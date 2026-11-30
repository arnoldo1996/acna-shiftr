#include "UI/ShapeEditor.h"
#include "UI/Theme.h"
#include "Plugin/PluginProcessor.h"
#include "Mod/StepShapes.h"
#include <cmath>

namespace shiftr
{

//==============================================================================
ShapeEditor::ShapeEditor (ShiftrProcessor& p) : proc (p)
{
    setOpaque (false);

    shapeBox.setTextWhenNothingSelected ("Shape");
    shapeBox.setColour (juce::ComboBox::backgroundColourId, theme::inset);
    shapeBox.onChange = [this]
    {
        if (suppressBoxChange) return;
        const int shape = shapeBox.getSelectedId() - 1;
        const int l = lane();
        for (int s : selectedSteps())
            proc.shared.stepShape[(size_t) l][(size_t) s].store (shape);

        proc.bank.render (shape);
        proc.bank.pump();
        repaint();
    };
    addAndMakeVisible (shapeBox);

    colourBtn.setTooltip ("Colours");
    colourBtn.onClick = [this] { showColourMenu(); };
    addAndMakeVisible (colourBtn);

    rebuildShapeBox();
    colourBtn.setSwatchColour (curveColour());
    startTimerHz (30);
}

int ShapeEditor::lane() const
{
    return juce::jlimit (0, kNumLanes - 1, proc.shared.selectedLane.load());
}

int ShapeEditor::focusedStep() const
{
    return juce::jlimit (0, kMaxSteps - 1, proc.shared.selectedStep.load());
}

std::vector<int> ShapeEditor::selectedSteps() const
{
    const int l = lane();
    const int steps = juce::jlimit (1, kMaxSteps, (int) *proc.ph.lane[(size_t) l][lsSteps]);
    const juce::uint32 mask = proc.shared.stepSelection.load();

    std::vector<int> out;
    for (int s = 0; s < steps; ++s)
        if (mask & (1u << s))
            out.push_back (s);

    if (out.empty())
        out.push_back (focusedStep());

    return out;
}

juce::Colour ShapeEditor::curveColour() const
{
    return theme::laneColour (proc.shared.laneColour[(size_t) lane()].load());
}

void ShapeEditor::rebuildShapeBox()
{
    suppressBoxChange = true;
    shapeBox.clear (juce::dontSendNotification);

    for (int i = 0; i < kNumShapes; ++i)
    {
        const auto& s = proc.bank.shape (i);
        if (i > 11 && s.name.startsWith ("Shape "))
            continue;
        shapeBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + s.name, i + 1);
    }

    shapeBox.setSelectedId (currentShape() + 1, juce::dontSendNotification);
    suppressBoxChange = false;
}

int ShapeEditor::currentShape() const
{
    const int l = lane();
    const int s = focusedStep();
    return juce::jlimit (0, kNumShapes - 1, proc.shared.stepShape[(size_t) l][(size_t) s].load());
}

void ShapeEditor::resized()
{
    auto b = getLocalBounds();
    colourBtn.setBounds (b.getRight() - 226, 9, 22, 20);
    shapeBox.setBounds (b.getRight() - 196, 9, 184, 20);
}

juce::Rectangle<float> ShapeEditor::plot() const
{
    return getLocalBounds().toFloat().reduced (14.0f).withTrimmedTop (38.0f).withTrimmedBottom (18.0f);
}

juce::Point<float> ShapeEditor::toScreen (float x, float y) const
{
    auto r = plot();
    return { r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight() };
}

float ShapeEditor::xFromScreen (float px) const
{
    auto r = plot();
    return juce::jlimit (0.0f, 1.0f, (px - r.getX()) / r.getWidth());
}

float ShapeEditor::yFromScreen (float py) const
{
    auto r = plot();
    return juce::jlimit (0.0f, 1.0f, (r.getBottom() - py) / r.getHeight());
}

