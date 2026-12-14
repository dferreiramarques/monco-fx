// The single-pedal plugins start from their own defaults where the engine's would be silent
// (Kerf's pedals start with Mix at 0, which leaves the sound untouched).
#pragma once
#include "../../engine/Pedal.hpp"
#include <cstring>

struct SpDefault { const char* id; float value; };

// the plugin's config header lists them in kSpDefaults
template <size_t N>
inline float spDefault(const SpDefault (&defaults)[N], const mfx::PedalInfo& info, int i) {
    for (const SpDefault& d : defaults)
        if (std::strcmp(d.id, info.params[i].id) == 0) return d.value;
    return info.params[i].def;
}
