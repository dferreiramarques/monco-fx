// Valve Channel – model of a Hanson Thermionics DMP-1g style valve mic pre
// (LL1538 1:5 input transformer, EF86 pentode, 13D9 triodes, 5814A cathode
// follower) followed by a classic British console-style EQ section.
#pragma once
#include <cmath>
#include <cstdint>
#include "ValveChannelParams.hpp"

namespace vc {

struct Biquad {
    double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    void setIdentity() { b0=1; b1=b2=a1=a2=0; }
    void setRaw(double B0,double B1,double B2,double A0,double A1,double A2) {
        b0=B0/A0; b1=B1/A0; b2=B2/A0; a1=A1/A0; a2=A2/A0;
    }
    void lowpass(double f, double fs, double Q) {
        const double w=2*M_PI*f/fs, c=std::cos(w), al=std::sin(w)/(2*Q);
        setRaw((1-c)/2, 1-c, (1-c)/2, 1+al, -2*c, 1-al);
    }
    void highpass(double f, double fs, double Q) {
        const double w=2*M_PI*f/fs, c=std::cos(w), al=std::sin(w)/(2*Q);
        setRaw((1+c)/2, -(1+c), (1+c)/2, 1+al, -2*c, 1-al);
    }
    void peak(double f, double fs, double Q, double dB) {
        const double A=std::pow(10,dB/40), w=2*M_PI*f/fs, c=std::cos(w), al=std::sin(w)/(2*Q);
        setRaw(1+al*A, -2*c, 1-al*A, 1+al/A, -2*c, 1-al/A);
    }
    void lowShelf(double f, double fs, double Q, double dB) {
        const double A=std::pow(10,dB/40), w=2*M_PI*f/fs, c=std::cos(w), s=std::sin(w), al=s/(2*Q), sa=2*std::sqrt(A)*al;
        setRaw(A*((A+1)-(A-1)*c+sa), 2*A*((A-1)-(A+1)*c), A*((A+1)-(A-1)*c-sa),
               (A+1)+(A-1)*c+sa, -2*((A-1)+(A+1)*c), (A+1)+(A-1)*c-sa);
    }
    void highShelf(double f, double fs, double Q, double dB) {
        const double A=std::pow(10,dB/40), w=2*M_PI*f/fs, c=std::cos(w), s=std::sin(w), al=s/(2*Q), sa=2*std::sqrt(A)*al;
        setRaw(A*((A+1)+(A-1)*c+sa), -2*A*((A-1)+(A+1)*c), A*((A+1)+(A-1)*c-sa),
               (A+1)-(A-1)*c+sa, 2*((A-1)-(A+1)*c), (A+1)-(A-1)*c-sa);
    }
    inline double process(double x) {
        const double y=b0*x+z1; z1=b1*x-a1*y+z2; z2=b2*x-a2*y; return y;
    }
    void reset() { z1=z2=0; }
};

struct OnePole {   // simple one-pole LP/HP
    double a=0, s=0;
    void setLP(double f, double fs) { a = 1-std::exp(-2*M_PI*f/fs); }
    inline double lp(double x) { s += a*(x-s); return s; }
    inline double hp(double x) { s += a*(x-s); return x-s; }
    void reset() { s=0; }
};

struct AAFilter {   // 8th-order Butterworth for 4x oversampling
    Biquad s[4];
    void setup(double fc, double fs) {
        for (int k=1;k<=4;++k) s[k-1].lowpass(fc, fs, 1.0/(2.0*std::cos((2*k-1)*M_PI/16.0)));
    }
    inline double process(double x) { for (auto& b:s) x=b.process(x); return x; }
    void reset() { for (auto& b:s) b.reset(); }
};

// Valve gain stage: Child-Langmuir-like 3/2 power law with softplus cutoff,
// soft grid-conduction limit, normalised to small-signal gain A, inverting.
struct ValveStage {
    double A=10, Vb=1.0, k=4, Vgc=1.0, i0=0, g0=1;
    void setup(double gain, double bias, double knee, double gridLimit) {
        A=gain; Vb=bias; k=knee; Vgc=gridLimit;
        i0 = cur(0); const double h=1e-5; g0 = (cur(h)-cur(-h))/(2*h);
    }
    inline double cur(double v) const {
        const double z = k*(v+Vb);
        const double sp = z > 30 ? z : std::log1p(std::exp(z));
        const double u = sp/k; return u*std::sqrt(u);
    }
    inline double process(double v) const {
        if (v > 0) v = Vgc*std::tanh(v/Vgc);           // grid conduction
        return -A*(cur(v)-i0)/g0;
    }
};

class ChannelStrip {
public:
    void setSampleRate(double sr) {
        fs=sr; const double fo=sr*OS;
        const double fc = std::fmin(20000.0, 0.45*sr);
        up.setup(fc, fo); down.setup(fc, fo);
        xfLow.setLP(110.0, fo); xfHp.setLP(12.0, sr);
        cpl1.setLP(4.0, fo); cpl2.setLP(4.0, fo); cpl3.setLP(4.0, fo); outCap.setLP(6.0, sr);
        s1.setup(45.0, 1.25, 3.0, 1.2);    // EF86 pentode, diode-biased cathode
        s2.setup(22.0, 1.0,  4.0, 1.0);    // 13D9 V2a
        s3.setup(14.0, 2.0,  3.0, 1.8);    // 13D9 V2b / 5814A V3a after volume pot
        smoothK = 1-std::exp(-1/(0.02*sr));
        dirty=true; reset();
    }
    void reset() {
        up.reset(); down.reset(); xfLow.reset(); xfHp.reset(); cpl1.reset(); cpl2.reset(); cpl3.reset(); outCap.reset();
        for (auto& b:eq) b.reset(); hpf1.reset(); sag=0;
        driveS=drive; outS=outGain; bypS = power ? 0 : 1;
    }

