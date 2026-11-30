#pragma once

#include <vector>
#include "Core/Params.h"
#include "Mod/Shape.h"

namespace shiftr
{

/** Finds a shape slot that no step references, or -1. */
int findFreeShapeSlot (const Shared& shared, int preferredStart = 12);

/** True if any step outside `mine` (on `lane`) references `shape`. */
bool shapeUsedOutside (const Shared& shared, int shape, int lane, const std::vector<int>& mine);

/** Copies a shape into a free slot and renders it. Returns the new slot, or -1. */
int forkShape (Shared& shared, ShapeBank& bank, int from, const juce::String& name);

/** Makes the selected steps own a private curve before it is edited.

    - Single step: forks if the curve is shared with any other step.
    - Several steps: they must share one curve that nobody else uses; forks if not.

    Returns the shape slot the steps now reference.
*/
int preparePrivateShape (Shared& shared, ShapeBank& bank, int lane, const std::vector<int>& steps);

} // namespace shiftr
