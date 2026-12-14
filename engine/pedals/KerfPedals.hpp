// The four pedals that Kerf shipped with (Comp, Bits, Drive, Reverb), ported from kerf.html.
// They keep Kerf's sound exactly: same maths, same ranges, same "mix 0 = untouched" rule.
// Comp and Reverb look at the whole buffer (RMS, peak normalisation), so they are "offline":
// the host must hand them the whole slice in one process() call.
#pragma once
#include "../Pedal.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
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
    void setSampleRate(double sr) override { fs = sr; }
    void reset() override { ms = -1; gs = 1; }
    void setStreaming(bool on) override { streaming = on; }
    void setParam(int i, float v) override {
        if (i == 0) ratio = v; else if (i == 1) mix = v; else if (i == 2) target = v; else if (i == 3) out = dbToGain(v);
    }
    void process(float* buf, int n) override {
        if (ratio <= 1 || mix <= 0 || n <= 0) return;
        const double amount = (ratio - 1) / 7.0;
        if (streaming) { processStreaming(buf, n, amount); return; }
        double rms = 0;
        for (int i = 0; i < n; ++i) rms += (double)buf[i] * buf[i];
        rms = std::sqrt(rms / n);
        const double gain = rms > 0 ? (target / 100.0) / rms : 1.0;
        const double g = 1 + amount * (gain - 1), m = mix / 100.0;
        for (int i = 0; i < n; ++i) { const double s = buf[i]; buf[i] = (float)((s * (1 - m) + s * g * m) * out); }
    }
private:
    // Streaming: the slice's RMS becomes a running RMS (300 ms), the gain is capped at +18 dB so
    // silence is not pulled up, and it glides (50 ms) instead of jumping.
    void processStreaming(float* buf, int n, double amount) {
        const double aEnv = 1 - std::exp(-1 / (0.3 * fs)), aGain = 1 - std::exp(-1 / (0.05 * fs));
        const double m = mix / 100.0, t = target / 100.0;
        for (int i = 0; i < n; ++i) {
            const double s = buf[i];
            if (ms < 0) ms = s * s;   // first sample after a reset
            ms += aEnv * (s * s - ms);
            const double rms = std::sqrt(ms);
            const double gain = rms > 1e-4 ? std::min(8.0, t / rms) : 1.0;
            gs += aGain * ((1 + amount * (gain - 1)) - gs);
            buf[i] = (float)((s * (1 - m) + s * gs * m) * out);
        }
    }
    double ratio = 1, mix = 0, target = 30, out = 1;
    double fs = 48000, ms = -1, gs = 1; bool streaming = false;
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

// ---- Reverb: a train of echoes, then a 2 s diffuse tail (convolution with decaying noise) ----
// Kerf used to run the diffuse part as a Web Audio ConvolverNode on its master output, after every
// pedal. It now lives here, so the reverb sits where it is in the chain and its tail goes through the
// pedals after it. The impulse response, its normalisation (Web Audio's, -58 dB at 44.1 kHz over the
// RMS of the response) and the dry/wet blend are the same; the noise comes from a fixed seed.

// In-place iterative radix-2 FFT on separate real/imaginary arrays; n is a power of two.
static void fftInPlace(std::vector<double>& re, std::vector<double>& im, bool inverse) {
    const size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = 2 * 3.141592653589793 / (double)len * (inverse ? 1 : -1);
        const double wr = std::cos(ang), wi = std::sin(ang);
        for (size_t i = 0; i < n; i += len) {
            double cr = 1, ci = 0;
            for (size_t k = 0; k < len / 2; ++k) {
                const size_t a = i + k, b = a + len / 2;
                const double tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
                re[b] = re[a] - tr; im[b] = im[a] - ti;
                re[a] += tr; im[a] += ti;
                const double nr = cr * wr - ci * wi;
                ci = cr * wi + ci * wr; cr = nr;
            }
        }
    }
    if (inverse) for (size_t i = 0; i < n; ++i) { re[i] /= (double)n; im[i] /= (double)n; }
}

// The impulse response: 2 s of noise decaying by e^-3, scaled like Web Audio's ConvolverNode.
static void reverbImpulse(double fs, std::vector<double>& h) {
    const size_t len = (size_t)std::lround(2.0 * fs);
    h.resize(len);
    uint32_t x = 22222;   // fixed seed: the same tail every time
    double sumSq = 0;
    for (size_t i = 0; i < len; ++i) {
        x = x * 1664525u + 1013904223u;
        const double u = (double)x / 4294967296.0 * 2 - 1;
        h[i] = u * std::exp(-3.0 * (double)i / (double)len);
        sumSq += h[i] * h[i];
    }
    const double power = std::sqrt(sumSq / (double)len);
    const double scale = 0.0012589254117941673 * (44100.0 / fs) / (power > 0.000125 ? power : 0.000125);
    for (size_t i = 0; i < len; ++i) h[i] *= scale;
}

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
    "Room (short) or hall (long) reflections with a diffuse tail.",
    true, kReverbParams, 5
};

