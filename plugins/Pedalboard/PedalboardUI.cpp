// Pedalboard UI: Kerf's rack. The pedals stand in the order the sound goes through them; drag one by
// its name to move it, × takes it off the board (it keeps its settings), the + tile after the last pedal
// (always there) lists the pedals that are off and puts one back at the end, ⋯ opens every control, the footswitch turns a pedal on and off.
#include "DistrhoUI.hpp"
#include "DistrhoPlugin.hpp"   // Plugin, for the controller state (direct access)
#include "PedalboardShared.hpp"
#include "ControllerStatus.hpp"
#include "../common/PedalLook.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

START_NAMESPACE_DISTRHO

static const float W = DISTRHO_UI_DEFAULT_WIDTH, H = DISTRHO_UI_DEFAULT_HEIGHT;
static const float RX = 24, RY = 78, PW = 132, PH = 270, GAP = 10;       // rack geometry
static const float ADDW = 124;

using look::rgba;

// The two controls on the pedal itself (the rest are behind ⋯), as in Kerf's rack
static const struct { const char* pedal; const char* a; const char* b; } kMain[] = {
    { "kerf.comp", "ratio", "mix" }, { "kerf.bits", "bits", "mix" }, { "kerf.drive", "drive", "mix" },
    { "kerf.reverb", "mode", "mix" }, { "monco.greenringer", "drive", "level" },
    { "monco.valvechannel", "gain", "fader" }, { "monco.kappa60", "gain", "volume" },
};

enum Action { aNone, aKnob, aButton, aOn, aRemove, aMore, aHandle, aAdd, aBypass, aClose, aBackdrop, aPlus };
struct Hot { Action act; int pedal, param; float x, y, w, h; };   // param: DPF index; box x,y,w,h

class PedalboardUI : public UI {
public:
    PedalboardUI() : UI(W, H), fScale(getScaleFactor()) {
        loadSharedResources();
        if (std::fabs(fScale - 1.0) > 0.001) { setGeometryConstraints(W * fScale, H * fScale, true); setSize(W * fScale, H * fScale); }
        else setGeometryConstraints(W, H, true);
        nPedals = pb::pedalCount();
        vals = new float[pb::paramCount()];
        for (int i = 0; i < pb::paramCount(); ++i) vals[i] = 0;
        for (int p = 0; p < nPedals; ++p) {
            const mfx::PedalInfo* info = mfx::registryInfo(p);
            vals[pb::onIndex(p)] = pb::defaultOn(p) ? 1.f : 0.f;
            for (int i = 0; i < info->paramCount && i < pb::kSlots - 1; ++i) vals[pb::paramIndex(p, i)] = info->params[i].def;
        }
        chain = pb::parseChain(pb::kDefaultChain);
        // the footswitch controller's state, straight from the plugin (DISTRHO_PLUGIN_WANT_DIRECT_ACCESS)
        if (Plugin* plugin = static_cast<Plugin*>(getPluginInstancePointer()))
            if (pb::HasControllerStatus* h = dynamic_cast<pb::HasControllerStatus*>(plugin)) ctl = &h->controllerStatus();
    }
    ~PedalboardUI() override { delete[] vals; }

protected:
    void parameterChanged(uint32_t i, float v) override {
        if ((int)i >= pb::paramCount()) return;
        vals[i] = v; repaint();
    }
    void stateChanged(const char* key, const char* value) override {
        if (std::strcmp(key, "chain") == 0) { chain = pb::parseChain(value); repaint(); }
    }

    // the controller changes on its own: repaint when what it shows changes
    void uiIdle() override {
        if (!ctl) return;
        const int now = (ctl->connected ? 1 : 0) | (ctl->phone ? 2 : 0) | (ctl->owner ? 4 : 0) | ((ctl->sel.load() + 1) << 3)
                      ^ (ctl->latestPlugin * 31) ^ (ctl->latestFirmware * 17) ^ (ctl->firmware * 7);
        if (now != shownCtl) { shownCtl = now; repaint(); }
    }

    void onNanoDisplay() override {
        if (std::fabs(fScale - 1.0) > 0.001) scale(fScale, fScale);
        nHot = 0;
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        drawBackground();
        drawHeader();
        drawRack();
        if (editor >= 0) drawEditor(editor);
        else if (addMenu) drawAddMenu();
        else if (knobDrag >= 0) drawBubble();
    }

