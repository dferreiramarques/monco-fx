// Green Ringer (Dan Armstrong) – circuit-inspired octave-up model
// Stages: C1 input HPF -> Q1 inverting amp (-R4/R5) -> Q2 PNP phase splitter
// (asymmetric saturation) -> C2/C3 + D1/D2 || R8/R9 full-wave rectifier into
// R10||R11 bias node (Newton solve, explicit cap update) -> Q3 follower -> C4 HPF.
#pragma once
#include <cmath>
#include <cstring>
#include <cstdint>

namespace gr {

struct Biquad {
    double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    void lowpass(double fc, double fs, double Q) {
        const double w = 2.0*M_PI*fc/fs, c = std::cos(w), s = std::sin(w), al = s/(2*Q);
        const double a0 = 1+al;
        b0 = (1-c)/2/a0; b1 = (1-c)/a0; b2 = b0; a1 = -2*c/a0; a2 = (1-al)/a0;
    }
    inline double process(double x) {
        const double y = b0*x + z1;
        z1 = b1*x - a1*y + z2;
        z2 = b2*x - a2*y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
};

// 12th-order Butterworth lowpass (6 biquads) for oversampling
struct AAFilter {
    Biquad s[6];
    void setup(double fc, double fs) {
        for (int k = 1; k <= 6; ++k) {
            const double Q = 1.0 / (2.0*std::cos((2*k-1)*M_PI/24.0));
            s[k-1].lowpass(fc, fs, Q);
        }
    }
    inline double process(double x) { for (auto& b : s) x = b.process(x); return x; }
    void reset() { for (auto& b : s) b.reset(); }
};

struct OnePoleHP {
    double a=0, x1=0, y1=0;
    void setup(double fc, double fs) { const double rc = 1.0/(2*M_PI*fc); const double dt = 1.0/fs; a = rc/(rc+dt); }
    inline double process(double x) { const double y = a*(y1 + x - x1); x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0; }
};

class GreenRinger {
public:
    static constexpr int OS = 4;

    // user params
    double drive = 1.0;     // linear input gain (1.0 full scale = 1 V)
    double level = 1.0;     // linear output gain
    double mix = 1.0;       // 0 dry .. 1 wet
    double balance = 0.0;   // -1..1 phase-splitter mismatch
    int    diode = 0;       // 0 = Si (1N4148), 1 = Ge (1N34A)
    double wear = 0.0;      // 0..1 electronic "loss": tolerances, sag, drift, ripple, hiss

    GreenRinger() {
        // fixed component tolerances for this "unit" (deterministic seed)
        uint32_t r = 0x6A1E5EEDu;
        auto rnd = [&r]() { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (r / 4294967295.0) * 2.0 - 1.0; };
        tolIs = rnd(); tolR = rnd(); tolC = rnd(); tolGain = rnd(); tolBal = rnd();
    }

    void setSampleRate(double sr) {
        fs = sr; fsOS = sr * OS; T = 1.0 / fsOS;
        hpIn.setup(1.0/(2*M_PI*124e3*47e-9), fs);     // C1 into R2||R3  (~27 Hz)
        hpOut.setup(1.0/(2*M_PI*32e3*100e-9), fs);    // C4 into R13||VR1 (~50 Hz)
        const double fc = std::fmin(20000.0, 0.45*sr);
        up.setup(fc, fsOS); down.setup(fc, fsOS);
        reset();
    }

    void reset() {
        hpIn.reset(); hpOut.reset(); up.reset(); down.reset();
        vC2 = vC3 = 0; node = 0; env = 0; dr1 = dr2 = dr3 = 0; ripPh = 0;
    }

    inline float process(float in) {
        const double x = hpIn.process((double)in * drive);
        updateWear(x);
        double acc = 0;
        for (int i = 0; i < OS; ++i) {
            const double u = up.process(i == 0 ? x*OS : 0.0);
            acc = down.process(core(u));
        }
        double wet = hpOut.process(acc) * kOutScale;
        if (wear > 0) wet += wear * (1.5e-4 * white() + 2.5e-4 * std::sin(ripPh) + 1.0e-4 * std::sin(2*ripPh));
        return (float)(level * (mix*wet + (1.0-mix)*in));
    }

private:
    double fs=48000, fsOS=192000, T=1.0/192000;
    OnePoleHP hpIn, hpOut;
    AAFilter up, down;
    double vC2=0, vC3=0, node=0;
    // wear state
    double tolIs=0, tolR=0, tolC=0, tolGain=0, tolBal=0;
    double env=0, dr1=0, dr2=0, dr3=0, ripPh=0;
    double supply=1.0, gainMod=1.0, balMod=0.0, IsMod2=1.0, IsMod3=1.0, R8m=68e3, R9m=68e3, C2m=47e-9, C3m=47e-9, clipShift=0;
    uint32_t nz = 0x1234567u;
    inline double white() { nz ^= nz << 13; nz ^= nz >> 17; nz ^= nz << 5; return (nz / 4294967295.0) * 2.0 - 1.0; }

