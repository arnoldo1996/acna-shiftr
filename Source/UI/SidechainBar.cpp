#include "UI/SidechainBar.h"
#include "UI/Theme.h"
#include "Plugin/PluginProcessor.h"

namespace shiftr
{

SidechainBar::SidechainBar (ShiftrProcessor& p)
    : proc (p),
      listenBtn (p.apvts, "sc_listen", "Listen"),
      hpKnob (p.apvts, "sc_hpFreq", "HP", 34.0f),
      thrKnob (p.apvts, "sc_threshold", "THR", 34.0f),
      sensKnob (p.apvts, "sc_sensitivity", "SENS", 34.0f)
{
    sourceBox.addItem ("External", 1);
    sourceBox.addItem ("Self", 2);
    sourceBox.setColour (juce::ComboBox::backgroundColourId, theme::inset);
    sourceBox.onChange = [this]
    {
        if (auto* prm = proc.apvts.getParameter ("sc_source"))
            prm->setValueNotifyingHost (sourceBox.getSelectedId() == 2 ? 1.0f : 0.0f);
    };
    addAndMakeVisible (sourceBox);

    triggerBox.addItem ("Peak", 1);
    triggerBox.addItem ("Transient", 2);
    triggerBox.addItem ("Gate", 3);
    triggerBox.addItem ("Follow", 4);
    triggerBox.setColour (juce::ComboBox::backgroundColourId, theme::inset);
    triggerBox.onChange = [this]
    {
        if (auto* prm = proc.apvts.getParameter ("sc_trigger"))
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (triggerBox.getSelectedId() - 1)));
    };
    addAndMakeVisible (triggerBox);

    sourceBox.setSelectedId ((int) *p.ph.sc[scSource] + 1, juce::dontSendNotification);
    triggerBox.setSelectedId ((int) *p.ph.sc[scTrigger] + 1, juce::dontSendNotification);

    addAndMakeVisible (listenBtn);
    hpKnob.setBarMode (true);
    thrKnob.setBarMode (true);
    sensKnob.setBarMode (true);
    addAndMakeVisible (hpKnob);
    addAndMakeVisible (thrKnob);
    addAndMakeVisible (sensKnob);
    addAndMakeVisible (meter);

    startTimerHz (30);
}

void SidechainBar::resized()
{
    auto b = getLocalBounds().reduced (14, 4);
    b.removeFromLeft (104);

    sourceBox.setBounds (b.removeFromLeft (94).withTrimmedTop (17).withHeight (22));
    b.removeFromLeft (10);
    listenBtn.setBounds (b.removeFromLeft (58).withTrimmedTop (17).withHeight (22));
    b.removeFromLeft (20);

    hpKnob.setBounds (b.removeFromLeft (88).withTrimmedTop (12).withHeight (34));
    b.removeFromLeft (10);
    thrKnob.setBounds (b.removeFromLeft (88).withTrimmedTop (12).withHeight (34));
    b.removeFromLeft (10);
    sensKnob.setBounds (b.removeFromLeft (88).withTrimmedTop (12).withHeight (34));
    b.removeFromLeft (14);

    triggerBox.setBounds (b.removeFromLeft (96).withTrimmedTop (17).withHeight (22));

    meter.setBounds (b.removeFromRight (110).withTrimmedTop (27).withHeight (10));
}

void SidechainBar::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    theme::drawPanel (g, b, {});

    g.setColour (theme::accent);
    g.fillRect (14.0f, 0.5f, 42.0f, 2.0f);

    g.setColour (theme::textDim);
    g.setFont (theme::titleFont (9.5f));
    g.drawText ("SIDECHAIN", 14, 10, 90, 14, juce::Justification::centredLeft, false);

    const bool live = meterValue > 0.02f;
    auto c = juce::Point<float> (102.0f, 17.0f);
    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi * 0.25f, c.x, c.y));
    g.setColour (live ? theme::accent : theme::textOff.withAlpha (0.4f));
    g.fillRect (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);

    g.setColour (theme::textDim);
    g.setFont (theme::titleFont (7.5f));
    g.drawText ("SOURCE", sourceBox.getX(), sourceBox.getY() - 11, 80, 10,
                juce::Justification::centredLeft, false);
    g.drawText ("TRIGGER", triggerBox.getX(), triggerBox.getY() - 11, 80, 10,
                juce::Justification::centredLeft, false);
    g.drawText ("DETECTOR", meter.getX(), meter.getY() - 11, 100, 10,
                juce::Justification::centredLeft, false);

    g.setColour (theme::line.withAlpha (0.7f));
    for (auto* k : { &hpKnob, &thrKnob, &sensKnob })
        g.fillRect ((float) k->getX() - 5.0f, 25.0f, 1.0f, 30.0f);
}

void SidechainBar::timerCallback()
{
    const float e = proc.sidechain.lastEnv (juce::jlimit (0, 3, (int) *proc.ph.sc[scBand]));
    meterValue = juce::jmax (e, meterValue * 0.85f);
    meter.setLevel (meterValue);
    meter.repaint();
    listenBtn.repaint();
}

} // namespace shiftr
