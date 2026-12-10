// Valve Channel UI – original layout, same controls as a classic console channel
#include "DistrhoUI.hpp"
#include "ValveChannelParams.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

START_NAMESPACE_DISTRHO
using namespace vc;

static const float W = DISTRHO_UI_DEFAULT_WIDTH, H = DISTRHO_UI_DEFAULT_HEIGHT;
static const float A0 = 0.75f*M_PI, A1 = 2.25f*M_PI;   // knob sweep (300 deg)

enum CtlType { KNOB, STEP, TOGGLE, BUTTON, FADER };
struct Ctl { CtlType type; int param; float x, y, r, w, h; float min, max, def; const char* label; };

// fader taper: (dB, normalised position from top)
static const float kTaper[][2] = { {10,0}, {5,.1f}, {0,.2f}, {-5,.3f}, {-10,.4f}, {-20,.55f}, {-30,.7f}, {-40,.82f}, {-60,1} };
static float faderPos(float db) {
    for (int i=0;i<8;++i) if (db >= kTaper[i+1][0]) { const float t=(db-kTaper[i][0])/(kTaper[i+1][0]-kTaper[i][0]); return kTaper[i][1]+t*(kTaper[i+1][1]-kTaper[i][1]); }
    return 1;
}
static float faderDb(float pos) {
    if (pos <= 0) return 10; if (pos >= 1) return -60;
    for (int i=0;i<8;++i) if (pos <= kTaper[i+1][1]) { const float t=(pos-kTaper[i][1])/(kTaper[i+1][1]-kTaper[i][1]); return kTaper[i][0]+t*(kTaper[i+1][0]-kTaper[i][0]); }
    return -60;
}

class ValveChannelUI : public UI {
public:
    ValveChannelUI() : UI(W, H), fScale(getScaleFactor()) {
        loadSharedResources();
        if (std::fabs(fScale-1.0) > 0.001) { setGeometryConstraints(W*fScale, H*fScale, true); setSize(W*fScale, H*fScale); }
        else setGeometryConstraints(W, H, true);
        const float FD = faderX, FY = faderTop, FH = faderBot - faderTop;
        Ctl c[] = {
            { STEP,   kGain,    146, 158, 50, 0,0, 0, kGainSteps-1, kGainDefault, "GAIN" },
            { KNOB,   kHfGain,   80, 328, 27, 0,0, -16, 16, 0, "HIGH  12k" },
            { STEP,   kHpf,     212, 328, 27, 0,0, 0, kHpfSteps-1, 0, "HIGH PASS  Hz" },
            { STEP,   kMidFreq,  80, 446, 27, 0,0, 0, kMidSteps-1, 2, "MID  kHz" },
            { KNOB,   kMidGain, 212, 446, 27, 0,0, -18, 18, 0, "MID  dB" },
            { STEP,   kLowFreq,  80, 564, 27, 0,0, 0, kLowSteps-1, 0, "LOW  Hz" },
            { KNOB,   kLowGain, 212, 564, 27, 0,0, -16, 16, 0, "LOW  dB" },
            { BUTTON, kEqIn,     38, 644, 0, 92, 34, 0,1,1, "EQ" },
            { BUTTON, kPhase,   150, 644, 0, 92, 34, 0,1,0, "PHASE" },
            { TOGGLE, kMicZ,    330, 106, 0, 76, 24, 0,1,1, "MIC Z" },
            { TOGGLE, kPad,     330, 158, 0, 76, 24, 0,1,0, "PAD" },
            { FADER,  kFader,    FD,  FY, 0, 40, FH, kFaderMin, 10, 0, "LEVEL" },
            { KNOB,   kOutput,  368, 578, 24, 0,0, -24, 12, 0, "OUTPUT" },
            { TOGGLE, kPower,   330, 654, 0, 76, 24, 0,1,1, "POWER" },
        };
        nCtl = sizeof(c)/sizeof(c[0]); std::memcpy(ctl, c, sizeof(c));
        for (int i=0;i<nCtl;++i) vals[ctl[i].param] = ctl[i].def;
    }

protected:
    void parameterChanged(uint32_t i, float v) override { if (i < kParamCount) { vals[i] = v; repaint(); } }

