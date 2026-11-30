#include "UI/ModulePanel.h"
#include "UI/Theme.h"
#include "Plugin/PluginProcessor.h"

namespace shiftr
{

static const char* kSourceNames[kNumSources] = {
    "Lane 1", "Lane 2", "Lane 3", "Lane 4", "Lane 5", "Lane 6", "Lane 7", "Lane 8",
    "Sidechain", "SC Low", "SC Mid", "SC High",
    "Velocity", "Mod Wheel",
    "Macro 1", "Macro 2", "Macro 3", "Macro 4"
};

//==============================================================================
ModSlotRow::ModSlotRow (ShiftrProcessor& p, int li, int si)
    : proc (p), layer (li), slot (si)
{
    for (int i = 0; i < kNumSources; ++i)
        srcBox.addItem (kSourceNames[i], i + 1);

    const int type = (int) *proc.ph.layers[(size_t) layer].type;
    destBox.addItem ("-", 1);

    if (type > 0)
    {
        const auto& def = moduleDef ((ModuleType) type);
        for (int i = 0; i < def.count; ++i)
            destBox.addItem (def.params[i].name, i + 2);
    }

    srcBox.setColour (juce::ComboBox::backgroundColourId, theme::inset);
    destBox.setColour (juce::ComboBox::backgroundColourId, theme::inset);

    srcBox.onChange = [this]
    {
        proc.shared.slotSource[(size_t) layer][(size_t) slot].store (srcBox.getSelectedId() - 1);
    };

    destBox.onChange = [this]
    {
        proc.shared.slotDest[(size_t) layer][(size_t) slot].store (destBox.getSelectedId() - 2);
    };

    depth.setSliderStyle (juce::Slider::LinearHorizontal);
    depth.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    depth.setColour (juce::Slider::trackColourId, theme::accentDim);
    depth.setColour (juce::Slider::backgroundColourId, theme::inset);
    depth.setTooltip ("Modulation depth");

    depthAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, slotId (layer + 1, slot + 1), depth);
    addAndMakeVisible (depth);

    onBtn.onClick = [this]
    {
        proc.shared.slotEnabled[(size_t) layer][(size_t) slot].store (onBtn.getToggleState() ? 1 : 0);
    };
    addAndMakeVisible (onBtn);

    addAndMakeVisible (srcBox);
    addAndMakeVisible (destBox);

    refreshFromState();
}

void ModSlotRow::refreshFromState()
{
    const int src = proc.shared.slotSource[(size_t) layer][(size_t) slot].load();
    const int dst = proc.shared.slotDest[(size_t) layer][(size_t) slot].load();
    const bool on = proc.shared.slotEnabled[(size_t) layer][(size_t) slot].load() != 0;

    srcBox.setSelectedId (juce::jlimit (0, kNumSources - 1, src) + 1, juce::dontSendNotification);
    destBox.setSelectedId (dst < 0 ? 1 : dst + 2, juce::dontSendNotification);
    onBtn.setToggleState (on, juce::dontSendNotification);
}

void ModSlotRow::paint (juce::Graphics& g)
{
    if (depth.findColour (juce::Slider::trackColourId) != theme::accentDim)
        depth.setColour (juce::Slider::trackColourId, theme::accentDim);

    auto b = getLocalBounds().toFloat().reduced (0.0f, 1.0f);
    const bool on = proc.shared.slotEnabled[(size_t) layer][(size_t) slot].load() != 0;

    theme::drawPlate (g, b, on ? theme::panelAlt : theme::inset,
                      on ? theme::lineStrong : theme::line, 5.0f);

    if (on)
    {
        g.setColour (theme::accent);
        g.fillRect (b.getX() + 3.0f, b.getY() + 4.0f, 2.0f, b.getHeight() - 8.0f);
    }
}

void ModSlotRow::resized()
{
    auto b = getLocalBounds().reduced (4, 2);
    const int onW = 34;
    const int depthW = juce::jmax (50, b.getWidth() / 4);

    onBtn.setBounds (b.removeFromRight (onW));
    b.removeFromRight (4);
    depth.setBounds (b.removeFromRight (depthW));
    b.removeFromRight (6);

    const int srcW = juce::jmax (62, b.getWidth() * 42 / 100);
    srcBox.setBounds (b.removeFromLeft (srcW).reduced (0, 1));
    b.removeFromLeft (4);
    destBox.setBounds (b.reduced (0, 1));
}

