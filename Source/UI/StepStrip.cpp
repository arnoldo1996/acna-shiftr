#include "UI/StepStrip.h"
#include "UI/Theme.h"
#include "Plugin/PluginProcessor.h"
#include <algorithm>
#include <vector>

namespace shiftr
{

StepStrip::StepStrip (ShiftrProcessor& p) : proc (p)
{
    startTimerHz (30);
}

juce::Rectangle<int> StepStrip::gridArea() const
{
    return getLocalBounds().reduced (12, 0).withTrimmedTop (26).withTrimmedBottom (10);
}

int StepStrip::stepAt (juce::Point<int> p) const
{
    auto g = gridArea();
    if (! g.contains (p))
        return -1;

    const int lane = juce::jlimit (0, kNumLanes - 1, proc.shared.selectedLane.load());
    const int steps = juce::jlimit (1, kMaxSteps, (int) *proc.ph.lane[(size_t) lane][lsSteps]);
    const float w = (float) g.getWidth() / (float) steps;
    return juce::jlimit (0, steps - 1, (int) ((float) (p.x - g.getX()) / w));
}

static std::vector<int> selectionFor (const ShiftrProcessor& proc, int lane, int steps)
{
    const juce::uint32 mask = proc.shared.stepSelection.load();
    std::vector<int> out;
    for (int s = 0; s < steps; ++s)
        if (mask & (1u << s))
            out.push_back (s);
    if (out.empty())
        out.push_back (juce::jlimit (0, kMaxSteps - 1, proc.shared.selectedStep.load()));
    return out;
}

void StepStrip::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    theme::drawPanel (g, b, {});

    const int lane = juce::jlimit (0, kNumLanes - 1, proc.shared.selectedLane.load());
    const int steps = juce::jlimit (1, kMaxSteps, (int) *proc.ph.lane[(size_t) lane][lsSteps]);
    const int focused = juce::jlimit (0, kMaxSteps - 1, proc.shared.selectedStep.load());
    const int liveStep = proc.sequencer.stepOf (lane);
    const bool playing = proc.playing.load();

    const auto sel = selectionFor (proc, lane, steps);
    const auto col = theme::laneColour (proc.shared.laneColour[(size_t) lane].load());

    g.setColour (theme::textDim);
    g.setFont (theme::titleFont (9.5f));
    g.drawText ("SEQUENCE", getLocalBounds().reduced (14, 0).withHeight (24),
                juce::Justification::centredLeft, false);

    juce::String info = juce::String (steps) + " STEPS  ·  "
        + juce::String (proc.sequencer.gridPPQ ((int) *proc.ph.lane[(size_t) lane][lsGrid]) * 4.0, 2)
        + "/4  ·  SWING " + juce::String ((int) *proc.ph.lane[(size_t) lane][lsSwing]) + "%";
    if (sel.size() > 1)
        info = juce::String (sel.size()) + " SELECTED  ·  " + info;

    g.setColour (theme::textOff);
    g.setFont (theme::mono (7.5f));
    g.drawText (info, getLocalBounds().reduced (14, 0).withHeight (24),
                juce::Justification::centredRight, false);

    auto area = gridArea();
    const float w = (float) area.getWidth() / (float) steps;
    const float top = (float) area.getY();

    // ruler baseline
    g.setColour (theme::line);
    g.fillRect (area.getX(), area.getY() + 15, area.getWidth(), 1);

