// Pedalboard: every monco-fx engine pedal on one board, in the order you choose (Kerf's rack as a plugin).
// Each pedal runs twice (left and right) in the engine's streaming mode.
#include "DistrhoPlugin.hpp"
#include "PedalboardShared.hpp"
#include "Controller.hpp"
#include "../../engine/monco_fx.h"
#include <atomic>
#include <cstring>
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

START_NAMESPACE_DISTRHO

class PedalboardPlugin : public Plugin, public pb::HasControllerStatus {
public:
    PedalboardPlugin() : Plugin(pb::paramCount(), 0, 1) {
        nPedals = pb::pedalCount();
        vals = new float[pb::paramCount()];
        for (int i = 0; i < pb::paramCount(); ++i) vals[i] = 0;
        for (int p = 0; p < nPedals; ++p) {
            const mfx::PedalInfo* info = mfx::registryInfo(p);
            for (int c = 0; c < 2; ++c) {
                inst[p][c] = mfx_create(info->id, getSampleRate());
                mfx_set_streaming(inst[p][c], 1);
            }
            vals[pb::onIndex(p)] = pb::defaultOn(p) ? 1.f : 0.f;
            on[p] = pb::defaultOn(p);
            for (int i = 0; i < info->paramCount && i < pb::kSlots - 1; ++i) vals[pb::paramIndex(p, i)] = info->params[i].def;
            pendingReset[p] = false;
        }
        const uint64_t code = pb::encodeChain(pb::parseChain(pb::kDefaultChain));
        chainCode = code; activeCode = code; active = pb::decodeChain(code);
        controller = new pb::Controller(vals, &chainCode);
        controller->start();
    }
    ~PedalboardPlugin() override {
        delete controller;   // stops its thread before the values go
        for (int p = 0; p < nPedals; ++p) for (int c = 0; c < 2; ++c) mfx_destroy(inst[p][c]);
        delete[] vals;
    }

public:
    pb::ControllerStatus& controllerStatus() override { return controller->getStatus(); }

protected:
    const char* getLabel() const override { return "Pedalboard"; }
    const char* getDescription() const override { return "Every monco-fx pedal on one board: choose the order, take pedals off and put them back, as in Kerf"; }
    const char* getMaker() const override { return "monco"; }
    const char* getHomePage() const override { return "https://github.com/dferreiramarques/monco-fx"; }
    const char* getLicense() const override { return "MIT"; }
    uint32_t getVersion() const override { return d_version(PB_VERSION_MAJOR, PB_VERSION_MINOR, PB_VERSION_PATCH); }

