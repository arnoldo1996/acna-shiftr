#include "UI/TopBar.h"
#include "UI/Theme.h"
#include "Plugin/PluginProcessor.h"

namespace shiftr
{

TopBar::TopBar (ShiftrProcessor& p)
    : proc (p),
      mixKnob (p.apvts, "g_mix", "Master", 36.0f)
{
    mixKnob.compact = true;
    addAndMakeVisible (mixKnob);

    prev.setColour (juce::TextButton::buttonColourId, theme::panelAlt);
    next.setColour (juce::TextButton::buttonColourId, theme::panelAlt);
    prev.onClick = [this] { stepPatch (-1); };
    next.onClick = [this] { stepPatch (1); };
    addAndMakeVisible (prev);
    addAndMakeVisible (next);

    presetBtn.setButtonText ({});
    presetBtn.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    presetBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
    presetBtn.onClick = [this] { if (onOpenBrowser) onOpenBrowser(); };
    presetBtn.setTooltip ("Open the patch library");
    addAndMakeVisible (presetBtn);

    addAndMakeVisible (meterL);
    addAndMakeVisible (meterR);

    shownName = proc.presets.currentName();
    startTimerHz (30);
}

void TopBar::stepPatch (int delta)
{
    proc.presets.step (delta);
    shownName = proc.presets.currentName();
    repaint();
}

void TopBar::resized()
{
    const int W = getWidth();
    const int px = 246;

    prev.setBounds (px, 21, 24, 24);
    presetBtn.setBounds (px + 30, 15, 286, 34);
    next.setBounds (px + 322, 21, 24, 24);

    mixKnob.setBounds (W - 52, 9, 36, 36);

    meterL.setBounds (W - 186, 21, 72, 8);
    meterR.setBounds (W - 186, 33, 72, 8);
}

void TopBar::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (theme::bg);
    g.fillRect (b);
    g.setColour (theme::line);
    g.fillRect (b.getX(), b.getBottom() - 1.0f, b.getWidth(), 1.0f);

    const int W = getWidth();

    // brand block
    g.setColour (theme::accent);
    g.fillRect (16, 14, 4, 36);
    g.setColour (theme::accent);
    g.setFont (theme::titleFont (8.5f));
    g.drawText ("ACNA", 28, 11, 150, 11, juce::Justification::centredLeft, false);
    g.setColour (theme::text);
    g.setFont (theme::titleFont (22.0f));
    g.drawText ("SHIFTR", 28, 20, 190, 26, juce::Justification::centredLeft, false);
    g.setColour (theme::textOff);
    g.setFont (theme::titleFont (7.5f));
    g.drawText ("MOTION CONSOLE", 29, 46, 190, 10, juce::Justification::centredLeft, false);

    // preset block
    const int px = 246;
    g.setColour (theme::textOff);
    g.setFont (theme::titleFont (8.0f));
    g.drawText ("PATCH", px + 2, 8, 100, 10, juce::Justification::centredLeft, false);

    g.setColour (theme::lineStrong);
    g.fillRect (px + 30, 47, 286, 1);

    g.setColour (theme::text);
    g.setFont (theme::titleFont (14.0f));
    g.drawText (shownName, px + 34, 23, 248, 22, juce::Justification::centredLeft, true);

    // chevron hint
    juce::Path chev;
    const float cx = (float) (px + 305), cy = 34.0f;
    chev.addTriangle (cx - 4.0f, cy - 2.5f, cx + 4.0f, cy - 2.5f, cx, cy + 3.5f);
    g.setColour (theme::accent.withAlpha (0.85f));
    g.fillPath (chev);

    // tempo + sync
    const int tx = W - 390;
    g.setColour (theme::textOff);
    g.setFont (theme::titleFont (7.5f));
    g.drawText ("TEMPO", tx, 10, 60, 10, juce::Justification::centredLeft, false);

    g.setColour (theme::text);
    g.setFont (theme::mono (16.0f));
    g.drawText (juce::String (proc.hostBpm.load(), 1), tx, 21, 66, 20,
                juce::Justification::centredLeft, false);
    g.setColour (theme::textOff);
    g.setFont (theme::font (7.5f));
    g.drawText ("BPM", tx + 62, 27, 24, 10, juce::Justification::centredLeft, false);

    const int sx = tx + 100;
    g.setColour (theme::textOff);
    g.setFont (theme::titleFont (7.5f));
    g.drawText ("SYNC", sx, 10, 40, 10, juce::Justification::centredLeft, false);

    const bool manual = *proc.ph.g[gTempoSource] > 0.5f;
    auto chip = juce::Rectangle<int> (sx, 23, 58, 18);
    theme::drawChip (g, chip, manual ? "MANUAL" : "HOST",
                     manual ? theme::mod : theme::accent, false);

    // output meters
    g.setColour (theme::textOff);
    g.setFont (theme::titleFont (7.5f));
    g.drawText ("OUTPUT", W - 186, 9, 72, 10, juce::Justification::centredLeft, false);
    g.setColour (theme::textOff);
    g.setFont (theme::mono (7.0f));
    g.drawText ("L", W - 198, 21, 10, 8, juce::Justification::centredRight, false);
    g.drawText ("R", W - 198, 33, 10, 8, juce::Justification::centredRight, false);

    // mix
    g.setColour (theme::textOff);
    g.setFont (theme::titleFont (7.0f));
    g.drawText ("MIX", W - 62, 47, 44, 10, juce::Justification::centred, false);

    if (auto* p = proc.apvts.getParameter ("g_mix"))
    {
        g.setColour (theme::textDim);
        g.setFont (theme::mono (7.0f));
        g.drawText (p->getCurrentValueAsText(), W - 62, 56, 44, 10,
                    juce::Justification::centred, false);
    }
}

void TopBar::timerCallback()
{
    meterL.setLevel (proc.shared.masterPeakL.load());
    meterR.setLevel (proc.shared.masterPeakR.load());
    meterL.repaint();
    meterR.repaint();
    mixKnob.repaint();

    const auto name = proc.presets.currentName();
    if (name != shownName)
    {
        shownName = name;
        repaint();
    }

    static double lastBpm = -1.0;
    if (std::abs (proc.hostBpm.load() - lastBpm) > 0.01)
    {
        lastBpm = proc.hostBpm.load();
        repaint();
    }
}

} // namespace shiftr
