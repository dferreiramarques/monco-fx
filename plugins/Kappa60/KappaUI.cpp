// Kappa Hybrid 60 UI – cream panel, army-green print, after the original Vexel amp front
#include "DistrhoUI.hpp"
#include "KappaParams.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

extern "C" const unsigned char kappa_font_lobster[], kappa_font_lobster_end[];
extern "C" const unsigned char kappa_font_fira[], kappa_font_fira_end[];

START_NAMESPACE_DISTRHO
using namespace kappa;

static const float W = DISTRHO_UI_DEFAULT_WIDTH, H = DISTRHO_UI_DEFAULT_HEIGHT;
static const float A0 = 0.75f*M_PI, A1 = 2.25f*M_PI;      // 300 degree sweep
static const float KY = 285;                                // control row centre

enum CtlType { BIGKNOB, KNOB, EQKNOB, FILTERKNOB, TOGGLE };
struct Ctl { CtlType type; int param; float x, y, r; float min, max, def; const char* label; };

class KappaUI : public UI {
public:
    KappaUI() : UI(W, H), fScale(getScaleFactor()) {
        loadSharedResources();
        fLogo = createFontFromMemory("lobster", kappa_font_lobster, (uint)(kappa_font_lobster_end - kappa_font_lobster), false);
        fSans = createFontFromMemory("fira", kappa_font_fira, (uint)(kappa_font_fira_end - kappa_font_fira), false);
        if (std::fabs(fScale-1.0) > 0.001) { setGeometryConstraints(W*fScale, H*fScale, true); setSize(W*fScale, H*fScale); }
        else setGeometryConstraints(W, H, true);
        const Ctl c[] = {
            { TOGGLE,     kHiZ,     165, KY, 12, 0, 1, 1, "HI-Z" },
            { TOGGLE,     kOD,      222, KY, 12, 0, 1, 0, "OD" },
            { KNOB,       kODGain,  285, KY, 22, 0, 10, 5, "OD GAIN" },
            { BIGKNOB,    kGain,    388, KY, 40, 0, 10, 5, "GAIN" },
            { EQKNOB,     kLow,     505, KY, 26, -kEqRange, kEqRange, 0, "LOW" },
            { EQKNOB,     kLoMid,   577, KY, 26, -kEqRange, kEqRange, 0, "LO MID" },
            { EQKNOB,     kHiMid,   649, KY, 26, -kEqRange, kEqRange, 0, "HI MID" },
            { EQKNOB,     kHigh,    721, KY, 26, -kEqRange, kEqRange, 0, "HIGH" },
            { FILTERKNOB, kFilter,  810, KY+12, 18, 0, 2, kFilterOff, "FILTER" },
            { BIGKNOB,    kVolume,  915, KY, 40, 0, 10, 5, "VOLUME" },
            { TOGGLE,     kCab,     1000, KY, 12, 0, 1, 1, "CAB" },
            { TOGGLE,     kPower,   1068, KY+14, 12, 0, 1, 1, "POWER" },
        };
        nCtl = sizeof(c)/sizeof(c[0]); std::memcpy(ctl, c, sizeof(c));
        for (int i=0;i<nCtl;++i) vals[ctl[i].param] = ctl[i].def;
    }

protected:
    void parameterChanged(uint32_t i, float v) override {
        if (i >= kParamCount) return;
        if (i == kMeter) { if (std::fabs(v - vals[i]) < 0.004f) return; }
        vals[i] = v; repaint();
    }

    void onNanoDisplay() override {
        if (std::fabs(fScale-1.0) > 0.001) scale(fScale, fScale);
        drawPanel(); drawGrille(); drawEye(); drawControlsPrint();
        for (int i=0;i<nCtl;++i) {
            const Ctl& c = ctl[i];
            switch (c.type) {
            case BIGKNOB: case KNOB: case EQKNOB: drawKnob(c); break;
            case FILTERKNOB: drawFilterKnob(c); break;
            case TOGGLE: drawToggle(c); break;
            }
        }
        if (drag >= 0 && ctl[drag].type != TOGGLE) drawBubble(ctl[drag]);
    }

