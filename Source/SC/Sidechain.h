#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include "Core/Params.h"
#include "DSP/Dsp.h"

namespace shiftr
{

struct SidechainParams
{
    bool  external = true;
    float inputGain = 0.0f;
    float hpFreq = 20.0f;
    int   hpSlope = 1;
    int   band = 0;
    bool  lowOn = false, midOn = false, highOn = false;
    float lowGain = 0.0f, midGain = 0.0f, highGain = 0.0f;
    int   trigger = 0;
    float sensitivity = 0.0f;
    float threshold = -30.0f;
    float attack = 1.0f;
    float release = 120.0f;
    float hysteresis = 3.0f;
    float refractory = 40.0f;
};

//==============================================================================
/** Analysis-only sidechain: HP filter, 3-band split, envelope followers,
    trigger detection. Never touches the main audio path.

    `envOut` is [4][numSamples] with bands {broad, low, mid, high}.
*/
class Sidechain
{
public:
    void prepare (double sampleRate);
    void reset();

    /** Returns the sample index of the first trigger in the block, or -1. */
    int process (const float* left, const float* right, int numSamples,
                 const SidechainParams& p, float* envOut);

    float lastEnv (int band) const noexcept { return env[(size_t) juce::jlimit (0, 3, band)]; }

private:
    double sr = 48000.0;
    SVF hp, split200, split3000;
    std::array<float, 4> env {};
    std::array<double, 4> relCoef {};
    float attackCoef = 0.5f;
    bool  armed = true;
    int   refractoryCounter = 0;
    float fastEnv = 0.0f, slowEnv = 0.0f;
};

} // namespace shiftr