//==============================================================================
ModulePanel::ModulePanel (ShiftrProcessor& p) : proc (p)
{
    typeBox.setColour (juce::ComboBox::backgroundColourId, theme::inset);
    for (int t = 0; t <= kNumModuleTypes; ++t)
        typeBox.addItem (t == 0 ? "Empty" : moduleName ((ModuleType) t), t + 1);

    typeBox.onChange = [this]
    {
        const int t = typeBox.getSelectedId() - 1;
        if (auto* p = proc.apvts.getParameter (layerId (layer + 1, "type")))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) t));

        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ModulePanel> (this)]
        {
            if (safe != nullptr) safe->rebuild();
        });
    };
    addAndMakeVisible (typeBox);

    setLayer (proc.shared.selectedLayer.load());
    startTimerHz (20);
}

void ModulePanel::setLayer (int index)
{
    layer = juce::jlimit (0, kNumLayers - 1, index);
    builtType = -99;
    rebuild();
}

//==============================================================================
void ModulePanel::rebuild()
{
    const int type = (int) *proc.ph.layers[(size_t) layer].type;
    if (type == builtType)
        return;

    builtType = type;
    knobRecs.clear();
    owned.clear();
    slotRows.clear();

    auto addKnob = [this] (const juce::String& id, const juce::String& label, int dest, bool primary)
    {
        juce::ignoreUnused (primary);
        auto k = std::make_unique<Knob> (proc.apvts, id, label, 42.0f);
        k->setBarMode (true);
        k->modProvider = [this, dest] { return dest >= 0 ? modFor (dest) : 0.0f; };
        addAndMakeVisible (*k);
        knobRecs.push_back ({ k.get(), dest, primary });
        owned.push_back (std::move (k));
    };

    // layer common
    addKnob (layerId (layer + 1, "mix"), "Mix", -1, false);
    addKnob (layerId (layer + 1, "gain"), "Gain", -1, false);
    addKnob (layerId (layer + 1, "pan"), "Pan", -1, false);

    if (type > 0)
    {
        const auto& def = moduleDef ((ModuleType) type);
        int numericSeen = 0;

        for (int i = 0; i < def.count; ++i)
        {
            const auto& pd = def.params[i];
            const juce::String id = layerId (layer + 1, juce::String (def.prefix) + "_" + pd.suffix);

            if (pd.type == kChoice || pd.type == kBool)
            {
                auto label = std::make_unique<juce::Label>();
                label->setText (pd.name, juce::dontSendNotification);
                label->setColour (juce::Label::textColourId, theme::textDim);
                label->setFont (theme::font (10.0f, true));
                label->setJustificationType (juce::Justification::centredLeft);
                addAndMakeVisible (*label);
                owned.push_back (std::move (label));

                if (pd.type == kChoice)
                {
                    auto c = std::make_unique<ParamChoice> (proc.apvts, id);
                    addAndMakeVisible (*c);
                    owned.push_back (std::move (c));
                }
                else
                {
                    auto c = std::make_unique<ParamToggle> (proc.apvts, id, pd.name);
                    addAndMakeVisible (*c);
                    owned.push_back (std::move (c));
                }
            }
            else
            {
                addKnob (id, pd.name, i, numericSeen < 2);
                ++numericSeen;
            }
        }
    }

    if (type > 0)
        for (int s = 0; s < kModSlots; ++s)
        {
            auto row = std::make_unique<ModSlotRow> (proc, layer, s);
            addAndMakeVisible (*row);
            slotRows.push_back (std::move (row));
        }

    typeBox.setSelectedId (type + 1, juce::dontSendNotification);
    layoutControls();
}

