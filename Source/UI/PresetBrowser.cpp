#include "UI/PresetBrowser.h"
#include "UI/Theme.h"
#include "Plugin/PluginProcessor.h"

namespace shiftr
{

PresetBrowser::PresetBrowser (ShiftrProcessor& p, PresetManager& pm)
    : proc (p), presets (pm)
{
    setWantsKeyboardFocus (true);
    setOpaque (false);

    search.setTextToShowWhenEmpty ("Search presets...", theme::textOff);
    search.setColour (juce::TextEditor::backgroundColourId, theme::inset);
    search.setColour (juce::TextEditor::outlineColourId, theme::line);
    search.setColour (juce::TextEditor::textColourId, theme::text);
    search.onTextChange = [this] { refresh(); };
    addAndMakeVisible (search);

    category.setColour (juce::ComboBox::backgroundColourId, theme::inset);
    category.onChange = [this] { refresh(); };
    addAndMakeVisible (category);

    list.setColour (juce::ListBox::backgroundColourId, theme::inset);
    list.setColour (juce::ListBox::outlineColourId, theme::line);
    list.setOutlineThickness (1);
    list.setRowHeight (30);
    list.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, theme::lineStrong);
    list.getVerticalScrollBar().setColour (juce::ScrollBar::trackColourId, theme::inset);
    addAndMakeVisible (list);

    nameField.setTextToShowWhenEmpty ("New preset name...", theme::textOff);
    nameField.setColour (juce::TextEditor::backgroundColourId, theme::inset);
    nameField.setColour (juce::TextEditor::outlineColourId, theme::line);
    nameField.setColour (juce::TextEditor::textColourId, theme::text);
    addAndMakeVisible (nameField);

    for (auto* b : { &loadBtn, &saveBtn, &deleteBtn, &closeBtn })
    {
        b->setColour (juce::TextButton::buttonColourId, theme::panelAlt);
        addAndMakeVisible (*b);
    }

    loadBtn.onClick   = [this] { loadSelected(); };
    saveBtn.onClick   = [this] { saveCurrent(); };
    deleteBtn.onClick = [this] { deleteSelected(); };
    closeBtn.onClick  = [this] { if (onClose) onClose(); };

    rebuildCategories();
    refresh();
}

//==============================================================================
void PresetBrowser::visibilityChanged()
{
    if (isVisible())
    {
        rebuildCategories();
        refresh();
        grabKeyboardFocus();
    }
}

void PresetBrowser::rebuildCategories()
{
    const auto previous = category.getText();
    category.clear (juce::dontSendNotification);
    category.addItem ("All categories", 1);

    juce::StringArray cats;
    for (auto& e : presets.getEntries())
        cats.addIfNotAlreadyThere (e.category);

    cats.sort (true);
    int id = 2;
    for (auto& c : cats)
        category.addItem (c, id++);

    if (previous.isNotEmpty())
        for (int i = 0; i < category.getNumItems(); ++i)
            if (category.getItemText (i) == previous)
                category.setSelectedItemIndex (i, juce::dontSendNotification);

    if (category.getSelectedId() == 0)
        category.setSelectedId (1, juce::dontSendNotification);
}

void PresetBrowser::refresh()
{
    visible.clear();

    const auto query = search.getText().trim().toLowerCase();
    const auto cat = category.getSelectedId() <= 1 ? juce::String() : category.getText();

    const auto& all = presets.getEntries();

    for (int i = 0; i < (int) all.size(); ++i)
    {
        const auto& e = all[(size_t) i];

        if (cat.isNotEmpty() && e.category != cat && ! (cat == "User" && ! e.factory))
            continue;

        if (query.isNotEmpty()
            && ! e.name.toLowerCase().contains (query)
            && ! e.category.toLowerCase().contains (query))
            continue;

        visible.push_back (i);
    }

    list.updateContent();
    list.repaint();
    repaint();
}

int PresetBrowser::getNumRows() { return (int) visible.size(); }

int PresetBrowser::selectedEntry() const
{
    const int row = list.getSelectedRow();
    if (row < 0 || row >= (int) visible.size())
        return -1;
    return visible[(size_t) row];
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= (int) visible.size())
        return;

    const int idx = visible[(size_t) row];
    const auto& e = presets.getEntries()[(size_t) idx];
    const bool isCurrent = idx == presets.getCurrent();

    if (selected)
        g.fillAll (theme::accent.withAlpha (0.10f));
    else if (isCurrent)
        g.fillAll (theme::panelAlt.withAlpha (0.7f));

    if (isCurrent || selected)
    {
        g.setColour (theme::accent);
        g.fillRect (0, 4, 3, height - 8);
    }

    g.setColour (isCurrent ? theme::accentSoft : theme::text);
    g.setFont (theme::titleFont (11.0f));
    g.drawText (e.name, 14, 0, width - 160, height, juce::Justification::centredLeft, true);

    g.setColour (theme::textOff);
    g.setFont (theme::titleFont (7.5f));
    g.drawText (e.factory ? "FACTORY" : "USER", width - 150, 0, 60, height,
                juce::Justification::centredRight, false);

    g.setColour (theme::textDim);
    g.setFont (theme::font (8.5f));
    g.drawText (e.category, width - 86, 0, 76, height, juce::Justification::centredRight, true);
}

