// The four pedals that Kerf shipped with (Comp, Bits, Drive, Reverb), ported from kerf.html.
// They keep Kerf's sound exactly: same maths, same ranges, same "mix 0 = untouched" rule.
// Comp and Reverb look at the whole buffer (RMS, peak normalisation), so they are "offline":
// the host must hand them the whole slice in one process() call.
#pragma once
#include "../Pedal.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace mfx {

// Parameters past "mix" were added later; at their defaults each pedal is sample-exact with the
// original kerf.html maths, so projects made before them sound the same.
static inline double dbToGain(double db) { return std::pow(10.0, db / 20.0); }
// one-pole low-pass coefficient for a cutoff in Hz
static inline double onePole(double fc, double fs) { return 1.0 - std::exp(-2.0 * 3.141592653589793 * fc / fs); }

// ---- Comp: pulls the slice's RMS towards a target level, knob 1..8 sets how far ----
static const ParamInfo kCompParams[] = {
    { "ratio",  "Ratio",  1, 8, 1, 0.1f, "", kKnob, nullptr, false },
    { "mix",    "Mix",    0, 100, 0, 1, "%", kKnob, nullptr, false },
    { "target", "Target", 5, 100, 30, 1, "%", kKnob, nullptr, false },     // RMS level it pulls towards
    { "output", "Output", -12, 12, 0, 0.5f, "dB", kKnob, nullptr, false },
};
static const PedalInfo kCompInfo = {
    "kerf.comp", "Comp", "Kerf Comp", "Kerf", "purple",
    "Evens out a slice by pulling its level towards a target.",
    true, kCompParams, 4
};

class KerfComp : public Pedal {
public:
    const PedalInfo& info() const override { return kCompInfo; }
    void setSampleRate(double) override {}
    void reset() override {}
    void setParam(int i, float v) override {
        if (i == 0) ratio = v; else if (i == 1) mix = v; else if (i == 2) target = v; else if (i == 3) out = dbToGain(v);
    }
    void process(float* buf, int n) override {
        if (ratio <= 1 || mix <= 0 || n <= 0) return;
        const double amount = (ratio - 1) / 7.0;
        double rms = 0;
        for (int i = 0; i < n; ++i) rms += (double)buf[i] * buf[i];
        rms = std::sqrt(rms / n);
        const double gain = rms > 0 ? (target / 100.0) / rms : 1.0;
        const double g = 1 + amount * (gain - 1), m = mix / 100.0;
        for (int i = 0; i < n; ++i) { const double s = buf[i]; buf[i] = (float)((s * (1 - m) + s * g * m) * out); }
    }
private:
    double ratio = 1, mix = 0, target = 30, out = 1;
};

// ---- Bits: bit-depth and sample-rate reduction ----
static const ParamInfo kBitsParams[] = {
    { "bits",   "Depth",  2, 16, 16, 1, "", kKnob, nullptr, false },
    { "mix",    "Mix",    0, 100, 0, 1, "%", kKnob, nullptr, false },
    { "rate",   "Downsample", 1, 32, 1, 1, "x", kKnob, nullptr, false },  // holds each value for N samples
    { "output", "Output", -12, 12, 0, 0.5f, "dB", kKnob, nullptr, false },
};
static const PedalInfo kBitsInfo = {
    "kerf.bits", "Bits", "Kerf Bits", "Kerf", "green",
    "Bit crusher: fewer bits and a lower sample rate, more grit.",
    false, kBitsParams, 4
};

class KerfBits : public Pedal {
public:
    const PedalInfo& info() const override { return kBitsInfo; }
    void setSampleRate(double) override {}
    void reset() override { count = 0; held = 0; }
    void setParam(int i, float v) override {
        if (i == 0) bits = std::lround(v); else if (i == 1) mix = v;
        else if (i == 2) rate = std::max(1L, std::lround(v)); else if (i == 3) out = dbToGain(v);
    }
    void process(float* buf, int n) override {
        if (mix <= 0) return;
        const double levels = std::pow(2.0, bits), m = mix / 100.0;
        for (int i = 0; i < n; ++i) {
            const double s = buf[i];
            if (count == 0) held = std::floor(s * levels + 0.5) / levels;   // JS Math.round
            if (++count >= rate) count = 0;
            buf[i] = (float)((s * (1 - m) + held * m) * out);
        }
    }
private:
    long bits = 16, rate = 1, count = 0; double mix = 0, held = 0, out = 1;
};

