#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace shiftr::theme
{

// ---------------------------------------------------------------------------
// ACNA SHIFTR 0.4 "Motion Console" palette
// Deep pine ink, acid lime primary, aqua secondary. Deliberately distinct from
// the graphite/amber look the product shipped with.
// ---------------------------------------------------------------------------
inline const juce::Colour bg          { 0xff07110f };
inline const juce::Colour panel       { 0xff0d1a17 };
inline const juce::Colour panelAlt    { 0xff142622 };
inline const juce::Colour inset       { 0xff040b09 };
inline const juce::Colour line        { 0xff213a34 };
inline const juce::Colour lineStrong  { 0xff36584d };
inline const juce::Colour text        { 0xffe9f5ee };
inline const juce::Colour textDim     { 0xff91aaa0 };
inline const juce::Colour textOff     { 0xff50665d };
inline const juce::Colour ink         { 0xff06110c };

// Mutable accent: the user can switch palettes at runtime.
inline juce::Colour accent     { 0xffc7f24e };
inline juce::Colour accentDim  { 0xff78972d };
inline juce::Colour accentSoft { 0xffe4ff9d };
inline const juce::Colour mod  { 0xff4fe0c0 };   // modulation / playhead secondary

inline const juce::Colour ok          { 0xff5ce38a };
inline const juce::Colour warn        { 0xfff2c14e };
inline const juce::Colour danger      { 0xffff5c6c };

struct AccentChoice { const char* name; juce::uint32 rgb; };

inline const AccentChoice kAccents[] = {
    { "Lime",   0xffc7f24e },
    { "Aqua",   0xff4fe0c0 },
    { "Mint",   0xff5ce38a },
    { "Violet", 0xffb48cff },
    { "Ice",    0xff8fc7ff },
    { "Rose",   0xffff7aa8 },
};

constexpr int kNumAccents = (int) (sizeof (kAccents) / sizeof (kAccents[0]));

inline juce::Colour accentColour (int index)
{
    return juce::Colour (kAccents[(size_t) juce::jlimit (0, kNumAccents - 1, index)].rgb);
}

inline void setAccent (int index)
{
    accent = accentColour (index);
    accentDim = accent.darker (0.42f);
    accentSoft = accent.brighter (0.40f);
}

/** Lane colour: 0 means "follow the accent". */
inline juce::Colour laneColour (juce::uint32 argb)
{
    return argb == 0 ? accent : juce::Colour (argb);
}

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Bahnschrift", size,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font titleFont (float size)
{
    auto f = font (size, true);
    f.setExtraKerningFactor (0.11f);
    return f;
}

inline juce::Font mono (float size)
{
    return juce::Font (juce::FontOptions ("Consolas", size, juce::Font::plain));
}

/** A chamfered console plate (corners cut at 45 degrees). */
void drawPlate (juce::Graphics&, juce::Rectangle<float> bounds,
                juce::Colour fill, juce::Colour outline, float cut = 9.0f);

void drawPanel (juce::Graphics&, juce::Rectangle<float> bounds,
                const juce::String& title = {}, bool accentEdge = false);

void drawHeader (juce::Graphics&, juce::Rectangle<int> bounds, const juce::String& title,
                 const juce::String& right = {});

/** Small bordered status chip used in the curve header. */
void drawChip (juce::Graphics&, juce::Rectangle<int> bounds, const juce::String& label,
               juce::Colour colour, bool filled = false);

//==============================================================================
class ShiftrLnf : public juce::LookAndFeel_V4
{
public:
    ShiftrLnf();

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& background,
                               bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
};

} // namespace shiftr::theme
