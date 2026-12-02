#include "Plugin/PluginEditor.h"
#include "Plugin/PluginProcessor.h"

using namespace shiftr;

//==============================================================================
ShiftrEditor::ShiftrEditor (ShiftrProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      topBar (p),
      layerRail (p),
      shapeEditor (p),
      stepStrip (p),
      modulePanel (p),
      sidechainBar (p),
      browser (p, p.presets)
{
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);

    addAndMakeVisible (topBar);
    addAndMakeVisible (layerRail);
    addAndMakeVisible (shapeEditor);
    addAndMakeVisible (stepStrip);
    addAndMakeVisible (modulePanel);
    addAndMakeVisible (sidechainBar);
    addChildComponent (browser);

    browser.onClose = [this] { toggleBrowser (false); };
    topBar.onOpenBrowser = [this] { toggleBrowser (! browser.isVisible()); };

    setWantsKeyboardFocus (true);
    setResizable (true, true);
    setResizeLimits (1200, 760, 2600, 1700);
    setSize (1360, 860);

    captureDocument();
    lastHash = hashState();

    lastAccent = proc.shared.themeAccent.load();

    // QA hook: force an accent palette (SHIFTR_ACCENT=0..5)
    if (auto a = juce::SystemStats::getEnvironmentVariable ("SHIFTR_ACCENT", {}); a.isNotEmpty())
    {
        lastAccent = juce::jlimit (0, theme::kNumAccents - 1, a.getIntValue());
        proc.shared.themeAccent.store (lastAccent);
    }

    applyTheme();

    proc.presets.onChange = [this]
    {
        lastAccent = proc.shared.themeAccent.load();
        applyTheme();
        layerRail.repaint();
        shapeEditor.repaint();
        stepStrip.repaint();
        modulePanel.repaint();
        repaint();
    };

    startTimerHz (30);

    // QA hook: open the library on launch (SHIFTR_OPEN_BROWSER=1)
    if (juce::SystemStats::getEnvironmentVariable ("SHIFTR_OPEN_BROWSER", {}) == "1")
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ShiftrEditor> (this)]
        {
            if (safe != nullptr) safe->toggleBrowser (true);
        });
}

ShiftrEditor::~ShiftrEditor()
{
    proc.presets.onChange = nullptr;
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

//==============================================================================
void ShiftrEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg);

    if (acna::brandtheme::palette().technical)
    {
        auto tech = getLocalBounds().toFloat();
        acna::brandtheme::drawTechnicalGrid (g, tech, theme::line, 28.0f, 0.28f);
        acna::brandtheme::drawCalibrationMarks (g, tech.removeFromBottom (22.0f),
                                                theme::textOff, 32, 0.6f);
    }

    auto b = getLocalBounds().toFloat();
    juce::ColourGradient wash (theme::panelAlt.withAlpha (0.55f),
                               b.getCentreX(), b.getY(),
                               theme::bg.withAlpha (0.0f),
                               b.getCentreX(), b.getY() + 260.0f, false);
    g.setGradientFill (wash);
    g.fillRect (b);

    g.setColour (theme::line);
    g.fillRect (0.0f, 63.0f, b.getWidth(), 1.0f);
}

void ShiftrEditor::resized()
{
    auto area = getLocalBounds();

    topBar.setBounds (area.removeFromTop (64));

    area.reduce (10, 0);
    layerRail.setBounds (area.removeFromTop (92));
    area.removeFromTop (8);

    auto bottom = area.removeFromBottom (76);
    sidechainBar.setBounds (bottom);
    area.removeFromBottom (8);

    modulePanel.setBounds (area.removeFromRight (376));
    area.removeFromRight (8);

    stepStrip.setBounds (area.removeFromBottom (142));
    area.removeFromBottom (8);

    shapeEditor.setBounds (area);

    browser.setBounds (getLocalBounds());
}

//==============================================================================
void ShiftrEditor::toggleBrowser (bool show)
{
    browser.setVisible (show);
    if (show)
    {
        browser.toFront (true);
        browser.grabKeyboardFocus();
    }
    else
    {
        grabKeyboardFocus();
    }
    repaint();
}

//==============================================================================
void ShiftrEditor::captureDocument()
{
    document.reset();
    proc.getStateInformation (document);
}