// ---- Drive: soft (tanh) or hard clipping, with a tone control on the clipped signal ----
static const char* const kDriveShapes[] = { "Soft", "Hard" };
static const ParamInfo kDriveParams[] = {
    { "drive",  "Drive",  0, 100, 0, 1, "%", kKnob, nullptr, false },
    { "mix",    "Mix",    0, 100, 0, 1, "%", kKnob, nullptr, false },
    { "tone",   "Tone",   0, 100, 100, 1, "%", kKnob, nullptr, false },    // 100 = open, lower = darker
    { "shape",  "Shape",  0, 1, 0, 1, "", kEnum, kDriveShapes, false },
    { "output", "Output", -12, 12, 0, 0.5f, "dB", kKnob, nullptr, false },
};
static const PedalInfo kDriveInfo = {
    "kerf.drive", "Drive", "Kerf Drive", "Kerf", "orange",
    "Overdrive with soft or hard clipping and a tone control.",
    false, kDriveParams, 5
};

class KerfDrive : public Pedal {
public:
    const PedalInfo& info() const override { return kDriveInfo; }
    void setSampleRate(double sr) override { fs = sr; }
    void reset() override { lp = 0; }
    void setParam(int i, float v) override {
        if (i == 0) drive = v; else if (i == 1) mix = v; else if (i == 2) tone = v;
        else if (i == 3) hard = v > 0.5f; else if (i == 4) out = dbToGain(v);
    }
    void process(float* buf, int n) override {
        if (mix <= 0) return;
        const double amt = 1 + (drive / 100.0) * 10, m = mix / 100.0;
        const bool filt = tone < 100;
        const double a = filt ? onePole(200.0 * std::pow(100.0, tone / 100.0), fs) : 1;   // 200 Hz..20 kHz
        for (int i = 0; i < n; ++i) {
            const double s = buf[i], x = s * amt;
            double w = hard ? std::max(-1.0, std::min(1.0, x)) : std::tanh(x);
            if (filt) { lp += a * (w - lp); w = lp; }
            buf[i] = (float)((s * (1 - m) + w * m) * out);
        }
    }
private:
    double fs = 48000, drive = 0, mix = 0, tone = 100, out = 1, lp = 0; bool hard = false;
};

// ---- Reverb: a short or long train of echoes, peak-normalised ----
static const char* const kReverbModes[] = { "Short", "Long" };
static const ParamInfo kReverbParams[] = {
    { "mode",  "Mode",  0, 1, 0, 1, "", kEnum, kReverbModes, false },
    { "mix",   "Mix",   0, 100, 0, 1, "%", kKnob, nullptr, false },
    { "size",  "Size",  50, 200, 100, 1, "%", kKnob, nullptr, false },     // spacing of the echoes
    { "decay", "Decay", 50, 150, 100, 1, "%", kKnob, nullptr, false },     // how slowly they fade
    { "tone",  "Tone",  0, 100, 100, 1, "%", kKnob, nullptr, false },      // 100 = bright, lower = damped
};
static const PedalInfo kReverbInfo = {
    "kerf.reverb", "Reverb", "Kerf Reverb", "Kerf", "blue",
    "Room (short) or hall (long) reflections.",
    true, kReverbParams, 5
};

class KerfReverb : public Pedal {
public:
    const PedalInfo& info() const override { return kReverbInfo; }
    void setSampleRate(double sr) override { fs = sr; }
    void reset() override {}
    void setParam(int i, float v) override {
        if (i == 0) longMode = v > 0.5f; else if (i == 1) mix = v;
        else if (i == 2) size = v; else if (i == 3) decay = v; else if (i == 4) tone = v;
    }
    void process(float* buf, int n) override {
        // Kerf's knob goes 0..100 but only ever blended up to 50 % wet.
        const double m = mix * 0.5 / 100.0;
        if (m <= 0 || n <= 0) return;
        const double delayTime = (longMode ? 0.08 : 0.025) * (size / 100.0);
        const double decayRate = std::min(0.95, (longMode ? 0.65 : 0.25) * (decay / 100.0));
        const int numDelays = longMode ? 12 : 3;
        const long delaySamples = (long)std::floor(delayTime * fs);
        // the echoes come from a damped copy of the input when Tone is below 100
        src.assign(buf, buf + n);
        if (tone < 100) {
            const double a = onePole(500.0 * std::pow(40.0, tone / 100.0), fs);   // 500 Hz..20 kHz
            double y = 0;
            for (int i = 0; i < n; ++i) { y += a * (src[i] - y); src[i] = y; }
        }
        out.assign(buf, buf + n);
        for (int d = 0; d < numDelays && delaySamples > 0; ++d) {
            const long delay = delaySamples * (d + 1);
            const double dec = std::pow(decayRate, d + 1);
            for (long i = delay; i < n; ++i) out[i] += src[i - delay] * dec;
        }
        double peak = 0;
        for (int i = 0; i < n; ++i) { const double a = std::fabs(out[i]); if (a > peak) peak = a; }
        const double norm = peak > 1 ? 1.0 / peak : 1.0;
        for (int i = 0; i < n; ++i) buf[i] = (float)(buf[i] * (1 - m) + out[i] * norm * m);
    }
private:
    double fs = 48000, mix = 0, size = 100, decay = 100, tone = 100; bool longMode = false;
    std::vector<double> src, out;
};

} // namespace mfx