    bool onMouse(const MouseEvent& ev) override {
        if (ev.button != 1) return false;
        const float mx = ev.pos.getX()/fScale, my = ev.pos.getY()/fScale;
        if (!ev.press) { if (drag >= 0) { editParameter(ctl[drag].param, false); drag = -1; repaint(); } return true; }
        const int h = hit(mx, my);
        if (h < 0) return false;
        const Ctl& c = ctl[h];
        if (c.type == TOGGLE) { set(c.param, vals[c.param] > 0.5f ? 0.f : 1.f, true); return true; }
        if (h == lastClick && ev.time - lastTime < 350) { set(c.param, c.def, true); lastClick = -1; return true; }
        lastClick = h; lastTime = ev.time;
        drag = h; dragY = my; dragV = vals[c.param];
        editParameter(c.param, true); repaint();
        return true;
    }
    bool onMotion(const MotionEvent& ev) override {
        if (drag < 0) return false;
        const Ctl& c = ctl[drag];
        const float d = dragY - ev.pos.getY()/fScale;
        const bool fine = ev.mod & kModifierShift;
        if (c.type == FILTERKNOB) set(c.param, clamp(std::round(dragV + d/30.f), 0, 2));
        else set(c.param, clamp(dragV + d/(fine?800.f:200.f)*(c.max-c.min), c.min, c.max));
        return true;
    }
    bool onScroll(const ScrollEvent& ev) override {
        const int h = hit(ev.pos.getX()/fScale, ev.pos.getY()/fScale);
        if (h < 0 || ctl[h].type == TOGGLE) return false;
        const Ctl& c = ctl[h]; const float s = ev.delta.getY() > 0 ? 1.f : -1.f;
        const float step = c.type == FILTERKNOB ? 1.f : (c.max-c.min)/40.f;
        set(c.param, clamp(vals[c.param] + s*step, c.min, c.max), true);
        return true;
    }

private:
    double fScale; FontId fLogo = -1, fSans = -1;
    Ctl ctl[16]; int nCtl = 0;
    float vals[kParamCount] = {};
    int drag = -1, lastClick = -1; uint lastTime = 0; float dragY = 0, dragV = 0;

    static float clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
    void set(int p, float v, bool gesture=false) {
        vals[p] = v; if (gesture) editParameter(p, true);
        setParameterValue(p, v); if (gesture) editParameter(p, false); repaint();
    }
    int hit(float x, float y) const {
        for (int i=0;i<nCtl;++i) {
            const Ctl& c = ctl[i]; const float rr = c.type == TOGGLE ? 22 : c.r + 14;
            const float dx = x-c.x, dy = y-c.y; if (dx*dx+dy*dy <= rr*rr) return i;
        }
        return -1;
    }

    // ---------- palette ----------
    static Color green(int a=255) { return Color(46, 82, 52, a); }
    static Color cream(int a=255) { return Color(236, 232, 214, a); }
    void label(float x, float y, const char* s, float size, Color c, int align = ALIGN_CENTER|ALIGN_MIDDLE, FontId f = -2) {
        fontFaceId(f == -2 ? fSans : f); fontSize(size); fillColor(c); textAlign(align); text(x, y, s, nullptr);
    }
    void doubleRect(float x, float y, float w, float h) {
        beginPath(); rect(x, y, w, h); strokeColor(green()); strokeWidth(2.2f); stroke();
        beginPath(); rect(x+5, y+5, w-10, h-10); strokeWidth(1.1f); stroke();
    }

