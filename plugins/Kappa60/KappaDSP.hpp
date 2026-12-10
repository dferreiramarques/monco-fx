// Kappa Hybrid 60 – model of David Ferreira Marques' Vexel Kappa Hybrid 60 preamp
//  input (Hi-Z guitar / line)  ->  2x 12AU7 gain stages (gain pot between them)
//  -> optional 12AX7 overdrive stage (own gain pot)  ->  active 4-band EQ
//  -> 3-way filter (high cut / off / low cut)  ->  volume  ->  speaker sim (provisional)
// Solid-state rectified supply: stiff rails, so no B+ sag is modelled.
// The power amp is left out on purpose: the plugin runs in a DAW.
#pragma once
#include "../ValveChannel/ValveChannelDSP.hpp"   // Biquad, OnePole, AAFilter, ValveStage
#include "KappaParams.hpp"
#include "SpeakerIR.hpp"
#include <initializer_list>

namespace kappa {
using vc::Biquad; using vc::OnePole; using vc::AAFilter; using vc::ValveStage;

// Valve stage with the two memory effects that give a real preamp its "natural compression":
//  - cathode bias shift: Rk||Ck averages the plate current; when clipping makes that average
//    rise, the cathode climbs, the grid is biased further negative and gain drops (tau ~ Rk*Ck)
//  - grid blocking: on positive peaks the grid conducts and charges the coupling cap, which then
//    shifts the stage towards cut-off and only bleeds off through the grid leak (tau ~ Rg*Cc)
// Both recover after the note, which is the attack-then-settle "bloom".
struct DynValveStage {
    ValveStage st;
    double kc = 1.0, aK = 0, vk = 0;          // cathode degeneration (gm*Rk), averaging coef, state
    double aChg = 0, aDis = 0, gc = 0;        // coupling cap charge/discharge coefs, state
    double share = 0.35;                      // share of the overdrive that the cap takes (Rsource vs grid)
    void setup(double gain, double bias, double knee, double gridLimit, double gmRk,
               double tauK, double tauGrid, double fs, double chargeShare = 0.35) {
        share = chargeShare;
        st.setup(gain, bias, knee, gridLimit);
        kc = gmRk; aK = 1 - std::exp(-1/(tauK*fs));
        aChg = 1 - std::exp(-1/(0.0004*fs)); aDis = 1 - std::exp(-1/(tauGrid*fs));
    }
    void reset() { vk = gc = 0; }
    inline double process(double v) {
        // grid voltage after the coupling cap; it conducts once it swings past the bias (grid ~ 0 V)
        const double th = st.Vb * 0.85 + vk;
        double g = v - gc;
        if (g > th) gc += aChg * (g - th) * share;     // grid current charges the cap (partial: Rg/Rsource)
        else gc -= aDis * gc;                         // bleeds off through the grid leak
        g = v - gc;
        const double out = st.process(g - vk);        // cathode rise reduces grid-cathode drive
        const double di = -out / st.A;                // plate-current deviation (grid-volt units)
        vk += aK * (kc * di - vk);
        return out;
    }
};

class Amp {
public:
    void setSampleRate(double sr) {
        fs = sr; const double fo = sr*OS;
        const double fc = std::fmin(20000.0, 0.45*sr);
        up.setup(fc, fo); down.setup(fc, fo);
        inHp.setLP(20.0, sr);
        c1.setLP(8.0, fo); c2.setLP(8.0, fo); c3.setLP(12.0, fo); outDc.setLP(10.0, sr);
        odPre.setLP(700.0, fo);          // OD stage: bright-ish coupling (bass trimmed before clipping)
        odPost.setLP(6500.0, fo);        // fizz tamer after the 12AX7 (Miller / plate cap)
        // 12AU7: low mu, lots of headroom (hi-fi style). 12AX7: high mu, early clipping.
        //           gain bias knee grid  gm*Rk  tau cathode  tau grid
        au1.setup(11.0, 3.2, 1.4, 2.8,  kGmRkAU, 0.035, 0.060, fo);   // 12AU7, Rk 1k5 / 22 uF
        au2.setup(11.0, 3.2, 1.4, 2.8,  kGmRkAU, 0.035, 0.060, fo);
        ax.setup (55.0, 1.3, 3.0, 1.1,  kGmRkAX, 0.025, 0.080, fo, 0.03);   // 12AX7, Rk 1k5 / 22 uF
        speaker.design(kMedusa100, sr, closedCabSm57); cabSub.highpass(45.0, sr, 0.7);   // Fane Medusa 100 12" in a closed cab, SM57 close
        envA = 1-std::exp(-1/(0.010*sr)); envR = 1-std::exp(-1/(0.300*sr));
        smoothK = 1-std::exp(-1/(0.02*sr));
        dirty = true; reset();
    }
    void reset() {
        up.reset(); down.reset(); inHp.reset(); c1.reset(); c2.reset(); c3.reset(); outDc.reset();
        odPre.reset(); odPost.reset(); au1.reset(); au2.reset(); ax.reset();
        for (auto* b : {&eq[0],&eq[1],&eq[2],&eq[3],&flt[0],&flt[1],&cabSub}) b->reset();
        speaker.reset();
        env = 0; gainS = gainPot; odS = odPot; volS = vol; bypS = power ? 0 : 1;
    }
    void setParams(const float* p) {
        hiZ = p[kHiZ] > 0.5f; od = p[kOD] > 0.5f; cab = p[kCab] > 0.5f; power = p[kPower] > 0.5f;
        gainPot = taper(p[kGain], 0.015);           // log pot, 0..10
        odPot   = taper(p[kODGain], 0.05);
        const double v = p[kVolume] / 10.0; vol = 2.0*v*v;   // 10 = +6 dB, 5 = -6 dB
        eqDb[0]=p[kLow]; eqDb[1]=p[kLoMid]; eqDb[2]=p[kHiMid]; eqDb[3]=p[kHigh];
        filter = (int)std::lround(p[kFilter]);
        dirty = true;
    }
    inline float process(float in) {
        if (dirty) updateFilters();
        gainS += smoothK*(gainPot-gainS); odS += smoothK*(odPot-odS); volS += smoothK*(vol-volS);
        bypS += smoothK*((power?0.0:1.0)-bypS);

        // input jack: 1.0 FS = 1 V. Line mode pads 12 dB (keyboards, synths).
        double x = inHp.hp(in * (hiZ ? 1.0 : 0.25));
        double acc = 0;
        for (int i=0;i<OS;++i) { const double u = up.process(i==0 ? x*OS : 0.0); acc = down.process(valves(u)); }
        double y = outDc.hp(acc) * kNorm / std::sqrt(std::fmax(gainS, 1e-4) / kGain5);   // half of the gain change reaches the output
        for (int b=0;b<4;++b) if (eqDb[b] != 0) y = eq[b].process(y);
        if (filter != kFilterOff) { y = flt[0].process(y); y = flt[1].process(y); }
        y *= volS;
        if (cab) y = cabSub.process(speaker.process((float)y)) * kCabTrim;   // biquad cleans the sub-bass the short FIR can't
        const double a = std::fabs(y); env += (a > env ? envA : envR) * (a - env);
        return (float)((1-bypS)*y + bypS*in);
    }
    float meter() const {   // magic eye: 0..1 over -40..0 dBFS
        const double db = 20*std::log10(env + 1e-9); return (float)std::fmin(1.0, std::fmax(0.0, (db + 40.0)/40.0));
    }
private:
    static constexpr int OS = 4;
    static constexpr double kNorm = 1.0/8.0;
    static constexpr double kGain5 = 0.1224745;   // taper(5, 0.015)
    static constexpr double kOdLevel = 0.055;   // valve-volts back to DAW scale (set by test renders)
    double fs = 48000;
    AAFilter up, down;
    OnePole inHp, c1, c2, c3, outDc, odPre, odPost;
    DynValveStage au1, au2, ax;
    static constexpr double kGmRkAU = 1.6, kGmRkAX = 1.4;
    Biquad eq[4], flt[2], cabSub;
    SpeakerIR speaker;
    static constexpr double kCabTrim = 0.8;   // the speaker's +12 dB 2.2 kHz peak makes it louder; keep CAB on/off similar
    bool hiZ=true, od=false, cab=true, power=true, dirty=true;
    double gainPot=0.1, odPot=0.1, vol=0.5, gainS=0.1, odS=0.1, volS=0.5, bypS=0, smoothK=0.001;
    double eqDb[4] = {0,0,0,0}; int filter = kFilterOff;
    double env=0, envA=0.01, envR=0.001;

