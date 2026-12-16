// Pedalboard: the monco-fx controller (an ESP32-C3/S3 with two footswitches and a web page for the phone,
// firmware in firmware/monco-ctl). It talks to the plugin over its native USB serial port, so it works
// in any DAW without MIDI routing, and it hears back what the board is doing.
//
// A background thread looks for the controller (USB CDC ports: COMx behind usbser on Windows,
// /dev/ttyACM* on Linux, /dev/cu.usbmodem* on macOS), says "hello" and waits for "monco-ctl 1".
// Then it sends the whole board and keeps it up to date; what the controller asks for goes to the
// audio thread through a small queue (the plugin applies it in run() and tells the host).
//
// Lines, plugin -> controller:
//   monco-ctl 1 | ver plugin x.y.z | cat <catalogue JSON> | chain 0,3,1 | sel p | on p 0|1 | val p i v | bypass 0|1 | end | ping
// Lines, controller -> plugin:
//   hello | next | prev | sel p | toggle | on p 0|1 | set p i v | bypass 0|1 | phone 0|1
//   ver fw x.y.z | latest plugin x.y.z | latest fw x.y.z   (the newest releases, as the phone app found them)
// p is the pedal's registry index (its place in the catalogue), i the engine parameter index.
//
// Only one Pedalboard instance drives the controller at a time; the others wait their turn.
#pragma once
#include "PedalboardShared.hpp"
#include "ControllerStatus.hpp"
#include "../../engine/monco_fx.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace pb {

// ---- serial port ---------------------------------------------------------------------------------

class SerialPort {
public:
    ~SerialPort() { close(); }
    bool isOpen() const {
#ifdef _WIN32
        return h != INVALID_HANDLE_VALUE;
#else
        return fd >= 0;
#endif
    }

    // Ports that may be the controller: USB CDC (ACM) devices only, so Bluetooth and UART ports are left alone
    static std::vector<std::string> candidates() {
        std::vector<std::string> out;
#ifdef _WIN32
        HKEY key;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &key) != ERROR_SUCCESS) return out;
        for (DWORD i = 0;; ++i) {
            char name[256], data[64];
            DWORD nl = sizeof(name), dl = sizeof(data), type = 0;
            if (RegEnumValueA(key, i, name, &nl, nullptr, &type, (BYTE*)data, &dl) != ERROR_SUCCESS) break;
            if (type != REG_SZ || dl == 0) continue;
            data[dl < sizeof(data) ? dl : sizeof(data) - 1] = 0;
            if (std::strstr(name, "USBSER")) out.push_back(data);
        }
        RegCloseKey(key);
#else
        if (DIR* d = opendir("/dev")) {
            while (dirent* e = readdir(d)) {
                if (!std::strncmp(e->d_name, "ttyACM", 6) || !std::strncmp(e->d_name, "cu.usbmodem", 11))
                    out.push_back(std::string("/dev/") + e->d_name);
            }
            closedir(d);
        }
#endif
        return out;
    }

    bool open(const std::string& name) {
        close();
#ifdef _WIN32
        const std::string path = "\\\\.\\" + name;
        h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        DCB dcb = {};
        dcb.DCBlength = sizeof(dcb);
        GetCommState(h, &dcb);
        dcb.BaudRate = 115200; dcb.ByteSize = 8; dcb.Parity = NOPARITY; dcb.StopBits = ONESTOPBIT;
        dcb.fBinary = TRUE; dcb.fOutxCtsFlow = FALSE; dcb.fOutxDsrFlow = FALSE;
        // DTR and RTS low: on the ESP32's USB serial they are the boot and reset lines (DTR high on a
        // reset starts the chip in download mode)
        dcb.fDtrControl = DTR_CONTROL_DISABLE;
        dcb.fRtsControl = RTS_CONTROL_DISABLE;
        dcb.fOutX = FALSE; dcb.fInX = FALSE;
        if (!SetCommState(h, &dcb)) { close(); return false; }
        COMMTIMEOUTS t = {};
        t.ReadIntervalTimeout = MAXDWORD; t.ReadTotalTimeoutMultiplier = MAXDWORD; t.ReadTotalTimeoutConstant = 50;
        t.WriteTotalTimeoutConstant = 500;
        SetCommTimeouts(h, &t);
        PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
        return true;
#else
        fd = ::open(name.c_str(), O_RDWR | O_NOCTTY);
        if (fd < 0) return false;
        termios t = {};
        if (tcgetattr(fd, &t) != 0) { close(); return false; }
        cfmakeraw(&t);
        cfsetispeed(&t, B115200); cfsetospeed(&t, B115200);
        t.c_cflag |= CLOCAL | CREAD;
        t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 1;   // reads return after 100 ms without data
        t.c_cflag &= ~HUPCL;
        tcsetattr(fd, TCSANOW, &t);
        int lines = TIOCM_DTR | TIOCM_RTS;   // low, as on Windows
        ioctl(fd, TIOCMBIC, &lines);
        tcflush(fd, TCIOFLUSH);
        return true;
#endif
    }

    void close() {
#ifdef _WIN32
        if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); h = INVALID_HANDLE_VALUE; }