    void onNanoDisplay() override {
        if (std::fabs(fScale-1.0) > 0.001) scale(fScale, fScale);
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        drawPanel();
        for (int i=0;i<nCtl;++i) {
            const Ctl& c = ctl[i];
            switch (c.type) {
            case KNOB:   drawKnob(c); break;
            case STEP:   drawStepKnob(c); break;
            case TOGGLE: drawToggle(c); break;
            case BUTTON: drawButton(c); break;
            case FADER:  drawFader(c); break;
            }
        }
    }

    bool onMouse(const MouseEvent& ev) override {
        if (ev.button != 1) return false;
        const float mx = ev.pos.getX()/fScale, my = ev.pos.getY()/fScale;
        if (!ev.press) { if (drag >= 0) { editParameter(ctl[drag].param, false); drag = -1; } return true; }
        const int h = hit(mx, my);
        if (h < 0) return false;
        const Ctl& c = ctl[h];
        if (c.type == TOGGLE || c.type == BUTTON) { set(c.param, vals[c.param] > 0.5f ? 0.f : 1.f, true); return true; }
        if ((c.type == KNOB || c.type == STEP || c.type == FADER) && h == lastClick && ev.time - lastTime < 350) {
            set(c.param, c.def, true); lastClick = -1; return true;   // double click: reset
        }
        lastClick = h; lastTime = ev.time;
        drag = h; dragY = my; dragV = vals[c.param];
        editParameter(c.param, true);
        if (c.type == FADER) set(c.param, faderDb((my - c.y)/c.h));
        return true;
    }

    bool onMotion(const MotionEvent& ev) override {
        if (drag < 0) return false;
        const Ctl& c = ctl[drag];
        const float my = ev.pos.getY()/fScale, d = dragY - my;
        const bool fine = ev.mod & kModifierShift;
        if (c.type == KNOB) set(c.param, clamp(dragV + d/(fine?800.f:200.f)*(c.max-c.min), c.min, c.max));
        else if (c.type == STEP) set(c.param, clamp(std::round(dragV + d/16.f), c.min, c.max));
        else if (c.type == FADER) set(c.param, faderDb((my - c.y)/c.h));
        return true;
    }

    bool onScroll(const ScrollEvent& ev) override {
        const int h = hit(ev.pos.getX()/fScale, ev.pos.getY()/fScale);
        if (h < 0) return false;
        const Ctl& c = ctl[h]; const float s = ev.delta.getY() > 0 ? 1.f : -1.f;
        float v = vals[c.param];
        if (c.type == KNOB) v += s*(c.max-c.min)/64.f;
        else if (c.type == STEP) v += s;
        else if (c.type == FADER) v = v <= kFaderMin+0.01f && s > 0 ? -40.f : v + s;
        else return false;
        set(c.param, clamp(v, c.min, c.max), true);
        return true;
    }

private:
    double fScale;
    Ctl ctl[16]; int nCtl = 0;
    float vals[kParamCount] = {};
    int drag = -1, lastClick = -1; uint lastTime = 0; float dragY = 0, dragV = 0;
    static constexpr float faderX = 348, faderTop = 216, faderBot = 474;

    static float clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
    void set(int p, float v, bool gesture=false) {
        vals[p] = v;
        if (gesture) editParameter(p, true);
        setParameterValue(p, v);
        if (gesture) editParameter(p, false);
        repaint();
    }
    int hit(float x, float y) const {
        for (int i=0;i<nCtl;++i) {
            const Ctl& c = ctl[i];
            if (c.type == KNOB || c.type == STEP) { const float dx=x-c.x, dy=y-c.y; if (dx*dx+dy*dy <= (c.r+10)*(c.r+10)) return i; }
            else if (c.type == FADER) { if (x >= c.x-10 && x <= c.x+c.w+10 && y >= c.y-14 && y <= c.y+c.h+14) return i; }
            else if (x >= c.x && x <= c.x+c.w && y >= c.y && y <= c.y+c.h) return i;
        }
        return -1;
    }