    void drawPanel() {
        beginPath(); rect(0, 0, W, H);
        fillPaint(linearGradient(0, 0, 0, H, Color(240, 237, 222), Color(222, 217, 198))); fill();
        // subtle edge shading of the folded front plate
        beginPath(); rect(0, 0, W, H); strokePaint(linearGradient(0,0,0,H, Color(255,255,255,120), Color(0,0,0,60))); strokeWidth(3); stroke();
        // handles
        for (int side = 0; side < 2; ++side) {
            const float x = side == 0 ? 20 : W - 34;
            const float stub0 = side == 0 ? x + 7 : x - 22, stub1 = side == 0 ? x + 30 : x + 7;
            for (float yy : {214.f, 410.f}) {
                beginPath(); roundedRect(stub0, yy - 6, stub1 - stub0, 12, 6);
                fillPaint(linearGradient(0, yy-6, 0, yy+6, Color(250,250,250), Color(120,120,125))); fill();
            }
            beginPath(); roundedRect(x, 206, 14, 212, 7);
            fillPaint(linearGradient(x, 0, x+14, 0, Color(130,130,135), Color(250,250,252))); fill();
            beginPath(); roundedRect(x, 206, 14, 212, 7); strokeColor(Color(90,90,95,150)); strokeWidth(1); stroke();
        }
    }

    // seigaiha (overlapping wave scales) inside a box
    void waves(float x, float y, float w, float h, float R) {
        save(); scissor(x, y, w, h);
        const float dy = R*0.5f;
        int row = 0;
        for (float cy = y - R*0.2f; cy < y + h + R; cy += dy, ++row) {
            const float off = (row & 1) ? R : 0;
            for (float cx = x - R + off; cx < x + w + R; cx += 2*R) {
                beginPath(); circle(cx, cy, R); fillColor(cream()); fill();
                strokeColor(green()); strokeWidth(R > 15 ? 1.3f : 0.9f);
                for (int k = 0; k < 5; ++k) { beginPath(); circle(cx, cy, R*(1.0f - k*0.2f) - 0.6f); stroke(); }
            }
        }
        restore();
    }

    void drawGrille() {
        const float gx = 74, gy = 36, gw = 822, gh = 152;
        beginPath(); rect(gx, gy, gw, gh); fillColor(cream()); fill();
        waves(gx+7, gy+7, gw-14, gh-14, 27);
        doubleRect(gx, gy, gw, gh);
        // logo with cream halo
        const char* logo = "Vexel"; const char* model = "Kappa Hybrid 60";
        for (int pass = 0; pass < 2; ++pass) {
            fontFaceId(fLogo); textAlign(ALIGN_LEFT|ALIGN_BASELINE);
            if (pass == 0) {
                fillColor(cream());
                for (float a = 0; a < 2*M_PI; a += M_PI/8) {
                    fontSize(82); text(102 + 5*std::cos(a), 120 + 5*std::sin(a), logo, nullptr);
                    fontSize(30); text(112 + 4*std::cos(a), 162 + 4*std::sin(a), model, nullptr);
                }
            } else {
                fillColor(green());
                fontSize(82); text(102, 120, logo, nullptr);
                fontSize(30); text(112, 162, model, nullptr);
            }
        }
        // small pattern box with SIGNAL
        const float px = 990, py = 36, pw = 76, ph = 152;
        beginPath(); rect(px, py, pw, ph); fillColor(cream()); fill();
        waves(px+7, py+7, pw-14, ph-14, 11);
        doubleRect(px, py, pw, ph);
        save(); translate(px + pw - 14, py + 70); rotate(M_PI/2);
        beginPath(); rect(-24, -7, 48, 14); fillColor(cream()); fill();
        label(0, 0, "SIGNAL", 9, green()); restore();
    }

    void drawEye() {
        const float ex = 906, ey = 40, ew = 74, eh = 144, cx = ex + ew/2;
        const float m = clamp(vals[kMeter], 0, 1) * (vals[kPower] > 0.5f ? 1.f : 0.f);
        beginPath(); roundedRect(ex, ey, ew, eh, 3); fillColor(Color(14, 20, 14)); fill();
        // glass + dim phosphor
        beginPath(); roundedRect(cx - 16, ey + 14, 32, eh - 28, 12);
        fillPaint(linearGradient(cx-16, 0, cx+16, 0, Color(40,70,40,140), Color(20,40,20,140))); fill();
        // EM84-style bars closing from both ends as the level rises
        const float half = (eh - 32) / 2, L = 6 + m * (half - 4);
        const Color on(120, 255, 110), glow(90, 255, 90, (int)(60 + 150*m));
        beginPath(); roundedRect(cx - 26, ey + 8, 52, eh - 16, 20);
        fillPaint(radialGradient(cx, ey + eh/2, 4, 52, glow, Color(90,255,90,0))); fill();
        beginPath(); roundedRect(cx - 10, ey + 16, 20, L, 4); fillColor(on); fill();
        beginPath(); roundedRect(cx - 10, ey + eh - 16 - L, 20, L, 4); fillColor(on); fill();
        // vent slats over the window
        for (int i = 0; i < 6; ++i) {
            const float yy = ey + 6 + i*6;
            beginPath(); rect(ex + 4, yy, ew - 8, 3.2f); fillColor(Color(200, 198, 185)); fill();
        }
        beginPath(); roundedRect(ex, ey, ew, eh, 3); strokeColor(green()); strokeWidth(2); stroke();
    }

