// monco-ctl: a footswitch controller for the monco-fx Pedalboard, on an ESP32-C3 or ESP32-S3
// (any ESP32 with a native USB port and Bluetooth LE).
//
//   Button NAV (GPIO 4 to GND): press = next pedal (right), hold 0.6 s = previous pedal (left)
//   Button ON  (GPIO 5 to GND): turns the selected pedal on and off (latching switch: every flip; see ON_LATCHING)
//   Phone: the monco ctl web app (https://fx.monco.io/ctl/, Chrome on Android)
//          connects over Bluetooth LE and shows the selected pedal with all its controls. Wi-Fi stays free.
//   LED on PIN_LED (GPIO 6, see config.h): lit = selected pedal on, slow blink = no plugin.
//   RGB LED (if the board has one): green = selected pedal on, red = off, blue blink = no plugin.
//
// Plugin <-> controller: the native USB serial port; the plugin finds it by itself. The line protocol
// is in plugins/Pedalboard/Controller.hpp.
// Controller <-> phone: the Nordic UART Service, with the same lines. The phone says "sync" and gets
// the whole board (cat, chain, sel, on, val, bypass, link), then every change as the plugin sends it;
// it sends next, prev, toggle, sel, on, set and bypass, which go on to the plugin.
//
// Arduino IDE / arduino-cli: board "ESP32C3 Dev Module" (or "ESP32S3 Dev Module"), USB CDC On Boot: Enabled
// (arduino-cli: -b esp32:esp32:esp32c3:CDCOnBoot=cdc). If it stays silent after an upload, it is still
// in the bootloader: press RST.
#include <BLE.h>
#include "config.h"

static const int kMaxPedals = 15, kMaxParams = 15;

// ---- the board, as the plugin last told us ---------------------------------------------------------
String catalog = "";            // the engine's catalogue JSON, passed to the phone as it is
int chain[kMaxPedals]; int chainLen = 0;
int sel = -1;
bool pedalOn[kMaxPedals] = {};
float vals[kMaxPedals][kMaxParams] = {};
bool bypass = false;
int nPedals = 0;                // pedals the plugin has told us about
uint32_t lastRx = 0;            // millis() of the last line from the plugin
bool linked() { return lastRx && millis() - lastRx < 3000; }

void toPlugin(const String& s) { Serial.print(s); Serial.print('\n'); }

// ---- phone (Bluetooth LE, Nordic UART Service) ------------------------------------------------------
BLEStream ble(1024);
String outbox;                  // lines waiting for the phone; sent as fast as BLE takes them

void toPhone(const String& s) {
  if (!ble.isConnected()) return;
  if (outbox.length() > 32768) return;   // nobody is reading
  outbox += s; outbox += '\n';
}

String pluginVer = "";            // "x.y.z", as the plugin said ("ver plugin x.y.z")

void sendBoard() {
  toPhone(String("link ") + (linked() ? 1 : 0));
  toPhone("ver fw " FW_VERSION);
  if (pluginVer.length()) toPhone("ver plugin " + pluginVer);
  if (catalog.length()) toPhone("cat " + catalog);
  String c = "chain ";
  for (int k = 0; k < chainLen; ++k) { if (k) c += ','; c += chain[k]; }
  toPhone(c);
  toPhone("sel " + String(sel));
  for (int p = 0; p < nPedals; ++p) toPhone("on " + String(p) + " " + (pedalOn[p] ? 1 : 0));
  for (int p = 0; p < nPedals; ++p) {
    String v = "vals " + String(p);
    char b[16];
    for (int i = 0; i < kMaxParams; ++i) { snprintf(b, sizeof b, " %g", vals[p][i]); v += b; }
    toPhone(v);
  }
  toPhone(String("bypass ") + (bypass ? 1 : 0));
  toPhone("end");
}

