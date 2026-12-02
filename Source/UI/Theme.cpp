#include "UI/Theme.h"

namespace shiftr::theme
{

static juce::Path platePath (juce::Rectangle<float> r, float cut)
{
    cut = juce::jlimit (0.0f, juce::jmin (r.getWidth(), r.getHeight()) * 0.28f, cut);

    juce::Path p;
    p.startNewSubPath (r.getX() + cut, r.getY());
    p.lineTo (r.getRight() - cut, r.getY());
    p.lineTo (r.getRight(), r.getY() + cut);
    p.lineTo (r.getRight(), r.getBottom() - cut);
    p.lineTo (r.getRight() - cut, r.getBottom());
    p.lineTo (r.getX() + cut, r.getBottom());
    p.lineTo (r.getX(), r.getBottom() - cut);
    p.lineTo (r.getX(), r.getY() + cut);
    p.closeSubPath();
    return p;
}

void drawPlate (juce::Graphics& g, juce::Rectangle<float> bounds,
                juce::Colour fill, juce::Colour outline, float cut)
{
    const auto p = platePath (bounds.reduced (0.5f), cut);
    g.setColour (fill);
    g.fillPath (p);
    g.setColour (outline);
    g.strokePath (p, juce::PathStrokeType (1.0f));
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> bounds,
                const juce::String& title, bool accentEdge)
{
    drawPlate (g, bounds, panel, line, 9.0f);

    if (accentEdge)
    {
        g.setColour (accent.withAlpha (0.85f));
        g.fillRect (bounds.getX() + 12.0f, bounds.getY() + 0.5f,
                    juce::jmin (54.0f, bounds.getWidth() * 0.25f), 2.0f);
    }

    if (title.isNotEmpty())
    {
        g.setColour (textDim);
        g.setFont (titleFont (9.5f));
        g.drawText (title.toUpperCase(),
                    bounds.reduced (14.0f, 0.0f).withHeight (28.0f),
                    juce::Justification::centredLeft, false);
    }
}

void drawHeader (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title,
                 const juce::String& right)
{
    g.setColour (textDim);
    g.setFont (titleFont (9.5f));
    g.drawText (title.toUpperCase(), bounds.reduced (14, 0),
                juce::Justification::centredLeft, false);

    if (right.isNotEmpty())
    {
        g.setColour (textOff);
        g.setFont (font (9.0f));
        g.drawText (right, bounds.reduced (14, 0),
                    juce::Justification::centredRight, false);
    }

    g.setColour (line);
    g.fillRect (bounds.getX() + 14, bounds.getBottom() - 1, bounds.getWidth() - 28, 1);
}

void drawChip (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& label,
               juce::Colour colour, bool filled)
{
    const auto r = bounds.toFloat();
    const auto p = platePath (r, 4.0f);
    if (filled)
    {
        g.setColour (colour);
        g.fillPath (p);
    }
    else
    {
        g.setColour (colour.withAlpha (0.08f));
        g.fillPath (p);
        g.setColour (colour.withAlpha (0.55f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    g.setColour (filled ? ink : colour);
    g.setFont (titleFont (8.5f));
    g.drawText (label, bounds, juce::Justification::centred, false);
}

//==============================================================================
ShiftrLnf::ShiftrLnf()
    : LookAndFeel_V4 (getDarkColourScheme())
{
    refreshColours();
}

void ShiftrLnf::refreshColours()
{
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::DocumentWindow::textColourId, text);

    setColour (juce::PopupMenu::backgroundColourId, panelAlt);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::headerTextColourId, textDim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.18f));
    setColour (juce::PopupMenu::highlightedTextColourId, accentSoft);

    setColour (juce::ComboBox::backgroundColourId, inset);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::ComboBox::focusedOutlineColourId, accent);

    setColour (juce::TextButton::buttonColourId, panelAlt);
    setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.20f));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, accentSoft);

    setColour (juce::Slider::thumbColourId, accent);
    setColour (juce::Slider::trackColourId, accentDim);
    setColour (juce::Slider::backgroundColourId, inset);
    setColour (juce::Slider::rotarySliderFillColourId, accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, line);

    setColour (juce::Label::textColourId, text);
    setColour (juce::TextEditor::backgroundColourId, inset);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, line);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.25f));

    setColour (juce::ListBox::backgroundColourId, inset);
    setColour (juce::ListBox::outlineColourId, line);
    setColour (juce::ListBox::textColourId, text);

    setColour (juce::ScrollBar::thumbColourId, lineStrong);
    setColour (juce::ScrollBar::trackColourId, inset);
}

void ShiftrLnf::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                      const juce::Colour& background,
                                      bool highlighted, bool down)
{
    if (background.isTransparent())
        return;

    auto b = button.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = background;

    if (down)
        fill = fill.brighter (0.12f);
    else if (highlighted)
        fill = fill.brighter (0.06f);

    drawPlate (g, b, fill, line, 5.0f);

    if (button.getToggleState())
    {
        g.setColour (accent);
        g.fillRect (b.getX() + 4.0f, b.getBottom() - 2.5f, b.getWidth() - 8.0f, 2.0f);
    }
}

void ShiftrLnf::drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                              int buttonX, int buttonY, int buttonW, int buttonH,
                              juce::ComboBox& box)
{
    juce::ignoreUnused (isButtonDown, buttonX, buttonY, buttonW, buttonH);

    auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    drawPlate (g, b, inset, box.hasKeyboardFocus (true) ? accent.withAlpha (0.7f) : line, 4.0f);

    // accent notch on the left edge
    g.setColour (accent.withAlpha (0.85f));
    g.fillRect (b.getX() + 3.0f, b.getY() + 4.0f, 2.0f, b.getHeight() - 8.0f);

    juce::Path arrow;
    const float ax = b.getRight() - 14.0f;
    const float ay = b.getCentreY() - 1.0f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.5f);
    g.setColour (accent);
    g.fillPath (arrow);
}

void ShiftrLnf::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                  float sliderPos, float minSliderPos, float maxSliderPos,
                                  juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos,
                                          minSliderPos, maxSliderPos, style, slider);
        return;
    }

    juce::ignoreUnused (minSliderPos, maxSliderPos);

    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    auto track = b.withSizeKeepingCentre (b.getWidth(), 4.0f);

    g.setColour (inset);
    g.fillRect (track);
    g.setColour (line);
    g.drawRect (track, 1.0f);

    const float t = juce::jlimit (0.0f, 1.0f, (sliderPos - (float) x) / juce::jmax (1.0f, (float) width));
    g.setColour (slider.isEnabled() ? accentDim : lineStrong);
    g.fillRect (track.withWidth (track.getWidth() * t));

    auto thumb = juce::Rectangle<float> (3.0f, 13.0f)
                     .withCentre ({ juce::jlimit (b.getX() + 1.5f, b.getRight() - 1.5f, sliderPos),
                                    b.getCentreY() });
    g.setColour (slider.isEnabled() ? accent : lineStrong);
    g.fillRect (thumb);
}

} // namespace shiftr::theme