    void drawControlsPrint() {
        // label band: thin line, labels, double line
        beginPath(); moveTo(64, 350); lineTo(W-64, 350); strokeColor(green()); strokeWidth(1.4f); stroke();
        beginPath(); moveTo(64, 392); lineTo(W-64, 392); strokeWidth(2.6f); stroke();
        beginPath(); moveTo(64, 399); lineTo(W-64, 399); strokeWidth(1.1f); stroke();
        label(105, 371, "INPUT", 13, green());
        for (int i=0;i<nCtl;++i) label(ctl[i].x, 371, ctl[i].label, 13, green());
        // 4 band EQ bracket
        beginPath(); moveTo(486, 236); lineTo(486, 228); lineTo(740, 228); lineTo(740, 236);
        strokeColor(green()); strokeWidth(1.4f); stroke();
        beginPath(); rect(578, 221, 70, 14); fillColor(Color(231,227,210)); fill();
        label(613, 228, "4 BAND EQ", 9.5f, green());
        // filter legends
        label(810, 236, "OFF", 9.5f, green()); label(770, 252, "HIGH CUT", 9.5f, green()); label(851, 252, "LOW CUT", 9.5f, green());
        // input jack with green ring
        beginPath(); circle(105, KY, 24); fillColor(green()); fill();
        beginPath(); circle(105, KY, 15); fillPaint(radialGradient(105, KY-4, 2, 16, Color(235,235,238), Color(120,120,125))); fill();
        beginPath(); circle(105, KY, 7); fillColor(Color(18,18,18)); fill();
        // ON led
        const bool on = vals[kPower] > 0.5f;
        label(1068, 236, "ON", 10, green());
        beginPath(); circle(1068, 256, 9); fillPaint(radialGradient(1068, 256, 1, 9, on ? Color(170,255,120,200) : Color(0,0,0,0), Color(120,255,80,0))); fill();
        beginPath(); circle(1068, 256, 4); fillColor(on ? Color(185,255,110) : Color(110,120,100)); fill();
    }

    float angleFor(const Ctl& c, float v) const { return A0 + (v - c.min)/(c.max - c.min)*(A1 - A0); }

    void cap(float x, float y, float r, float ang) {
        beginPath(); circle(x, y + 3, r + 1); fillColor(Color(0,0,0,70)); fill();
        beginPath(); circle(x, y, r); fillPaint(linearGradient(x, y-r, x, y+r, Color(205,205,208), Color(110,110,115))); fill();
        // knurling
        strokeColor(Color(70,70,75,150)); strokeWidth(1);
        for (int k = 0; k < 40; ++k) {
            const float a = k * 2*M_PI/40, c = std::cos(a), s = std::sin(a);
            beginPath(); moveTo(x + c*(r-1), y + s*(r-1)); lineTo(x + c*(r*0.78f), y + s*(r*0.78f)); stroke();
        }
        // brushed top
        beginPath(); circle(x, y, r*0.72f);
        fillPaint(radialGradient(x - r*0.2f, y - r*0.25f, 1, r*0.9f, Color(250,250,250), Color(160,160,165))); fill();
        beginPath(); circle(x, y, r*0.72f); strokeColor(Color(255,255,255,110)); strokeWidth(1); stroke();
        const float c = std::cos(ang), s = std::sin(ang);
        beginPath(); moveTo(x + c*r*0.15f, y + s*r*0.15f); lineTo(x + c*r*0.95f, y + s*r*0.95f);
        strokeColor(Color(40,40,42)); strokeWidth(r > 30 ? 3 : 2.2f); lineCap(ROUND); stroke();
    }

