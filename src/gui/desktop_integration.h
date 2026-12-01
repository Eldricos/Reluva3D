// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include <filesystem>
#include <string>

namespace reluva::desktop {

/** Shared player/viewer data directory, selected before loading configuration. */
std::filesystem::path dataDir();
/** Whether the executable directory contains the portable-mode marker. */
bool portableMode();
/** Change portable mode for the next startup; never move or delete existing data. */
Error setPortableMode(bool enabled);
/** Create a desktop shortcut to a configured player target without replacing an existing shortcut. */
Error createShortcut(const std::string &target, const std::string &description, bool viewer);
/** Check the installed build's version against stable GitHub releases, if HTTPS is available. */
std::string checkUpdates(bool &available);
/** Build version from CMake. */
const char *version();

} // namespace reluva::desktop
