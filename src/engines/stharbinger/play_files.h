// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"
#include "engines/stharbinger/detection.h"

#include <vector>

namespace reluva::stharbinger {

/**
 * The files that decide how the game in `parts` plays, in groups that are
 * always the same: its scripts, action sequences, animations and
 * conversations. They are looked up as the engine does, so one that would
 * be read in place of another counts, wherever it is; so does one missing.
 * The pictures, the sounds and the other videos aren't among them.
 */
std::vector<PlayFiles> playFiles(const std::vector<GamePart> &parts);

/** The releases whose files are known, each with both its CDs. */
const std::vector<PlayRelease> &playReleases();

} // namespace reluva::stharbinger
