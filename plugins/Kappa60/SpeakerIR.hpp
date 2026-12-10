// Speaker simulation: minimum-phase FIR built from a measured magnitude response.
// The response is given as (Hz, dB) points read off the manufacturer's chart and is
// turned into an impulse response for the current sample rate (cepstral method).
#pragma once
#include <cmath>
#include <complex>
#include <vector>

namespace kappa {

struct ResponsePoint { float hz, db; };

// Fane Medusa 100 (12", 8 ohm), "Frequency response data", half space, 975 l sealed box.
// Digitised from the Fane Axiom series datasheet chart; 1 kHz sits near 101.5 dB.
static const ResponsePoint kMedusa100[] = {
    {20,80},{22,68.5},{25,71},{30,73.5},{35,78},{40,81.5},{45,82},{48,86},{52,94},{56,93},{60,90.5},
    {66,93},{75,96.5},{82,100},{100,100.5},{115,99},{130,99},{145,96.5},{160,96},{175,100},{195,99},
    {230,97.5},{300,97.5},{350,97},{400,98.5},{450,96.5},{500,99},{600,100},{700,100},{800,100.5},
    {950,101.5},{1100,102},{1250,100},{1400,98.5},{1600,99.5},{1800,103},{2000,110},{2200,113.5},
    {2400,111},{2600,108},{3000,108.5},{3400,105.5},{4000,105.5},{4500,101.5},{5000,101.5},{5500,99},
    {6000,93},{6500,86},{7000,87},{7500,85},{8000,80.5},{9000,79},{10000,78},{11000,73},{12000,77},
    {13000,77.5},{14500,75.5},{16000,72},{18000,73},{20000,71}
};

// Analog magnitude helpers (dB) for shaping the response with a cabinet and a microphone.
namespace shape {
inline double hp2(double f, double fc, double q) { const double x = f/fc; return 20*std::log10(x*x / std::sqrt((1-x*x)*(1-x*x) + (x/q)*(x/q))); }
inline double lp2(double f, double fc, double q) { const double x = f/fc; return 20*std::log10(1.0 / std::sqrt((1-x*x)*(1-x*x) + (x/q)*(x/q))); }
inline double hp1(double f, double fc) { const double x = f/fc; return 20*std::log10(x / std::sqrt(1 + x*x)); }
inline double peak(double f, double f0, double q, double gainDb) {
    const double A = std::pow(10.0, gainDb/40.0), x = f/f0;
    const std::complex<double> s(0, x);
    return 20*std::log10(std::abs((s*s + s*(A/q) + 1.0) / (s*s + s/(A*q) + 1.0)));
}
}

// Closed-back 1x12 cabinet (sealed box resonance and boxiness) + Shure SM57 close on the cone.
inline double closedCabSm57(double f) {
    using namespace shape;
    const double cab = hp2(f, 85.0, 1.15) + peak(f, 180.0, 1.0, 1.5);           // sealed-box roll-off + bump
    const double mic = hp1(f, 70.0) + peak(f, 5800.0, 1.1, 4.5) + peak(f, 2800.0, 1.4, 1.0)
                     + lp2(f, 13000.0, 0.7);                                       // SM57 presence, top roll-off
    return cab + mic;
}

class SpeakerIR {
public:
    template <size_t N> void design(const ResponsePoint (&pts)[N], double fs, double (*extra)(double) = nullptr) { design(pts, (int)N, fs, extra); }

    void design(const ResponsePoint* pts, int n, double fs, double (*extra)(double) = nullptr) {
        L = fs <= 50000 ? 1024 : fs <= 100000 ? 2048 : 4096;   // ~21 ms of response at any rate
        const int M = 4*L;                   // FFT size for the design
        std::vector<std::complex<double>> X(M);
        auto total = [&](double f) { return dbAt(pts, n, f) + (extra && f > 0 ? extra(f) : 0.0); };
        const double ref = total(1000.0);
        for (int k = 0; k <= M/2; ++k) {
            const double f = k * fs / M;
            const double db = (k == 0 ? total(fs/M) - 30.0 : total(f)) - ref;
            X[k] = std::log(std::pow(10.0, db/20.0) + 1e-9);     // log magnitude (real)
            if (k > 0 && k < M/2) X[M-k] = X[k];
        }
        // real cepstrum -> fold to causal -> exp -> min-phase spectrum -> impulse response
        fft(X, true);
        for (int i = 1; i < M/2; ++i) { X[i] *= 2.0; X[M-i] = 0; }
        fft(X, false);
        for (auto& v : X) v = std::exp(v);
        fft(X, true);
        h.assign(L, 0.f);
        for (int i = 0; i < L; ++i) {
            double w = 1.0;
            if (i > L*3/4) { const double t = double(i - L*3/4) / (L/4); w = 0.5*(1 + std::cos(M_PI*t)); }
            h[i] = (float)(X[i].real() * w);
        }
        buf.assign(2*L, 0.f); pos = 0;
    }
    void reset() { std::fill(buf.begin(), buf.end(), 0.f); pos = 0; }

    inline float process(float x) {
        if (h.empty()) return x;
        pos = (pos == 0 ? L : pos) - 1;
        buf[pos] = buf[pos + L] = x;
        const float* b = &buf[pos]; const float* k = h.data();
        float acc = 0.f;
        for (int i = 0; i < L; ++i) acc += k[i] * b[i];
        return acc;
    }
    const std::vector<float>& taps() const { return h; }

private:
    std::vector<float> h, buf; int pos = 0, L = 1024;

    // dB at f: log-frequency interpolation; outside the chart, roll off 12 dB/octave
    static double dbAt(const ResponsePoint* p, int n, double f) {
        if (f <= p[0].hz) { const double oct = std::log2(std::fmax(f, 1.0) / p[0].hz); return p[0].db + 12.0*oct; }
        if (f >= p[n-1].hz) { const double oct = std::log2(f / p[n-1].hz); return p[n-1].db - 12.0*oct; }
        for (int i = 0; i < n-1; ++i)
            if (f <= p[i+1].hz) {
                const double t = std::log(f/p[i].hz) / std::log(p[i+1].hz/p[i].hz);
                return p[i].db + t*(p[i+1].db - p[i].db);
            }
        return p[n-1].db;
    }
    static void fft(std::vector<std::complex<double>>& a, bool inverse) {
        const int n = (int)a.size();
        for (int i = 1, j = 0; i < n; ++i) { int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
        for (int len = 2; len <= n; len <<= 1) {
            const double ang = 2*M_PI/len * (inverse ? 1 : -1);
            const std::complex<double> wl(std::cos(ang), std::sin(ang));
            for (int i = 0; i < n; i += len) {
                std::complex<double> w(1);
                for (int j = 0; j < len/2; ++j) { auto u = a[i+j], v = a[i+j+len/2]*w; a[i+j] = u+v; a[i+j+len/2] = u-v; w *= wl; }
            }
        }
        if (inverse) for (auto& v : a) v /= n;
    }
};
} // namespace kappa