    inline void updateWear(double x) {
        const double w = wear;
        // battery sag: envelope of input current draw
        const double a = std::fabs(x);
        const double k = a > env ? 1 - std::exp(-1/(0.004*fs)) : 1 - std::exp(-1/(0.25*fs));
        env += k * (a - env);
        // slow thermal/bias drift: filtered noise ~0.3-1 Hz, scaled to roughly +-1
        const double kd = 1 - std::exp(-2*M_PI*0.6/fs);
        const double g = 0.5 / std::sqrt(kd/6.0);  // -> std ~0.5
        dr1 += kd * (white()*g - dr1); dr2 += kd * (white()*g - dr2); dr3 += kd * (white()*g - dr3);
        // mains ripple 50 Hz (cheap adaptor)
        ripPh += 2*M_PI*50.0/fs; if (ripPh > 2*M_PI) ripPh -= 2*M_PI;

        supply   = 1.0 - w*0.30*std::tanh(env*1.5) + w*0.012*std::sin(ripPh) + w*0.02*dr3;
        gainMod  = 1.0 + w*(0.15*tolGain + 0.04*dr1);
        balMod   = w*(0.20*tolBal + 0.06*dr2);
        clipShift= w*0.25*dr1;
        IsMod2   = std::exp( w*(1.2*tolIs + 0.3*dr2));
        IsMod3   = std::exp(-w*(1.2*tolIs - 0.3*dr3));
        R8m = 68e3*(1 + w*0.10*tolR);  R9m = 68e3*(1 - w*0.10*tolR);
        C2m = 47e-9*(1 + w*0.20*tolC); C3m = 47e-9*(1 - w*0.20*tolC);
    }

    static constexpr double A     = 18e3/6.2e3;   // Q1 gain R4/R5
    static constexpr double Rth   = 11e3;         // R10 || R11
    static constexpr double kOutScale = 3.5;

    // asymmetric saturation of the Q2 splitter (headroom from DC bias points)
    inline double splitClip(double d) const {
        const double up = std::fmax(0.5, 3.4*supply + clipShift), dn = std::fmax(0.3, 1.1*supply - 0.4*clipShift);
        return d > 0 ? up*std::tanh(d/up) : dn*std::tanh(d/dn);
    }

    inline double core(double x) {
        const double Is0 = diode ? 2.0e-7 : 2.52e-9;
        const double Is2 = Is0*IsMod2, Is3 = Is0*IsMod3;
        const double R8 = R8m, R9 = R9m;
        const double nVt = diode ? 1.3*0.02585 : 1.752*0.02585;

        const double d = splitClip(-A * gainMod * x);            // Q1 inverts, Q2 base swing
        const double k = 0.3 * balance + balMod;
        const double e =  d * (1.0 + k);               // Q2 emitter (in phase)
        const double c = -d * (1.0 - k);               // Q2 collector (inverted)
        const double p2 = e - vC2, p3 = c - vC3;

        // solve KCL at summing node: f(n) = i2 + i3 - n/Rth = 0  (monotonic)
        double n = node;
        for (int it = 0; it < 24; ++it) {
            const double v2 = p2 - n, v3 = p3 - n;
            const double e2 = std::exp(std::fmin(v2/nVt, 40.0));
            const double e3 = std::exp(std::fmin(v3/nVt, 40.0));
            const double f  = Is2*(e2-1) + v2/R8 + Is3*(e3-1) + v3/R9 - n/Rth;
            const double df = -(Is2*e2/nVt + 1/R8 + Is3*e3/nVt + 1/R9 + 1/Rth);
            double step = -f/df;
            if (step >  0.25) step =  0.25;
            if (step < -0.25) step = -0.25;
            n += step;
            if (std::fabs(step) < 1e-9) break;
        }
        node = n;
        const double i2 = Is2*(std::exp(std::fmin((p2-n)/nVt,40.0))-1) + (p2-n)/R8;
        const double i3 = Is3*(std::exp(std::fmin((p3-n)/nVt,40.0))-1) + (p3-n)/R9;
        vC2 += i2 * T / C2m;
        vC3 += i3 * T / C3m;
        return n;                                       // Q3 follower ~ unity
    }
};

} // namespace gr
