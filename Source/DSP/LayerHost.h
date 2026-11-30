#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <memory>
#include "Core/Params.h"
#include "DSP/Effect.h"

namespace shiftr
{

class LayerHost
{
public:
    LayerHost();
    ~LayerHost();

    void prepare (double sampleRate, int maxBlock);
    void reset();

    /** Renders the 8-layer chain in place. `laneOut` is [kNumLanes][stride].
        Snapshots are mutated (their `mod` arrays are filled per sub-block).
    */
    void process (juce::AudioBuffer<float>& buffer, int numSamples,
                  LayerSnapshot* snapshots, const float* laneOut, int laneStride);

private:
    struct Slot
    {
        std::array<std::unique_ptr<Effect>, kNumModuleTypes + 1> effects; // index by (int) type
        std::array<float, kMaxBlock> wetL {}, wetR {};
        float mixSmooth = 1.0f;
    };

    std::array<Slot, kNumLayers> layers;
    double sr = 48000.0;
};

} // namespace shiftr
