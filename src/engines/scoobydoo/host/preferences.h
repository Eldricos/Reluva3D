// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>
#include <map>
#include <string>

namespace reluva::scoobydoo {

/** The file's name: beside the program, which is at `C:\` (0x445690, by GetModuleFileNameA). */
inline constexpr const char *kIniName = "Scooby.ini";

/**
 * What `Scooby.ini`'s `[Preferences]` can set, by its keys (`Culprit`,
 * `StartingScene`, `StartingLevel`) and with the program's own names for
 * the values (SUSPECT_JOSEPH): see running.md. An empty value is left out.
 */
using Preferences = std::map<std::string, std::string>;

/**
 * Writes `Scooby.ini` where the program reads it, `C:\` as the save folder
 * holds it, or takes it away when there's nothing to set, so that the
 * game is its own again.
 */
Error writePreferences(const std::filesystem::path &saveDir, const Preferences &preferences);

} // namespace reluva::scoobydoo
