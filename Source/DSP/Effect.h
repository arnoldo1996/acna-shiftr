#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <memory>
#include "Core/Params.h"

namespace shiftr
{

//==============================================================================
/** Everything an effect needs for one sub-block. */
struct LayerSnapshot
{
    int   type = 0;
    bool  enabled = false;
    float mix = 100.0f;
    float gainDb = 0.0f;
    float pan = 0.0f;
    float width = 100.0f;
    bool  phaseInvert = false;

    double bpm = 120.0;
    float  note = 60.0f;

    std::array<float, kParamsPerModule> base {};
    std::array<float, kParamsPerModule> mod {};

    std::array<int, kModSlots>   src {};
    std::array<int, kModSlots>   dst {};
    std::array<float, kModSlots> depth {};
    std::array<bool, kModSlots>  slotOn {};
};

//==============================================================================
class Effect
{
public:
    virtual ~Effect() = default;
    virtual void prepare (double sampleRate, int maxBlock) = 0;
    virtual void reset() = 0;
    virtual void process (float* left, float* right, int numSamples, const LayerSnapshot& s) = 0;
};

Effect* createEffect (ModuleType type);

} // namespace shiftr