    // ---- parameters (set from plugin) ----
    void setParams(const float* p) {
        const int gi = (int)std::lround(p[kGain]);
        mic = gainIsMic(gi);
        const double eff = mic ? gainDb(gi) - 50.0 : gainDb(gi);   // MIC 50 == LINE 0 (+ transformer)
        drive = std::pow(10.0, eff/20.0) * (p[kPad] > 0.5f ? 0.1 : 1.0);
        hiZ = p[kMicZ] > 0.5f;
        hfDb = p[kHfGain]; midIdx = (int)std::lround(p[kMidFreq]); midDb = p[kMidGain];
        lowIdx = (int)std::lround(p[kLowFreq]); lowDb = p[kLowGain]; hpfIdx = (int)std::lround(p[kHpf]);
        eqIn = p[kEqIn] > 0.5f; phase = p[kPhase] > 0.5f; power = p[kPower] > 0.5f;
        const double fader = p[kFader] <= kFaderMin + 0.01f ? 0.0 : std::pow(10.0, p[kFader]/20.0);
        outGain = fader * std::pow(10.0, p[kOutput]/20.0) * (phase ? -1.0 : 1.0);
        dirty = true;
    }

    inline float process(float in) {
        if (dirty) updateFilters();
        driveS += smoothK*(drive-driveS); outS += smoothK*(outGain-outS);
        bypS += smoothK*((power?0.0:1.0)-bypS);

        double x = in * driveS * kIn;                    // volts at the first grid
        if (mic) x = micZ.process(x);
        double acc=0;
        for (int i=0;i<OS;++i) {
            double u = up.process(i==0 ? x*OS : 0.0);
            acc = down.process(valves(u));
        }
        double y = outCap.hp(acc) / (gTotal*kIn);       // back to "dB gain" scale
        if (hpfIdx>0) { y = hpf1.hp(y); y = eq[3].process(y); }
        if (eqIn) { y = eq[0].process(y); if (midDb!=0) y = eq[1].process(y); if (lowIdx>0) y = eq[2].process(y); }
        y *= outS;
        return (float)((1-bypS)*y + bypS*in);
    }

private:
    static constexpr int OS = 4;
    static constexpr double kIn = 0.006;  // 1.0 FS -> 6 mV peak at V1 grid (0 dB setting)
    double fs=48000;
    AAFilter up, down;
    OnePole xfLow, xfHp, cpl1, cpl2, cpl3, outCap, hpf1;
    ValveStage s1, s2, s3;
    Biquad eq[4], micZ;          // eq: HF, MID, LOW, HPF biquad
    double gTotal = 45.0*22.0*14.0*kPot;
    static constexpr double kPot = 0.025;   // VR2 volume pot setting (fixed, ~-32 dB)
    double sag=0;

    bool mic=false, hiZ=true, eqIn=true, phase=false, power=true, dirty=true;
    double drive=1, outGain=1, driveS=1, outS=1, bypS=0, smoothK=0.001;
    double hfDb=0, midDb=0, lowDb=0; int midIdx=2, lowIdx=0, hpfIdx=0;

    inline double valves(double v) {
        if (mic) {   // LL1538 core: LF flux saturation
            const double lo = xfLow.lp(v); const double vT = 0.35;
            v = v - lo + vT*std::tanh(lo/vT);
        }
        // B+ sag: heavy drive compresses headroom slightly
        double a = s1.process(v);
        a = cpl1.hp(a);
        sag += 0.0005*(std::fabs(a) - sag);
        double b = s2.process(a * (1.0 - 0.02*std::fmin(sag, 5.0)));
        b = cpl2.hp(b) * kPot;
        double c = s3.process(b);
        c = cpl3.hp(c);
        // V3b cathode follower: soft ceiling at ~±60 V
        return 60.0*std::tanh(c/60.0);
    }

    void updateFilters() {
        dirty=false;
        eq[0].highShelf(12000.0, fs, 0.6, hfDb);
        eq[1].peak(kMidHz[midIdx<0?0:midIdx>5?5:midIdx], fs, 0.9 + 0.5*std::fabs(midDb)/18.0, midDb);
        if (lowIdx>0) eq[2].lowShelf(kLowHz[lowIdx], fs, 1.1, lowDb);
        if (hpfIdx>0) { hpf1.setLP(kHpfHz[hpfIdx], fs); eq[3].highpass(kHpfHz[hpfIdx], fs, 1.0); }  // 18 dB/oct
        // Mic Z: low impedance loads the transformer (darker), high = open, slightly airy
        if (hiZ) micZ.highShelf(9000.0, fs*1.0, 0.7, +0.8); else micZ.highShelf(6000.0, fs, 0.7, -1.5);
        (void)xfHp;
    }
};

} // namespace vc
