#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UI/Widgets.h"

class ShiftrProcessor;

namespace shiftr
{

class TopBar : public juce::Component, private juce::Timer
{
public:
    explicit TopBar (ShiftrProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void()> onOpenBrowser;

private:
    void timerCallback() override;
    void stepPatch (int delta);

    ShiftrProcessor& proc;
    Knob mixKnob;
    LevelMeter meterL, meterR;
    juce::TextButton prev { "<" }, next { ">" };
    juce::TextButton presetBtn;
    juce::String shownName;
};

} // namespace shiftr
