#pragma once

#include <array>
#include "Core/Params.h"
#include "Mod/Shape.h"

namespace shiftr
{

struct LaneSnapshot
{
    bool  enabled = false;
    int   steps = 16;
    int   grid = 4;
    int   direction = 0;
    int   retrigger = 0;
    int   polarity = 0;
    float rate = 1.0f;
    float swing = 0.0f;
    float smooth = 5.0f;
    float phase = 0.0f;
    float level = 100.0f;

    std::array<int, kMaxSteps>   stepShape {};
    std::array<float, kMaxSteps> stepLevel {};
    std::array<int, kMaxSteps>   stepFlags {};
    std::array<int, kMaxSteps>   stepRatchet {};
    std::array<float, kMaxSteps> stepProb {};
};

//==============================================================================
/** Sample-accurate step sequencer with per-step shapes, ratchets, probability,
    swing and polyrhythmic rate. One instance drives all eight lanes.
*/
class Sequencer
{
public:
    void prepare (double sampleRate) { sr = sampleRate; resetAll(); }
    void resetAll();

    /** Restart a lane at step 0 from the given musical position. */
    void retrigger (int lane, double ppq);

    void render (const LaneSnapshot* lanes,
                 double hostPpq, double freePpq, double bpm,
                 const ShapeBank& bank,
                 float* out, int numSamples, int stride);

    int   stepOf (int lane) const noexcept { return lastStep[(size_t) lane]; }
    int   stepCount (int lane) const noexcept { return lastCount[(size_t) lane]; }
    float phaseOf (int lane) const noexcept { return lastPhase[(size_t) lane]; }

    static double gridPPQ (int gridIndex) noexcept;

private:
    struct State
    {
        double  offset = 0.0;
        long long lastIndex = LLONG_MIN;
        int     lastStep = 0;
        int     lastCount = 0;
        float   held = 0.0f;
        float   smoothed = 0.0f;
        bool    fired = true;
        juce::uint32 rng = 1u;
        bool    initialised = false;
    };

    std::array<State, kNumLanes> st {};
    std::array<int, kNumLanes> lastStep {};
    std::array<int, kNumLanes> lastCount {};
    std::array<float, kNumLanes> lastPhase {};
    double sr = 48000.0;
};

} // namespace shiftr
