// Kerf Drive: the engine's Drive pedal (kerf.drive) as its own plugin.
#pragma once
#include "../../engine/pedals/KerfPedals.hpp"
#include "../common/SinglePedalDefaults.hpp"
#define SP_CLASS   mfx::KerfDrive
#define SP_INFO    mfx::kDriveInfo
#define SP_LABEL   "KerfDrive"
#define SP_VERSION d_version(0, 1, 0)
// a fresh insert is heard (the engine's Mix 0 leaves the sound untouched)
static const SpDefault kSpDefaults[] = { { "drive", 50 }, { "mix", 100 } };
