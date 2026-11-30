#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class ShiftrProcessor;

namespace shiftr
{

class LayerRail : public juce::Component, private juce::Timer
{
public:
    explicit LayerRail (ShiftrProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }

    juce::Rectangle<int> rowBounds (int index) const;
    int rowAt (juce::Point<int>) const;

    ShiftrProcessor& proc;
    int pressedRow = -1;
};

} // namespace shiftr
