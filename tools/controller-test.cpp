// Talks to a monco-ctl controller on USB with the Pedalboard's own Controller, without a DAW:
// connects, sends the board, then prints what the footswitches and the phone ask for (Ctrl+C to stop).
// Windows: cl /std:c++17 /EHsc /I dpf/distrho tools/controller-test.cpp plugins/Pedalboard/Engine.cpp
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
    pb::Controller c(vals.data(), &chain);
    c.start();
    bool was = false;
    for (int t = 0; t < seconds * 50; ++t) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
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