    // ---------- palette ----------
    Color cream() { return Color(232, 220, 198); }
    Color dim()   { return Color(150, 142, 128); }
    Color amber(int a=255) { return Color(240, 160, 48, a); }

    void label(float x, float y, const char* s, float size, Color c, int align = ALIGN_CENTER|ALIGN_MIDDLE) {
        fontSize(size); fillColor(c); textAlign(align); text(x, y, s, nullptr);
    }

    void drawPanel() {
        const bool on = vals[kPower] > 0.5f;
        beginPath(); rect(0,0,W,H); fillPaint(linearGradient(0,0,0,H, Color(36,38,42), Color(22,23,26))); fill();
        // left module
        beginPath(); roundedRect(10, 62, 272, 648, 8); fillPaint(linearGradient(0,62,0,710, Color(44,47,52), Color(32,34,38))); fill();
        strokeColor(Color(0,0,0,120)); strokeWidth(1); stroke();
        // right module
        beginPath(); roundedRect(292, 62, 158, 648, 8); fillPaint(linearGradient(0,62,0,710, Color(52,50,46), Color(36,35,33))); fill();
        strokeColor(Color(0,0,0,120)); stroke();
        // header
        label(20, 32, "VALVE CHANNEL", 22, cream(), ALIGN_LEFT|ALIGN_MIDDLE);
        label(440, 26, "monco", 14, amber(), ALIGN_RIGHT|ALIGN_MIDDLE);
        label(440, 42, "valve pre  \xC2\xB7  console eq", 9, dim(), ALIGN_RIGHT|ALIGN_MIDDLE);
        // valve glow window next to title
        beginPath(); circle(218, 31, 9); fillPaint(radialGradient(218,31,1,11, on ? amber(255) : Color(70,60,50), on ? Color(200,80,10,0) : Color(40,36,32))); fill();
        beginPath(); circle(218, 31, 9); strokeColor(Color(0,0,0,160)); strokeWidth(1.5f); stroke();
        // section captions
        beginPath(); moveTo(26, 252); lineTo(96, 252); moveTo(196, 252); lineTo(266, 252); strokeColor(Color(255,255,255,25)); strokeWidth(1); stroke();
        label(146, 252, "E Q U A L I S E R", 9, dim());
        label(371, 76, "P R E A M P", 9, dim());
        label(371, 196, "L E V E L", 9, dim());
    }

    void knobBody(float x, float y, float r, float ang, Color cap) {
        beginPath(); circle(x, y+3, r+2); fillColor(Color(0,0,0,90)); fill();                         // shadow
        beginPath(); circle(x, y, r); fillPaint(linearGradient(x, y-r, x, y+r, Color(120,120,118), Color(40,40,40))); fill(); // skirt
        beginPath(); circle(x, y, r*0.78f); fillPaint(linearGradient(x, y-r, x, y+r, cap, Color(cap.red*0.45f, cap.green*0.45f, cap.blue*0.45f))); fill();
        beginPath(); circle(x, y, r*0.78f); strokeColor(Color(255,255,255,30)); strokeWidth(1); stroke();
        const float cx = std::cos(ang), sy = std::sin(ang);
        beginPath(); moveTo(x+cx*r*0.25f, y+sy*r*0.25f); lineTo(x+cx*r*0.92f, y+sy*r*0.92f);
        strokeColor(cream()); strokeWidth(r > 40 ? 4 : 2.5f); lineCap(ROUND); stroke();
    }

