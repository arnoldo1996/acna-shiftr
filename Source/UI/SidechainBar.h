#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UI/Widgets.h"

class ShiftrProcessor;

namespace shiftr
{

class SidechainBar : public juce::Component, private juce::Timer
{
public:
    explicit SidechainBar (ShiftrProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    ShiftrProcessor& proc;
    juce::ComboBox sourceBox, triggerBox;
    ParamToggle listenBtn;
    Knob hpKnob, thrKnob, sensKnob;
    LevelMeter meter;
    float meterValue = 0.0f;
};

} // namespace shiftr
