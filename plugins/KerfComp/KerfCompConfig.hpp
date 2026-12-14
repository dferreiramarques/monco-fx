// Kerf Comp: the engine's Comp pedal (kerf.comp) as its own plugin.
#pragma once
#include "../../engine/pedals/KerfPedals.hpp"
#include "../common/SinglePedalDefaults.hpp"
#define SP_CLASS   mfx::KerfComp
#define SP_INFO    mfx::kCompInfo
#define SP_LABEL   "KerfComp"
#define SP_VERSION d_version(0, 1, 0)
// a fresh insert is heard (the engine's Mix 0 leaves the sound untouched)
static const SpDefault kSpDefaults[] = { { "ratio", 4 }, { "mix", 100 } };
