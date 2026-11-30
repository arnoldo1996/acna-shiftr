#include "UI/Widgets.h"

namespace shiftr
{

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
            juce::String labelText, float diameter)
    : state (apvts), label (std::move (labelText))
{
    id = paramId;

    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                         juce::MathConstants<float>::pi * 2.75f, true);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setVelocityBasedMode (false);
    setMouseDragSensitivity (140);

    if (auto* p = state.getParameter (id))
    {
        setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        setTooltip (p->getName (64));
    }

    attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, *this);
    setSize ((int) diameter, (int) diameter + 34);
}

void Knob::setBarMode (bool shouldUseBar)
{
    barMode = shouldUseBar;
    setSliderStyle (barMode ? juce::Slider::LinearHorizontal
                            : juce::Slider::RotaryVerticalDrag);
    setMouseDragSensitivity (barMode ? 180 : 140);
    repaint();
}

void Knob::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();

    if (barMode)
    {
        auto labelArea = area.removeFromTop (13.0f);
        auto valueArea = labelArea;

        g.setColour (theme::textDim);
        g.setFont (theme::titleFont (8.0f));
        g.drawText (label.toUpperCase(), labelArea.toNearestInt(),
                    juce::Justification::centredLeft, false);

        juce::String valueText;
        if (auto* p = state.getParameter (id))
            valueText = p->getCurrentValueAsText();

        g.setColour (theme::text);
        g.setFont (theme::mono (8.5f));
        g.drawText (valueText, valueArea.toNearestInt(),
                    juce::Justification::centredRight, false);

        const float t = juce::jlimit (0.0f, 1.0f, (float) valueToProportionOfLength (getValue()));
        auto track = area.withTrimmedTop (8.0f).withHeight (4.0f);

        g.setColour (theme::inset);
        g.fillRect (track);
        g.setColour (theme::line);
        g.drawRect (track, 1.0f);

        g.setColour (theme::accentDim);
        g.fillRect (track.withWidth (track.getWidth() * t));

        // modulation range
        if (modProvider)
        {
            const float mv = juce::jlimit (-1.0f, 1.0f, modProvider());
            if (std::abs (mv) > 0.005f)
            {
                const float a = juce::jlimit (0.0f, 1.0f, t);
                const float b = juce::jlimit (0.0f, 1.0f, t + mv * 0.5f);
                const float x1 = track.getX() + track.getWidth() * juce::jmin (a, b);
                const float x2 = track.getX() + track.getWidth() * juce::jmax (a, b);
                g.setColour (theme::mod.withAlpha (0.9f));
                g.fillRect (x1, track.getY() - 3.0f, juce::jmax (1.0f, x2 - x1), 2.0f);
            }
        }

        auto thumb = juce::Rectangle<float> (3.0f, 12.0f)
                         .withCentre ({ track.getX() + track.getWidth() * t, track.getCentreY() });
        g.setColour (isEnabled() ? theme::accent : theme::lineStrong);
        g.fillRect (thumb);
        return;
    }

    const float d = compact ? juce::jmin (area.getWidth(), area.getHeight())
                            : juce::jmin (area.getWidth(), area.getHeight() - 34.0f);
    auto circle = juce::Rectangle<float> (d, d).withCentre ({ area.getCentreX(),
                                                             compact ? area.getCentreY()
                                                                     : area.getY() + d * 0.5f });

    const float radius = d * 0.5f - 3.0f;
    const float t = (float) valueToProportionOfLength (getValue());
    const float a0 = juce::MathConstants<float>::pi * 1.25f;
    const float a1 = juce::MathConstants<float>::pi * 2.75f;
    const float angle = a0 + t * (a1 - a0);

    g.setColour (theme::inset);
    g.fillEllipse (circle);
    g.setColour (theme::line);
    g.drawEllipse (circle, 1.0f);

    juce::Path track;
    track.addCentredArc (circle.getCentreX(), circle.getCentreY(), radius, radius, 0.0f, a0, a1, true);
    g.setColour (theme::lineStrong);
    g.strokePath (track, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    if (t > 0.001f)
    {
        juce::Path arc;
        arc.addCentredArc (circle.getCentreX(), circle.getCentreY(), radius, radius, 0.0f, a0, angle, true);
        g.setColour (theme::accent);
        g.strokePath (arc, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    if (modProvider)
    {
        const float mv = juce::jlimit (-1.0f, 1.0f, modProvider());
        if (std::abs (mv) > 0.005f)
        {
            const float tm = juce::jlimit (0.0f, 1.0f, t + mv * 0.5f);
            const float am = a0 + tm * (a1 - a0);
            juce::Path mod;
            mod.addCentredArc (circle.getCentreX(), circle.getCentreY(), radius + 4.0f, radius + 4.0f,
                               0.0f, juce::jmin (angle, am), juce::jmax (angle, am), true);
            g.setColour (theme::mod.withAlpha (0.8f));
            g.strokePath (mod, juce::PathStrokeType (1.4f));
        }
    }

    const float px = circle.getCentreX() + std::sin (angle) * (radius - 5.0f);
    const float py = circle.getCentreY() - std::cos (angle) * (radius - 5.0f);
    g.setColour (theme::text);
    g.drawLine (circle.getCentreX(), circle.getCentreY(), px, py, 2.0f);
    g.setColour (theme::accent);
    g.fillEllipse (px - 1.8f, py - 1.8f, 3.6f, 3.6f);

    if (compact)
        return;

    auto textArea = area.withTrimmedTop (d + 2.0f).toNearestInt();
    g.setColour (theme::textDim);
    g.setFont (theme::titleFont (8.0f));
    g.drawText (label.toUpperCase(), textArea.removeFromTop (12), juce::Justification::centred, false);

    juce::String valueText;
    if (auto* p = state.getParameter (id))
        valueText = p->getCurrentValueAsText();

    g.setColour (theme::text);
    g.setFont (theme::mono (9.5f));
    g.drawText (valueText, textArea, juce::Justification::centred, false);
}

//==============================================================================
ParamChoice::ParamChoice (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId)
{
    if (auto* p = apvts.getParameter (paramId))
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p))
            addItemList (choice->choices, 1);

        setSelectedId ((int) p->convertFrom0to1 (p->getValue()) + 1, juce::dontSendNotification);
    }

    setColour (juce::ComboBox::backgroundColourId, theme::inset);
    setColour (juce::ComboBox::outlineColourId, theme::line);
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::ComboBox::focusedOutlineColourId, theme::accent);

    attach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, paramId, *this);
}