    void initParameter(uint32_t index, Parameter& p) override {
        if (index == pb::kBypass) { p.initDesignation(kParameterDesignationBypass); return; }
        const int pedal = pb::pedalOf((int)index), slot = pb::slotOf((int)index);
        const mfx::PedalInfo* info = mfx::registryInfo(pedal);
        String sym(info->id);
        sym.replace('.', '_');
        p.hints = kParameterIsAutomatable;
        if (slot == 0) {
            p.name = String(info->fullName) + " On";
            p.shortName = String(info->name) + " On";
            p.symbol = sym + "_on";
            p.hints |= kParameterIsBoolean | kParameterIsInteger;
            p.ranges = ParameterRanges(pb::defaultOn(pedal) ? 1 : 0, 0, 1);
            return;
        }
        const int i = slot - 1;
        if (i >= info->paramCount) {   // a slot for parameters the pedal may get later
            p.name = String(info->fullName) + " (unused)";
            p.symbol = sym + "_unused" + String(i);
            p.hints = kParameterIsHidden;
            p.ranges = ParameterRanges(0, 0, 1);
            return;
        }
        const mfx::ParamInfo& q = info->params[i];
        p.name = String(info->fullName) + " " + q.name;
        p.shortName = q.name;
        p.symbol = sym + "_" + q.id;
        p.unit = q.unit;
        p.ranges = ParameterRanges(q.def, q.min, q.max);
        if (q.hidden) { p.hints = kParameterIsHidden; return; }   // the board covers it (Power) or it is an output (meter)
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

    void initState(uint32_t index, State& s) override {
        if (index != 0) return;
        s.key = "chain";
        s.label = "Chain";
        s.defaultValue = pb::kDefaultChain;
        s.hints = kStateIsHostReadable;
    }

    float getParameterValue(uint32_t index) const override { return (int)index < pb::paramCount() ? vals[index] : 0.f; }

    void setParameterValue(uint32_t index, float v) override {
        if ((int)index >= pb::paramCount()) return;
        vals[index] = v;
        if (index == pb::kBypass) { bypass = v > 0.5f; return; }
        const int pedal = pb::pedalOf((int)index), slot = pb::slotOf((int)index);
        if (slot == 0) {
            const bool now = v > 0.5f;
            if (now && !on[pedal]) pendingReset[pedal] = true;   // comes back from silence, not from old state
            on[pedal] = now;
            return;
        }
        const mfx::PedalInfo* info = mfx::registryInfo(pedal);
        const int i = slot - 1;
        if (i >= info->paramCount || info->params[i].hidden) return;
        for (int c = 0; c < 2; ++c) mfx_set_param(inst[pedal][c], i, v);
    }

    void setState(const char* key, const char* value) override {
        if (std::strcmp(key, "chain") != 0) return;
        chainCode = pb::encodeChain(pb::parseChain(value));
    }

    void activate() override {
        for (int p = 0; p < nPedals; ++p) for (int c = 0; c < 2; ++c) mfx_reset(inst[p][c]);
    }
    void sampleRateChanged(double sr) override {
        for (int p = 0; p < nPedals; ++p) for (int c = 0; c < 2; ++c) mfx_set_sample_rate(inst[p][c], sr);
    }

    void run(const float** in, float** out, uint32_t n) override {
#if defined(__SSE__) || defined(_M_X64)
        const unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040);
#endif
        // a new chain: pedals that just came onto the board start from silence
        const uint64_t code = chainCode.load();
        if (code != activeCode) {
            const pb::Chain next = pb::decodeChain(code);
            for (int k = 0; k < next.n; ++k) if (!active.has(next.order[k])) pendingReset[(int)next.order[k]] = true;
            active = next; activeCode = code;
        }
        // what the footswitch controller asked for: apply it and tell the host
        controller->ran();
        pb::Controller::Cmd cmd;
        while (controller->pop(cmd)) {
            setParameterValue((uint32_t)cmd.index, cmd.value);
            requestParameterValueChange((uint32_t)cmd.index, cmd.value);
        }
        for (int c = 0; c < 2; ++c) if (out[c] != in[c]) std::memcpy(out[c], in[c], sizeof(float) * n);
        if (!bypass) {
            for (int k = 0; k < active.n; ++k) {
                const int p = active.order[k];
                if (p >= nPedals || !on[p]) continue;
                if (pendingReset[p].exchange(false)) for (int c = 0; c < 2; ++c) mfx_reset(inst[p][c]);
                for (int c = 0; c < 2; ++c) mfx_process(inst[p][c], out[c], (int)n);
            }
        }
#if defined(__SSE__) || defined(_M_X64)
        _mm_setcsr(csr);
#endif
    }

private:
    int nPedals = 0;
    float* vals = nullptr;
    mfx_pedal* inst[pb::kMaxPedals][2] = {};
    bool on[pb::kMaxPedals] = {};
    bool bypass = false;
    std::atomic<bool> pendingReset[pb::kMaxPedals];
    std::atomic<uint64_t> chainCode { 0 };
    uint64_t activeCode = 0;
    pb::Chain active;
    pb::Controller* controller = nullptr;
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PedalboardPlugin)
};

Plugin* createPlugin() { return new PedalboardPlugin(); }
END_NAMESPACE_DISTRHO