    bool onMouse(const MouseEvent& ev) override {
        if (ev.button != 1) return false;
        const float mx = ev.pos.getX() / fScale, my = ev.pos.getY() / fScale;
        if (!ev.press) {
            if (knobDrag >= 0) { editParameter(knobDrag, false); knobDrag = -1; repaint(); }
            if (pedalDrag >= 0) {
                if (dragMoved) { chain = previewChain(); sendChain(); }
                else if (ctl && ctl->connected) ctl->requestSel = pedalDrag;   // a click on the name: the footswitches act on this pedal
                pedalDrag = -1; repaint();
            }
            return true;
        }
        const Hot* h = hit(mx, my);
        if (!h) return false;
        switch (h->act) {
        case aNone: break;
        case aKnob: {
            const int p = h->param;
            if (p == lastKnob && ev.time - lastTime < 350) { setParam(p, paramDef(p), true); lastKnob = -1; return true; }
            lastKnob = p; lastTime = ev.time;
            knobDrag = p; dragY = my; dragV = vals[p];
            editParameter(p, true); repaint();
            break; }
        case aButton: {
            setParam(h->param, look::nextValue(paramInfo(h->param), vals[h->param]), true);
            break; }
        case aOn: setParam(pb::onIndex(h->pedal), vals[pb::onIndex(h->pedal)] > 0.5f ? 0.f : 1.f, true); break;
        case aBypass: setParam(pb::kBypass, vals[pb::kBypass] > 0.5f ? 0.f : 1.f, true); break;
        case aRemove: chain.remove(h->pedal); sendChain(); break;
        case aAdd: chain.add(h->pedal); addMenu = false; sendChain(); break;
        case aPlus: addMenu = true; repaint(); break;
        case aMore: editor = h->pedal; repaint(); break;
        case aClose: case aBackdrop: editor = -1; addMenu = false; repaint(); break;
        case aHandle:
            pedalDrag = h->pedal; dragMoved = false; dragStartX = mx;
            grab = mx - (RX + chain.indexOf(h->pedal) * (PW + GAP)); dragX = mx - grab;
            break;
        }
        return true;
    }

    bool onMotion(const MotionEvent& ev) override {
        const float mx = ev.pos.getX() / fScale, my = ev.pos.getY() / fScale;
        if (knobDrag >= 0) {
            const mfx::ParamInfo& q = paramInfo(knobDrag);
            const bool fine = ev.mod & kModifierShift;
            const float d = dragY - my;
            float v = dragV + d / (fine ? 800.f : 200.f) * (q.max - q.min);
            if (q.kind != mfx::kKnob) v = dragV + std::round(d / 18.f);   // one step every 18 px
            setParam(knobDrag, look::quantise(q, v));
            return true;
        }
        if (pedalDrag >= 0) {
            if (!dragMoved && std::fabs(mx - dragStartX) < 5) return true;
            dragMoved = true;
            dragX = mx - grab;
            repaint();
            return true;
        }
        return false;
    }

    bool onScroll(const ScrollEvent& ev) override {
        const Hot* h = hit(ev.pos.getX() / fScale, ev.pos.getY() / fScale);
        if (!h || h->act != aKnob) return false;
        const mfx::ParamInfo& q = paramInfo(h->param);
        const float s = ev.delta.getY() > 0 ? 1.f : -1.f;
        const float step = q.kind != mfx::kKnob ? 1.f : q.step > 0 ? q.step : (q.max - q.min) / 50.f;
        setParam(h->param, look::quantise(q, vals[h->param] + s * step), true);
        return true;
    }

private:
    double fScale;
    pb::ControllerStatus* ctl = nullptr;
    int shownCtl = -1;
    int nPedals = 0;
    float* vals = nullptr;
    pb::Chain chain;
    Hot hots[160]; int nHot = 0;
    int editor = -1;
    bool addMenu = false;   // the list the + tile opens
    float plusX = 0;        // where the + tile is, for the list
    int knobDrag = -1, lastKnob = -1; uint lastTime = 0; float dragY = 0, dragV = 0;
    int pedalDrag = -1; bool dragMoved = false; float dragStartX = 0, dragX = 0, grab = 0;