juce::uint64 ShiftrEditor::hashState() const
{
    juce::uint64 h = 1469598103934665603ull;

    auto mix = [&h] (float f)
    {
        juce::uint32 bits;
        std::memcpy (&bits, &f, sizeof (bits));
        h ^= bits;
        h *= 1099511628211ull;
    };

    for (auto* p : proc.getParameters())
        mix (p->getValue());

    for (int l = 0; l < kNumLanes; ++l)
        for (int s = 0; s < kMaxSteps; ++s)
        {
            mix ((float) proc.shared.stepShape[(size_t) l][(size_t) s].load());
            mix (proc.shared.stepLevel[(size_t) l][(size_t) s].load());
            mix ((float) proc.shared.stepFlags[(size_t) l][(size_t) s].load());
            mix ((float) proc.shared.stepRatchet[(size_t) l][(size_t) s].load());
            mix (proc.shared.stepProb[(size_t) l][(size_t) s].load());
        }

    for (int l = 0; l < kNumLayers; ++l)
        for (int s = 0; s < kModSlots; ++s)
        {
            mix ((float) proc.shared.slotSource[(size_t) l][(size_t) s].load());
            mix ((float) proc.shared.slotDest[(size_t) l][(size_t) s].load());
            mix ((float) proc.shared.slotEnabled[(size_t) l][(size_t) s].load());
        }

    for (int i = 0; i < kNumShapes; ++i)
    {
        const auto& sh = proc.bank.shape (i);
        mix ((float) sh.getNumNodes());
        mix (sh.bipolar ? 1.0f : 0.0f);
        for (int k = 0; k < sh.getNumNodes(); ++k)
        {
            const auto& nd = sh.getNode (k);
            mix (nd.x); mix (nd.y); mix (nd.tension); mix ((float) nd.type);
        }
    }

    return h;
}

//==============================================================================
void ShiftrEditor::pushSnapshot()
{
    undoStack.push_back (document);
    if (undoStack.size() > 50)
        undoStack.erase (undoStack.begin());

    redoStack.clear();
    captureDocument();
}

void ShiftrEditor::maybePushUndo()
{
    if (restoring)
        return;

    const auto h = hashState();
    const auto now = juce::Time::currentTimeMillis();

    if (h != lastHash)
    {
        lastHash = h;
        pendingChange = true;
        lastChangeMs = now;
        return;
    }

    if (pendingChange && now - lastChangeMs > 650)
    {
        pendingChange = false;
        pushSnapshot();
    }
}

void ShiftrEditor::restore (const juce::MemoryBlock& block)
{
    restoring = true;
    proc.setStateInformation (block.getData(), (int) block.getSize());
    restoring = false;

    lastHash = hashState();
    pendingChange = false;

    layerRail.repaint();
    modulePanel.setLayer (proc.shared.selectedLayer.load());
    shapeEditor.repaint();
    stepStrip.repaint();
    repaint();
}

void ShiftrEditor::undo()
{
    if (undoStack.empty())
        return;

    redoStack.push_back (document);
    document = undoStack.back();
    undoStack.pop_back();
    restore (document);
}

void ShiftrEditor::redo()
{
    if (redoStack.empty())
        return;

    undoStack.push_back (document);
    document = redoStack.back();
    redoStack.pop_back();
    restore (document);
}

//==============================================================================
bool ShiftrEditor::keyPressed (const juce::KeyPress& key)
{
    if (acna::brandtheme::handleThemeKey (key))
    {
        lnf.refreshColours();
        sendLookAndFeelChange();
        repaint();
        return true;
    }

    const auto mods = key.getModifiers();

    if (key.getKeyCode() == juce::KeyPress::escapeKey && browser.isVisible())
    {
        toggleBrowser (false);
        return true;
    }

    if (mods.isCommandDown() && key.getTextCharacter() == 'z')
    {
        if (mods.isShiftDown()) redo(); else undo();
        return true;
    }

    if (mods.isCommandDown() && key.getTextCharacter() == 'y')
    {
        redo();
        return true;
    }

    return false;
}

//==============================================================================
void ShiftrEditor::applyTheme()
{
    theme::setAccent (lastAccent);

    lnf.setColour (juce::ComboBox::arrowColourId, theme::accent);
    lnf.setColour (juce::ComboBox::focusedOutlineColourId, theme::accent);
    lnf.setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent.withAlpha (0.25f));
    lnf.setColour (juce::PopupMenu::highlightedTextColourId, theme::accentSoft);
    lnf.setColour (juce::Slider::thumbColourId, theme::accent);
    lnf.setColour (juce::TextButton::textColourOnId, theme::accentSoft);
    lnf.setColour (juce::ListBox::textColourId, theme::text);
}

//==============================================================================
void ShiftrEditor::timerCallback()
{
    if (++tick % 15 == 0)
        maybePushUndo();

    // QA hook: render the editor to a PNG (SHIFTR_SNAPSHOT=path)
    if (snapshotTick < 0)
    {
        if (auto path = juce::SystemStats::getEnvironmentVariable ("SHIFTR_SNAPSHOT", {}); path.isNotEmpty())
        {
            snapshotTick = tick + 20;   // let layout + first paint settle
            snapshotPath = path;
        }
        else
        {
            snapshotTick = 0;
        }
    }
    else if (snapshotTick > 0 && tick >= snapshotTick)
    {
        snapshotTick = 0;
        auto img = createComponentSnapshot (getLocalBounds(), true, 2.0f);
        juce::File out (snapshotPath);
        out.deleteFile();
        if (auto stream = out.createOutputStream())
        {
            juce::PNGImageFormat png;
            png.writeImageToStream (img, *stream);
        }
    }

    const int acc = proc.shared.themeAccent.load();
    if (acc != lastAccent)
    {
        lastAccent = acc;
        applyTheme();
        if (auto* top = getTopLevelComponent())
            top->repaint();
    }

    layerRail.repaint();
}

