#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>
#include "UI/Widgets.h"

class ShiftrProcessor;

namespace shiftr
{

class ShapeEditor : public juce::Component, private juce::Timer
{
public:
    explicit ShapeEditor (ShiftrProcessor&);
    ~ShapeEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    ShiftrProcessor& proc;
    juce::ComboBox shapeBox;
    SwatchButton colourBtn;
    int dragNode = -1;
    bool suppressBoxChange = false;

    int lane() const;
    int focusedStep() const;
    std::vector<int> selectedSteps() const;
    juce::Colour curveColour() const;

    juce::Rectangle<float> plot() const;
    juce::Point<float> toScreen (float x, float y) const;
    float xFromScreen (float px) const;
    float yFromScreen (float py) const;
    int   currentShape() const;
    void  rebuildShapeBox();
    void  applyEdit();
    void  unifySelection();
    void  makeUnique();
    void  showColourMenu();
    int   hitNode (juce::Point<float> p) const;
};

} // namespace shiftr