    // ---------- parameters ----------
    const mfx::ParamInfo& paramInfo(int index) const {
        return mfx::registryInfo(pb::pedalOf(index))->params[pb::slotOf(index) - 1];
    }
    float paramDef(int index) const { return paramInfo(index).def; }
    void setParam(int p, float v, bool gesture = false) {
        vals[p] = v;
        if (gesture) editParameter(p, true);
        setParameterValue(p, v);
        if (gesture) editParameter(p, false);
        repaint();
    }
    void sendChain() {
        char buf[512];
        pb::formatChain(chain, buf, sizeof buf);
        setState("chain", buf);
        repaint();
    }
    // ---------- hit testing ----------
    void addHot(Action a, int pedal, int param, float x, float y, float w, float h) {
        if (nHot < (int)(sizeof hots / sizeof hots[0])) hots[nHot++] = { a, pedal, param, x, y, w, h };
    }
    const Hot* hit(float x, float y) const {
        for (int i = nHot - 1; i >= 0; --i) {   // last drawn is on top
            const Hot& h = hots[i];
            if (x >= h.x && x <= h.x + h.w && y >= h.y && y <= h.y + h.h) return &h;
        }
        return nullptr;
    }

    // While a pedal is dragged, the others make room where it would land
    pb::Chain previewChain() const {
        pb::Chain c = chain;
        if (pedalDrag < 0 || !dragMoved) return c;
        int at = (int)std::floor((dragX + PW / 2 - RX) / (PW + GAP));
        c.insert(pedalDrag, at);
        return c;
    }

    void label(float x, float y, const char* s, float size, Color c, int align = ALIGN_CENTER | ALIGN_MIDDLE) {
        look::label(*this, x, y, s, size, c, align);
    }

    // ---------- drawing ----------
    void drawBackground() {
        beginPath(); rect(0, 0, W, H);
        fillPaint(linearGradient(0, 0, 0, H, rgba(38, 38, 42), rgba(22, 22, 25))); fill();
        // the board: a dark plank with rails
        beginPath(); roundedRect(12, RY - 14, W - 24, PH + 28, 10);
        fillPaint(linearGradient(0, RY - 14, 0, RY + PH + 14, rgba(54, 54, 60), rgba(34, 34, 38))); fill();
        strokeColor(rgba(0, 0, 0, 120)); strokeWidth(1); stroke();
        for (float y : { RY + 40.f, RY + PH - 40.f }) {
            beginPath(); rect(12, y, W - 24, 3); fillColor(rgba(0, 0, 0, 60)); fill();
        }
    }

    void drawHeader() {
        label(24, 34, "monco", 14, rgba(160, 160, 168), ALIGN_LEFT | ALIGN_MIDDLE);
        label(78, 34, "Pedalboard", 22, rgba(236, 236, 240), ALIGN_LEFT | ALIGN_MIDDLE);
        label(212, 35, "Drag a pedal by its name to move it  \xc2\xb7  \xc3\x97 takes it off  \xc2\xb7  \xe2\x8b\xaf every control",
              12, rgba(140, 140, 150), ALIGN_LEFT | ALIGN_MIDDLE);
        // Bypass: the whole board
        const bool by = vals[pb::kBypass] > 0.5f;
        const float bx = W - 132, by0 = 18, bw = 108, bh = 32;
        beginPath(); roundedRect(bx, by0, bw, bh, 6);
        fillColor(by ? rgba(196, 64, 52) : rgba(58, 58, 64)); fill();
        strokeColor(rgba(0, 0, 0, 120)); strokeWidth(1); stroke();
        beginPath(); circle(bx + 16, by0 + bh / 2, 4.5f); fillColor(by ? rgba(255, 210, 200) : rgba(90, 90, 96)); fill();
        label(bx + 62, by0 + bh / 2 + 1, "BYPASS", 13, rgba(240, 240, 244));
        addHot(aBypass, -1, pb::kBypass, bx, by0, bw, bh);
        label(W - 146, 35, "IN \xe2\x86\x92 \xe2\x86\x92 OUT", 11, rgba(120, 120, 130), ALIGN_RIGHT | ALIGN_MIDDLE);
        drawControllerStatus();
    }

