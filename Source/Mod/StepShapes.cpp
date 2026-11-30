#include "Mod/StepShapes.h"
#include <algorithm>

namespace shiftr
{

int findFreeShapeSlot (const Shared& shared, int preferredStart)
{
    bool used[kNumShapes] = {};

    for (int l = 0; l < kNumLanes; ++l)
        for (int s = 0; s < kMaxSteps; ++s)
        {
            const int idx = shared.stepShape[(size_t) l][(size_t) s].load();
            if (idx >= 0 && idx < kNumShapes)
                used[idx] = true;
        }

    for (int i = juce::jlimit (0, kNumShapes - 1, preferredStart); i < kNumShapes; ++i)
        if (! used[i])
            return i;

    for (int i = 0; i < juce::jlimit (0, kNumShapes - 1, preferredStart); ++i)
        if (! used[i])
            return i;

    return -1;
}

bool shapeUsedOutside (const Shared& shared, int shape, int lane, const std::vector<int>& mine)
{
    for (int l = 0; l < kNumLanes; ++l)
        for (int s = 0; s < kMaxSteps; ++s)
        {
            if (l == lane && std::find (mine.begin(), mine.end(), s) != mine.end())
                continue;

            if (shared.stepShape[(size_t) l][(size_t) s].load() == shape)
                return true;
        }

    return false;
}

int forkShape (Shared& shared, ShapeBank& bank, int from, const juce::String& name)
{
    if (from < 0 || from >= kNumShapes)
        return -1;

    const int slot = findFreeShapeSlot (shared);
    if (slot < 0)
        return -1;

    bank.shape (slot) = bank.shape (from);
    bank.shape (slot).name = name;
    bank.render (slot);
    return slot;
}

int preparePrivateShape (Shared& shared, ShapeBank& bank, int lane, const std::vector<int>& steps)
{
    if (steps.empty())
        return -1;

    lane = juce::jlimit (0, kNumLanes - 1, lane);

    std::vector<int> mine;
    mine.reserve (steps.size());
    for (int s : steps)
        mine.push_back (juce::jlimit (0, kMaxSteps - 1, s));

    const int current = juce::jlimit (0, kNumShapes - 1,
                                      shared.stepShape[(size_t) lane][(size_t) mine.front()].load());

    bool allSame = true;
    for (int s : mine)
        if (shared.stepShape[(size_t) lane][(size_t) s].load() != current)
            allSame = false;

    if (allSame && ! shapeUsedOutside (shared, current, lane, mine))
        return current;

    const juce::String name = mine.size() == 1
                                ? "Step " + juce::String (mine.front() + 1)
                                : "Steps " + juce::String (mine.front() + 1) + "+";

    const int slot = forkShape (shared, bank, current, name);
    if (slot < 0)
        return current;

    for (int s : mine)
        shared.stepShape[(size_t) lane][(size_t) s].store (slot);

    return slot;
}

} // namespace shiftr