//==============================================================================
ParamToggle::ParamToggle (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                          juce::String labelText)
    : juce::Button (paramId), label (std::move (labelText))
{
    setClickingTogglesState (true);
    setColour (juce::TextButton::buttonOnColourId, theme::accent);
    attach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, paramId, *this);
}

void ParamToggle::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();

    theme::drawPlate (g, b,
                      on ? theme::accent.withAlpha (0.16f)
                         : (highlighted || down ? theme::panelAlt : theme::inset),
                      on ? theme::accent : theme::line, 4.0f);

    g.setColour (on ? theme::accentSoft : theme::textDim);
    g.setFont (theme::titleFont (9.0f));
    g.drawText (label.toUpperCase(), getLocalBounds(), juce::Justification::centred, false);
}

//==============================================================================
void ToggleDot::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.27f;

    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi * 0.25f, c.x, c.y));

    if (getToggleState())
    {
        g.setColour (theme::accent.withAlpha (highlighted || down ? 1.0f : 0.22f));
        g.fillRect (c.x - r - 2.0f, c.y - r - 2.0f, (r + 2.0f) * 2.0f, (r + 2.0f) * 2.0f);
        g.setColour (theme::accent);
        g.fillRect (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    }
    else
    {
        g.setColour (highlighted || down ? theme::textDim : theme::lineStrong);
        g.drawRect (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.3f);
    }
}

//==============================================================================
void SwatchButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (3.0f);
    theme::drawPlate (g, b, theme::inset, highlighted || down ? theme::text : theme::lineStrong, 4.0f);
    theme::drawPlate (g, b.reduced (3.0f), colour, colour.brighter (0.2f), 3.0f);
}

//==============================================================================
void LevelMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const int segments = horizontal ? 18 : 12;
    const float gap = 1.0f;
    const float segW = (b.getWidth() - gap * (segments - 1)) / (float) segments;
    const float segH = (b.getHeight() - gap * (segments - 1)) / (float) segments;

    const float db = juce::Decibels::gainToDecibels (juce::jmax (1.0e-6f, level));
    const float t = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    const int lit = (int) std::round (t * (float) segments);

    for (int i = 0; i < segments; ++i)
    {
        const float frac = (float) i / (float) juce::jmax (1, segments - 1);
        auto seg = horizontal
            ? juce::Rectangle<float> (b.getX() + (float) i * (segW + gap), b.getY(), segW, b.getHeight())
            : juce::Rectangle<float> (b.getX(), b.getBottom() - (float) (i + 1) * (segH + gap) + gap,
                                      b.getWidth(), segH);

        g.setColour (theme::line.withAlpha (0.55f));
        g.fillRect (seg);

        if (i < lit)
        {
            auto c = frac > 0.88f ? theme::danger : (frac > 0.68f ? theme::warn : theme::ok);
            g.setColour (c);
            g.fillRect (seg);
        }
    }

    g.setColour (theme::line);
    g.drawRect (b, 1.0f);
}

//==============================================================================
void Section::paint (juce::Graphics& g)
{
    auto b = getLocalBounds();
    theme::drawPanel (g, b.toFloat(), title);
}

juce::Rectangle<int> Section::contentArea() const
{
    return getLocalBounds().withTrimmedTop (30).reduced (12, 8);
}

} // namespace shiftr