    // monco-ctl: is the footswitch controller there, and the phone behind it
    void drawControllerStatus() {
        if (!ctl) return;
        const float y = 56;
        const bool on = ctl->connected, owner = ctl->owner;

        // newer releases, as the phone app found them on fx.monco.io (the plugin itself never goes online)
        char u[160] = "";
        const int lp = ctl->latestPlugin, lf = ctl->latestFirmware, fw = ctl->firmware;
        auto ver = [](int v, char* out, size_t cap) { std::snprintf(out, cap, "%d.%d.%d", v / 10000, v / 100 % 100, v % 100); };
        char a[16], f[16];
        if (lp > pb::ownVersion()) { ver(lp, a, sizeof a); std::snprintf(u, sizeof u, "Pedalboard %s", a); }
        if (on && fw && lf > fw) {
            ver(lf, f, sizeof f);
            const size_t k = std::strlen(u);
            std::snprintf(u + k, sizeof u - k, "%smonco-ctl firmware %s", k ? "  \xc2\xb7  " : "", f);
        }

        beginPath(); circle(216, y, 4);
        fillColor(on ? rgba(80, 200, 110) : rgba(90, 90, 98)); fill();
        char b[160];
        if (on) std::snprintf(b, sizeof b, "monco-ctl connected  \xc2\xb7  phone %s%s", ctl->phone ? "connected" : "not connected",
                              u[0] ? "" : "  \xc2\xb7  click a pedal's name to put the footswitches on it");   // the hint gives way to an update
        else if (!owner) std::snprintf(b, sizeof b, "monco-ctl is driven by another Pedalboard instance");
        else std::snprintf(b, sizeof b, "monco-ctl footswitch controller not found (plug it in by USB)");
        label(226, y + 1, b, 11, on ? rgba(170, 200, 176) : rgba(120, 120, 130), ALIGN_LEFT | ALIGN_MIDDLE);

        if (u[0]) {
            char line[220];
            std::snprintf(line, sizeof line, "Update available: %s  \xe2\x80\x94  fx.monco.io", u);
            label(W - 24, y + 1, line, 11, rgba(245, 170, 60), ALIGN_RIGHT | ALIGN_MIDDLE);
        }
    }

    void drawRack() {
        const pb::Chain c = previewChain();
        // the cable: the order the sound goes
        if (c.n > 0) {
            beginPath(); moveTo(12, RY + PH / 2); lineTo(RX + c.n * (PW + GAP) - GAP / 2, RY + PH / 2);
            strokeColor(rgba(20, 20, 22)); strokeWidth(5); stroke();
        }
        for (int k = 0; k < c.n; ++k) {
            const int p = c.order[k];
            if (p == pedalDrag && dragMoved) continue;   // drawn last, under the pointer
            drawPedal(p, RX + k * (PW + GAP), RY, true);
        }
        // the + tile, always after the last pedal: opens the list of pedals that are off the board
        const int nOut = outPedals(nullptr);
        const float x = RX + c.n * (PW + GAP), y = RY;
        plusX = x;
        const bool can = nOut > 0;
        beginPath(); roundedRect(x, y, ADDW, PH, 10);
        fillColor(rgba(255, 255, 255, addMenu ? 22 : 10)); fill();
        strokeColor(rgba(255, 255, 255, can ? 60 : 28)); strokeWidth(1.2f); stroke();
        const float cx = x + ADDW / 2, cy = y + PH / 2 - 14;
        beginPath(); circle(cx, cy, 26);
        fillColor(rgba(255, 255, 255, can ? 26 : 8)); fill();
        strokeColor(rgba(255, 255, 255, can ? 110 : 40)); strokeWidth(1.5f); stroke();
        beginPath(); moveTo(cx - 11, cy); lineTo(cx + 11, cy); moveTo(cx, cy - 11); lineTo(cx, cy + 11);
        strokeColor(rgba(240, 240, 244, can ? 255 : 70)); strokeWidth(2.5f); stroke();
        if (can) {
            label(cx, cy + 46, "Add a pedal", 12, rgba(220, 220, 226));
            addHot(aPlus, -1, -1, x, y, ADDW, PH);
        } else {
            label(cx, cy + 46, "Every pedal is", 11, rgba(140, 140, 150));
            label(cx, cy + 61, "on the board", 11, rgba(140, 140, 150));
        }
        if (pedalDrag >= 0 && dragMoved) drawPedal(pedalDrag, dragX, RY - 6, false);
    }

