#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <memory>

#include "Core/Params.h"
#include "Core/PresetManager.h"
#include "Mod/Shape.h"
#include "Mod/Sequencer.h"
#include "DSP/LayerHost.h"
#include "SC/Sidechain.h"

//==============================================================================
class ShiftrProcessor : public juce::AudioProcessor
{
public:
    ShiftrProcessor();
    ~ShiftrProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ACNA SHIFTR"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;
    shiftr::ParamHandles   ph;
    shiftr::Shared         shared;
    shiftr::ShapeBank      bank;
    shiftr::Sequencer      sequencer;
    shiftr::LayerHost      layers;
    shiftr::Sidechain      sidechain;
    shiftr::PresetManager  presets;

    std::atomic<bool>  playing { false };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<double> hostPpq { 0.0 };
    std::atomic<float>  velocity { 0.8f };
    std::atomic<float>  lastNote { 60.0f };
    std::atomic<float>  modWheel { 0.0f };
    std::atomic<float>  inPeakL { 0.0f }, inPeakR { 0.0f };

    void retriggerLane (int lane);
    void retriggerAll();

    shiftr::ShapeBank& getBank() noexcept { return bank; }
    shiftr::Shared&    getShared() noexcept { return shared; }

    // Factory patches (index 0 = init).
    int  getNumFactoryPatches() const;
    juce::String getFactoryPatchName (int index) const;
    juce::String getFactoryPatchCategory (int index) const;
    void loadFactoryPatch (int index);
    int  getCurrentPatch() const noexcept { return currentPatch; }
    void setCurrentPatch (int i) { currentPatch = i; }

    void saveStateToTree (juce::ValueTree& root);
    void loadStateFromTree (const juce::ValueTree& root);

private:
    juce::AudioBuffer<float> dryBuf, modBuf, scEnvBuf;
    shiftr::LaneSnapshot laneSnaps[shiftr::kNumLanes];
    shiftr::LayerSnapshot layerSnaps[shiftr::kNumLayers];
    shiftr::SidechainParams scParams;

    double sr = 48000.0;
    double freePhase = 0.0;
    double lastPpq = -1.0;
    bool   wasPlaying = false;
    bool   ppqValid = false;
    int    currentPatch = 0;

    void applyInitPatch();
    void buildSnapshots (double bpm, float note);
    void updateSidechain (const float* l, const float* r, int n);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShiftrProcessor)
};
