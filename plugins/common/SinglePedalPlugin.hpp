// One engine pedal as its own plugin (Kerf Comp, Drive, Bits, Reverb), stereo as two mono copies, in
// the engine's streaming mode. Include after the plugin's config header, which defines:
//   SP_CLASS     the mfx::Pedal class            SP_INFO     its mfx::PedalInfo
//   SP_LABEL     plugin label (no spaces)         SP_VERSION  d_version(...)
//   kSpDefaults  {engine param id, value} pairs that replace the engine's defaults in this plugin
// Parameters: 0 = Bypass (the footswitch), 1 + i = engine parameter i (new ones are appended).
#pragma once
#include "DistrhoPlugin.hpp"
#include <cstring>
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

START_NAMESPACE_DISTRHO

class SinglePedalPlugin : public Plugin {
public:
    SinglePedalPlugin() : Plugin(1 + SP_INFO.paramCount, 0, 0) {
        for (int c = 0; c < 2; ++c) { dsp[c].setSampleRate(getSampleRate()); dsp[c].setStreaming(true); }
        for (int i = 0; i < SP_INFO.paramCount; ++i) {
            vals[i] = spDefault(kSpDefaults, SP_INFO, i);
            for (int c = 0; c < 2; ++c) dsp[c].setParam(i, vals[i]);
        }
        for (int c = 0; c < 2; ++c) dsp[c].reset();
    }

protected:
    const char* getLabel() const override { return SP_LABEL; }
    const char* getDescription() const override { return SP_INFO.description; }
    const char* getMaker() const override { return "monco"; }
    const char* getHomePage() const override { return "https://github.com/dferreiramarques/monco-fx"; }
    const char* getLicense() const override { return "MIT"; }
    uint32_t getVersion() const override { return SP_VERSION; }

    void initParameter(uint32_t index, Parameter& p) override {
        if (index == 0) { p.initDesignation(kParameterDesignationBypass); return; }
        const mfx::ParamInfo& q = SP_INFO.params[index - 1];
        p.hints = kParameterIsAutomatable;
        p.name = q.name;
        p.symbol = q.id;
        p.unit = q.unit;
        p.ranges = ParameterRanges(spDefault(kSpDefaults, SP_INFO, (int)index - 1), q.min, q.max);
        if (q.hidden) { p.hints = kParameterIsHidden; return; }
        if (q.kind != mfx::kKnob) {
            p.hints |= kParameterIsInteger;
            if (q.kind == mfx::kToggle) p.hints |= kParameterIsBoolean;
            if (q.labels) {
                const int n = (int)(q.max - q.min + 0.5f) + 1;
                ParameterEnumerationValue* v = new ParameterEnumerationValue[n];
                for (int k = 0; k < n; ++k) { v[k].value = q.min + k; v[k].label = q.labels[k]; }
                p.enumValues.count = (uint8_t)n; p.enumValues.restrictedMode = true; p.enumValues.values = v;
            }
        }
    }

    float getParameterValue(uint32_t index) const override { return index == 0 ? (bypass ? 1.f : 0.f) : vals[index - 1]; }
    void setParameterValue(uint32_t index, float v) override {
        if (index == 0) { bypass = v > 0.5f; return; }
        const int i = (int)index - 1;
        if (i >= SP_INFO.paramCount || i >= kMax) return;
        vals[i] = v;
        if (!SP_INFO.params[i].hidden) for (int c = 0; c < 2; ++c) dsp[c].setParam(i, v);
    }

    void activate() override { for (int c = 0; c < 2; ++c) dsp[c].reset(); }
    void sampleRateChanged(double sr) override {
        for (int c = 0; c < 2; ++c) {
            dsp[c].setSampleRate(sr);
            for (int i = 0; i < SP_INFO.paramCount; ++i) dsp[c].setParam(i, vals[i]);
        }
    }

    void run(const float** in, float** out, uint32_t n) override {
#if defined(__SSE__) || defined(_M_X64)
        const unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040);
#endif
        for (int c = 0; c < 2; ++c) if (out[c] != in[c]) std::memcpy(out[c], in[c], sizeof(float) * n);
        if (!bypass) {
            if (wasBypassed) for (int c = 0; c < 2; ++c) dsp[c].reset();   // back on: no stale echoes
            for (int c = 0; c < 2; ++c) dsp[c].process(out[c], (int)n);
        }
        wasBypassed = bypass;
#if defined(__SSE__) || defined(_M_X64)
        _mm_setcsr(csr);
#endif
    }

private:
    static const int kMax = 16;
    SP_CLASS dsp[2];
    float vals[kMax] = {};
    bool bypass = false, wasBypassed = false;
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SinglePedalPlugin)
};

Plugin* createPlugin() { return new SinglePedalPlugin(); }
END_NAMESPACE_DISTRHO
