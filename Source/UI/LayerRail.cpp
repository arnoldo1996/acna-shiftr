#include "UI/LayerRail.h"
#include "UI/Theme.h"
#include "Plugin/PluginProcessor.h"

namespace shiftr
{

LayerRail::LayerRail (ShiftrProcessor& p) : proc (p) { startTimerHz (20); }

juce::Rectangle<int> LayerRail::rowBounds (int index) const
{
    auto b = getLocalBounds().reduced (10, 0).withTrimmedTop (24).withTrimmedBottom (8);
    const int gap = 6;
    const int w = (b.getWidth() - gap * (kNumLayers - 1)) / kNumLayers;
    return { b.getX() + index * (w + gap), b.getY(), w, b.getHeight() };
}

int LayerRail::rowAt (juce::Point<int> p) const
{
    for (int i = 0; i < kNumLayers; ++i)
        if (rowBounds (i).contains (p))
            return i;
    return -1;
}

static juce::Colour colourForType (int t)
{
    switch (t)
    {
        case 1:  return theme::accent;
        case 2:  return juce::Colour (0xff4fe0c0);
        case 3:  return juce::Colour (0xffff7aa8);
        case 4:  return juce::Colour (0xffb48cff);
        case 5:  return juce::Colour (0xff5ce38a);
        case 6:  return juce::Colour (0xff8fc7ff);
        case 7:  return juce::Colour (0xffc7f24e);
        case 8:  return juce::Colour (0xff71b7ff);
        case 9:  return juce::Colour (0xff7bdc9a);
        case 10: return juce::Colour (0xffff8fc0);
        case 11: return juce::Colour (0xffd9d27a);
        case 12: return juce::Colour (0xff67d6c2);
        default: return theme::lineStrong;
    }
}

void LayerRail::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    theme::drawPanel (g, b, {});

    g.setColour (theme::textDim);
    g.setFont (theme::titleFont (9.5f));
    g.drawText ("LANE DECK", getLocalBounds().reduced (12, 0).withHeight (22),
                juce::Justification::centredLeft, false);

    g.setColour (theme::textOff);
    g.setFont (theme::font (8.0f));
    g.drawText ("8 SERIAL LAYERS  ·  CLICK TO EDIT  ·  DIAMOND TOGGLES BYPASS",
                getLocalBounds().reduced (12, 0).withHeight (22),
                juce::Justification::centredRight, false);

    const int sel = proc.shared.selectedLayer.load();

    for (int i = 0; i < kNumLayers; ++i)
    {
        auto row = rowBounds (i).toFloat();
        const int type = (int) *proc.ph.layers[(size_t) i].type;
        const bool on = *proc.ph.layers[(size_t) i].enabled > 0.5f;
        const bool selected = i == sel;

        theme::drawPlate (g, row,
                          selected ? theme::accent : theme::panelAlt,
                          selected ? theme::accentSoft : theme::line, 6.0f);

        const auto textCol = selected ? theme::ink : (on ? theme::text : theme::textOff);
        const auto dimCol  = selected ? theme::ink.withAlpha (0.62f) : theme::textOff;

        // index
        g.setColour (dimCol);
        g.setFont (theme::mono (8.5f));
        g.drawText (juce::String (i + 1).paddedLeft ('0', 2),
                    row.withTrimmedLeft (9.0f).withWidth (24.0f).toNearestInt(),
                    juce::Justification::centredLeft, false);

        // name
        g.setColour (textCol);
        g.setFont (theme::titleFont (11.0f));
        g.drawText (type == 0 ? "Empty" : moduleName ((ModuleType) type),
                    row.withTrimmedLeft (9.0f).withTrimmedRight (26.0f)
                       .withTrimmedTop (16.0f).withHeight (18.0f).toNearestInt(),
                    juce::Justification::centredLeft, true);

        // slot / state line
        g.setColour (dimCol);
        g.setFont (theme::font (7.5f));
        g.drawText (type == 0 ? "UNASSIGNED SLOT" : "SERIAL INSERT",
                    row.withTrimmedLeft (9.0f).withTrimmedRight (26.0f)
                       .withTrimmedTop (33.0f).withHeight (12.0f).toNearestInt(),
                    juce::Justification::centredLeft, false);

        // type colour strip along the bottom
        g.setColour (selected ? theme::ink.withAlpha (0.7f)
                              : colourForType (type).withAlpha (on ? 0.9f : 0.28f));
        g.fillRect (row.getX() + 8.0f, row.getBottom() - 4.0f, row.getWidth() - 16.0f, 2.0f);

        // bypass diamond
        auto c = juce::Point<float> (row.getRight() - 13.0f, row.getY() + 13.0f);
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi * 0.25f, c.x, c.y));
        if (on)
        {
            g.setColour (selected ? theme::ink : theme::ok);
            g.fillRect (c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f);
        }
        else
        {
            g.setColour (selected ? theme::ink.withAlpha (0.6f) : theme::textOff);
            g.drawRect (c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f, 1.2f);
        }
    }
}

void LayerRail::mouseDown (const juce::MouseEvent& e)
{
    pressedRow = rowAt (e.getPosition());
    if (pressedRow >= 0)
    {
        proc.shared.selectedLayer.store (pressedRow);
        proc.shared.selectedLane.store (pressedRow);
        proc.shared.selectedStep.store (0);
        proc.shared.stepSelection.store (1u);
        repaint();
    }
}

void LayerRail::mouseUp (const juce::MouseEvent& e)
{
    const int r = rowAt (e.getPosition());
    if (r >= 0 && r == pressedRow)
    {
        auto row = rowBounds (r);
        if (e.getPosition().x > row.getRight() - 28)
        {
            if (auto* p = proc.apvts.getParameter (layerId (r + 1, "enabled")))
                p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        }
    }
    pressedRow = -1;
    repaint();
}

} // namespace shiftr
