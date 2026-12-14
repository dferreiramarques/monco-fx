// Kerf Bits: the engine's Bits pedal (kerf.bits) as its own plugin.
#pragma once
#include "../../engine/pedals/KerfPedals.hpp"
#include "../common/SinglePedalDefaults.hpp"
#define SP_CLASS   mfx::KerfBits
#define SP_INFO    mfx::kBitsInfo
#define SP_LABEL   "KerfBits"
#define SP_VERSION d_version(0, 1, 0)
// a fresh insert is heard (the engine's Mix 0 leaves the sound untouched)
static const SpDefault kSpDefaults[] = { { "bits", 8 }, { "mix", 100 } };
