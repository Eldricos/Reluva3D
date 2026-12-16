// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Harbinger's mod profiles need beyond its resources' mountContent.

#pragma once

#include "common/content_layout.h"
#include "common/content_script.h"

#include <filesystem>

namespace reluva::stharbinger {

/**
 * Where the game's files go in a mod's package: its data folders as on
 * the CDs' DS9 folder (ART, ANIMS, SOUND...), the script archives and
 * the linker's tables at the top.
 */
ContentLayout contentLayoutFor();

/**
 * What a mod's script may use (P6.8): sized for the game's files (its
 * videos, the largest, a few tens of MB), and never to write a script.
 */
ContentScriptLimits scriptLimits();

/**
 * A profile's save folder `own` starts with the game's settings from
 * `shared` (the game's save folder), unless it has its own.
 */
void startSettingsFrom(const std::filesystem::path &own, const std::filesystem::path &shared);

} // namespace reluva::stharbinger
