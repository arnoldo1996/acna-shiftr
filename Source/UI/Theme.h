#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "AcnaBrandTheme.h"

namespace shiftr::theme
{

// ---------------------------------------------------------------------------
// ACNA SHIFTR palette. Copper is the parent accent; oxidised teal is the
// product secondary. Background, surface and type follow Brand System V1 and
// switch between Light, Dark and Technical.
// ---------------------------------------------------------------------------
inline juce::Colour bg          { acna::brandtheme::palette().background };
inline juce::Colour panel       { acna::brandtheme::palette().surface };
inline juce::Colour panelAlt    { acna::brandtheme::palette().surfaceAlt };
inline juce::Colour inset       { acna::brandtheme::palette().inset };
inline juce::Colour line        { acna::brandtheme::palette().border };
inline juce::Colour lineStrong  { acna::brandtheme::palette().borderStrong };
inline juce::Colour text        { acna::brandtheme::palette().text };
inline juce::Colour textDim     { acna::brandtheme::palette().textMuted };
inline juce::Colour textOff     { acna::brandtheme::palette().textFaint };
inline juce::Colour ink         { acna::brandtheme::palette().ink };

// Mutable accent: the user can switch palettes at runtime.
inline juce::Colour accent     { acna::brandtheme::palette().accent };
inline juce::Colour accentDim  { acna::brandtheme::palette().accentDim };
inline juce::Colour accentSoft { acna::brandtheme::palette().accentSoft };
inline juce::Colour mod        { acna::brandtheme::palette().secondary };   // modulation / playhead secondary

inline juce::Colour ok     { acna::brandtheme::palette().success };
inline juce::Colour warn   { acna::brandtheme::palette().warning };
inline juce::Colour danger { acna::brandtheme::palette().danger };

inline void refreshBrandPalette()
{
    const auto& p = acna::brandtheme::palette();
    bg = p.background;
    panel = p.surface;
    panelAlt = p.surfaceAlt;
    inset = p.inset;
    line = p.border;
    lineStrong = p.borderStrong;
    text = p.text;
    textDim = p.textMuted;
    textOff = p.textFaint;
    ink = p.ink;
    mod = p.secondary;
    ok = p.success;
    warn = p.warning;
    danger = p.danger;
}

inline struct BrandThemeInit
{
    BrandThemeInit()
    {
        acna::brandtheme::initProduct (acna::brandtheme::Product::Shiftr);
        refreshBrandPalette();
        acna::brandtheme::addListener ([] { refreshBrandPalette(); });
    }
} brandThemeInit;

struct AccentChoice { const char* name; juce::uint32 rgb; };

inline const AccentChoice kAccents[] = {
    { "Copper", 0xffa3501e },
    { "Teal",   0xff2e7d74 },
    { "Lime",   0xffc7f24e },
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

    /** Re-apply the mutable Brand System palette after a theme/accent change. */
    void refreshColours();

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

