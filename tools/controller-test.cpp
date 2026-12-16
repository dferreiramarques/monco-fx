// Talks to a monco-ctl controller on USB with the Pedalboard's own Controller, without a DAW:
// connects, sends the board, then prints what the footswitches and the phone ask for (Ctrl+C to stop).
//   controller-test [seconds] [two]   two: first an instance the "host" never runs, then one it runs,
//                                      which must take the controller over (Studio One keeps such instances)
// Build it with the plugin's float flags (-ffast-math), or it can miss bugs the plugin has:
//   g++ -std=gnu++17 -O3 -ffast-math -Idpf/distrho tools/controller-test.cpp plugins/Pedalboard/Engine.cpp -o controller-test -static
//   (MSVC: cl /std:c++17 /EHsc /O2 /fp:fast /I dpf/distrho tools/controller-test.cpp plugins/Pedalboard/Engine.cpp advapi32.lib)
#include "../plugins/Pedalboard/Controller.hpp"
#include <cstdio>

int main(int argc, char** argv) {
    const int seconds = argc > 1 ? std::atoi(argv[1]) : 30;
    std::vector<float> vals((size_t)pb::paramCount(), 0.f);
    for (int p = 0; p < pb::pedalCount(); ++p) {
        const mfx::PedalInfo* info = mfx::registryInfo(p);
        vals[(size_t)pb::onIndex(p)] = pb::defaultOn(p) ? 1.f : 0.f;
        for (int i = 0; i < info->paramCount && i < pb::kSlots - 1; ++i) vals[(size_t)pb::paramIndex(p, i)] = info->params[i].def;
    }
    std::atomic<uint64_t> chain { pb::encodeChain(pb::parseChain(pb::kDefaultChain)) };
    const bool two = argc > 2 && std::string(argv[2]) == "two";
    pb::Controller idle(vals.data(), &chain);   // never runs
    if (two) {
        idle.start();
        for (int t = 0; t < 300 && !idle.isConnected(); ++t) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        std::printf("idle instance: %s\n", idle.isConnected() ? "connected" : "not connected"); std::fflush(stdout);
    }
    pb::Controller c(vals.data(), &chain);
    c.start();
    bool was = false;
    for (int t = 0; t < seconds * 50; ++t) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        c.ran();   // as the plugin's run() does
        if (two && t == seconds * 25) { std::printf("idle instance now: %s\n", idle.isConnected() ? "connected" : "not connected"); std::fflush(stdout); }
        if (c.isConnected() != was) { was = !was; std::printf(was ? "controller connected\n" : "controller gone\n"); std::fflush(stdout); }
        pb::Controller::Cmd cmd;
        while (c.pop(cmd)) {   // as the plugin's run() does
            vals[(size_t)cmd.index] = cmd.value;
            std::printf("param %d = %g\n", cmd.index, (double)cmd.value); std::fflush(stdout);
        }
    }
    c.stop();
    { pb::ControllerStatus& s = c.getStatus(); std::printf("status: phone %d, firmware %d, latest plugin %d, latest fw %d\n", (int)s.phone, s.firmware.load(), s.latestPlugin.load(), s.latestFirmware.load()); }
    std::printf(was ? "ok\n" : "never connected\n");
    return was ? 0 : 1;
}