#else
        if (fd >= 0) { ::close(fd); fd = -1; }
#endif
    }

    // -1 on error, else bytes read (0 after a short wait)
    int read(char* buf, int cap) {
#ifdef _WIN32
        DWORD got = 0;
        if (!ReadFile(h, buf, (DWORD)cap, &got, nullptr)) return -1;
        return (int)got;
#else
        const ssize_t got = ::read(fd, buf, (size_t)cap);
        return got < 0 ? -1 : (int)got;
#endif
    }

    bool write(const std::string& s) {
        size_t done = 0;
        while (done < s.size()) {
#ifdef _WIN32
            DWORD w = 0;
            if (!WriteFile(h, s.data() + done, (DWORD)(s.size() - done), &w, nullptr) || w == 0) return false;
#else
            const ssize_t w = ::write(fd, s.data() + done, s.size() - done);
            if (w <= 0) return false;
#endif
            done += (size_t)w;
        }
        return true;
    }

private:
#ifdef _WIN32
    HANDLE h = INVALID_HANDLE_VALUE;
#else
    int fd = -1;
#endif
};

// ---- controller link -----------------------------------------------------------------------------

// A trace for support, only when the file is there: create %TEMP%\monco-ctl.log (or /tmp/monco-ctl.log), reopen the plugin.
inline FILE* traceFile() {
    static FILE* f = [] () -> FILE* {
#ifdef _WIN32
        const char* dir = std::getenv("TEMP");
#else
        const char* dir = "/tmp";
#endif
        if (!dir) return nullptr;
        const std::string path = std::string(dir) + "/monco-ctl.log";
        FILE* probe = std::fopen(path.c_str(), "r");
        if (!probe) return nullptr;
        std::fclose(probe);
        return std::fopen(path.c_str(), "a");
    }();
    return f;
}
inline void trace(const void* who, const char* fmt, ...) {
    FILE* f = traceFile();
    if (!f) return;
    static std::atomic<int> lines { 0 };
    if (++lines > 20000) return;
    char b[256];
    va_list ap; va_start(ap, fmt);
    std::vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    const long long ms = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count() % 1000000;
    std::fprintf(f, "%6lld.%03lld %p %s\n", ms / 1000, ms % 1000, who, b);
    std::fflush(f);
}

// The one Pedalboard that drives the controller (per process). It has to be one the host runs: hosts keep
// extra instances (Studio One does) whose run() is never called, and an owner like that would take the
// footswitches' changes and never apply them. So the instance that last ran takes over an owner that stopped running.
inline std::atomic<void*>& controllerOwner() { static std::atomic<void*> owner { nullptr }; return owner; }
inline std::atomic<void*>& lastRunner() { static std::atomic<void*> runner { nullptr }; return runner; }
inline std::atomic<int64_t>& ownerRanAt() { static std::atomic<int64_t> t { 0 }; return t; }
inline int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

class Controller {
public:
    struct Cmd { int index; float value; };

    // vals: the plugin's parameter values (read only here); chainCode: the board, as the plugin keeps it
    Controller(const float* vals, const std::atomic<uint64_t>* chainCode) : vals(vals), chainCode(chainCode) {}
    ~Controller() { stop(); }

    void start() { if (!thread.joinable()) { running = true; thread = std::thread([this] { loop(); }); } }
    void stop() {
        running = false;
        if (thread.joinable()) thread.join();
        void* me = this;
        controllerOwner().compare_exchange_strong(me, nullptr);
        me = this;
        lastRunner().compare_exchange_strong(me, nullptr);
    }

    // Audio thread, every run(): this instance is alive in the host
    void ran() {
        ++runs;
        if (lastRunner().load(std::memory_order_relaxed) != this) lastRunner().store(this, std::memory_order_relaxed);
        if (controllerOwner().load(std::memory_order_relaxed) == this) ownerRanAt().store(nowMs(), std::memory_order_relaxed);
    }

    bool isConnected() const { return status.connected.load(); }
    ControllerStatus& getStatus() { return status; }