    // audio-taper pot: 0 -> silence-ish floor, 10 -> 1
    static double taper(double v, double floor) { const double t = v/10.0; return t <= 0 ? 0.0 : floor * std::pow(1.0/floor, t); }

    inline double valves(double v) {
        double a = au1.process(v);                 // V1a 12AU7
        a = c1.hp(a) * gainS;                      // gain pot
        double b = au2.process(a);                 // V1b 12AU7 (inverts again)
        b = c2.hp(b);
        if (od) {                                  // 12AX7 overdrive: bass trimmed, hard grid clip
            const double lo = odPre.lp(b);
            double o = ((b - lo) * 6.0 + lo * 1.5) * odS;
            o = ax.process(o);
            o = odPost.lp(c3.hp(o));
            b = -o * kOdLevel;                         // level matched roughly to the clean path
        }
        return b;
    }
    void updateFilters() {
        dirty = false;
        eq[0].lowShelf(kLowHz, fs, 0.7, eqDb[0]);
        eq[1].peak(kLoMidHz, fs, 0.8, eqDb[1]);
        eq[2].peak(kHiMidHz, fs, 0.8, eqDb[2]);
        eq[3].highShelf(kHighHz, fs, 0.7, eqDb[3]);
        if (filter == kLowCut) { flt[0].highpass(kLowCutHz, fs, 0.54); flt[1].highpass(kLowCutHz, fs, 1.31); }
        else if (filter == kHighCut) { flt[0].lowpass(kHighCutHz, fs, 0.54); flt[1].lowpass(kHighCutHz, fs, 1.31); }
    }
};
} // namespace kappa
