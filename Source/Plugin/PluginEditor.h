#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>
#include "UI/Theme.h"
#include "UI/TopBar.h"
#include "UI/LayerRail.h"
#include "UI/ShapeEditor.h"
#include "UI/StepStrip.h"
#include "UI/ModulePanel.h"
#include "UI/SidechainBar.h"
#include "UI/PresetBrowser.h"

class ShiftrProcessor;

//==============================================================================
class ShiftrEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ShiftrEditor (ShiftrProcessor&);
    ~ShiftrEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;

    void toggleBrowser (bool show);
    void applyTheme();
    void captureDocument();
    juce::uint64 hashState() const;
    void maybePushUndo();
    void undo();
    void redo();
    void restore (const juce::MemoryBlock&);
    void pushSnapshot();

    ShiftrProcessor& proc;
    shiftr::theme::ShiftrLnf lnf;

    shiftr::TopBar       topBar;
    shiftr::LayerRail    layerRail;
    shiftr::ShapeEditor  shapeEditor;
    shiftr::StepStrip    stepStrip;
    shiftr::ModulePanel  modulePanel;
    shiftr::SidechainBar sidechainBar;
    shiftr::PresetBrowser browser;

    std::vector<juce::MemoryBlock> undoStack, redoStack;
    juce::MemoryBlock document;
    juce::uint64 lastHash = 0;
    juce::int64  lastChangeMs = 0;
    bool  pendingChange = false;
    bool  restoring = false;
    int   tick = 0;
    int   lastAccent = -1;
    int   snapshotTick = -1;
    juce::String snapshotPath;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShiftrEditor)
};
