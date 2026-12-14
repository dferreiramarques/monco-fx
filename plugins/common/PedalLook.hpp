// The look of an engine pedal, shared by the Pedalboard and the single-pedal plugins (Kerf Comp,
// Drive, Bits, Reverb): colours, value text, knobs, buttons, LED, screws and footswitch, all drawn
// from the engine's ParamInfo. Include after DistrhoUI.hpp.
#pragma once
#include "DistrhoUI.hpp"
#include "../../engine/Pedal.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

START_NAMESPACE_DISTRHO
namespace look {

static const float A0 = 0.75f * (float)M_PI, A1 = 2.25f * (float)M_PI;   // 270 degree knob sweep

// DGL takes alpha as 0..1; these colours are written 0..255
inline Color rgba(int r, int g, int b, int a = 255) { return Color(r, g, b, a / 255.f); }

// PedalInfo::color names
inline Color pedalColor(const char* name) {
    static const struct { const char* n; int r, g, b; } k[] = {
        { "purple", 112, 72, 160 }, { "green", 52, 132, 88 }, { "orange", 214, 120, 40 },
        { "blue", 52, 104, 178 }, { "red", 178, 52, 52 }, { "cream", 226, 214, 182 },
        { "lime", 120, 176, 52 }, { "grey", 120, 124, 130 },
    };
    for (const auto& c : k) if (std::strcmp(c.n, name) == 0) return rgba(c.r, c.g, c.b);
    return rgba(120, 124, 130);
}
inline bool isLight(const Color& c) { return c.red * 0.3f + c.green * 0.59f + c.blue * 0.11f > 0.62f; }
// print on a pedal of colour `base`
inline Color ink(const Color& base) { return isLight(base) ? rgba(40, 36, 30) : rgba(250, 250, 252); }
inline Color inkDim(const Color& base) { return isLight(base) ? rgba(40, 36, 30, 150) : rgba(250, 250, 252, 165); }

// Kerf's format: labels for lists, the step's decimals, the unit
inline void format(const mfx::ParamInfo& q, float v, char* b, size_t cap) {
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

inline float quantise(const mfx::ParamInfo& q, float v) {
    if (v < q.min) v = q.min;
    if (v > q.max) v = q.max;
    if (q.kind != mfx::kKnob) return std::round(v);
    if (q.step > 0) v = q.min + std::round((v - q.min) / q.step) * q.step;
    return v < q.min ? q.min : v > q.max ? q.max : v;
}

// switches and short lists are buttons (a click steps them), the rest are knobs
inline bool isButton(const mfx::ParamInfo& q) { return q.kind == mfx::kToggle || (q.kind == mfx::kEnum && q.max - q.min < 3); }
// the value a click on a button gives
inline float nextValue(const mfx::ParamInfo& q, float v) {
    if (q.kind == mfx::kToggle) return v > q.min ? q.min : q.max;
    return v + 1 > q.max ? q.min : v + 1;
}

inline void label(NanoVG& vg, float x, float y, const char* s, float size, const Color& c,
                  int align = NanoVG::ALIGN_CENTER | NanoVG::ALIGN_MIDDLE) {
    vg.fontSize(size); vg.fillColor(c); vg.textAlign(align); vg.text(x, y, s, nullptr);
}

struct Box { float x, y, w, h; };

// One control centred at (cx, cy): a knob of radius r, or a button; value and name below.
// Returns the area that answers the mouse.
inline Box control(NanoVG& vg, const mfx::ParamInfo& q, float v, float cx, float cy, float r, const Color& ink, const Color& inkDim) {
    char b[48]; format(q, v, b, sizeof b);
    Box box;
    if (isButton(q)) {
        const bool pressed = q.kind == mfx::kToggle && v > q.min;
        vg.beginPath(); vg.roundedRect(cx - r - 6, cy - 13, 2 * r + 12, 26, 6);
        vg.fillColor(pressed ? rgba(255, 255, 255, 70) : rgba(0, 0, 0, 70)); vg.fill();
        vg.strokeColor(rgba(0, 0, 0, 120)); vg.strokeWidth(1); vg.stroke();
        label(vg, cx, cy + 1, b, 12, ink);
        box = { cx - r - 6, cy - 13, 2 * r + 12, 26 };
    } else {
        const float t = (v - q.min) / (q.max - q.min), ang = A0 + t * (A1 - A0);
        vg.beginPath(); vg.arc(cx, cy, r + 4, A0, A1, NanoVG::CW); vg.strokeColor(rgba(0, 0, 0, 90)); vg.strokeWidth(3); vg.stroke();
        if (t > 0.001f) { vg.beginPath(); vg.arc(cx, cy, r + 4, A0, ang, NanoVG::CW); vg.strokeColor(ink); vg.strokeWidth(3); vg.stroke(); }
        vg.beginPath(); vg.circle(cx, cy + 2, r); vg.fillColor(rgba(0, 0, 0, 80)); vg.fill();
        vg.beginPath(); vg.circle(cx, cy, r);
        vg.fillPaint(vg.radialGradient(cx - r * 0.3f, cy - r * 0.35f, 1, r * 1.3f, rgba(70, 70, 76), rgba(22, 22, 26))); vg.fill();
        vg.beginPath(); vg.moveTo(cx + std::cos(ang) * r * 0.3f, cy + std::sin(ang) * r * 0.3f);
        vg.lineTo(cx + std::cos(ang) * r * 0.9f, cy + std::sin(ang) * r * 0.9f);
        vg.strokeColor(rgba(240, 240, 244)); vg.strokeWidth(2.4f); vg.lineCap(NanoVG::ROUND); vg.stroke();
        label(vg, cx, cy + r + 13, b, 11, ink);
        box = { cx - r - 6, cy - r - 6, 2 * r + 12, 2 * r + 12 };
    }
    label(vg, cx, cy + r + 28, q.name, 11, inkDim);
    return box;
}

// the exact value in a dark bubble above a knob (box from control())
inline void bubble(NanoVG& vg, const mfx::ParamInfo& q, float v, const Box& k) {
    char b[48]; format(q, v, b, sizeof b);
    const float cx = k.x + k.w / 2, y = k.y - 14;
    vg.beginPath(); vg.roundedRect(cx - 40, y - 12, 80, 24, 6); vg.fillColor(rgba(16, 16, 18, 235)); vg.fill();
    label(vg, cx, y, b, 12.5f, rgba(240, 240, 244));
}

inline void screw(NanoVG& vg, float x, float y) {
    vg.beginPath(); vg.circle(x, y, 3.6f);
    vg.fillPaint(vg.radialGradient(x - 1, y - 1, 0.5f, 4, rgba(230, 230, 234), rgba(110, 110, 116))); vg.fill();
    vg.beginPath(); vg.moveTo(x - 2.4f, y); vg.lineTo(x + 2.4f, y); vg.strokeColor(rgba(70, 70, 76)); vg.strokeWidth(1); vg.stroke();
}

// enclosure: shadow, painted body, four screws
inline void body(NanoVG& vg, float x, float y, float w, float h, const Color& base) {
    vg.beginPath(); vg.roundedRect(x + 2, y + 5, w, h, 11); vg.fillColor(rgba(0, 0, 0, 110)); vg.fill();
    vg.beginPath(); vg.roundedRect(x, y, w, h, 11);
    vg.fillPaint(vg.linearGradient(x, y, x, y + h, Color(base, rgba(255, 255, 255), 0.16f), Color(base, rgba(0, 0, 0), 0.22f)));
    vg.fill();
    vg.strokeColor(rgba(0, 0, 0, 140)); vg.strokeWidth(1); vg.stroke();
    screw(vg, x + 9, y + 9); screw(vg, x + w - 9, y + 9); screw(vg, x + 9, y + h - 9); screw(vg, x + w - 9, y + h - 9);
}

inline void led(NanoVG& vg, float x, float y, bool lit) {
    if (lit) {
        vg.beginPath(); vg.circle(x, y, 10);
        vg.fillPaint(vg.radialGradient(x, y, 1, 10, rgba(255, 70, 50, 200), rgba(255, 70, 50, 0))); vg.fill();
    }
    vg.beginPath(); vg.circle(x, y, 4.5f); vg.fillColor(lit ? rgba(255, 90, 70) : rgba(70, 30, 28)); vg.fill();
}

// returns the area that answers the mouse
inline Box footswitch(NanoVG& vg, float fx, float fy) {
    vg.beginPath(); vg.circle(fx, fy + 2, 24); vg.fillColor(rgba(0, 0, 0, 90)); vg.fill();
    vg.beginPath(); vg.circle(fx, fy, 23);
    vg.fillPaint(vg.radialGradient(fx - 6, fy - 7, 2, 26, rgba(246, 246, 248), rgba(120, 120, 126))); vg.fill();
    vg.beginPath(); vg.circle(fx, fy, 15);
    vg.fillPaint(vg.linearGradient(fx, fy - 15, fx, fy + 15, rgba(200, 200, 206), rgba(150, 150, 156))); vg.fill();
    vg.beginPath(); vg.circle(fx, fy, 15); vg.strokeColor(rgba(90, 90, 96)); vg.strokeWidth(1); vg.stroke();
    return { fx - 26, fy - 26, 52, 52 };
}

} // namespace look
END_NAMESPACE_DISTRHO
