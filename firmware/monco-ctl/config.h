// monco-ctl settings
#pragma once

// Footswitches: each one between the pin and GND (the internal pull-ups are used)
#define PIN_NAV 4            // press = next pedal, hold = previous pedal
#define PIN_ON  5            // selected pedal on/off
#define LONG_PRESS_MS 600

// The name the phone sees over Bluetooth
#define BLE_NAME "monco-ctl"

// This firmware's version: told to the plugin and the phone, which compares it with fx.monco.io/versions.json
#define FW_VERSION "0.2.0"

// Bluetooth pacing towards the phone: bytes per notification and the gap between them
#define BLE_CHUNK   180
#define BLE_PACE_MS 10
