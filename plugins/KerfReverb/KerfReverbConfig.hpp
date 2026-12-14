// Kerf Reverb: the engine's Reverb pedal (kerf.reverb) as its own plugin.
#pragma once
#include "../../engine/pedals/KerfPedals.hpp"
#include "../common/SinglePedalDefaults.hpp"
#define SP_CLASS   mfx::KerfReverb
#define SP_INFO    mfx::kReverbInfo
#define SP_LABEL   "KerfReverb"
#define SP_VERSION d_version(0, 1, 0)
// a fresh insert is heard (the engine's Mix 0 leaves the sound untouched)
static const SpDefault kSpDefaults[] = { { "mix", 50 } };