//==============================================================================
void ModulePanel::layoutControls()
{
    auto b = getLocalBounds().reduced (14, 0);
    int y = b.getY() + 34;

    paramsHeaderY = y;
    y += 22;

    // Numeric parameters: two-column strips, not a knob grid.
    {
        const int gap = 8;
        const int cw = (b.getWidth() - gap) / 2;
        int n = 0;

        for (auto& kr : knobRecs)
        {
            const int col = n % 2;
            const int row = n / 2;
            kr.knob->setBounds (b.getX() + col * (cw + gap), y + row * 31, cw, 30);
            ++n;
        }

        if (n > 0)
            y += ((n + 1) / 2) * 31 + 6;
    }

    if (builtType > 0)
    {
        std::vector<Component*> choices;
        std::vector<Component*> labels;

        for (auto& c : owned)
        {
            if (dynamic_cast<ParamChoice*> (c.get()) != nullptr
                || dynamic_cast<ParamToggle*> (c.get()) != nullptr)
                choices.push_back (c.get());
            else if (dynamic_cast<juce::Label*> (c.get()) != nullptr)
                labels.push_back (c.get());
        }

        const int gap = 8;
        const int cw = (b.getWidth() - gap) / 2;

        for (size_t i = 0; i < choices.size(); ++i)
        {
            const int row = (int) (i / 2);
            const int col = (int) (i % 2);
            const int x = b.getX() + col * (cw + gap);
            const int yy = y + row * 41;

            if (i < labels.size())
            {
                labels[i]->setBounds (x, yy, cw, 12);
                labels[i]->setVisible (true);
            }

            choices[i]->setBounds (x, yy + 13, cw, 22);
        }

        if (! choices.empty())
            y += ((int) choices.size() + 1) / 2 * 41;
    }

    modHeaderY = y + 4;
    y += 28;

    for (auto& r : slotRows)
    {
        r->setBounds (b.getX(), y, b.getWidth(), 30);
        y += 31;
    }
}

float ModulePanel::modFor (int destination) const
{
    float sum = 0.0f;
    for (int s = 0; s < kModSlots; ++s)
    {
        if (proc.shared.slotEnabled[(size_t) layer][(size_t) s].load() == 0) continue;
        if (proc.shared.slotDest[(size_t) layer][(size_t) s].load() != destination) continue;

        const int src = proc.shared.slotSource[(size_t) layer][(size_t) s].load();
        const float depth = proc.ph.layers[(size_t) layer].slotDepth[(size_t) s]->load() / 100.0f;
        sum += proc.shared.laneValue[(size_t) juce::jlimit (0, kNumSources - 1, src)].load() * depth;
    }
    return juce::jlimit (-1.0f, 1.0f, sum);
}

//==============================================================================
void ModulePanel::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    theme::drawPanel (g, b, {});

    g.setColour (theme::accent);
    g.fillRect (14.0f, 0.5f, 58.0f, 2.0f);

    const int type = (int) *proc.ph.layers[(size_t) layer].type;

    g.setColour (theme::textDim);
    g.setFont (theme::titleFont (9.5f));
    juce::String title = "MODULE " + juce::String (layer + 1).paddedLeft ('0', 2);
    if (type > 0)
        title << "  /  " << juce::String (moduleName ((ModuleType) type)).toUpperCase();
    g.drawText (title, getLocalBounds().reduced (14, 0).withHeight (30),
                juce::Justification::centredLeft, false);

    if (type == 0)
    {
        g.setColour (theme::textOff);
        g.setFont (theme::font (11.5f));
        g.drawFittedText ("Choose a module above to populate this lane.\n"
                          "Each lane is a serial insert; any lane can modulate any parameter.",
                          getLocalBounds().reduced (24).withTrimmedTop (86),
                          juce::Justification::centredTop, 4);
        return;
    }

    auto section = [&g, this] (int y, const char* number, const char* name)
    {
        theme::drawChip (g, { 14, y, 26, 16 }, number, theme::accent, true);
        g.setColour (theme::textDim);
        g.setFont (theme::titleFont (9.0f));
        g.drawText (name, 46, y, 180, 16, juce::Justification::centredLeft, false);
        g.setColour (theme::line);
        g.fillRect (14, y + 19, getWidth() - 28, 1);
    };

    section (paramsHeaderY, "01", "PARAMETERS");
    section (modHeaderY, "02", "MODULATION");

    g.setColour (theme::line.withAlpha (0.75f));
    g.fillRect (getWidth() / 2, paramsHeaderY + 22, 1,
                juce::jmax (0, modHeaderY - paramsHeaderY - 28));

    g.setColour (theme::textDim);
    g.setFont (theme::mono (7.0f));
    g.drawText ("SOURCE        DEST                 DEPTH",
                juce::Rectangle<int> (14, modHeaderY, getWidth() - 28, 16),
                juce::Justification::centredRight, false);
}

void ModulePanel::resized()
{
    typeBox.setBounds (getWidth() - 152, 7, 140, 20);
    layoutControls();
}

void ModulePanel::timerCallback()
{
    const int sel = proc.shared.selectedLayer.load();
    if (sel != layer)
        setLayer (sel);

    for (auto& kr : knobRecs)
        kr.knob->repaint();

    for (auto& r : slotRows)
        r->repaint();
}

} // namespace shiftr