    // Audio thread: the next parameter change the controller asked for
    bool pop(Cmd& c) {
        const unsigned t = tail.load(std::memory_order_relaxed);
        if (t == head.load(std::memory_order_acquire)) return false;
        c = queue[t % kQueue];
        tail.store(t + 1, std::memory_order_release);
        ++applied;
        return true;
    }

private:
    static const unsigned kQueue = 256;
    const float* vals;
    const std::atomic<uint64_t>* chainCode;
    std::thread thread;
    std::atomic<bool> running { false };
    std::atomic<unsigned> runs { 0 }, applied { 0 };
    ControllerStatus status;
    Cmd queue[kQueue] = {};
    std::atomic<unsigned> head { 0 }, tail { 0 };

    SerialPort port;
    std::string rx;
    int sel = -1;
    // what the controller has been told, to send only changes
    uint64_t sentChain = 0;
    int sentSel = -2;
    std::vector<float> sent;
    std::vector<char> unsent;

    void push(int index, float v) {
        const unsigned h = head.load(std::memory_order_relaxed);
        if (h - tail.load(std::memory_order_acquire) >= kQueue) return;   // full: drop it
        queue[h % kQueue] = { index, v };
        head.store(h + 1, std::memory_order_release);
    }

    bool sleepFor(int ms) {
        for (int t = 0; t < ms && running; t += 20) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        return running;
    }

    void loop() {
        if (!sleepFor(1500)) return;   // hosts scanning plugins open and close instances quickly
        while (running) {
            if (!claim()) {
                if (status.owner) trace(this, "not the owner (owner %p, last ran %p, runs %u)", controllerOwner().load(), lastRunner().load(), runs.load());
                status.owner = false; sleepFor(500); continue;
            }
            if (!status.owner) trace(this, "owner (runs %u)", runs.load());
            status.owner = true;
            if (!connect()) { sleepFor(2000); continue; }
            status.connected = true;
            trace(this, "connected (runs %u)", runs.load());
            sendAll();
            auto lastPing = std::chrono::steady_clock::now();
            while (running) {
                char buf[512];
                const int n = port.read(buf, sizeof(buf));
                if (n < 0) break;
                for (int k = 0; k < n; ++k) {
                    if (buf[k] == '\n') { if (rx != "ping") trace(this, "<- %s", rx.c_str()); handle(rx); rx.clear(); }
                    else if (buf[k] != '\r' && rx.size() < 512) rx += buf[k];
                }
                if (controllerOwner().load() != this) { trace(this, "taken over"); break; }   // a running instance took over
                {
                    static thread_local unsigned lastApplied = 0; static thread_local auto lastLog = std::chrono::steady_clock::now();
                    const auto t = std::chrono::steady_clock::now();
                    if (applied != lastApplied || t - lastLog > std::chrono::seconds(5)) {
                        trace(this, "runs %u, applied %u, queued %u", runs.load(), applied.load(), head.load() - tail.load());
                        lastApplied = applied; lastLog = t;
                    }
                }
                if (!sendChanges()) break;
                const auto now = std::chrono::steady_clock::now();
                if (now - lastPing > std::chrono::seconds(1)) { if (!port.write("ping\n")) break; lastPing = now; }
            }
            status.connected = false; status.phone = false;
            port.close();
        }
        port.close();
    }

    // Free: take it if this one runs, or nobody ever ran. Held by an instance that hasn't run for 2 s: take it if this one runs.
    bool claim() {
        void* cur = controllerOwner().load();
        if (cur == this) return true;
        void* const runner = lastRunner().load();
        const bool runs = runner == this;
        const bool want = cur == nullptr ? (runs || runner == nullptr) : (runs && nowMs() - ownerRanAt().load() > 2000);
        if (!want || !controllerOwner().compare_exchange_strong(cur, this)) return false;
        ownerRanAt() = nowMs();
        return true;
    }

    bool connect() {
        for (const std::string& name : SerialPort::candidates()) {
            if (!running) return false;
            if (!port.open(name)) continue;
            rx.clear();
            // opening the port may reset the ESP32: say hello a few times while it boots
            for (int waited = 0; waited < 3000 && running; waited += 50) {
                if (waited % 500 == 0 && !port.write("hello\n")) break;
                {
                    char buf[256];
                    const int n = port.read(buf, sizeof(buf));
                    if (n < 0) break;
                    bool found = false;
                    for (int k = 0; k < n; ++k) {   // lines after the answer (ver fw, phone) are handled too
                        if (buf[k] == '\n') {
                            if (found) handle(rx);
                            else if (rx.compare(0, 9, "monco-ctl") == 0) found = true;
                            rx.clear();
                        } else if (buf[k] != '\r' && rx.size() < 256) rx += buf[k];
                    }
                    if (found) return true;
                }
            }
            port.close();
        }
        return false;
    }

    Chain chain() const { return decodeChain(chainCode->load()); }