class KerfReverb : public Pedal {
public:
    const PedalInfo& info() const override { return kReverbInfo; }
    void setSampleRate(double sr) override {
        if (sr != fs) { fs = sr; ir.clear(); specN = 0; if (streaming) prepareStreaming(); }
    }
    void reset() override { clearStreaming(); }
    void setStreaming(bool on) override { streaming = on; if (on) prepareStreaming(); }
    void setParam(int i, float v) override {
        if (i == 0) longMode = v > 0.5f; else if (i == 1) mix = v;
        else if (i == 2) size = v; else if (i == 3) decay = v; else if (i == 4) tone = v;
    }
    // the last echo plus the 2 s diffuse tail
    int tailSamples() const override {
        if (streaming || wet() <= 0) return 0;
        return (int)(delaySamples() * numDelays() + std::lround(2.0 * fs));
    }
    void process(float* buf, int n) override {
        const double m = wet();
        if (streaming) { processStreaming(buf, n, m); return; }
        if (m <= 0 || n <= 0) return;
        echoes(buf, n, m);
        diffuse(buf, n, m);
    }
private:
    // Kerf's knob goes 0..100 but only ever blended up to 50 % wet.
    double wet() const { return mix * 0.5 / 100.0; }
    int numDelays() const { return longMode ? 12 : 3; }
    long delaySamples() const { return (long)std::floor((longMode ? 0.08 : 0.025) * (size / 100.0) * fs); }

    // the echo train, peak-normalised (Kerf's original reverb)
    void echoes(float* buf, int n, double m) {
        const double decayRate = std::min(0.95, (longMode ? 0.65 : 0.25) * (decay / 100.0));
        const long ds = delaySamples();
        // the echoes come from a damped copy of the input when Tone is below 100
        src.assign(buf, buf + n);
        if (tone < 100) {
            const double a = onePole(500.0 * std::pow(40.0, tone / 100.0), fs);   // 500 Hz..20 kHz
            double y = 0;
            for (int i = 0; i < n; ++i) { y += a * (src[i] - y); src[i] = y; }
        }
        out.assign(buf, buf + n);
        for (int d = 0; d < numDelays() && ds > 0; ++d) {
            const long delay = ds * (d + 1);
            const double dec = std::pow(decayRate, d + 1);
            for (long i = delay; i < n; ++i) out[i] += src[i - delay] * dec;
        }
        double peak = 0;
        for (int i = 0; i < n; ++i) { const double a = std::fabs(out[i]); if (a > peak) peak = a; }
        const double norm = peak > 1 ? 1.0 / peak : 1.0;
        for (int i = 0; i < n; ++i) buf[i] = (float)(buf[i] * (1 - m) + out[i] * norm * m);
    }

    // dry * (1 - m) + (input convolved with the impulse response) * m, by FFT
    void diffuse(float* buf, int n, double m) {
        if (ir.empty()) reverbImpulse(fs, ir);
        size_t N = 1;
        while (N < (size_t)n + ir.size() - 1) N <<= 1;
        if (N != specN) {   // spectrum of the response for this FFT size
            hr.assign(N, 0); hi.assign(N, 0);
            std::copy(ir.begin(), ir.end(), hr.begin());
            fftInPlace(hr, hi, false);
            specN = N;
        }
        xr.assign(N, 0); xi.assign(N, 0);
        for (int i = 0; i < n; ++i) xr[i] = buf[i];
        fftInPlace(xr, xi, false);
        for (size_t k = 0; k < N; ++k) {
            const double r = xr[k] * hr[k] - xi[k] * hi[k], im = xr[k] * hi[k] + xi[k] * hr[k];
            xr[k] = r; xi[k] = im;
        }
        fftInPlace(xr, xi, true);
        for (int i = 0; i < n; ++i) buf[i] = (float)(buf[i] * (1 - m) + xr[i] * m);
    }

