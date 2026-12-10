#include "DistrhoPlugin.hpp"
#include "KappaDSP.hpp"
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

START_NAMESPACE_DISTRHO
using namespace kappa;

class KappaPlugin : public Plugin {
public:
    KappaPlugin() : Plugin(kParamCount, 0, 0) {
        for (uint32_t i = 0; i < kParamCount; ++i) { Parameter p; initParameter(i, p); vals[i] = p.ranges.def; }
        for (auto& a : amp) { a.setSampleRate(getSampleRate()); a.setParams(vals); }
    }
protected:
    const char* getLabel() const override { return "KappaHybrid60"; }
    const char* getDescription() const override { return "Vexel Kappa Hybrid 60 guitar preamp: 2x12AU7, 12AX7 overdrive, 4-band EQ, filter"; }
    const char* getMaker() const override { return "monco"; }
    const char* getHomePage() const override { return "https://github.com/dferreiramarques/monco-fx"; }
    const char* getLicense() const override { return "MIT"; }
    uint32_t getVersion() const override { return d_version(0, 1, 0); }

    void initParameter(uint32_t i, Parameter& p) override {
        p.hints = kParameterIsAutomatable;
        auto toggle = [&](const char* name, const char* sym, int def, const char* off, const char* on) {
            p.name = name; p.symbol = sym; p.hints |= kParameterIsBoolean | kParameterIsInteger;
            p.ranges = ParameterRanges(def, 0, 1);
            ParameterEnumerationValue* v = new ParameterEnumerationValue[2];
            v[0].value = 0; v[0].label = off; v[1].value = 1; v[1].label = on;
            p.enumValues.count = 2; p.enumValues.restrictedMode = true; p.enumValues.values = v;
        };
        auto knob = [&](const char* name, const char* sym, float def) { p.name = name; p.symbol = sym; p.ranges = ParameterRanges(def, 0, 10); };
        auto eq = [&](const char* name, const char* sym) { p.name = name; p.symbol = sym; p.unit = "dB"; p.ranges = ParameterRanges(0, -kEqRange, kEqRange); };
        switch (i) {
        case kHiZ:    toggle("Hi-Z", "hiz", 1, "Line", "Guitar"); break;
        case kOD:     toggle("OD", "od", 0, "Off", "On"); break;
        case kODGain: knob("OD Gain", "odgain", 5); break;
        case kGain:   knob("Gain", "gain", 5); break;
        case kLow:    eq("Low", "low"); break;
        case kLoMid:  eq("Lo Mid", "lomid"); break;
        case kHiMid:  eq("Hi Mid", "himid"); break;
        case kHigh:   eq("High", "high"); break;
        case kFilter: {
            p.name = "Filter"; p.symbol = "filter"; p.hints |= kParameterIsInteger; p.ranges = ParameterRanges(kFilterOff, 0, 2);
            ParameterEnumerationValue* v = new ParameterEnumerationValue[3];
            v[0].value = 0; v[0].label = "High Cut"; v[1].value = 1; v[1].label = "Off"; v[2].value = 2; v[2].label = "Low Cut";
            p.enumValues.count = 3; p.enumValues.restrictedMode = true; p.enumValues.values = v; break; }
        case kVolume: knob("Volume", "volume", 5); break;
        case kCab:    toggle("Cab", "cab", 1, "Off", "On"); break;
        case kPower:  toggle("Power", "power", 1, "Off", "On"); break;
        case kMeter:  p.name = "Signal"; p.symbol = "meter"; p.hints = kParameterIsOutput; p.ranges = ParameterRanges(0, 0, 1); break;
        }
    }
    float getParameterValue(uint32_t i) const override { return i == kMeter ? meter : vals[i]; }
    void setParameterValue(uint32_t i, float v) override { if (i == kMeter) return; vals[i] = v; for (auto& a : amp) a.setParams(vals); }
    void activate() override { for (auto& a : amp) a.reset(); }
    void sampleRateChanged(double sr) override { for (auto& a : amp) { a.setSampleRate(sr); a.setParams(vals); } }

    void run(const float** in, float** out, uint32_t n) override {
#if defined(__SSE__) || defined(_M_X64)
        const unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040);
#endif
        for (int c = 0; c < 2; ++c)
            for (uint32_t i = 0; i < n; ++i) out[c][i] = amp[c].process(in[c][i]);
        meter = std::fmax(amp[0].meter(), amp[1].meter());
#if defined(__SSE__) || defined(_M_X64)
        _mm_setcsr(csr);
#endif
    }
private:
    float vals[kParamCount] = {};
    float meter = 0;
    Amp amp[2];
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KappaPlugin)
};
Plugin* createPlugin() { return new KappaPlugin(); }
END_NAMESPACE_DISTRHO