    void drawKnob(const Ctl& c) {
        const float ang = angleFor(c, vals[c.param]);
        const int dots = 11;
        if (c.type == BIGKNOB) {
            beginPath(); circle(c.x, c.y, c.r + 18); fillColor(green()); fill();
            for (int i=0;i<dots;++i) { const float a = A0 + i*(A1-A0)/(dots-1);
                beginPath(); circle(c.x + std::cos(a)*(c.r+10), c.y + std::sin(a)*(c.r+10), 2.4f); fillColor(cream()); fill(); }
            beginPath(); circle(c.x, c.y, c.r + 4); fillColor(Color(30,48,32)); fill();
        } else {
            beginPath(); circle(c.x, c.y, c.r + 9); strokeColor(green()); strokeWidth(2.2f); stroke();
            for (int i=0;i<dots;++i) { const float a = A0 + i*(A1-A0)/(dots-1);
                beginPath(); circle(c.x + std::cos(a)*(c.r+4.5f), c.y + std::sin(a)*(c.r+4.5f), 1.5f); fillColor(green()); fill(); }
            if (c.type == EQKNOB) { beginPath(); circle(c.x, c.y - c.r - 14, 2); fillColor(green()); fill(); }   // centre detent mark
        }
        cap(c.x, c.y, c.r, ang);
    }

    void drawFilterKnob(const Ctl& c) {
        const int pos = (int)std::lround(vals[c.param]);
        const float a[3] = { 1.5f*(float)M_PI - 0.8f, 1.5f*(float)M_PI, 1.5f*(float)M_PI + 0.8f };
        for (int i=0;i<3;++i) { beginPath(); circle(c.x + std::cos(a[i])*(c.r+10), c.y + std::sin(a[i])*(c.r+10), i == pos ? 3.2f : 2.2f); fillColor(green()); fill(); }
        cap(c.x, c.y, c.r, a[pos < 0 ? 0 : pos > 2 ? 2 : pos]);
    }

    void drawToggle(const Ctl& c) {
        const bool on = vals[c.param] > 0.5f;
        beginPath(); circle(c.x, c.y, 13); fillPaint(radialGradient(c.x, c.y-3, 2, 14, Color(240,240,242), Color(120,120,126))); fill();
        beginPath(); circle(c.x, c.y, 13); strokeColor(Color(80,80,85)); strokeWidth(1); stroke();
        beginPath(); circle(c.x, c.y, 6); fillColor(Color(70,70,74)); fill();
        const float ty = on ? c.y - 30 : c.y + 30;
        beginPath(); moveTo(c.x, c.y); lineTo(c.x, ty);
        strokePaint(linearGradient(c.x-3, 0, c.x+3, 0, Color(150,150,155), Color(250,250,252))); strokeWidth(6); lineCap(ROUND); stroke();
        beginPath(); circle(c.x, ty, 4.5f); fillColor(Color(235,235,238)); fill();
        beginPath(); circle(c.x, ty, 4.5f); strokeColor(Color(110,110,115)); strokeWidth(1); stroke();
    }

    void drawBubble(const Ctl& c) {
        char b[32]; const float v = vals[c.param];
        if (c.type == EQKNOB) std::snprintf(b, sizeof(b), "%+.1f dB", v);
        else if (c.type == FILTERKNOB) std::snprintf(b, sizeof(b), "%s", (int)std::lround(v) == 0 ? "HIGH CUT" : (int)std::lround(v) == 2 ? "LOW CUT" : "OFF");
        else std::snprintf(b, sizeof(b), "%.1f", v);
        const float y = c.y - c.r - (c.type == BIGKNOB ? 40 : 30);
        beginPath(); roundedRect(c.x - 38, y - 12, 76, 24, 6); fillColor(green(235)); fill();
        label(c.x, y, b, 13, cream());
    }

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KappaUI)
};

UI* createUI() { return new KappaUI(); }
END_NAMESPACE_DISTRHO
