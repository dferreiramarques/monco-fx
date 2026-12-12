// The four pedals that Kerf shipped with (Comp, Bits, Drive, Reverb), ported from kerf.html.
// They keep Kerf's sound exactly: same maths, same ranges, same "mix 0 = untouched" rule.
// Comp and Reverb look at the whole buffer (RMS, peak normalisation), so they are "offline":
// the host must hand them the whole slice in one process() call.
#pragma once
#include "../Pedal.hpp"
#include <cmath>
#include <vector>

namespace mfx {

// ---- Comp: pulls the slice's RMS towards a target level, knob 1..8 sets how far ----
static const ParamInfo kCompParams[] = {
    { "ratio", "Ratio", 1, 8, 1, 0.1f, "", kKnob, nullptr, false },
    { "mix",   "Mix",   0, 100, 0, 1, "%", kKnob, nullptr, false },
};
static const PedalInfo kCompInfo = {
    "kerf.comp", "Comp", "Kerf Comp", "Kerf", "purple",
    "Evens out a slice by pulling its level towards a fixed target.",
    true, kCompParams, 2
};

class KerfComp : public Pedal {
public:
    const PedalInfo& info() const override { return kCompInfo; }
    void setSampleRate(double) override {}
    void reset() override {}
    void setParam(int i, float v) override { if (i == 0) ratio = v; else if (i == 1) mix = v; }
    void process(float* buf, int n) override {
        if (ratio <= 1 || mix <= 0 || n <= 0) return;
        const double amount = (ratio - 1) / 7.0;
        double rms = 0;
        for (int i = 0; i < n; ++i) rms += (double)buf[i] * buf[i];
        rms = std::sqrt(rms / n);
        const double gain = rms > 0 ? 0.3 / rms : 1.0;
        const double g = 1 + amount * (gain - 1), m = mix / 100.0;
        for (int i = 0; i < n; ++i) { const double s = buf[i]; buf[i] = (float)(s * (1 - m) + s * g * m); }
    }
private:
    double ratio = 1, mix = 0;
};

// ---- Bits: bit-depth reduction ----
static const ParamInfo kBitsParams[] = {
    { "bits", "Depth", 2, 16, 16, 1, "", kKnob, nullptr, false },
    { "mix",  "Mix",   0, 100, 0, 1, "%", kKnob, nullptr, false },
};
static const PedalInfo kBitsInfo = {
    "kerf.bits", "Bits", "Kerf Bits", "Kerf", "green",
    "Bit crusher: fewer bits, more grit.",
    false, kBitsParams, 2
};

class KerfBits : public Pedal {
public:
    const PedalInfo& info() const override { return kBitsInfo; }
    void setSampleRate(double) override {}
    void reset() override {}
    void setParam(int i, float v) override { if (i == 0) bits = std::lround(v); else if (i == 1) mix = v; }
    void process(float* buf, int n) override {
        if (mix <= 0) return;
        const double levels = std::pow(2.0, bits), m = mix / 100.0;
        for (int i = 0; i < n; ++i) {
            const double s = buf[i];
            const double q = std::floor(s * levels + 0.5) / levels;   // JS Math.round
            buf[i] = (float)(s * (1 - m) + q * m);
        }
    }
private:
    long bits = 16; double mix = 0;
};

// ---- Drive: tanh overdrive ----
static const ParamInfo kDriveParams[] = {
    { "drive", "Drive", 0, 100, 0, 1, "%", kKnob, nullptr, false },
    { "mix",   "Mix",   0, 100, 0, 1, "%", kKnob, nullptr, false },
};
static const PedalInfo kDriveInfo = {
    "kerf.drive", "Drive", "Kerf Drive", "Kerf", "orange",
    "Soft-clipping overdrive.",
    false, kDriveParams, 2
};

class KerfDrive : public Pedal {
public:
    const PedalInfo& info() const override { return kDriveInfo; }
    void setSampleRate(double) override {}
    void reset() override {}
    void setParam(int i, float v) override { if (i == 0) drive = v; else if (i == 1) mix = v; }
    void process(float* buf, int n) override {
        if (mix <= 0) return;
        const double amt = 1 + (drive / 100.0) * 10, m = mix / 100.0;
        for (int i = 0; i < n; ++i) { const double s = buf[i]; buf[i] = (float)(s * (1 - m) + std::tanh(s * amt) * m); }
    }
private:
    double drive = 0, mix = 0;
};

// ---- Reverb: a short or long train of echoes, peak-normalised ----
static const char* const kReverbModes[] = { "Short", "Long" };
static const ParamInfo kReverbParams[] = {
    { "mode", "Mode", 0, 1, 0, 1, "", kEnum, kReverbModes, false },
    { "mix",  "Mix",  0, 100, 0, 1, "%", kKnob, nullptr, false },
};
static const PedalInfo kReverbInfo = {
    "kerf.reverb", "Reverb", "Kerf Reverb", "Kerf", "blue",
    "Room (short) or hall (long) reflections.",
    true, kReverbParams, 2
};

class KerfReverb : public Pedal {
public:
    const PedalInfo& info() const override { return kReverbInfo; }
    void setSampleRate(double sr) override { fs = sr; }
    void reset() override {}
    void setParam(int i, float v) override { if (i == 0) longMode = v > 0.5f; else if (i == 1) mix = v; }
    void process(float* buf, int n) override {
        // Kerf's knob goes 0..100 but only ever blended up to 50 % wet.
        const double m = mix * 0.5 / 100.0;
        if (m <= 0 || n <= 0) return;
        const double delayTime = longMode ? 0.08 : 0.025;
        const double decayRate = longMode ? 0.65 : 0.25;
        const int numDelays = longMode ? 12 : 3;
        const long delaySamples = (long)std::floor(delayTime * fs);
        out.assign(buf, buf + n);
        for (int d = 0; d < numDelays; ++d) {
            const long delay = delaySamples * (d + 1);
            const double decay = std::pow(decayRate, d + 1);
            for (long i = delay; i < n; ++i) out[i] += buf[i - delay] * decay;
        }
        double peak = 0;
        for (int i = 0; i < n; ++i) { const double a = std::fabs(out[i]); if (a > peak) peak = a; }
        const double norm = peak > 1 ? 1.0 / peak : 1.0;
        for (int i = 0; i < n; ++i) buf[i] = (float)(buf[i] * (1 - m) + out[i] * norm * m);
    }
private:
    double fs = 48000, mix = 0; bool longMode = false;
    std::vector<double> out;
};

} // namespace mfx