    for (int s = 0; s < steps; ++s)
    {
        auto cell = juce::Rectangle<float> ((float) area.getX() + w * (float) s, top,
                                            w, (float) area.getHeight());

        const int shapeIdx = proc.shared.stepShape[(size_t) lane][(size_t) s].load();
        const float level = proc.shared.stepLevel[(size_t) lane][(size_t) s].load();
        const bool on = (proc.shared.stepFlags[(size_t) lane][(size_t) s].load() & 1) != 0;
        const bool selected = std::find (sel.begin(), sel.end(), s) != sel.end();
        const bool beat = s % 4 == 0;

        g.setColour (on ? theme::panelAlt.withAlpha (0.55f) : theme::inset);
        g.fillRect (cell.reduced (0.5f, 0.0f));

        // column separator
        g.setColour (beat ? theme::lineStrong.withAlpha (0.8f) : theme::line.withAlpha (0.5f));
        g.fillRect (cell.getRight() - 1.0f, cell.getY(), 1.0f, cell.getHeight());

        if (! on)
        {
            g.setColour (theme::textOff.withAlpha (0.6f));
            g.fillRect (cell.getX() + 4.0f, cell.getCentreY(), cell.getWidth() - 8.0f, 1.0f);
        }
        else
        {
            const float bodyTop = cell.getY() + 17.0f;
            const float bodyBottom = cell.getBottom() - 3.0f;
            const float bodyH = juce::jmax (1.0f, bodyBottom - bodyTop);

            // level column
            g.setColour (col.withAlpha (selected ? 0.16f : 0.10f));
            g.fillRect (cell.getX() + 2.0f, bodyBottom - bodyH * juce::jlimit (0.0f, 1.0f, level),
                        cell.getWidth() - 4.0f, bodyH * juce::jlimit (0.0f, 1.0f, level));

            // per-step curve
            const auto& shape = proc.bank.shape (juce::jlimit (0, kNumShapes - 1, shapeIdx));
            juce::Path p;
            const int pts = 14;
            for (int i = 0; i <= pts; ++i)
            {
                const float u = (float) i / (float) pts;
                const float x = cell.getX() + 4.0f + u * (cell.getWidth() - 8.0f);
                const float y = bodyBottom - 3.0f - shape.evaluate (u) * (bodyH - 6.0f);
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (col.withAlpha (0.9f));
            g.strokePath (p, juce::PathStrokeType (1.2f));
        }

        // selection / focus / playhead
        if (playing && s == liveStep)
        {
            g.setColour (theme::mod);
            g.fillRect (cell.getX(), cell.getY(), cell.getWidth() - 1.0f, 3.0f);
        }
        else if (selected)
        {
            g.setColour (col);
            g.fillRect (cell.getX(), cell.getY(), cell.getWidth() - 1.0f, 2.0f);
        }

        if (s == focused)
        {
            g.setColour (col);
            g.drawRect (cell.reduced (0.5f), 1.2f);
        }
        else if (selected)
        {
            g.setColour (col.withAlpha (0.55f));
            g.drawRect (cell.reduced (0.5f), 1.0f);
        }

        if (beat)
        {
            g.setColour (theme::textOff);
            g.fillRect (cell.getX(), cell.getBottom() - 3.0f, 6.0f, 2.0f);
        }

        g.setColour (s == focused ? theme::accent : theme::textOff);
        g.setFont (theme::mono (7.5f));
        g.drawText (juce::String (s + 1),
                    cell.withHeight (15.0f).toNearestInt(),
                    juce::Justification::centred, false);
    }
}

//==============================================================================
void StepStrip::mouseDown (const juce::MouseEvent& e)
{
    const int s = stepAt (e.getPosition());
    if (s < 0) return;

    const int lane = juce::jlimit (0, kNumLanes - 1, proc.shared.selectedLane.load());
    const int steps = juce::jlimit (1, kMaxSteps, (int) *proc.ph.lane[(size_t) lane][lsSteps]);
    const int focused = juce::jlimit (0, kMaxSteps - 1, proc.shared.selectedStep.load());
    const juce::uint32 mask = proc.shared.stepSelection.load();

    if (e.mods.isPopupMenu())
    {
        const auto sel = selectionFor (proc, lane, steps);
        juce::PopupMenu m;
        m.addSectionHeader (sel.size() > 1 ? juce::String (sel.size()) + " steps selected"
                                           : "Step " + juce::String (s + 1));

        const int flags = proc.shared.stepFlags[(size_t) lane][(size_t) s].load();
        m.addItem (1, "Enabled", true, (flags & 1) != 0);
        m.addSeparator();

        juce::PopupMenu levels;
        for (int pct : { 100, 75, 50, 25, 0 })
            levels.addItem (100 + pct, juce::String (pct) + " %");
        m.addSubMenu ("Level", levels);

        juce::PopupMenu probs;
        for (int pct : { 100, 75, 50, 25, 0 })
            probs.addItem (200 + pct, juce::String (pct) + " %");
        m.addSubMenu ("Probability", probs);

        juce::PopupMenu rats;
        for (int r : { 1, 2, 3, 4, 6, 8 })
            rats.addItem (300 + r, juce::String (r) + (r == 1 ? " (off)" : " hits"));
        m.addSubMenu ("Ratchet", rats);

        juce::PopupMenu shapes;
        for (int i = 0; i < 12; ++i)
            shapes.addItem (400 + i, juce::String (i + 1).paddedLeft ('0', 2) + "  "
                                      + proc.bank.shape (i).name);
        m.addSubMenu ("Shape", shapes);

        m.addSeparator();
        m.addItem (2, "Copy shape");
        m.addItem (3, "Paste shape");
        m.addItem (5, "Select all steps");
        m.addSeparator();
        m.addItem (4, "Clear " + juce::String (sel.size() > 1 ? "selected steps" : "step"));

        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [this, lane, steps, sel] (int result)
                         {
                             if (result == 0) return;
                             auto& sh = proc.shared;

                             for (int st : sel)
                             {
                                 if (result == 1)
                                 {
                                     const int f = sh.stepFlags[(size_t) lane][(size_t) st].load();
                                     sh.stepFlags[(size_t) lane][(size_t) st].store (f ^ 1);
                                 }
                                 else if (result >= 100 && result < 200)
                                     sh.stepLevel[(size_t) lane][(size_t) st].store ((result - 100) / 100.0f);
                                 else if (result >= 200 && result < 300)
                                     sh.stepProb[(size_t) lane][(size_t) st].store ((float) (result - 200));
                                 else if (result >= 300 && result < 400)
                                     sh.stepRatchet[(size_t) lane][(size_t) st].store (result - 300);
                                 else if (result >= 400 && result < 500)
                                     sh.stepShape[(size_t) lane][(size_t) st].store (result - 400);
                                 else if (result == 3 && shapeClipboard >= 0)
                                     sh.stepShape[(size_t) lane][(size_t) st].store (shapeClipboard);
                                 else if (result == 4)
                                 {
                                     sh.stepLevel[(size_t) lane][(size_t) st].store (1.0f);
                                     sh.stepFlags[(size_t) lane][(size_t) st].store (1);
                                     sh.stepRatchet[(size_t) lane][(size_t) st].store (1);
                                     sh.stepProb[(size_t) lane][(size_t) st].store (100.0f);
                                 }
                             }

                             if (result == 2)
                                 shapeClipboard = sh.stepShape[(size_t) lane][(size_t) sel.front()].load();

                             if (result == 5)
                             {
                                 const juce::uint32 all = steps >= 32 ? 0xffffffffu : ((1u << steps) - 1u);
                                 sh.stepSelection.store (all);
                             }

                             repaint();
                         });

        return;
    }

    // selection gestures
    if (e.mods.isShiftDown())
    {
        const int lo = juce::jmin (focused, s), hi = juce::jmax (focused, s);
        juce::uint32 m = mask;
        for (int i = lo; i <= hi; ++i) m |= (1u << i);
        proc.shared.stepSelection.store (m);
    }
    else if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        proc.shared.stepSelection.store (mask ^ (1u << s));
    }
    else
    {
        proc.shared.stepSelection.store (1u << s);
    }

    proc.shared.selectedStep.store (s);
    repaint();
}

void StepStrip::mouseDrag (const juce::MouseEvent& e)
{
    auto area = gridArea();
    const int lane = juce::jlimit (0, kNumLanes - 1, proc.shared.selectedLane.load());
    const int steps = juce::jlimit (1, kMaxSteps, (int) *proc.ph.lane[(size_t) lane][lsSteps]);

    const float t = 1.0f - juce::jlimit (0.0f, 1.0f,
                     (float) (e.getPosition().y - area.getY()) / (float) area.getHeight());

    for (int s : selectionFor (proc, lane, steps))
        proc.shared.stepLevel[(size_t) lane][(size_t) s].store (juce::jlimit (0.0f, 1.0f, t));

    repaint();
}

} // namespace shiftr
