// Kappa Hybrid 60 – shared parameter definitions (DSP + UI)
#pragma once
namespace kappa {
enum Param {
    kHiZ = 0, kOD, kODGain, kGain, kLow, kLoMid, kHiMid, kHigh,
    kFilter, kVolume, kCab, kPower, kMeter, kParamCount
};
enum Filter { kHighCut = 0, kFilterOff = 1, kLowCut = 2 };
// EQ centre frequencies (Hz)
static constexpr float kLowHz = 100, kLoMidHz = 400, kHiMidHz = 1500, kHighHz = 4000;
static constexpr float kEqRange = 12;            // +-dB
static constexpr float kLowCutHz = 150, kHighCutHz = 3500;
}
