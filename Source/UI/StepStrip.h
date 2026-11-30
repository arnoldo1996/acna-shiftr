#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class ShiftrProcessor;

namespace shiftr
{

class StepStrip : public juce::Component, private juce::Timer
{
public:
    explicit StepStrip (ShiftrProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }

    juce::Rectangle<int> gridArea() const;
    int stepAt (juce::Point<int>) const;

    ShiftrProcessor& proc;
    int shapeClipboard = -1;
};

} // namespace shiftr
