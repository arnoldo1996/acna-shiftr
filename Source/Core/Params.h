#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace shiftr
{
//==============================================================================
constexpr int kNumLayers       = 8;
constexpr int kNumLanes        = 8;
constexpr int kMaxSteps        = 32;
constexpr int kNumShapes       = 128;
constexpr int kMaxNodes        = 64;
constexpr int kModSlots        = 8;
constexpr int kParamsPerModule = 80;
constexpr int kLutSize         = 1024;
constexpr int kMaxBlock        = 2048;

// lanes 0-7, sidechain 8-11, velocity 12, mod wheel 13, macros 14-17
constexpr int kNumSources      = 18;

//==============================================================================
enum class ModuleType : int
{
    Empty = 0, Volume, Filter, Distortion, Phaser, Flanger,
    Chorus, Delay, Reverb, Resonator, Particle, Pitch, Pan
};

constexpr int kNumModuleTypes = 12;

//==============================================================================
enum ParamType { kFloat = 0, kChoice = 1, kBool = 2, kInt = 3 };

struct ParamDef
{
    const char* suffix;
    const char* name;
    int         type;
    float       min, max, def, centre;
    const char* choices;
    bool        automatable;
};

struct ModuleDef
{
    ModuleType      type;
    const char*     prefix;
    const char*     name;
    const ParamDef* params;
    int             count;
};

const ModuleDef& moduleDef (ModuleType t);
int              moduleOffset (ModuleType t);
const char*      moduleName (ModuleType t);
ModuleType       moduleTypeFromName (const juce::String& name);

//==============================================================================
juce::String laneId (int lane1Based, const juce::String& suffix);
juce::String layerId (int layer1Based, const juce::String& suffix);
juce::String slotId (int layer1Based, int slot1Based);

//==============================================================================
enum GlobalParam
{
    gMix = 0, gOutput, gBypass, gTempoSource, gBpm, gTimeSigNum, gTimeSigDen,
    gQuality, gShapeMode, gSnapX, gSnapY, gMacro1, gMacro2, gMacro3, gMacro4,
    kNumGlobalParams
};

enum SidechainParam
{
    scSource = 0, scListen, scInputGain, scHpFreq, scHpSlope, scBand,
    scLowOn, scLowGain, scMidOn, scMidGain, scHighOn, scHighGain,
    scTrigger, scSensitivity, scThreshold, scAttack, scRelease,
    scHysteresis, scRefractory, kNumSidechainParams
};

enum LaneParam
{
    lsEnabled = 0, lsSteps, lsGrid, lsRate, lsSwing, lsDirection,
    lsRetrigger, lsSmooth, lsPolarity, lsPhase, lsLevel, kNumLaneParams
};

enum LayerCommon
{
    lcType = 0, lcEnabled, lcMix, lcGain, lcPan, lcWidth, lcPhaseInvert,
    kNumLayerCommon
};

//==============================================================================
struct ParamHandles
{
    std::array<std::atomic<float>*, kNumGlobalParams>    g{};
    std::array<std::atomic<float>*, kNumSidechainParams> sc{};
    std::array<std::array<std::atomic<float>*, kNumLaneParams>, kNumLanes> lane{};

    struct Layer
    {
        std::atomic<float>* type = nullptr;
        std::atomic<float>* enabled = nullptr;
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* pan = nullptr;
        std::atomic<float>* width = nullptr;
        std::atomic<float>* phaseInvert = nullptr;
        std::array<std::atomic<float>*, kParamsPerModule> mod{};
        std::array<std::atomic<float>*, kModSlots> slotDepth{};
    };
    std::array<Layer, kNumLayers> layers{};

    void build (juce::AudioProcessorValueTreeState& apvts);
};

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// Structural (non-automated) state shared between message and audio threads.
struct Shared
{
    std::array<std::array<std::atomic<int>,   kMaxSteps>, kNumLanes> stepShape{};
    std::array<std::array<std::atomic<float>, kMaxSteps>, kNumLanes> stepLevel{};
    std::array<std::array<std::atomic<int>,   kMaxSteps>, kNumLanes> stepFlags{};   // bit0 = enabled
    std::array<std::array<std::atomic<int>,   kMaxSteps>, kNumLanes> stepRatchet{};
    std::array<std::array<std::atomic<float>, kMaxSteps>, kNumLanes> stepProb{};

    std::array<std::array<std::atomic<int>, kModSlots>, kNumLayers> slotSource{};
    std::array<std::array<std::atomic<int>, kModSlots>, kNumLayers> slotDest{};
    std::array<std::array<std::atomic<int>, kModSlots>, kNumLayers> slotEnabled{};

    std::array<std::atomic<int>, kNumLanes>  laneShapeDefault{};  // shape used when a step has none
    std::atomic<int>  selectedStep{ 0 };
    std::atomic<int>  selectedLayer{ 0 };
    std::atomic<int>  selectedLane{ 0 };
    std::atomic<float> playheadStep{ -1.0f };
    std::atomic<float> laneValue[kNumLanes] {};
    std::atomic<float> masterPeakL{ 0.0f }, masterPeakR{ 0.0f };

    // ---- editing / appearance ----
    std::atomic<juce::uint32> stepSelection{ 1u };          // bitmask of selected steps
    std::array<std::atomic<juce::uint32>, kNumLanes> laneColour {};  // 0 = follow accent
    std::atomic<int> themeAccent { 0 };

    void reset();
};

} // namespace shiftr