// One notification at a time, a few ms apart: the BLE stack drops notifications it has no room for
void flushPhone() {
  if (!ble.isConnected()) { outbox = ""; return; }
  if (!outbox.length()) return;
  static uint32_t last = 0;
  if (millis() - last < BLE_PACE_MS) return;
  last = millis();
  const size_t n = outbox.length() < BLE_CHUNK ? outbox.length() : BLE_CHUNK;
  const size_t sent = ble.write((const uint8_t*)outbox.c_str(), n);
  if (sent) outbox.remove(0, sent);
}

String bleRx;
void handlePhoneLine(const String& l) {
  if (l == "sync") { outbox = ""; sendBoard(); return; }
  // only what the plugin understands goes on to it
  if (l == "next" || l == "prev" || l == "toggle" || l.startsWith("sel ") || l.startsWith("on ") ||
      l.startsWith("set ") || l.startsWith("bypass ") || l.startsWith("latest ")) toPlugin(l);
}

void readPhone() {
  while (ble.available()) {
    const int c = ble.read();
    if (c < 0) break;
    if (c == '\n') { handlePhoneLine(bleRx); bleRx = ""; }
    else if (c != '\r' && bleRx.length() < 128) bleRx += (char)c;
  }
}

// ---- plugin (USB serial) -----------------------------------------------------------------------------
String bootInfo() {
  static const char* names[] = {"unknown", "power-on", "ext", "software", "panic", "int-wdt", "task-wdt", "wdt",
                                "deep-sleep", "brownout", "sdio", "usb", "jtag", "efuse", "pwr-glitch", "cpu-lockup"};
  const int r = (int)esp_reset_reason();
  return String("boot ") + (r >= 0 && r < 16 ? names[r] : "?") + " up " + (millis() / 1000) + "s heap " + ESP.getFreeHeap();
}

String rx;
void handlePluginLine(String& l) {
  const bool was = linked();
  lastRx = millis();
  if (!was) toPhone("link 1");
  int p, i, v; float f;
  if (l == "hello") {
    toPlugin("monco-ctl 1"); toPlugin("ver fw " FW_VERSION); toPlugin(String("phone ") + (ble.isConnected() ? 1 : 0));
    toPlugin(bootInfo());   // why it last started and for how long it has run: the plugin ignores it, a monitor shows it
    return;
  }
  if (l.startsWith("ver plugin ")) pluginVer = l.substring(11);
  if (l == "ping" || l.startsWith("monco-ctl")) return;
  if (l.startsWith("cat ")) { catalog = l.substring(4); toPhone(l); return; }
  if (l.startsWith("chain")) {
    chainLen = 0;
    const char* s = l.c_str() + 5;
    while (*s && chainLen < kMaxPedals) {
      while (*s == ' ' || *s == ',') ++s;
      if (!*s) break;
      chain[chainLen++] = atoi(s);
      while (*s && *s != ',') ++s;
    }
    toPhone(l); return;
  }
  const char* s = l.c_str();
  if (sscanf(s, "sel %d", &p) == 1) sel = p;
  else if (sscanf(s, "on %d %d", &p, &v) == 2) { if (p >= 0 && p < kMaxPedals) { pedalOn[p] = v; if (p >= nPedals) nPedals = p + 1; } }
  else if (sscanf(s, "val %d %d %f", &p, &i, &f) == 3) { if (p >= 0 && p < kMaxPedals && i >= 0 && i < kMaxParams) vals[p][i] = f; }
  else if (sscanf(s, "bypass %d", &v) == 1) bypass = v;
  toPhone(l);   // sel, on, val, bypass, end
}

void readPlugin() {
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\n') { handlePluginLine(rx); rx = ""; }
    else if (c != '\r' && rx.length() < 16384) rx += c;
  }
}