    // ---- streaming: the same echoes through a delay line, the tail by uniform partitioned
    // convolution (overlap-save, 256-sample blocks), so the diffuse part comes 256 samples late;
    // nothing is peak-normalised (that needs the whole slice) ----
    static const int kBlock = 256;
    void prepareStreaming() {   // allocates: outside the audio thread
        if (ir.empty()) reverbImpulse(fs, ir);
        const size_t N = 2 * kBlock, bins = kBlock + 1;
        parts = (int)((ir.size() + kBlock - 1) / kBlock);
        partRe.assign((size_t)parts * bins, 0); partIm.assign((size_t)parts * bins, 0);
        fr.assign(N, 0); fi.assign(N, 0);
        for (int p = 0; p < parts; ++p) {
            std::fill(fr.begin(), fr.end(), 0.0); std::fill(fi.begin(), fi.end(), 0.0);
            for (int k = 0; k < kBlock && (size_t)(p * kBlock + k) < ir.size(); ++k) fr[k] = ir[(size_t)p * kBlock + k];
            fftInPlace(fr, fi, false);
            std::copy(fr.begin(), fr.begin() + bins, partRe.begin() + (size_t)p * bins);
            std::copy(fi.begin(), fi.begin() + bins, partIm.begin() + (size_t)p * bins);
        }
        fdlRe.assign(partRe.size(), 0); fdlIm.assign(partIm.size(), 0);
        accRe.assign(bins, 0); accIm.assign(bins, 0);
        inBlock.assign(N, 0); wetBlock.assign(kBlock, 0);
        size_t len = 1;   // longest echo: 0.08 s x Size 200 % x 12, plus room
        while (len < (size_t)(2.0 * fs) + 2) len <<= 1;
        line.assign(len, 0); lineMask = len - 1;
        clearStreaming();
    }
    void clearStreaming() {
        std::fill(fdlRe.begin(), fdlRe.end(), 0.0); std::fill(fdlIm.begin(), fdlIm.end(), 0.0);
        std::fill(inBlock.begin(), inBlock.end(), 0.0); std::fill(wetBlock.begin(), wetBlock.end(), 0.0);
        std::fill(line.begin(), line.end(), 0.0f);
        fill = 0; fdlPos = 0; linePos = 0; toneY = 0; idle = true;
    }
    void processStreaming(float* buf, int n, double m) {
        if (m <= 0 || line.empty()) { idle = true; return; }
        if (idle) { clearStreaming(); idle = false; }   // back on: start from silence, not old echoes
        const int nd = numDelays();
        const long ds = delaySamples();
        const double decayRate = std::min(0.95, (longMode ? 0.65 : 0.25) * (decay / 100.0));
        double dec[12];
        for (int d = 0; d < nd; ++d) dec[d] = std::pow(decayRate, d + 1);
        const bool damp = tone < 100;
        const double a = damp ? onePole(500.0 * std::pow(40.0, tone / 100.0), fs) : 1;
        for (int i = 0; i < n; ++i) {
            const double x = buf[i];
            double src = x;
            if (damp) { toneY += a * (x - toneY); src = toneY; }
            line[linePos] = (float)src;
            double e = x;
            for (int d = 0; d < nd && ds > 0; ++d) e += line[(linePos - (size_t)(ds * (d + 1))) & lineMask] * dec[d];
            linePos = (linePos + 1) & lineMask;
            const double y = (double)(float)(x * (1 - m) + e * m);   // the slice mode keeps floats here too
            inBlock[kBlock + fill] = y;
            buf[i] = (float)(y * (1 - m) + wetBlock[fill] * m);
            if (++fill == kBlock) { convolveBlock(); fill = 0; }
        }
    }
    void convolveBlock() {
        const size_t N = 2 * kBlock, bins = kBlock + 1;
        std::copy(inBlock.begin(), inBlock.end(), fr.begin());
        std::fill(fi.begin(), fi.end(), 0.0);
        fftInPlace(fr, fi, false);
        fdlPos = (fdlPos + parts - 1) % parts;   // newest block's spectrum goes in front
        std::copy(fr.begin(), fr.begin() + bins, fdlRe.begin() + (size_t)fdlPos * bins);
        std::copy(fi.begin(), fi.begin() + bins, fdlIm.begin() + (size_t)fdlPos * bins);
        std::fill(accRe.begin(), accRe.end(), 0.0); std::fill(accIm.begin(), accIm.end(), 0.0);
        for (int p = 0; p < parts; ++p) {
            const size_t xo = (size_t)((fdlPos + p) % parts) * bins, ho = (size_t)p * bins;
            const double* xr = &fdlRe[xo]; const double* xi = &fdlIm[xo];
            const double* hr = &partRe[ho]; const double* hi = &partIm[ho];
            for (size_t k = 0; k < bins; ++k) {
                accRe[k] += xr[k] * hr[k] - xi[k] * hi[k];
                accIm[k] += xr[k] * hi[k] + xi[k] * hr[k];
            }
        }
        for (size_t k = 0; k < bins; ++k) { fr[k] = accRe[k]; fi[k] = accIm[k]; }
        for (size_t k = bins; k < N; ++k) { fr[k] = accRe[N - k]; fi[k] = -accIm[N - k]; }   // real signal
        fftInPlace(fr, fi, true);
        for (int k = 0; k < kBlock; ++k) wetBlock[k] = fr[kBlock + k];   // overlap-save: the second half
        std::copy(inBlock.begin() + kBlock, inBlock.end(), inBlock.begin());
    }

    double fs = 48000, mix = 0, size = 100, decay = 100, tone = 100; bool longMode = false;
    std::vector<double> src, out, ir, hr, hi, xr, xi;
    size_t specN = 0;
    bool streaming = false, idle = true;
    int parts = 0, fill = 0, fdlPos = 0;
    std::vector<double> partRe, partIm, fdlRe, fdlIm, accRe, accIm, fr, fi, inBlock, wetBlock;
    std::vector<float> line; size_t lineMask = 0, linePos = 0; double toneY = 0;
};

} // namespace mfx
