// Pedalboard UI: Kerf's rack. The pedals stand in the order the sound goes through them; drag one by
// its name to move it, × takes it off the board (it keeps its settings), the Add tile puts it back at
// the end, ⋯ opens every control, the footswitch turns a pedal on and off.
#include "DistrhoUI.hpp"
#include "PedalboardShared.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

START_NAMESPACE_DISTRHO

static const float W = DISTRHO_UI_DEFAULT_WIDTH, H = DISTRHO_UI_DEFAULT_HEIGHT;
static const float A0 = 0.75f * (float)M_PI, A1 = 2.25f * (float)M_PI;   // 270 degree sweep
static const float RX = 24, RY = 78, PW = 132, PH = 270, GAP = 10;       // rack geometry
static const float ADDW = 124;

// DGL takes alpha as 0..1; these colours are written 0..255
static Color rgba(int r, int g, int b, int a = 255) { return Color(r, g, b, a / 255.f); }

// The two controls on the pedal itself (the rest are behind ⋯), as in Kerf's rack
static const struct { const char* pedal; const char* a; const char* b; } kMain[] = {
    { "kerf.comp", "ratio", "mix" }, { "kerf.bits", "bits", "mix" }, { "kerf.drive", "drive", "mix" },
    { "kerf.reverb", "mode", "mix" }, { "monco.greenringer", "drive", "level" },
    { "monco.valvechannel", "gain", "fader" }, { "monco.kappa60", "gain", "volume" },
};