// ---- buttons -----------------------------------------------------------------------------------------
struct Button {
  int pin; bool down = false; bool raw = false; uint32_t changed = 0, pressedAt = 0; bool longFired = false;
  explicit Button(int p) : pin(p) {}
  // a switch already closed at power-up is where it rests, not a press
  void begin() { pinMode(pin, INPUT_PULLUP); delay(5); raw = down = digitalRead(pin) == LOW; }
  // 1 = pressed, 2 = released, 0 = nothing
  uint32_t lastPress = 0;
  int poll() {
    const bool r = digitalRead(pin) == LOW;
    if (r != raw) { raw = r; changed = millis(); }
    if (raw == down || millis() - changed < DEBOUNCE_MS) return 0;
    if (raw && millis() - lastPress < LOCKOUT_MS) return 0;   // a bounce of the last press
    down = raw;
    if (down) lastPress = millis();
    return down ? 1 : 2;
  }
};
Button nav(PIN_NAV), onOff(PIN_ON);

void pollButtons() {
  // "sw nav|on 1|0": the bare presses and releases, for apps that want them (Resona: on = Ctrl held, nav = AltGr).
  // The plugin ignores them and keeps using next, prev and toggle.
  switch (nav.poll()) {
    case 1: nav.pressedAt = millis(); nav.longFired = false; toPlugin("sw nav 1"); break;
    case 2: toPlugin("sw nav 0"); if (!nav.longFired) toPlugin("next"); break;
  }
  if (nav.down && !nav.longFired && millis() - nav.pressedAt >= LONG_PRESS_MS) { nav.longFired = true; toPlugin("prev"); }
  const int e = onOff.poll();
  if (e) toPlugin(e == 1 ? "sw on 1" : "sw on 0");
  if (e == 1 || (ON_LATCHING && e == 2)) toPlugin("toggle");   // a latching switch toggles on every flip
}

// ---- LED ---------------------------------------------------------------------------------------------
void updateLed() {
  static uint32_t last = 0;
  if (millis() - last < 50) return;
  last = millis();
#if PIN_LED >= 0
  digitalWrite(PIN_LED, !linked() ? (millis() / 400) % 2 : (sel >= 0 && !bypass && pedalOn[sel]) ? HIGH : LOW);
#endif
#ifdef RGB_BUILTIN
  if (!linked()) { const bool b = (millis() / 400) % 2; rgbLedWrite(RGB_BUILTIN, 0, 0, b ? 24 : 0); return; }
  if (sel < 0) { rgbLedWrite(RGB_BUILTIN, 0, 0, 0); return; }
  if (bypass) { rgbLedWrite(RGB_BUILTIN, 24, 16, 0); return; }
  if (pedalOn[sel]) rgbLedWrite(RGB_BUILTIN, 0, 32, 0); else rgbLedWrite(RGB_BUILTIN, 24, 0, 0);
#endif
}

// ---- main --------------------------------------------------------------------------------------------
void setup() {
  Serial.setRxBufferSize(16384);   // the catalogue arrives in one line
  Serial.begin(115200);
  nav.begin(); onOff.begin();
#if PIN_LED >= 0
  pinMode(PIN_LED, OUTPUT);
#endif
  ble.begin(BLE_NAME);
}

void loop() {
  readPlugin();
  readPhone();
  pollButtons();
  flushPhone();
  updateLed();
  // with no phone, keep advertising so the app can come back (a dropped link must not need a reset)
  static uint32_t lastAdvCheck = 0;
  if (millis() - lastAdvCheck > 2000) {
    lastAdvCheck = millis();
    if (!ble.isConnected() && !BLE.getAdvertising().isAdvertising()) BLE.startAdvertising();
  }
  // tell the plugin when the phone comes and goes (its UI shows it)
  static bool hadPhone = false;
  if (ble.isConnected() != hadPhone) { hadPhone = !hadPhone; toPlugin(String("phone ") + (hadPhone ? 1 : 0)); }
  static bool wasLinked = false;
  const bool l = linked();
  if (wasLinked && !l) toPhone("link 0");
  wasLinked = l;
  // ask the plugin for the board until it answers (after a reset, or when the DAW opens later)
  static uint32_t lastHello = 0;
  if (!l && millis() - lastHello > 2000) { lastHello = millis(); toPlugin("hello"); }
  delay(1);
}
