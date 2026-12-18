// monco-ctl settings
#pragma once

// Footswitches: each one between the pin and GND (the internal pull-ups are used)
#define PIN_NAV 4            // press = next pedal, hold = previous pedal
#define PIN_ON  5            // selected pedal on/off
#define ON_LATCHING 1        // 1 = the on/off switch latches (stays closed/open): every flip toggles. 0 = momentary
// Status LED: pin -> 220-330 ohm resistor -> LED anode (long leg), cathode (short leg) -> GND.
// Lit = selected pedal on; dark = off; slow blink = no plugin. -1 = no LED.
#define PIN_LED 6
#define LONG_PRESS_MS 600
#define DEBOUNCE_MS   50   // a contact must hold this long to count
#define LOCKOUT_MS   250   // after a press, ignore the switch this long (wires and worn switches bounce)

// The name the phone sees over Bluetooth
#define BLE_NAME "monco-ctl"

// This firmware's version: told to the plugin and the phone, which compares it with fx.monco.io/versions.json
#define FW_VERSION "0.2.0"

// Bluetooth pacing towards the phone: bytes per notification and the gap between them
#define BLE_CHUNK   180
#define BLE_PACE_MS 10