    // the pedals that are off the board, in the registry's order; returns how many
    int outPedals(int* out) const {
        int n = 0;
        for (int p = 0; p < nPedals; ++p) if (!chain.has(p)) { if (out) out[n] = p; ++n; }
        return n;
    }

    // the list the + tile opens: one row per pedal that is off, with its colour
    void drawAddMenu() {
        int out[pb::kMaxPedals];
        const int n = outPedals(out);
        if (n == 0) { addMenu = false; return; }
        nHot = 0;   // only the list answers while it is open
        addHot(aBackdrop, -1, -1, 0, 0, W, H);
        const float rowH = 30, mw = 200, mh = 40 + n * rowH + 8;
        float mx = plusX + ADDW / 2 - mw / 2;
        if (mx + mw > W - 16) mx = W - 16 - mw;
        if (mx < 16) mx = 16;
        const float my = RY + 10;
        beginPath(); roundedRect(mx, my, mw, mh, 10);
        fillColor(rgba(30, 30, 34, 245)); fill();
        strokeColor(rgba(255, 255, 255, 50)); strokeWidth(1); stroke();
        addHot(aNone, -1, -1, mx, my, mw, mh);
        label(mx + 14, my + 20, "Add to the board", 12, rgba(150, 150, 160), ALIGN_LEFT | ALIGN_MIDDLE);
        for (int i = 0; i < n; ++i) {
            const mfx::PedalInfo* info = mfx::registryInfo(out[i]);
            const float ry = my + 34 + i * rowH;
            beginPath(); roundedRect(mx + 6, ry, mw - 12, rowH - 4, 6); fillColor(rgba(255, 255, 255, 14)); fill();
            beginPath(); roundedRect(mx + 14, ry + 6, 14, 14, 3); fillColor(look::pedalColor(info->color)); fill();
            label(mx + 38, ry + 13, info->fullName, 12.5f, rgba(236, 236, 240), ALIGN_LEFT | ALIGN_MIDDLE);
            label(mx + mw - 18, ry + 13, "+", 15, rgba(200, 200, 208));
            addHot(aAdd, out[i], -1, mx + 6, ry, mw - 12, rowH - 4);
        }
    }

    void drawPedal(int p, float x, float y, bool hot) {
        const mfx::PedalInfo* info = mfx::registryInfo(p);
        const Color base = look::pedalColor(info->color), ink = look::ink(base), inkDim = look::inkDim(base);
        const bool isOn = vals[pb::onIndex(p)] > 0.5f, lit = isOn && vals[pb::kBypass] <= 0.5f;
        if (ctl && ctl->connected && ctl->sel == p) {   // the pedal the footswitches act on
            beginPath(); roundedRect(x - 4, y - 4, PW + 8, PH + 8, 14);
            strokeColor(rgba(245, 158, 11)); strokeWidth(2.5f); stroke();
        }
        look::body(*this, x, y, PW, PH, base);

        // × and ⋯
        label(x + 24, y + 14, "\xc3\x97", 16, inkDim);
        label(x + PW - 24, y + 13, "\xe2\x8b\xaf", 16, inkDim);
        // LED
        look::led(*this, x + PW / 2, y + 15, lit);
        // name: the handle
        label(x + PW / 2, y + 42, info->name, 17, ink);
        if (hot) {
            addHot(aRemove, p, -1, x + 12, y + 2, 26, 24);
            addHot(aMore, p, -1, x + PW - 38, y + 2, 26, 24);
            addHot(aHandle, p, -1, x + 14, y + 30, PW - 28, 26);
        }

        // the two main controls
        int main[2] = { -1, -1 };
        for (const auto& m : kMain) {
            if (std::strcmp(m.pedal, info->id) != 0) continue;
            for (int i = 0; i < info->paramCount; ++i) {
                if (std::strcmp(info->params[i].id, m.a) == 0) main[0] = i;
                if (std::strcmp(info->params[i].id, m.b) == 0) main[1] = i;
            }
        }
        if (main[0] < 0) {   // a pedal the table doesn't know: its first two visible non-switch controls
            int k = 0;
            for (int i = 0; i < info->paramCount && k < 2; ++i)
                if (!info->params[i].hidden && info->params[i].kind != mfx::kToggle) main[k++] = i;
        }
        for (int k = 0; k < 2; ++k)
            if (main[k] >= 0) drawControl(pb::paramIndex(p, main[k]), x + (k == 0 ? 36 : PW - 36), y + 98, 20, ink, inkDim, hot);

        // footswitch
        const float fx = x + PW / 2, fy = y + 206;
        const look::Box fs = look::footswitch(*this, fx, fy);
        label(fx, fy + 38, isOn ? "ON" : "OFF", 11, inkDim);
        label(fx, y + PH - 12, info->group, 9.5f, inkDim);
        if (hot) addHot(aOn, p, -1, fs.x, fs.y, fs.w, fs.h);
    }