void PresetBrowser::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < (int) visible.size())
    {
        presets.loadIndex (visible[(size_t) row]);
        list.repaint();
        repaint();
    }
}

void PresetBrowser::returnKeyPressed (int row)
{
    if (row >= 0 && row < (int) visible.size())
    {
        presets.loadIndex (visible[(size_t) row]);
        list.repaint();
        repaint();
    }
}

void PresetBrowser::selectedRowsChanged (int lastRowSelected)
{
    deleteBtn.setEnabled (lastRowSelected >= 0 && lastRowSelected < (int) visible.size()
                          && ! presets.getEntries()[(size_t) visible[(size_t) lastRowSelected]].factory);
}

//==============================================================================
void PresetBrowser::loadSelected()
{
    const int idx = selectedEntry();
    if (idx >= 0)
    {
        presets.loadIndex (idx);
        list.repaint();
        repaint();
    }
}

void PresetBrowser::saveCurrent()
{
    auto name = nameField.getText().trim();
    if (name.isEmpty())
    {
        if (const int idx = selectedEntry(); idx >= 0)
            name = presets.getEntries()[(size_t) idx].name;
    }

    if (name.isEmpty())
        return;

    if (presets.saveCurrent (name, "User"))
    {
        nameField.clear();
        rebuildCategories();
        refresh();

        for (int r = 0; r < (int) visible.size(); ++r)
            if (visible[(size_t) r] == presets.getCurrent())
                list.selectRow (r);
    }
}

void PresetBrowser::deleteSelected()
{
    const int idx = selectedEntry();
    if (idx < 0)
        return;

    if (presets.getEntries()[(size_t) idx].factory)
        return;

    juce::AlertWindow::showAsync (
        juce::MessageBoxOptions()
            .withIconType (juce::MessageBoxIconType::WarningIcon)
            .withTitle ("Delete patch")
            .withMessage ("Delete \"" + presets.getEntries()[(size_t) idx].name + "\"?")
            .withButton ("Delete")
            .withButton ("Cancel"),
        [this, idx] (int result)
        {
            if (result == 1)
            {
                presets.deleteIndex (idx);
                refresh();
            }
        });
}

juce::Rectangle<int> PresetBrowser::panelBounds() const
{
    auto b = getLocalBounds();
    const int w = juce::jlimit (480, 640, b.getWidth() * 44 / 100);
    return b.withTrimmedLeft (b.getWidth() - w).reduced (12, 12);
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.58f));

    auto panel = panelBounds().toFloat();
    theme::drawPlate (g, panel, theme::panel, theme::lineStrong, 12.0f);

    g.setColour (theme::accent);
    g.fillRect (panel.getX() + 0.5f, panel.getY() + 16.0f, 3.0f, 48.0f);

    g.setColour (theme::accent);
    g.setFont (theme::titleFont (11.0f));
    g.drawText ("PATCH LIBRARY", panel.getX() + 20.0f, panel.getY() + 14.0f, 260.0f, 18.0f,
                juce::Justification::centredLeft, false);

    g.setColour (theme::textOff);
    g.setFont (theme::font (8.5f));
    g.drawText ("FACTORY + USER PATCHES  ·  DOUBLE-CLICK TO LOAD  ·  ESC TO CLOSE",
                panel.getX() + 20.0f, panel.getY() + 31.0f, panel.getWidth() - 80.0f, 12.0f,
                juce::Justification::centredLeft, false);

    g.setColour (theme::textOff);
    g.setFont (theme::titleFont (7.5f));
    g.drawText ("ACNA / LIBRARY", panel.getRight() - 170.0f, panel.getY() + 16.0f, 120.0f, 12.0f,
                juce::Justification::centredRight, false);

    g.setColour (theme::line);
    g.fillRect (panel.getX() + 20.0f, panel.getY() + 48.0f, panel.getWidth() - 40.0f, 1.0f);
}

void PresetBrowser::resized()
{
    auto panel = panelBounds();
    auto inner = panel.reduced (20, 0);

    closeBtn.setBounds (panel.getRight() - 46, panel.getY() + 12, 26, 22);

    const int topY = panel.getY() + 62;
    auto top = juce::Rectangle<int> (inner.getX(), topY, inner.getWidth(), 26);
    search.setBounds (top.removeFromLeft (juce::jmin (260, top.getWidth() * 55 / 100)));
    top.removeFromLeft (8);
    category.setBounds (top.removeFromLeft (juce::jmin (170, top.getWidth())));

    const int footerTop = panel.getBottom() - 96;
    nameField.setBounds (inner.getX(), footerTop + 16, inner.getWidth() - 88, 26);
    saveBtn.setBounds (inner.getRight() - 80, footerTop + 16, 80, 26);
    loadBtn.setBounds (inner.getX(), panel.getBottom() - 42, 78, 24);
    deleteBtn.setBounds (inner.getX() + 86, panel.getBottom() - 42, 78, 24);

    list.setBounds (inner.getX(), topY + 36, inner.getWidth(), footerTop - (topY + 36) - 10);

    const int row = list.getSelectedRow();
    deleteBtn.setEnabled (row >= 0 && row < (int) visible.size()
                          && ! presets.getEntries()[(size_t) visible[(size_t) row]].factory);
}

bool PresetBrowser::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (onClose) onClose();
        return true;
    }
    return false;
}

} // namespace shiftr
