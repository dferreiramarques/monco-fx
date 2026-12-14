// monco-fx engine: pedal registry, JSON catalogue and the C API.
#define _USE_MATH_DEFINES
#include <cmath>
#include "monco_fx.h"
#include "pedals/KerfPedals.hpp"
#include "pedals/MoncoPedals.hpp"
#include <cstdio>
#include <cstring>
#include <string>

#define MFX_ENGINE_VERSION "0.3.0"

using namespace mfx;

namespace {

typedef Pedal* (*Factory)();
template <class T> Pedal* make() { return new T(); }

struct Entry { const PedalInfo* info; Factory create; };

// Catalogue order = order in the host's "add pedal" menu.
const Entry kRegistry[] = {
    { &kCompInfo,         make<KerfComp> },
    { &kBitsInfo,         make<KerfBits> },
    { &kDriveInfo,        make<KerfDrive> },
    { &kReverbInfo,       make<KerfReverb> },
    { &kGreenRingerInfo,  make<GreenRingerPedal> },
    { &kValveChannelInfo, make<ValveChannelPedal> },
    { &kKappaInfo,        make<KappaPedal> },
};
const int kRegistryCount = sizeof(kRegistry) / sizeof(kRegistry[0]);

void jsonStr(std::string& o, const char* s) {
    o += '"';
    for (; s && *s; ++s) {
        const char c = *s;
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if ((unsigned char)c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += c;
    }
    o += '"';
}
void jsonNum(std::string& o, double v) { char b[32]; std::snprintf(b, sizeof b, "%.6g", v); o += b; }

std::string buildCatalog() {
    static const char* const kinds[] = { "knob", "enum", "toggle" };
    std::string o = "{\"engine\":\"" MFX_ENGINE_VERSION "\",\"api\":";
    jsonNum(o, MFX_API_VERSION);
    o += ",\"pedals\":[";
    for (int e = 0; e < kRegistryCount; ++e) {
        const PedalInfo& p = *kRegistry[e].info;
        if (e) o += ',';
        o += "{\"id\":"; jsonStr(o, p.id);
        o += ",\"name\":"; jsonStr(o, p.name);
        o += ",\"fullName\":"; jsonStr(o, p.fullName);
        o += ",\"group\":"; jsonStr(o, p.group);
        o += ",\"color\":"; jsonStr(o, p.color);
        o += ",\"description\":"; jsonStr(o, p.description);
        o += ",\"offline\":"; o += p.offline ? "true" : "false";
        o += ",\"params\":[";
        for (int i = 0; i < p.paramCount; ++i) {
            const ParamInfo& q = p.params[i];
            if (i) o += ',';
            o += "{\"id\":"; jsonStr(o, q.id);
            o += ",\"name\":"; jsonStr(o, q.name);
            o += ",\"min\":"; jsonNum(o, q.min);
            o += ",\"max\":"; jsonNum(o, q.max);
            o += ",\"default\":"; jsonNum(o, q.def);
            o += ",\"step\":"; jsonNum(o, q.step);
            o += ",\"unit\":"; jsonStr(o, q.unit);
            o += ",\"kind\":"; jsonStr(o, kinds[q.kind]);
            if (q.labels) {
                o += ",\"labels\":[";
                const int n = (int)std::lround(q.max - q.min) + 1;
                for (int l = 0; l < n; ++l) { if (l) o += ','; jsonStr(o, q.labels[l]); }
                o += ']';
            }
            o += ",\"hidden\":"; o += q.hidden ? "true" : "false";
            o += '}';
        }
        o += "]}";
    }
    o += "]}";
    return o;
}

} // namespace

int mfx::registryCount() { return kRegistryCount; }
const PedalInfo* mfx::registryInfo(int index) { return index >= 0 && index < kRegistryCount ? kRegistry[index].info : nullptr; }

struct mfx_pedal {
    Pedal* dsp;
    float values[64];
};

extern "C" {

const char* mfx_version(void) { return MFX_ENGINE_VERSION; }
int mfx_api_version(void) { return MFX_API_VERSION; }

const char* mfx_catalog_json(void) {
    static const std::string catalog = buildCatalog();
    return catalog.c_str();
}

mfx_pedal* mfx_create(const char* id, double sampleRate) {
    if (!id) return nullptr;
    for (int e = 0; e < kRegistryCount; ++e) {
        if (std::strcmp(kRegistry[e].info->id, id) != 0) continue;
        mfx_pedal* p = new mfx_pedal();
        p->dsp = kRegistry[e].create();
        const PedalInfo& info = p->dsp->info();
        p->dsp->setSampleRate(sampleRate > 0 ? sampleRate : 48000);
        for (int i = 0; i < info.paramCount && i < 64; ++i) { p->values[i] = info.params[i].def; p->dsp->setParam(i, p->values[i]); }
        p->dsp->reset();
        return p;
    }
    return nullptr;
}

void mfx_destroy(mfx_pedal* p) { if (p) { delete p->dsp; delete p; } }

int mfx_param_count(const mfx_pedal* p) { return p ? p->dsp->info().paramCount : 0; }

void mfx_set_param(mfx_pedal* p, int index, float value) {
    if (!p || index < 0 || index >= p->dsp->info().paramCount || index >= 64) return;
    value = clampParam(p->dsp->info().params[index], value);
    p->values[index] = value;
    p->dsp->setParam(index, value);
}

float mfx_get_param(const mfx_pedal* p, int index) {
    if (!p || index < 0 || index >= p->dsp->info().paramCount || index >= 64) return 0;
    return p->values[index];
}

void mfx_set_sample_rate(mfx_pedal* p, double sampleRate) {
    if (!p || !(sampleRate > 0)) return;
    p->dsp->setSampleRate(sampleRate);
    for (int i = 0; i < p->dsp->info().paramCount && i < 64; ++i) p->dsp->setParam(i, p->values[i]);
}

void mfx_reset(mfx_pedal* p) { if (p) p->dsp->reset(); }

void mfx_process(mfx_pedal* p, float* buf, int frames) {
    if (!p || !buf || frames <= 0) return;
    p->dsp->process(buf, frames);
}

int mfx_tail_samples(const mfx_pedal* p) { return p ? p->dsp->tailSamples() : 0; }

void mfx_set_streaming(mfx_pedal* p, int on) { if (p) { p->dsp->setStreaming(on != 0); p->dsp->reset(); } }

} // extern "C"