    // knob, or a button for switches and short lists
    void drawControl(int index, float cx, float cy, float r, Color ink, Color inkDim, bool hot) {
        const mfx::ParamInfo& q = paramInfo(index);
        const look::Box b = look::control(*this, q, vals[index], cx, cy, r, ink, inkDim);
        if (hot) addHot(look::isButton(q) ? aButton : aKnob, -1, index, b.x, b.y, b.w, b.h);
    }

    void drawEditor(int p) {
        const mfx::PedalInfo* info = mfx::registryInfo(p);
        nHot = 0;   // only the editor answers while it is open
        beginPath(); rect(0, 0, W, H); fillColor(rgba(0, 0, 0, 150)); fill();
        addHot(aBackdrop, -1, -1, 0, 0, W, H);
        int vis[pb::kSlots], nVis = 0;
        for (int i = 0; i < info->paramCount && i < pb::kSlots - 1; ++i) if (!info->params[i].hidden) vis[nVis++] = i;
        const int cols = nVis < 8 ? (nVis > 0 ? nVis : 1) : 8, rows = (nVis + cols - 1) / cols;
        const float cw = 104, ch = 108;
        const float pw = cols * cw + 40 < 380 ? 380 : cols * cw + 40, ph = 96 + rows * ch + 10;
        const float px = (W - pw) / 2, py = (H - ph) / 2;
        const Color base = look::pedalColor(info->color), ink = look::ink(base), inkDim = look::inkDim(base);
        beginPath(); roundedRect(px, py, pw, ph, 12);
        fillPaint(linearGradient(px, py, px, py + ph, Color(base, rgba(255, 255, 255), 0.12f), Color(base, rgba(0, 0, 0), 0.25f)));
        fill();
        strokeColor(rgba(0, 0, 0, 160)); strokeWidth(1); stroke();
        addHot(aNone, -1, -1, px, py, pw, ph);   // clicks on the panel itself do nothing
        label(px + 20, py + 26, info->fullName, 19, ink, ALIGN_LEFT | ALIGN_MIDDLE);
        label(px + 20, py + 50, info->description, 12, inkDim, ALIGN_LEFT | ALIGN_MIDDLE);
        beginPath(); roundedRect(px + pw - 78, py + 12, 64, 26, 6); fillColor(rgba(0, 0, 0, 70)); fill();
        label(px + pw - 46, py + 25, "Close", 12, ink);
        addHot(aClose, -1, -1, px + pw - 78, py + 12, 64, 26);
        for (int k = 0; k < nVis; ++k) {
            const int col = k % cols, row = k / cols;
            const float cx = px + 20 + cw / 2 + col * cw + (pw - 40 - cols * cw) / 2, cy = py + 100 + row * ch;
            drawControl(pb::paramIndex(p, vis[k]), cx, cy, 22, ink, inkDim, true);
        }
        if (knobDrag >= 0) drawBubble();
    }

    void drawBubble() {   // the exact value, above the knob being turned
        for (int i = 0; i < nHot; ++i)
            if (hots[i].act == aKnob && hots[i].param == knobDrag) {
                look::bubble(*this, paramInfo(knobDrag), vals[knobDrag], { hots[i].x, hots[i].y, hots[i].w, hots[i].h });
                return;
            }
    }

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PedalboardUI)
};

UI* createUI() { return new PedalboardUI(); }
END_NAMESPACE_DISTRHO