    void drawKnob(const Ctl& c) {
        const float v = vals[c.param], t = (v - c.min)/(c.max - c.min), ang = A0 + t*(A1-A0);
        const float rr = c.r + 7;
        beginPath(); arc(c.x, c.y, rr, A0, A1, CW); strokeColor(Color(0,0,0,110)); strokeWidth(3); lineCap(ROUND); stroke();
        const bool bip = c.min < 0 && c.max > 0;
        const float ref = bip ? A0 + (-c.min)/(c.max-c.min)*(A1-A0) : A0;
        if (std::fabs(ang-ref) > 0.01f) {
            beginPath(); arc(c.x, c.y, rr, std::fmin(ref,ang), std::fmax(ref,ang), CW);
            strokeColor(amber()); strokeWidth(3); stroke();
        }
        knobBody(c.x, c.y, c.r, ang, c.param == kOutput ? Color(70,70,72) : Color(92,96,104));
        label(c.x, c.y - c.r - (c.param == kOutput ? 22 : 34), c.label, 10, dim());
        char buf[32]; std::snprintf(buf, sizeof(buf), "%+.1f dB", v);
        label(c.x, c.y + c.r + 15, buf, 11, cream());
    }

    void drawStepKnob(const Ctl& c) {
        const int n = (int)c.max + 1; const int cur = (int)std::lround(vals[c.param]);
        const bool big = c.param == kGain;
        for (int i=0;i<n;++i) {
            const float a = A0 + (float)i/(n-1)*(A1-A0), rr = c.r + (big ? 10 : 8);
            const bool micT = big && gainIsMic(i);
            beginPath(); circle(c.x + std::cos(a)*rr, c.y + std::sin(a)*rr, i == cur ? 3.2f : 1.8f);
            fillColor(i == cur ? amber() : micT ? Color(190,120,60) : dim()); fill();
            const char* l = nullptr; char buf[8];
            if (big) { const int db = (int)gainDb(i); if (i==0||i==4||i==6||i==7||i==13||i==19) { std::snprintf(buf, sizeof(buf), db ? "%+d" : "%d", db); if (micT) std::snprintf(buf, sizeof(buf), "%d", db); l = buf; } }
            else l = c.param == kMidFreq ? kMidLabels[i] : c.param == kLowFreq ? kLowLabels[i] : kHpfLabels[i];
            if (l) { const float lr = c.r + (big ? 26 : 20); label(c.x + std::cos(a)*lr, c.y + std::sin(a)*lr, l, big ? 10 : 8.5f, i == cur ? cream() : dim()); }
        }
        const float ang = A0 + (float)cur/(n-1)*(A1-A0);
        knobBody(c.x, c.y, c.r, ang, big ? Color(150,74,40) : Color(92,96,104));
        label(c.x, c.y - c.r - (big ? 42 : 34), c.label, big ? 11 : 10, dim());
        if (big) {
            char buf[24]; std::snprintf(buf, sizeof(buf), gainDb(cur) ? "%s %+d" : "%s %d", gainIsMic(cur) ? "MIC" : "LINE", (int)gainDb(cur));
            if (gainIsMic(cur)) std::snprintf(buf, sizeof(buf), "MIC %d", (int)gainDb(cur));
            label(c.x, c.y + c.r + 28, buf, 13, gainIsMic(cur) ? amber() : cream());
            label(c.x - c.r - 34, c.y + c.r + 4, "LINE", 9, dim());
            label(c.x + c.r + 34, c.y + c.r + 4, "MIC", 9, Color(190,120,60));
        }
    }

    void drawToggle(const Ctl& c) {
        const bool on = vals[c.param] > 0.5f;
        const char* lo = c.param == kMicZ ? "LO" : c.param == kPad ? "0" : "OFF";
        const char* hi = c.param == kMicZ ? "HI" : c.param == kPad ? "-20" : "ON";
        label(c.x + c.w/2, c.y - 10, c.label, 10, dim());
        label(c.x - 8, c.y + c.h/2, lo, 9, on ? dim() : cream(), ALIGN_RIGHT|ALIGN_MIDDLE);
        label(c.x + c.w + 8, c.y + c.h/2, hi, 9, on ? cream() : dim(), ALIGN_LEFT|ALIGN_MIDDLE);
        beginPath(); roundedRect(c.x, c.y, c.w, c.h, c.h/2); fillColor(Color(16,16,18)); fill();
        strokeColor(Color(255,255,255,20)); strokeWidth(1); stroke();
        const float kx = on ? c.x + c.w - c.h/2 : c.x + c.h/2;
        if (on && c.param == kPower) { beginPath(); roundedRect(c.x, c.y, c.w, c.h, c.h/2); fillColor(amber(60)); fill(); }
        beginPath(); circle(kx, c.y + c.h/2, c.h/2 - 3);
        fillPaint(linearGradient(kx, c.y, kx, c.y+c.h, Color(210,210,206), Color(110,110,108))); fill();
        if (c.param == kPower) {
            beginPath(); circle(c.x + c.w/2, c.y + c.h + 16, 5);
            fillPaint(radialGradient(c.x + c.w/2, c.y + c.h + 16, 0.5f, 8, on ? amber() : Color(60,50,40), on ? Color(240,120,20,0) : Color(30,26,22))); fill();
        }
    }

