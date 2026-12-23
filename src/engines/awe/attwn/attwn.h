// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/awe/games.h"

// And Then There Were None's own code (docs/engines/awe/games/attwn/).

namespace reluva::awe::attwn {

/** What the shared AWE code needs to know of And Then There Were None. */
const GameInfo &game();

/** The release's files, by signature, for telling them from a mod's in a captured copy. */
std::vector<FileSignature> releaseFiles();

} // namespace reluva::awe::attwn
