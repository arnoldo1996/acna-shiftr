#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

class ShiftrProcessor;

namespace shiftr
{

/** Plugin-level preset library: factory patches + user .shiptr files. */
class PresetManager
{
public:
    struct Entry
    {
        juce::String name;
        juce::String category;
        juce::File   file;        // invalid for factory entries
        bool         factory = true;
    };

    explicit PresetManager (ShiftrProcessor&);

    void rescan();

    const std::vector<Entry>& getEntries() const noexcept { return entries; }
    int  getCurrent() const noexcept { return current; }

    bool loadIndex (int index);
    bool saveCurrent (const juce::String& name, const juce::String& category = "User");
    bool deleteIndex (int index);
    void step (int delta);

    juce::String currentName() const;
    static juce::File presetDirectory();

    /** Called after any load/save/delete so the UI can refresh. */
    std::function<void()> onChange;

private:
    ShiftrProcessor& proc;
    std::vector<Entry> entries;
    int current = 0;

    void rebuildIndex();
};

} // namespace shiftr
