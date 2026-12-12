// The monco-fx plugins as engine pedals: the same DSP the VST3/CLAP builds run, one mono instance each.
#pragma once
#include "../Pedal.hpp"
#include "../../plugins/GreenRinger/GreenRingerDSP.hpp"
#include "../../plugins/ValveChannel/ValveChannelDSP.hpp"
#include "../../plugins/Kappa60/KappaDSP.hpp"

namespace mfx {

// ---------------- Green Ringer ----------------
static const char* const kDiodeLabels[] = { "Si", "Ge" };
static const ParamInfo kGreenRingerParams[] = {
    { "drive",   "Drive",   -24, 24, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "level",   "Level",   -24, 12, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "mix",     "Mix",     0, 100, 100, 1, "%", kKnob, nullptr, false },
    { "balance", "Balance", -1, 1, 0, 0.01f, "", kKnob, nullptr, false },
    { "diode",   "Diode",   0, 1, 0, 1, "", kToggle, kDiodeLabels, false },
    { "wear",    "Wear",    0, 100, 0, 1, "%", kKnob, nullptr, false },
};
static const PedalInfo kGreenRingerInfo = {
    "monco.greenringer", "Ringer", "Green Ringer", "monco", "lime",
    "Dan Armstrong octave-up, circuit model with 4x oversampling.",
    false, kGreenRingerParams, 6
};

class GreenRingerPedal : public Pedal {
public:
    const PedalInfo& info() const override { return kGreenRingerInfo; }
    void setSampleRate(double sr) override { dsp.setSampleRate(sr); }
    void reset() override { dsp.reset(); }
    void setParam(int i, float v) override {
        switch (i) {
        case 0: dsp.drive = std::pow(10.0, v / 20.0); break;
        case 1: dsp.level = std::pow(10.0, v / 20.0); break;
        case 2: dsp.mix = v / 100.0; break;
        case 3: dsp.balance = v; break;
        case 4: dsp.diode = v > 0.5f ? 1 : 0; break;
        case 5: dsp.wear = v / 100.0; break;
        }
    }
    void process(float* buf, int n) override { for (int i = 0; i < n; ++i) buf[i] = dsp.process(buf[i]); }
private:
    gr::GreenRinger dsp;
};

// ---------------- Valve Channel ----------------
static const char* const kVcGain[vc::kGainSteps] = {
    "L-20","L-15","L-10","L-5","L0","L+5","L+10",
    "M20","M25","M30","M35","M40","M45","M50","M55","M60","M65","M70","M75","M80" };
static const char* const kVcMid[vc::kMidSteps] = { "360","700","1.6k","3.2k","4.8k","7.2k" };
static const char* const kVcLow[vc::kLowSteps] = { "Off","35","60","110","220" };
static const char* const kVcHpf[vc::kHpfSteps] = { "Off","50","80","160","300" };
static const char* const kVcMicZ[] = { "Lo", "Hi" };
static const char* const kVcPad[] = { "0", "-20" };
static const char* const kVcOnOff[] = { "Off", "On" };
static const char* const kVcPhase[] = { "Norm", "Inv" };
// Same order as vc::Param
static const ParamInfo kValveChannelParams[] = {
    { "gain",   "Gain",   0, vc::kGainSteps-1, vc::kGainDefault, 1, "", kEnum, kVcGain, false },
    { "micz",   "Mic Z",  0, 1, 1, 1, "", kToggle, kVcMicZ, false },
    { "pad",    "Pad",    0, 1, 0, 1, "", kToggle, kVcPad, false },
    { "hf",     "High",   -16, 16, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "midf",   "Mid Hz", 0, vc::kMidSteps-1, 2, 1, "", kEnum, kVcMid, false },
    { "mid",    "Mid",    -18, 18, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "lowf",   "Low Hz", 0, vc::kLowSteps-1, 0, 1, "", kEnum, kVcLow, false },
    { "low",    "Low",    -16, 16, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "hpf",    "HPF",    0, vc::kHpfSteps-1, 0, 1, "", kEnum, kVcHpf, false },
    { "eqin",   "EQ",     0, 1, 1, 1, "", kToggle, kVcOnOff, false },
    { "phase",  "Phase",  0, 1, 0, 1, "", kToggle, kVcPhase, false },
    { "fader",  "Fader",  vc::kFaderMin, 10, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "output", "Output", -24, 12, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "power",  "Power",  0, 1, 1, 1, "", kToggle, kVcOnOff, true },
};
static_assert(sizeof(kValveChannelParams) / sizeof(ParamInfo) == vc::kParamCount, "Valve Channel params");
static const PedalInfo kValveChannelInfo = {
    "monco.valvechannel", "Valve Ch", "Valve Channel", "monco", "cream",
    "Valve mic preamp (EF86, 13D9, 5814A) with a British console EQ.",
    false, kValveChannelParams, vc::kParamCount
};

class ValveChannelPedal : public Pedal {
public:
    ValveChannelPedal() { for (int i = 0; i < vc::kParamCount; ++i) vals[i] = kValveChannelParams[i].def; dsp.setParams(vals); }
    const PedalInfo& info() const override { return kValveChannelInfo; }
    void setSampleRate(double sr) override { dsp.setSampleRate(sr); dsp.setParams(vals); }
    void reset() override { dsp.reset(); }
    void setParam(int i, float v) override { if (i >= 0 && i < vc::kParamCount) { vals[i] = v; dsp.setParams(vals); } }
    void process(float* buf, int n) override { for (int i = 0; i < n; ++i) buf[i] = dsp.process(buf[i]); }
private:
    float vals[vc::kParamCount];
    vc::ChannelStrip dsp;
};

// ---------------- Kappa Hybrid 60 ----------------
static const char* const kKpHiZ[] = { "Line", "Gtr" };
static const char* const kKpOnOff[] = { "Off", "On" };
static const char* const kKpFilter[] = { "Hi Cut", "Off", "Lo Cut" };
// Same order as kappa::Param
static const ParamInfo kKappaParams[] = {
    { "hiz",    "Input",   0, 1, 1, 1, "", kToggle, kKpHiZ, false },
    { "od",     "OD",      0, 1, 0, 1, "", kToggle, kKpOnOff, false },
    { "odgain", "OD Gain", 0, 10, 5, 0.1f, "", kKnob, nullptr, false },
    { "gain",   "Gain",    0, 10, 5, 0.1f, "", kKnob, nullptr, false },
    { "low",    "Low",     -kappa::kEqRange, kappa::kEqRange, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "lomid",  "Lo Mid",  -kappa::kEqRange, kappa::kEqRange, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "himid",  "Hi Mid",  -kappa::kEqRange, kappa::kEqRange, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "high",   "High",    -kappa::kEqRange, kappa::kEqRange, 0, 0.5f, "dB", kKnob, nullptr, false },
    { "filter", "Filter",  0, 2, kappa::kFilterOff, 1, "", kEnum, kKpFilter, false },
    { "volume", "Volume",  0, 10, 5, 0.1f, "", kKnob, nullptr, false },
    { "cab",    "Cab",     0, 1, 1, 1, "", kToggle, kKpOnOff, false },
    { "power",  "Power",   0, 1, 1, 1, "", kToggle, kKpOnOff, true },
    { "meter",  "Signal",  0, 1, 0, 0, "", kKnob, nullptr, true },   // output only
};
static_assert(sizeof(kKappaParams) / sizeof(ParamInfo) == kappa::kParamCount, "Kappa params");
static const PedalInfo kKappaInfo = {
    "monco.kappa60", "Kappa 60", "Kappa Hybrid 60", "monco", "red",
    "Valve guitar preamp: 2x 12AU7, 12AX7 overdrive, 4-band EQ and a 12\" cab.",
    false, kKappaParams, kappa::kParamCount
};

class KappaPedal : public Pedal {
public:
    KappaPedal() { for (int i = 0; i < kappa::kParamCount; ++i) vals[i] = kKappaParams[i].def; dsp.setParams(vals); }
    const PedalInfo& info() const override { return kKappaInfo; }
    void setSampleRate(double sr) override { dsp.setSampleRate(sr); dsp.setParams(vals); }
    void reset() override { dsp.reset(); }
    void setParam(int i, float v) override {
        if (i >= 0 && i < kappa::kParamCount && i != kappa::kMeter) { vals[i] = v; dsp.setParams(vals); }
    }
    void process(float* buf, int n) override { for (int i = 0; i < n; ++i) buf[i] = dsp.process(buf[i]); }
private:
    float vals[kappa::kParamCount];
    kappa::Amp dsp;
};

} // namespace mfx