enum Action { aNone, aKnob, aButton, aOn, aRemove, aMore, aHandle, aAdd, aBypass, aClose, aBackdrop };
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

    void onNanoDisplay() override {
        if (std::fabs(fScale - 1.0) > 0.001) scale(fScale, fScale);
        nHot = 0;
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        drawBackground();
        drawHeader();
        drawRack();
        if (editor >= 0) drawEditor(editor);
        else if (knobDrag >= 0) drawBubble();
    }

    bool onMouse(const MouseEvent& ev) override {
        if (ev.button != 1) return false;
        const float mx = ev.pos.getX() / fScale, my = ev.pos.getY() / fScale;
        if (!ev.press) {
            if (knobDrag >= 0) { editParameter(knobDrag, false); knobDrag = -1; repaint(); }
            if (pedalDrag >= 0) {
                if (dragMoved) { chain = previewChain(); sendChain(); }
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
            const mfx::ParamInfo& q = paramInfo(h->param);
            float v = vals[h->param] + 1;
            if (q.kind == mfx::kToggle) v = vals[h->param] > q.min ? q.min : q.max;
            else if (v > q.max) v = q.min;
            setParam(h->param, v, true);
            break; }
        case aOn: setParam(pb::onIndex(h->pedal), vals[pb::onIndex(h->pedal)] > 0.5f ? 0.f : 1.f, true); break;
        case aBypass: setParam(pb::kBypass, vals[pb::kBypass] > 0.5f ? 0.f : 1.f, true); break;
        case aRemove: chain.remove(h->pedal); sendChain(); break;
        case aAdd: chain.add(h->pedal); sendChain(); break;
        case aMore: editor = h->pedal; repaint(); break;
        case aClose: case aBackdrop: editor = -1; repaint(); break;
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
            setParam(knobDrag, quantise(q, v));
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
        setParam(h->param, quantise(q, vals[h->param] + s * step), true);
        return true;
    }

private:
    double fScale;
    int nPedals = 0;
    float* vals = nullptr;
    pb::Chain chain;
    Hot hots[160]; int nHot = 0;
    int editor = -1;
    int knobDrag = -1, lastKnob = -1; uint lastTime = 0; float dragY = 0, dragV = 0;
    int pedalDrag = -1; bool dragMoved = false; float dragStartX = 0, dragX = 0, grab = 0;

    // ---------- parameters ----------
    const mfx::ParamInfo& paramInfo(int index) const {
        return mfx::registryInfo(pb::pedalOf(index))->params[pb::slotOf(index) - 1];
    }
    float paramDef(int index) const { return paramInfo(index).def; }
    static float quantise(const mfx::ParamInfo& q, float v) {
        if (v < q.min) v = q.min;
        if (v > q.max) v = q.max;
        if (q.kind != mfx::kKnob) return std::round(v);
        if (q.step > 0) v = q.min + std::round((v - q.min) / q.step) * q.step;
        return v < q.min ? q.min : v > q.max ? q.max : v;
    }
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
    // Kerf's format: labels for lists, the step's decimals, the unit
    static void format(const mfx::ParamInfo& q, float v, char* b, size_t cap) {
        if (q.labels) {
            int k = (int)std::lround(v - q.min);
            const int n = (int)std::lround(q.max - q.min) + 1;
            if (k < 0) k = 0;
            if (k >= n) k = n - 1;
            std::snprintf(b, cap, "%s", q.labels[k]);
            return;
        }
        int dec = 0;
        if (q.step > 0 && q.step < 1) dec = q.step < 0.05f ? 2 : 1;
        else if (q.step <= 0) dec = 2;
        if (q.unit[0] == '%') std::snprintf(b, cap, "%.*f%%", dec, v);
        else if (q.unit[0]) std::snprintf(b, cap, "%.*f %s", dec, v, q.unit);
        else std::snprintf(b, cap, "%.*f", dec, v);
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

    // ---------- palette ----------
    static Color pedalColor(const char* name) {
        static const struct { const char* n; int r, g, b; } k[] = {
            { "purple", 112, 72, 160 }, { "green", 52, 132, 88 }, { "orange", 214, 120, 40 },
            { "blue", 52, 104, 178 }, { "red", 178, 52, 52 }, { "cream", 226, 214, 182 },
            { "lime", 120, 176, 52 }, { "grey", 120, 124, 130 },
        };
        for (const auto& c : k) if (std::strcmp(c.n, name) == 0) return Color(c.r, c.g, c.b);
        return rgba(120, 124, 130);
    }
    static bool isLight(const Color& c) { return c.red * 0.3f + c.green * 0.59f + c.blue * 0.11f > 0.62f; }
    void label(float x, float y, const char* s, float size, Color c, int align = ALIGN_CENTER | ALIGN_MIDDLE) {
        fontSize(size); fillColor(c); textAlign(align); text(x, y, s, nullptr);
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
        // the Add tile: the pedals that are off the board
        int out[pb::kMaxPedals], nOut = 0;
        for (int p = 0; p < nPedals; ++p) if (!chain.has(p)) out[nOut++] = p;
        if (nOut > 0) {
            const float x = RX + c.n * (PW + GAP), y = RY;
            beginPath(); roundedRect(x, y, ADDW, PH, 10);
            fillColor(rgba(255, 255, 255, 10)); fill();
            strokeColor(rgba(255, 255, 255, 60)); strokeWidth(1.2f); stroke();
            label(x + ADDW / 2, y + 22, "Add", 14, rgba(220, 220, 226));
            for (int i = 0; i < nOut; ++i) {
                const float iy = y + 44 + i * 30;
                beginPath(); roundedRect(x + 8, iy, ADDW - 16, 24, 5); fillColor(rgba(255, 255, 255, 22)); fill();
                char b[64]; std::snprintf(b, sizeof b, "+ %s", mfx::registryInfo(out[i])->fullName);
                label(x + 16, iy + 12, b, 11.5f, rgba(230, 230, 236), ALIGN_LEFT | ALIGN_MIDDLE);
                addHot(aAdd, out[i], -1, x + 8, iy, ADDW - 16, 24);
            }
        } else if (c.n == 0) {
            label(W / 2, RY + PH / 2, "No pedals on the board", 14, rgba(150, 150, 160));
        }
        if (pedalDrag >= 0 && dragMoved) drawPedal(pedalDrag, dragX, RY - 6, false);
    }

    void screw(float x, float y) {
        beginPath(); circle(x, y, 3.6f); fillPaint(radialGradient(x - 1, y - 1, 0.5f, 4, rgba(230, 230, 234), rgba(110, 110, 116))); fill();
        beginPath(); moveTo(x - 2.4f, y); lineTo(x + 2.4f, y); strokeColor(rgba(70, 70, 76)); strokeWidth(1); stroke();
    }

    void drawPedal(int p, float x, float y, bool hot) {
        const mfx::PedalInfo* info = mfx::registryInfo(p);
        const Color base = pedalColor(info->color);
        const bool light = isLight(base);
        const Color ink = light ? rgba(40, 36, 30) : rgba(250, 250, 252);
        const Color inkDim = light ? rgba(40, 36, 30, 150) : rgba(250, 250, 252, 160);
        const bool isOn = vals[pb::onIndex(p)] > 0.5f, lit = isOn && vals[pb::kBypass] <= 0.5f;

        // shadow, body, bevel
        beginPath(); roundedRect(x + 2, y + 5, PW, PH, 11); fillColor(rgba(0, 0, 0, 110)); fill();
        beginPath(); roundedRect(x, y, PW, PH, 11);
        fillPaint(linearGradient(x, y, x, y + PH, Color(base, rgba(255, 255, 255), 0.16f), Color(base, rgba(0, 0, 0), 0.22f)));
        fill();
        strokeColor(rgba(0, 0, 0, 140)); strokeWidth(1); stroke();
        screw(x + 9, y + 9); screw(x + PW - 9, y + 9); screw(x + 9, y + PH - 9); screw(x + PW - 9, y + PH - 9);

        // × and ⋯
        label(x + 24, y + 14, "\xc3\x97", 16, inkDim);
        label(x + PW - 24, y + 13, "\xe2\x8b\xaf", 16, inkDim);
        // LED
        const float lx = x + PW / 2, ly = y + 15;
        if (lit) { beginPath(); circle(lx, ly, 10); fillPaint(radialGradient(lx, ly, 1, 10, rgba(255, 70, 50, 200), rgba(255, 70, 50, 0))); fill(); }
        beginPath(); circle(lx, ly, 4.5f); fillColor(lit ? rgba(255, 90, 70) : rgba(70, 30, 28)); fill();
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
        beginPath(); circle(fx, fy + 2, 24); fillColor(rgba(0, 0, 0, 90)); fill();
        beginPath(); circle(fx, fy, 23); fillPaint(radialGradient(fx - 6, fy - 7, 2, 26, rgba(246, 246, 248), rgba(120, 120, 126))); fill();
        beginPath(); circle(fx, fy, 15); fillPaint(linearGradient(fx, fy - 15, fx, fy + 15, rgba(200, 200, 206), rgba(150, 150, 156))); fill();
        beginPath(); circle(fx, fy, 15); strokeColor(rgba(90, 90, 96)); strokeWidth(1); stroke();
        label(fx, fy + 38, isOn ? "ON" : "OFF", 11, inkDim);
        label(fx, y + PH - 12, info->group, 9.5f, inkDim);
        if (hot) addHot(aOn, p, -1, fx - 26, fy - 26, 52, 52);
    }

    // knob, or a button for switches and short lists
    void drawControl(int index, float cx, float cy, float r, Color ink, Color inkDim, bool hot) {
        const mfx::ParamInfo& q = paramInfo(index);
        const float v = vals[index];
        char b[48]; format(q, v, b, sizeof b);
        const bool button = q.kind == mfx::kToggle || (q.kind == mfx::kEnum && q.max - q.min < 3);
        if (button) {
            const bool pressed = q.kind == mfx::kToggle && v > q.min;
            beginPath(); roundedRect(cx - r - 6, cy - 13, 2 * r + 12, 26, 6);
            fillColor(pressed ? rgba(255, 255, 255, 70) : rgba(0, 0, 0, 70)); fill();
            strokeColor(rgba(0, 0, 0, 120)); strokeWidth(1); stroke();
            label(cx, cy + 1, b, 12, ink);
            if (hot) addHot(aButton, -1, index, cx - r - 6, cy - 13, 2 * r + 12, 26);
        } else {
            const float t = (v - q.min) / (q.max - q.min), ang = A0 + t * (A1 - A0);
            beginPath(); arc(cx, cy, r + 4, A0, A1, CW); strokeColor(rgba(0, 0, 0, 90)); strokeWidth(3); stroke();
            if (t > 0.001f) { beginPath(); arc(cx, cy, r + 4, A0, ang, CW); strokeColor(ink); strokeWidth(3); stroke(); }
            beginPath(); circle(cx, cy + 2, r); fillColor(rgba(0, 0, 0, 80)); fill();
            beginPath(); circle(cx, cy, r); fillPaint(radialGradient(cx - r * 0.3f, cy - r * 0.35f, 1, r * 1.3f, rgba(70, 70, 76), rgba(22, 22, 26))); fill();
            beginPath(); moveTo(cx + std::cos(ang) * r * 0.3f, cy + std::sin(ang) * r * 0.3f);
            lineTo(cx + std::cos(ang) * r * 0.9f, cy + std::sin(ang) * r * 0.9f);
            strokeColor(rgba(240, 240, 244)); strokeWidth(2.4f); lineCap(ROUND); stroke();
            label(cx, cy + r + 13, b, 11, ink);
            if (hot) addHot(aKnob, -1, index, cx - r - 6, cy - r - 6, 2 * r + 12, 2 * r + 12);
        }
        label(cx, cy + r + 28, q.name, 11, inkDim);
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
        const Color base = pedalColor(info->color);
        const bool light = isLight(base);
        const Color ink = light ? rgba(40, 36, 30) : rgba(250, 250, 252);
        const Color inkDim = light ? rgba(40, 36, 30, 150) : rgba(250, 250, 252, 170);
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

    void drawBubble() {
        // the exact value, above the knob being turned
        for (int i = 0; i < nHot; ++i) {
            if (hots[i].act != aKnob || hots[i].param != knobDrag) continue;
            char b[48]; format(paramInfo(knobDrag), vals[knobDrag], b, sizeof b);
            const float cx = hots[i].x + hots[i].w / 2, y = hots[i].y - 14;
            beginPath(); roundedRect(cx - 40, y - 12, 80, 24, 6); fillColor(rgba(16, 16, 18, 235)); fill();
            label(cx, y, b, 12.5f, rgba(240, 240, 244));
            return;
        }
    }

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PedalboardUI)
};

UI* createUI() { return new PedalboardUI(); }
END_NAMESPACE_DISTRHO
