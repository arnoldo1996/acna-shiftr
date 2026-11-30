#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "UI/Theme.h"

namespace shiftr
{

//==============================================================================
class Knob : public juce::Slider
{
public:
    Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
          juce::String labelText, float diameter = 44.0f);

    void paint (juce::Graphics&) override;

    /** Wide parameter strip (label + value above a horizontal bar) instead of a dial. */
    void setBarMode (bool shouldUseBar);

    /** Returns the current modulation amount (-1..1) for the accent overlay. */
    std::function<float()> modProvider;

    juce::String label;
    bool compact = false;   // dial only, no label/value text

private:
    juce::AudioProcessorValueTreeState& state;
    juce::String id;
    bool barMode = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Knob)
};

//==============================================================================
class ParamChoice : public juce::ComboBox
{
public:
    ParamChoice (juce::AudioProcessorValueTreeState&, const juce::String& paramId);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attach;
};

//==============================================================================
class ParamToggle : public juce::Button
{
public:
    ParamToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId,
                 juce::String labelText);

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attach;
    juce::String label;
};

//==============================================================================
class ToggleDot : public juce::Button
{
public:
    ToggleDot() : juce::Button ("toggle") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

//==============================================================================
class SwatchButton : public juce::Button
{
public:
    SwatchButton() : juce::Button ("swatch") {}
    void setSwatchColour (juce::Colour c) { colour = c; repaint(); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::Colour colour = theme::accent;
};

//==============================================================================
class LevelMeter : public juce::Component
{
public:
    void setLevel (float newLevel) { level = juce::jmax (newLevel, level * 0.82f); }
    void paint (juce::Graphics&) override;
    void setHorizontal (bool h) { horizontal = h; }

private:
    float level = 0.0f;
    bool  horizontal = true;
};

//==============================================================================
class Section : public juce::Component
{
public:
    explicit Section (juce::String titleText) : title (std::move (titleText)) {}
    void paint (juce::Graphics&) override;
    juce::Rectangle<int> contentArea() const;

private:
    juce::String title;
};

} // namespace shiftr
