// One engine pedal, drawn as the pedal it is on Kerf's board, with every control on its face and the
// footswitch as Bypass. Include after the plugin's config header (see SinglePedalPlugin.hpp).
#pragma once
#include "DistrhoUI.hpp"
#include "PedalLook.hpp"

START_NAMESPACE_DISTRHO

class SinglePedalUI : public UI {
public:
    SinglePedalUI() : UI(W, H), fScale(getScaleFactor()) {
        loadSharedResources();
        if (std::fabs(fScale - 1.0) > 0.001) { setGeometryConstraints(W * fScale, H * fScale, true); setSize(W * fScale, H * fScale); }
        else setGeometryConstraints(W, H, true);
        for (int i = 0; i < SP_INFO.paramCount && i < kMax; ++i) vals[i] = spDefault(kSpDefaults, SP_INFO, i);
    }

protected:
    void parameterChanged(uint32_t index, float v) override {
        if (index == 0) bypass = v > 0.5f;
        else if ((int)index - 1 < kMax) vals[index - 1] = v;
        repaint();
    }

    void onNanoDisplay() override {
        if (std::fabs(fScale - 1.0) > 0.001) scale(fScale, fScale);
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        nHot = 0;
        beginPath(); rect(0, 0, W, H);
        fillPaint(linearGradient(0, 0, 0, H, look::rgba(38, 38, 42), look::rgba(22, 22, 25))); fill();

        const Color base = look::pedalColor(SP_INFO.color), ink = look::ink(base), inkDim = look::inkDim(base);
        const float x = 16, y = 14, w = W - 32, h = H - 32;
        look::body(*this, x, y, w, h, base);
        look::led(*this, x + w / 2, y + 20, !bypass);
        look::label(*this, x + w / 2, y + 52, SP_INFO.fullName, 22, ink);
        look::label(*this, x + w / 2, y + 78, SP_INFO.description, 12, inkDim);

        int vis[kMax], n = 0;
        for (int i = 0; i < SP_INFO.paramCount && i < kMax; ++i) if (!SP_INFO.params[i].hidden) vis[n++] = i;
        const float cw = 96, x0 = x + (w - n * cw) / 2 + cw / 2, cy = y + 136;
        for (int k = 0; k < n; ++k) {
            const mfx::ParamInfo& q = SP_INFO.params[vis[k]];
            const look::Box b = look::control(*this, q, vals[vis[k]], x0 + k * cw, cy, 24, ink, inkDim);
            addHot(vis[k], b);
        }
        const float fy = y + h - 64;
        addHot(-1, look::footswitch(*this, x + w / 2, fy));
        look::label(*this, x + w / 2, fy + 37, bypass ? "OFF" : "ON", 11, inkDim);
        look::label(*this, x + w - 20, y + h - 14, "monco \xc2\xb7 Kerf", 9.5f, inkDim, ALIGN_RIGHT | ALIGN_MIDDLE);

        if (drag >= 0)
            for (int i = 0; i < nHot; ++i)
                if (hots[i].param == drag) look::bubble(*this, SP_INFO.params[drag], vals[drag], hots[i].box);
    }

    bool onMouse(const MouseEvent& ev) override {
        if (ev.button != 1) return false;
        const float mx = ev.pos.getX() / fScale, my = ev.pos.getY() / fScale;
        if (!ev.press) {
            if (drag >= 0) { editParameter(1 + drag, false); drag = -1; repaint(); }
            return true;
        }
        const Hot* h = hit(mx, my);
        if (!h) return false;
        if (h->param < 0) { set(0, bypass ? 0.f : 1.f, true); bypass = !bypass; return true; }
        const mfx::ParamInfo& q = SP_INFO.params[h->param];
        if (look::isButton(q)) { set(1 + h->param, look::nextValue(q, vals[h->param]), true); return true; }
        if (h->param == lastClick && ev.time - lastTime < 350) {
            set(1 + h->param, spDefault(kSpDefaults, SP_INFO, h->param), true);
            lastClick = -1;
            return true;
        }
        lastClick = h->param; lastTime = ev.time;
        drag = h->param; dragY = my; dragV = vals[drag];
        editParameter(1 + drag, true); repaint();
        return true;
    }

    bool onMotion(const MotionEvent& ev) override {
        if (drag < 0) return false;
        const mfx::ParamInfo& q = SP_INFO.params[drag];
        const float d = dragY - ev.pos.getY() / fScale;
        float v = dragV + d / ((ev.mod & kModifierShift) ? 800.f : 200.f) * (q.max - q.min);
        if (q.kind != mfx::kKnob) v = dragV + std::round(d / 18.f);
        set(1 + drag, look::quantise(q, v));
        return true;
    }

    bool onScroll(const ScrollEvent& ev) override {
        const Hot* h = hit(ev.pos.getX() / fScale, ev.pos.getY() / fScale);
        if (!h || h->param < 0) return false;
        const mfx::ParamInfo& q = SP_INFO.params[h->param];
        if (look::isButton(q)) return false;
        const float s = ev.delta.getY() > 0 ? 1.f : -1.f;
        const float step = q.kind != mfx::kKnob ? 1.f : q.step > 0 ? q.step : (q.max - q.min) / 50.f;
        set(1 + h->param, look::quantise(q, vals[h->param] + s * step), true);
        return true;
    }

private:
    static constexpr float W = DISTRHO_UI_DEFAULT_WIDTH, H = DISTRHO_UI_DEFAULT_HEIGHT;
    static const int kMax = 16;
    struct Hot { int param; look::Box box; };   // param -1 = footswitch
    double fScale;
    float vals[kMax] = {};
    bool bypass = false;
    Hot hots[kMax + 1]; int nHot = 0;
    int drag = -1, lastClick = -1; uint lastTime = 0; float dragY = 0, dragV = 0;

    void addHot(int param, const look::Box& b) { if (nHot < kMax + 1) hots[nHot++] = { param, b }; }
    const Hot* hit(float x, float y) const {
        for (int i = nHot - 1; i >= 0; --i) {
            const look::Box& b = hots[i].box;
            if (x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h) return &hots[i];
        }
        return nullptr;
    }
    // index: plugin parameter (0 = Bypass, 1 + i = engine parameter i)
    void set(int index, float v, bool gesture = false) {
        if (index > 0) vals[index - 1] = v;
        if (gesture) editParameter(index, true);
        setParameterValue(index, v);
        if (gesture) editParameter(index, false);
        repaint();
    }

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SinglePedalUI)
};

UI* createUI() { return new SinglePedalUI(); }
END_NAMESPACE_DISTRHO
