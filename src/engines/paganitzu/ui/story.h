// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/ui/scene.h"

namespace reluva::paganitzu {

/**
 * Shows what comes before Part 1's title, the makers' logos and how Al
 * comes to the pyramid, or as much of it as the player lets it
 * (docs/engines/paganitzu/systems/title.md#before-the-title).
 */
void playStory(Scene &scene);

} // namespace reluva::paganitzu
