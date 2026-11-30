#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Core/PresetManager.h"

class ShiftrProcessor;

namespace shiftr
{

class PresetBrowser : public juce::Component,
                      private juce::ListBoxModel
{
public:
    PresetBrowser (ShiftrProcessor&, PresetManager&);
    ~PresetBrowser() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    bool keyPressed (const juce::KeyPress&) override;

    std::function<void()> onClose;

    // ListBoxModel
    int  getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;
    void selectedRowsChanged (int lastRowSelected) override;

private:
    void refresh();
    void rebuildCategories();
    void loadSelected();
    void saveCurrent();
    void deleteSelected();
    int  selectedEntry() const;
    juce::Rectangle<int> panelBounds() const;

    ShiftrProcessor& proc;
    PresetManager&   presets;

    juce::ListBox    list { "presets", this };
    juce::TextEditor search;
    juce::ComboBox   category;
    juce::TextButton loadBtn { "LOAD" }, saveBtn { "SAVE" },
                     deleteBtn { "DELETE" }, closeBtn { "X" };
    juce::TextEditor nameField;

    std::vector<int> visible;
    int lastCurrent = -1;
};

} // namespace shiftr
