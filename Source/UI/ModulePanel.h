#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>
#include "UI/Widgets.h"

class ShiftrProcessor;

namespace shiftr
{

//==============================================================================
class ModSlotRow : public juce::Component
{
public:
    ModSlotRow (ShiftrProcessor&, int layerIndex, int slotIndex);
    void paint (juce::Graphics&) override;
    void resized() override;

    void refreshFromState();

private:
    ShiftrProcessor& proc;
    int layer, slot;
    juce::ComboBox srcBox, destBox;
    juce::Slider depth;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> depthAtt;
    ToggleDot onBtn;
};

//==============================================================================
class ModulePanel : public juce::Component, private juce::Timer
{
public:
    explicit ModulePanel (ShiftrProcessor&);
    ~ModulePanel() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void setLayer (int index);

private:
    void timerCallback() override;
    void rebuild();
    void layoutControls();
    float modFor (int destination) const;

    ShiftrProcessor& proc;
    int layer = 0;
    int builtType = -99;

    juce::ComboBox typeBox;

    struct KnobRec { Knob* knob; int dest; bool primary; };
    std::vector<KnobRec> knobRecs;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::unique_ptr<ModSlotRow>> slotRows;

    int paramsHeaderY = 0;
    int modHeaderY = 0;
};

} // namespace shiftr
