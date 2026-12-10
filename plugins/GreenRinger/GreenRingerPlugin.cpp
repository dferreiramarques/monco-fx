#include "DistrhoPlugin.hpp"
#include "GreenRingerDSP.hpp"
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

START_NAMESPACE_DISTRHO

enum { pDrive = 0, pLevel, pMix, pBalance, pDiode, pWear, pCount };

class GreenRingerPlugin : public Plugin {
public:
    GreenRingerPlugin() : Plugin(pCount, 0, 0) {
        vals[pDrive] = 0.f; vals[pLevel] = 0.f; vals[pMix] = 100.f; vals[pBalance] = 0.f; vals[pDiode] = 0.f; vals[pWear] = 0.f;
        dsp.setSampleRate(getSampleRate());
        for (uint32_t i = 0; i < pCount; ++i) apply(i);
    }
protected:
    const char* getLabel() const override { return "GreenRinger"; }
    const char* getDescription() const override { return "Dan Armstrong Green Ringer octave-up, circuit-based model"; }
    const char* getMaker() const override { return "monco"; }
    const char* getHomePage() const override { return "https://monco.io"; }
    const char* getLicense() const override { return "ISC"; }
    uint32_t getVersion() const override { return d_version(0, 2, 0); }

    void initParameter(uint32_t i, Parameter& p) override {
        p.hints = kParameterIsAutomatable;
        switch (i) {
        case pDrive:   p.name = "Drive";   p.symbol = "drive";   p.unit = "dB"; p.ranges = ParameterRanges(0, -24, 24); break;
        case pLevel:   p.name = "Level";   p.symbol = "level";   p.unit = "dB"; p.ranges = ParameterRanges(0, -24, 12); break;
        case pMix:     p.name = "Mix";     p.symbol = "mix";     p.unit = "%";  p.ranges = ParameterRanges(100, 0, 100); break;
        case pBalance: p.name = "Balance"; p.symbol = "balance"; p.unit = "";   p.ranges = ParameterRanges(0, -1, 1); break;
        case pWear:    p.name = "Wear";    p.symbol = "wear";    p.unit = "%";  p.ranges = ParameterRanges(0, 0, 100); break;
        case pDiode: {
            p.name = "Diode"; p.symbol = "diode"; p.hints |= kParameterIsInteger;
            p.ranges = ParameterRanges(0, 0, 1);
            p.enumValues.count = 2; p.enumValues.restrictedMode = true;
            ParameterEnumerationValue* v = new ParameterEnumerationValue[2];
            v[0].value = 0; v[0].label = "Silicon";
            v[1].value = 1; v[1].label = "Germanium";
            p.enumValues.values = v;
            break; }
        }
    }
    float getParameterValue(uint32_t i) const override { return vals[i]; }
    void setParameterValue(uint32_t i, float v) override { vals[i] = v; apply(i); }

    void activate() override { dsp.reset(); }
    void sampleRateChanged(double sr) override { dsp.setSampleRate(sr); }

    void run(const float** inputs, float** outputs, uint32_t frames) override {
#if defined(__SSE__) || defined(_M_X64)
        const unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040); // FTZ + DAZ
#endif
        const float* in = inputs[0]; float* out = outputs[0];
        for (uint32_t i = 0; i < frames; ++i) out[i] = dsp.process(in[i]);
#if defined(__SSE__) || defined(_M_X64)
        _mm_setcsr(csr);
#endif
    }
private:
    float vals[pCount];
    gr::GreenRinger dsp;
    void apply(uint32_t i) {
        switch (i) {
        case pDrive:   dsp.drive = std::pow(10.0, vals[i]/20.0); break;
        case pLevel:   dsp.level = std::pow(10.0, vals[i]/20.0); break;
        case pMix:     dsp.mix = vals[i]/100.0; break;
        case pBalance: dsp.balance = vals[i]; break;
        case pWear:    dsp.wear = vals[i]/100.0; break;
        case pDiode:   dsp.diode = vals[i] > 0.5f ? 1 : 0; break;
        }
    }
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GreenRingerPlugin)
};

Plugin* createPlugin() { return new GreenRingerPlugin(); }

END_NAMESPACE_DISTRHO
