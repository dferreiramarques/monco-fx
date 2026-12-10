#include "DistrhoPlugin.hpp"
#include "ValveChannelDSP.hpp"
#include <cstdio>
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

START_NAMESPACE_DISTRHO
using namespace vc;

static ParameterEnumerationValue* makeEnum(int n, const char* const* labels) {
    ParameterEnumerationValue* v = new ParameterEnumerationValue[n];
    for (int i = 0; i < n; ++i) { v[i].value = (float)i; v[i].label = labels[i]; }
    return v;
}

class ValveChannelPlugin : public Plugin {
public:
    ValveChannelPlugin() : Plugin(kParamCount, 0, 0) {
        for (uint32_t i = 0; i < kParamCount; ++i) { Parameter p; initParameter(i, p); vals[i] = p.ranges.def; }
        for (auto& c : ch) { c.setSampleRate(getSampleRate()); c.setParams(vals); }
    }
protected:
    const char* getLabel() const override { return "ValveChannel"; }
    const char* getDescription() const override { return "Valve mic preamp (DMP-1g style) with console EQ"; }
    const char* getMaker() const override { return "monco"; }
    const char* getHomePage() const override { return "https://monco.io"; }
    const char* getLicense() const override { return "ISC"; }
    uint32_t getVersion() const override { return d_version(0, 1, 0); }

    void initParameter(uint32_t i, Parameter& p) override {
        p.hints = kParameterIsAutomatable;
        auto stepped = [&](const char* name, const char* sym, int n, int def, const char* const* labels) {
            p.name = name; p.symbol = sym; p.hints |= kParameterIsInteger;
            p.ranges = ParameterRanges(def, 0, n-1);
            p.enumValues.count = n; p.enumValues.restrictedMode = true; p.enumValues.values = makeEnum(n, labels);
        };
        auto toggle = [&](const char* name, const char* sym, int def, const char* off, const char* on) {
            const char* l[2] = { off, on };
            stepped(name, sym, 2, def, l); p.hints |= kParameterIsBoolean;
        };
        static const char* gainLabels[kGainSteps] = {
            "LINE -20","LINE -15","LINE -10","LINE -5","LINE 0","LINE +5","LINE +10",
            "MIC 20","MIC 25","MIC 30","MIC 35","MIC 40","MIC 45","MIC 50","MIC 55","MIC 60","MIC 65","MIC 70","MIC 75","MIC 80" };
        static const char* midL[kMidSteps] = { "360 Hz","700 Hz","1.6 kHz","3.2 kHz","4.8 kHz","7.2 kHz" };
        static const char* lowL[kLowSteps] = { "Off","35 Hz","60 Hz","110 Hz","220 Hz" };
        static const char* hpfL[kHpfSteps] = { "Off","50 Hz","80 Hz","160 Hz","300 Hz" };
        switch (i) {
        case kGain:    stepped("Gain", "gain", kGainSteps, kGainDefault, gainLabels); break;
        case kMicZ:    toggle("Mic Z", "micz", 1, "Lo", "Hi"); break;
        case kPad:     toggle("Pad", "pad", 0, "0 dB", "-20 dB"); break;
        case kHfGain:  p.name="High";      p.symbol="hf";   p.unit="dB"; p.ranges=ParameterRanges(0,-16,16); break;
        case kMidFreq: stepped("Mid Freq", "midf", kMidSteps, 2, midL); break;
        case kMidGain: p.name="Mid";       p.symbol="mid";  p.unit="dB"; p.ranges=ParameterRanges(0,-18,18); break;
        case kLowFreq: stepped("Low Freq", "lowf", kLowSteps, 0, lowL); break;
        case kLowGain: p.name="Low";       p.symbol="low";  p.unit="dB"; p.ranges=ParameterRanges(0,-16,16); break;
        case kHpf:     stepped("High Pass", "hpf", kHpfSteps, 0, hpfL); break;
        case kEqIn:    toggle("EQ In", "eqin", 1, "Off", "On"); break;
        case kPhase:   toggle("Phase", "phase", 0, "Normal", "Inverted"); break;
        case kFader:   p.name="Fader";     p.symbol="fader"; p.unit="dB"; p.ranges=ParameterRanges(0,kFaderMin,10); break;
        case kOutput:  p.name="Output";    p.symbol="output";p.unit="dB"; p.ranges=ParameterRanges(0,-24,12); break;
        case kPower:   toggle("Power", "power", 1, "Off", "On"); break;
        }
    }
    float getParameterValue(uint32_t i) const override { return vals[i]; }
    void setParameterValue(uint32_t i, float v) override { vals[i] = v; for (auto& c : ch) c.setParams(vals); }
    void activate() override { for (auto& c : ch) c.reset(); }
    void sampleRateChanged(double sr) override { for (auto& c : ch) { c.setSampleRate(sr); c.setParams(vals); } }

    void run(const float** in, float** out, uint32_t n) override {
#if defined(__SSE__) || defined(_M_X64)
        const unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040);
#endif
        for (int c = 0; c < 2; ++c)
            for (uint32_t i = 0; i < n; ++i) out[c][i] = ch[c].process(in[c][i]);
#if defined(__SSE__) || defined(_M_X64)
        _mm_setcsr(csr);
#endif
    }
private:
    float vals[kParamCount];
    ChannelStrip ch[2];
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ValveChannelPlugin)
};

Plugin* createPlugin() { return new ValveChannelPlugin(); }
END_NAMESPACE_DISTRHO
