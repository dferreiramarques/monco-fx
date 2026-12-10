// Shared parameter definitions (DSP + UI)
#pragma once

namespace vc {

enum Param {
    kGain = 0, kMicZ, kPad, kHfGain, kMidFreq, kMidGain, kLowFreq, kLowGain,
    kHpf, kEqIn, kPhase, kFader, kOutput, kPower, kParamCount
};

// Gain switch positions: LINE -20..+10 (step 5), MIC 20..80 (step 5)
static constexpr int kGainSteps = 20;
static constexpr int kGainDefault = 4;   // LINE 0
inline bool  gainIsMic(int i) { return i >= 7; }
inline float gainDb(int i)    { return i < 7 ? -20.f + 5.f*i : 20.f + 5.f*(i-7); }

static constexpr int kMidSteps = 6;
static const float kMidHz[kMidSteps] = { 360, 700, 1600, 3200, 4800, 7200 };
static const char* const kMidLabels[kMidSteps] = { ".36", ".7", "1.6", "3.2", "4.8", "7.2" };

static constexpr int kLowSteps = 5;      // 0 = off
static const float kLowHz[kLowSteps] = { 0, 35, 60, 110, 220 };
static const char* const kLowLabels[kLowSteps] = { "OFF", "35", "60", "110", "220" };

static constexpr int kHpfSteps = 5;      // 0 = off
static const float kHpfHz[kHpfSteps] = { 0, 50, 80, 160, 300 };
static const char* const kHpfLabels[kHpfSteps] = { "OFF", "50", "80", "160", "300" };

static constexpr float kFaderMin = -60.f;  // treated as -inf

} // namespace vc