    void fixSel(const Chain& c) {
        if (c.n == 0) { sel = -1; return; }
        if (sel < 0 || !c.has(sel)) sel = c.order[0];
    }

    bool line(const char* fmt, ...) {
        char b[96];
        va_list ap; va_start(ap, fmt);
        std::vsnprintf(b, sizeof(b), fmt, ap);
        va_end(ap);
        trace(this, "-> %s", b);
        return port.write(b);
    }

    void sendAll() {
        port.write("ver plugin " PB_VERSION_STRING "\n");
        std::string cat = "cat ";
        for (const char* s = mfx_catalog_json(); *s; ++s) if (*s != '\n' && *s != '\r') cat += *s;
        cat += '\n';
        port.write(cat);
        sentChain = ~chainCode->load();   // force everything out
        sentSel = -2;
        // "not sent yet" is a flag, not NaN: the plugin builds with -ffast-math, where v == NaN can come out true
        sent.assign((size_t)paramCount(), 0.f);
        unsent.assign((size_t)paramCount(), 1);
        sendChanges();
        port.write("end\n");
    }

    bool sendChanges() {
        const uint64_t code = chainCode->load();
        const Chain c = decodeChain(code);
        const int asked = status.requestSel.exchange(-1);   // a click on a pedal in the UI
        if (asked >= 0 && c.has(asked)) sel = asked;
        fixSel(c);
        status.sel = sel;
        if (code != sentChain) {
            std::string s = "chain ";
            for (int k = 0; k < c.n; ++k) { if (k) s += ','; s += std::to_string((int)c.order[k]); }
            s += '\n';
            if (!port.write(s)) return false;
            sentChain = code;
        }
        if (sel != sentSel) { if (!line("sel %d\n", sel)) return false; sentSel = sel; }
        for (int i = 0; i < paramCount(); ++i) {
            const float v = vals[i];
            if (!unsent[(size_t)i] && v == sent[(size_t)i]) continue;
            sent[(size_t)i] = v; unsent[(size_t)i] = 0;
            bool ok;
            if (i == kBypass) ok = line("bypass %d\n", v > 0.5f ? 1 : 0);
            else if (slotOf(i) == 0) ok = line("on %d %d\n", pedalOf(i), v > 0.5f ? 1 : 0);
            else ok = line("val %d %d %g\n", pedalOf(i), slotOf(i) - 1, (double)v);
            if (!ok) return false;
        }
        return true;
    }

    void handle(const std::string& l) {
        const char* s = l.c_str();
        int p = 0, i = 0;
        float v = 0;
        const Chain c = chain();
        fixSel(c);
        if (!std::strcmp(s, "hello")) { port.write("monco-ctl 1\n"); sendAll(); }
        else if (!std::strcmp(s, "next") || !std::strcmp(s, "prev")) {
            if (c.n == 0) return;
            const int at = c.indexOf(sel), step = s[0] == 'n' ? 1 : c.n - 1;
            sel = c.order[(at + step) % c.n];
        }
        else if (std::sscanf(s, "sel %d", &p) == 1) { if (c.has(p)) sel = p; }
        else if (!std::strcmp(s, "toggle")) { if (sel >= 0) push(onIndex(sel), vals[onIndex(sel)] > 0.5f ? 0.f : 1.f); }
        else if (std::sscanf(s, "on %d %f", &p, &v) == 2) { if (p >= 0 && p < pedalCount()) push(onIndex(p), v > 0.5f ? 1.f : 0.f); }
        else if (std::sscanf(s, "set %d %d %f", &p, &i, &v) == 3) {
            if (p < 0 || p >= pedalCount() || i < 0 || i >= kSlots - 1) return;
            const mfx::PedalInfo* info = mfx::registryInfo(p);
            if (i >= info->paramCount || info->params[i].hidden) return;
            const mfx::ParamInfo& q = info->params[i];
            push(paramIndex(p, i), v < q.min ? q.min : v > q.max ? q.max : v);
        }
        else if (std::sscanf(s, "bypass %f", &v) == 1) push(kBypass, v > 0.5f ? 1.f : 0.f);
        else if (std::sscanf(s, "phone %d", &p) == 1) status.phone = p != 0;
        else {
            int a = 0, b = 0, c = 0;
            if (std::sscanf(s, "ver fw %d.%d.%d", &a, &b, &c) == 3) status.firmware = packVersion(a, b, c);
            else if (std::sscanf(s, "latest plugin %d.%d.%d", &a, &b, &c) == 3) status.latestPlugin = packVersion(a, b, c);
            else if (std::sscanf(s, "latest fw %d.%d.%d", &a, &b, &c) == 3) status.latestFirmware = packVersion(a, b, c);
        }
    }
};

} // namespace pb
