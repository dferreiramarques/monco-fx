// monco-fx engine: the common shape of a pedal.
// Every pedal describes its parameters once (ParamInfo) and processes a mono buffer in place.
// The same pedals can be used by the DPF plugins, by Kerf (through WebAssembly) and by any host
// that links the C API in monco_fx.h.
#pragma once
#include <cstdint>

namespace mfx {

enum ParamKind { kKnob = 0, kEnum = 1, kToggle = 2 };

struct ParamInfo {
    const char* id;              // stable key, used to save presets/projects
    const char* name;            // short label for the knob
    float min, max, def, step;   // step 0 = continuous
    const char* unit;            // "", "%", "dB", "Hz"
    ParamKind kind;
    const char* const* labels;   // enum/toggle labels (max-min+1 entries), else nullptr
    bool hidden;                 // not shown in a pedalboard (the rack's own switch covers it)
};

struct PedalInfo {
    const char* id;              // stable key, e.g. "kerf.comp", "monco.greenringer"
    const char* name;            // name printed on the pedal
    const char* fullName;        // name in menus
    const char* group;           // "Kerf", "monco"
    const char* color;           // pedal colour hint for hosts: purple, green, orange, blue, red, cream, grey
    const char* description;
    bool offline;                // analyses the whole buffer it gets in one call (needs the whole slice at once)
    const ParamInfo* params;
    int paramCount;
};

class Pedal {
public:
    virtual ~Pedal() {}
    virtual const PedalInfo& info() const = 0;
    virtual void setSampleRate(double sr) = 0;
    virtual void reset() = 0;
    virtual void setParam(int index, float value) = 0;
    // Mono, in place. Offline pedals expect the whole buffer in one call.
    virtual void process(float* buf, int n) = 0;
    // How many samples the pedal keeps sounding after its input ends (a reverb's tail), with the
    // current parameters. The host appends that many zeros to the buffer before this pedal.
    virtual int tailSamples() const { return 0; }
    // Streaming (real-time) mode, for hosts that feed a live signal in blocks of any size (a plugin).
    // Pedals that are "offline" switch to a running version: Comp follows a running RMS instead of
    // the slice's, Reverb runs its echoes through delay lines and its tail through a partitioned
    // convolution. Other pedals already stream and ignore it. Call it outside the audio thread
    // (it may allocate), before process().
    virtual void setStreaming(bool) {}
};

// The registry, for C++ hosts that link the engine (the Pedalboard plugin): catalogue order.
int registryCount();
const PedalInfo* registryInfo(int index);

inline float clampParam(const ParamInfo& p, float v) {
    if (!(v == v)) return p.def;   // NaN
    return v < p.min ? p.min : v > p.max ? p.max : v;
}

} // namespace mfx
