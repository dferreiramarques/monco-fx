// Pedalboard: what the UI sees of the footswitch controller (Controller.hpp), through DPF's direct
// access. Kept apart from Controller.hpp so the UI does not pull in the serial port code (windows.h).
#pragma once
#include "PedalboardShared.hpp"
#include <atomic>

namespace pb {

struct ControllerStatus {
    std::atomic<bool> connected { false };   // a monco-ctl answered on a USB port
    std::atomic<bool> phone { false };       // the phone app is connected to it over Bluetooth
    std::atomic<bool> owner { true };        // false: another Pedalboard instance has the controller
    std::atomic<int> sel { -1 };             // the pedal the footswitches act on (registry index)
    std::atomic<int> requestSel { -1 };      // the UI asks to select this pedal (-1 = nothing asked)
    // versions as major*10000 + minor*100 + patch, 0 = unknown. The phone app looks up the latest
    // ones on fx.monco.io and passes them on through the controller: the plugin itself goes nowhere.
    std::atomic<int> firmware { 0 };         // the controller's firmware
    std::atomic<int> latestPlugin { 0 };
    std::atomic<int> latestFirmware { 0 };
};

inline int packVersion(int a, int b, int c) { return a * 10000 + b * 100 + c; }
inline int ownVersion() { return packVersion(PB_VERSION_MAJOR, PB_VERSION_MINOR, PB_VERSION_PATCH); }

// The plugin implements this; the UI finds it with dynamic_cast on getPluginInstancePointer()

struct HasControllerStatus {
    virtual ~HasControllerStatus() {}
    virtual ControllerStatus& controllerStatus() = 0;
};

} // namespace pb
