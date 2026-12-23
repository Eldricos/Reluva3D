// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/awe/games.h"

// Murder on the Orient Express's own code (docs/engines/awe/games/motoe/).

namespace reluva::awe::motoe {

/** What the shared AWE code needs to know of Murder on the Orient Express. */
const GameInfo &game();

/** The release's files, by signature, for telling them from a mod's in a captured copy. */
std::vector<FileSignature> releaseFiles();

} // namespace reluva::awe::motoe