    void drawButton(const Ctl& c) {
        const bool on = vals[c.param] > 0.5f;
        beginPath(); roundedRect(c.x, c.y+2, c.w, c.h, 4); fillColor(Color(0,0,0,100)); fill();
        beginPath(); roundedRect(c.x, c.y, c.w, c.h, 4);
        fillPaint(linearGradient(0, c.y, 0, c.y+c.h, on ? Color(236,214,170) : Color(90,88,84), on ? Color(196,170,120) : Color(60,58,55))); fill();
        if (on) { beginPath(); roundedRect(c.x-2, c.y-2, c.w+4, c.h+4, 6); strokeColor(amber(110)); strokeWidth(2); stroke(); }
        label(c.x + c.w/2, c.y + c.h/2 + 1, c.label, 12, on ? Color(40,30,20) : cream());
    }

    void drawFader(const Ctl& c) {
        const float cx = c.x + c.w/2;
        static const float marks[] = { 10, 5, 0, -5, -10, -20, -30, -40, -60 };
        for (float m : marks) {
            const float y = c.y + faderPos(m)*c.h; char b[8];
            if (m <= -60) std::snprintf(b, sizeof(b), "\xE2\x88\x9E"); else std::snprintf(b, sizeof(b), "%g", std::fabs(m));
            label(c.x - 14, y, b, 9, m == 0 ? cream() : dim(), ALIGN_RIGHT|ALIGN_MIDDLE);
            label(c.x + c.w + 14, y, b, 9, m == 0 ? cream() : dim(), ALIGN_LEFT|ALIGN_MIDDLE);
            beginPath(); moveTo(c.x - 8, y); lineTo(c.x - 2, y); moveTo(c.x + c.w + 2, y); lineTo(c.x + c.w + 8, y);
            strokeColor(Color(255,255,255,50)); strokeWidth(1); stroke();
        }
        beginPath(); roundedRect(cx - 3, c.y - 4, 6, c.h + 8, 3); fillColor(Color(8,8,10)); fill();
        const float y = c.y + faderPos(vals[c.param])*c.h;
        beginPath(); roundedRect(c.x - 2, y - 16 + 3, c.w + 4, 32, 4); fillColor(Color(0,0,0,120)); fill();
        beginPath(); roundedRect(c.x - 2, y - 16, c.w + 4, 32, 4);
        fillPaint(linearGradient(0, y-16, 0, y+16, Color(70,70,72), Color(24,24,26))); fill();
        for (int k=-2;k<=2;++k) { beginPath(); moveTo(c.x+4, y+k*5); lineTo(c.x+c.w-4, y+k*5); strokeColor(Color(255,255,255, k==0 ? 160 : 35)); strokeWidth(k==0 ? 2 : 1); stroke(); }
        char b[16]; const float v = vals[c.param];
        if (v <= kFaderMin + 0.01f) std::snprintf(b, sizeof(b), "-\xE2\x88\x9E dB"); else std::snprintf(b, sizeof(b), "%+.1f dB", v);
        label(cx, c.y + c.h + 24, b, 11, cream());
    }

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ValveChannelUI)
};

UI* createUI() { return new ValveChannelUI(); }
END_NAMESPACE_DISTRHO