//==============================================================================
void ShapeEditor::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    theme::drawPanel (g, b, {});

    const auto shapeIdx = currentShape();
    const auto& shape = proc.bank.shape (shapeIdx);
    const auto sel = selectedSteps();
    const auto col = curveColour();

    // ---- header chips -----------------------------------------------------
    int cx = 14;
    const int cy = 8;
    const int ch = 18;

    auto chip = [&g, &cx, cy, ch] (const juce::String& text, juce::Colour c, bool filled = false)
    {
        const int w = juce::jmax (34, (int) std::ceil (theme::titleFont (8.5f).getStringWidthFloat (text)) + 14);
        theme::drawChip (g, { cx, cy, w, ch }, text, c, filled);
        cx += w + 6;
    };

    chip ("L " + juce::String (lane() + 1).paddedLeft ('0', 2), theme::accent, true);
    chip ("S " + juce::String (focusedStep() + 1).paddedLeft ('0', 2), theme::textDim);

    if (sel.size() > 1)
        chip (juce::String (sel.size()) + " STEPS", theme::mod);
    else
        chip ("1 STEP", theme::textDim);

    chip (juce::String (shape.getNumNodes()) + " NODES", theme::textDim);

    const bool sharedShape = shapeUsedOutside (proc.shared, shapeIdx, lane(), sel);
    chip (sharedShape ? "SHARED" : "PRIVATE", sharedShape ? theme::mod : theme::accentSoft);

    // ---- canvas -----------------------------------------------------------
    auto r = plot();
    theme::drawPlate (g, r, theme::inset, theme::line, 7.0f);

    // dotted grid with stronger quarter divisions
    g.setColour (theme::line.withAlpha (0.55f));
    for (int ix = 1; ix < 16; ++ix)
    {
        const float x = r.getX() + r.getWidth() * (float) ix / 16.0f;
        for (int iy = 1; iy < 10; ++iy)
        {
            const float y = r.getY() + r.getHeight() * (float) iy / 10.0f;
            g.fillRect (x - 0.5f, y - 0.5f, 1.0f, 1.0f);
        }
    }

    g.setColour (theme::line.withAlpha (0.9f));
    for (int i = 1; i < 4; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / 4.0f;
        const float y = r.getY() + r.getHeight() * (float) i / 4.0f;
        g.fillRect (x, r.getY(), 1.0f, r.getHeight());
        g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
    }

    g.setColour (theme::lineStrong);
    g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.5f);

    // curve
    juce::Path curve, fill;
    const int samples = juce::jmax (96, (int) r.getWidth());
    for (int i = 0; i <= samples; ++i)
    {
        const float u = (float) i / (float) samples;
        const auto pt = toScreen (u, shape.evaluate (u));
        if (i == 0)
        {
            curve.startNewSubPath (pt);
            fill.startNewSubPath (r.getX(), r.getBottom());
            fill.lineTo (pt);
        }
        else
        {
            curve.lineTo (pt);
            fill.lineTo (pt);
        }
    }
    fill.lineTo (r.getRight(), r.getBottom());
    fill.closeSubPath();

    juce::ColourGradient grad (col.withAlpha (0.24f), r.getX(), r.getY(),
                               col.withAlpha (0.015f), r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillPath (fill);

    g.setColour (col.withAlpha (0.10f));
    g.strokePath (curve, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    g.setColour (col);
    g.strokePath (curve, juce::PathStrokeType (2.3f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    // diamond nodes
    for (int i = 0; i < shape.getNumNodes(); ++i)
    {
        const auto& nd = shape.getNode (i);
        const auto p = toScreen (nd.x, nd.y);
        const bool active = i == dragNode;

        juce::Path d;
        d.startNewSubPath (p.x, p.y - 5.2f);
        d.lineTo (p.x + 5.2f, p.y);
        d.lineTo (p.x, p.y + 5.2f);
        d.lineTo (p.x - 5.2f, p.y);
        d.closeSubPath();

        g.setColour (theme::inset);
        g.fillPath (d);
        g.setColour (active ? theme::text : col);
        g.strokePath (d, juce::PathStrokeType (active ? 2.0f : 1.5f));

        if (active)
        {
            g.setColour (col.withAlpha (0.28f));
            g.fillPath (d);
        }
    }

    // playhead
    {
        const int liveStep = proc.sequencer.stepOf (lane());
        const auto& m = proc.shared.stepSelection;
        const bool stepSelected = (m.load() & (1u << juce::jlimit (0, 31, liveStep))) != 0;

        if (liveStep >= 0 && stepSelected)
        {
            const float ph = proc.sequencer.phaseOf (lane());
            const float x = r.getX() + ph * r.getWidth();
            g.setColour (theme::mod.withAlpha (0.75f));
            g.fillRect (x - 0.5f, r.getY(), 1.5f, r.getHeight());

            juce::Path head;
            head.addTriangle (x - 4.0f, r.getY(), x + 4.0f, r.getY(), x, r.getY() + 6.0f);
            g.fillPath (head);
        }
    }

    // beat ruler
    g.setColour (theme::textOff);
    g.setFont (theme::mono (7.5f));
    for (int i = 0; i < 4; ++i)
    {
        g.drawText (juce::String (i) + "/4",
                    juce::Rectangle<float> (r.getX() + r.getWidth() * (float) i / 4.0f + 3.0f,
                                            r.getBottom() + 3.0f, 34.0f, 11.0f).toNearestInt(),
                    juce::Justification::centredLeft, false);
    }

    // vertical scale hint
    g.setColour (theme::textOff.withAlpha (0.8f));
    g.setFont (theme::mono (7.0f));
    g.drawText ("1.0", juce::Rectangle<float> (r.getX() + 4.0f, r.getY() + 2.0f, 24.0f, 10.0f).toNearestInt(),
                juce::Justification::centredLeft, false);
    g.drawText ("0.0", juce::Rectangle<float> (r.getX() + 4.0f, r.getBottom() - 13.0f, 24.0f, 10.0f).toNearestInt(),
                juce::Justification::centredLeft, false);
}

//==============================================================================
int ShapeEditor::hitNode (juce::Point<float> p) const
{
    const auto& shape = proc.bank.shape (currentShape());
    for (int i = 0; i < shape.getNumNodes(); ++i)
    {
        const auto n = toScreen (shape.getNode (i).x, shape.getNode (i).y);
        if (n.getDistanceFrom (p) < 10.0f)
            return i;
    }
    return -1;
}

static float snapValue (float v, int snapIndex)
{
    static const float divs[7] = { 0.0f, 64.0f, 32.0f, 16.0f, 8.0f, 4.0f, 2.0f };
    const int idx = juce::jlimit (0, 6, snapIndex);
    if (idx == 0) return v;
    return std::round (v * divs[idx]) / divs[idx];
}

void ShapeEditor::unifySelection()
{
    const int l = lane();
    const int shape = currentShape();
    for (int s : selectedSteps())
        proc.shared.stepShape[(size_t) l][(size_t) s].store (shape);
}

void ShapeEditor::makeUnique()
{
    const int l = lane();
    const int s = focusedStep();
    const int from = currentShape();

    const int slot = forkShape (proc.shared, proc.bank, from,
                                "Step " + juce::String (s + 1) + " copy");
    if (slot < 0)
        return;

    proc.shared.stepShape[(size_t) l][(size_t) s].store (slot);
    rebuildShapeBox();
    repaint();
}

void ShapeEditor::showColourMenu()
{
    const int l = lane();
    const auto laneArg = proc.shared.laneColour[(size_t) l].load();
    const int accentIdx = proc.shared.themeAccent.load();

    juce::PopupMenu m;
    m.addSectionHeader ("Accent colour");
    for (int i = 0; i < theme::kNumAccents; ++i)
        m.addItem (100 + i, theme::kAccents[i].name, true, i == accentIdx);

    m.addSectionHeader ("Lane " + juce::String (l + 1) + " colour");
    m.addItem (1, "Match accent", true, laneArg == 0);
    for (int i = 0; i < theme::kNumAccents; ++i)
        m.addItem (10 + i, theme::kAccents[i].name, true, laneArg == theme::kAccents[i].rgb);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&colourBtn),
                     [this, l] (int result)
                     {
                         if (result == 0) return;

                         if (result >= 100)
                         {
                             const int idx = result - 100;
                             proc.shared.themeAccent.store (idx);
                             theme::setAccent (idx);
                             colourBtn.setSwatchColour (curveColour());
                         }
                         else if (result == 1)
                         {
                             proc.shared.laneColour[(size_t) l].store (0);
                         }
                         else if (result >= 10)
                         {
                             proc.shared.laneColour[(size_t) l].store (theme::kAccents[(size_t) (result - 10)].rgb);
                             colourBtn.setSwatchColour (curveColour());
                         }

                         if (auto* top = getTopLevelComponent())
                             top->repaint();
                         repaint();
                     });
}

//==============================================================================
void ShapeEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (! plot().contains (p))
        return;

    const int idx = hitNode (p);

    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        if (idx >= 0)
        {
            m.addSectionHeader ("Node " + juce::String (idx + 1));
            const auto& shape = proc.bank.shape (currentShape());
            static const char* names[] = { "Linear", "Hold", "Curve", "S-Curve", "Expo", "Bezier", "Noise" };
            for (int t = 0; t < 7; ++t)
                m.addItem (100 + t, names[t], true, shape.getNode (idx).type == t);
            m.addSeparator();
            m.addItem (1, "Delete node");
            m.addSeparator();
        }
        else
        {
            m.addItem (2, "Reset to ramp");
            m.addItem (3, "Reset to S-curve");
            m.addSeparator();
        }

        m.addItem (4, "Make unique shape for this step");
        m.addItem (5, "Apply this shape to selected steps");

        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [this, idx] (int result)
                         {
                             if (result == 0) return;
                             auto& shape = proc.bank.shape (currentShape());
                             if (result == 1) shape.removeNode (idx);
                             else if (result == 2) shape.setDefaultRamp();
                             else if (result == 3) shape.setDefaultSCurve();
                             else if (result >= 100) shape.setNodeType (idx, (SegType) (result - 100));
                             else if (result == 4) { makeUnique(); return; }
                             else if (result == 5) { unifySelection(); }

                             proc.bank.render (currentShape());
                             repaint();
                         });
        return;
    }

    // Editing a step must never change another step: fork a private curve first.
    const auto sel = selectedSteps();
    const int before = currentShape();
    const int target = preparePrivateShape (proc.shared, proc.bank, lane(), sel);
    juce::ignoreUnused (target);

    if (currentShape() != before)
        rebuildShapeBox();

    const int shapeIdx = currentShape();

    if (idx >= 0)
    {
        dragNode = idx;
    }
    else
    {
        const int snapX = (int) *proc.ph.g[gSnapX];
        const float x = juce::jlimit (0.001f, 0.999f, snapValue (xFromScreen (p.x), snapX));
        auto& shape = proc.bank.shape (shapeIdx);
        dragNode = shape.addNode (x, yFromScreen (p.y));
    }

    proc.bank.render (shapeIdx);
    repaint();
}

void ShapeEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNode < 0)
        return;

    auto& shape = proc.bank.shape (currentShape());
    const int snapX = (int) *proc.ph.g[gSnapX];
    const int snapY = (int) *proc.ph.g[gSnapY];
    static const float ySteps[4] = { 0.0f, 0.05f, 0.10f, 0.25f };

    float x = xFromScreen (e.position.x);
    float y = yFromScreen (e.position.y);

    if (snapX > 0) x = snapValue (x, snapX);
    if (snapY > 0) y = std::round (y / ySteps[juce::jlimit (0, 3, snapY)]) * ySteps[juce::jlimit (0, 3, snapY)];

    shape.moveNode (dragNode, x, y);
    proc.bank.render (currentShape());
    repaint();
}

void ShapeEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragNode >= 0)
        proc.bank.render (currentShape());
    dragNode = -1;
    repaint();
}

void ShapeEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int idx = hitNode (e.position);
    if (idx > 0)
    {
        auto& shape = proc.bank.shape (currentShape());
        if (idx < shape.getNumNodes() - 1)
        {
            shape.removeNode (idx);
            applyEdit();
        }
    }
}

void ShapeEditor::applyEdit()
{
    proc.bank.render (currentShape());
    proc.bank.pump();
    repaint();
}

void ShapeEditor::timerCallback()
{
    const int l = lane();
    const int step = focusedStep();
    const juce::uint32 mask = proc.shared.stepSelection.load();
    const int sh = proc.shared.stepShape[(size_t) l][(size_t) step].load();

    static int lastLane = -1, lastStep = -1, lastShape = -1;
    static juce::uint32 lastMask = 0;

    if (l != lastLane || step != lastStep || sh != lastShape || mask != lastMask)
    {
        lastLane = l; lastStep = step; lastShape = sh; lastMask = mask;
        suppressBoxChange = true;
        shapeBox.setSelectedId (sh + 1, juce::dontSendNotification);
        suppressBoxChange = false;

        colourBtn.setSwatchColour (curveColour());
    }

    repaint();
}

} // namespace shiftr
