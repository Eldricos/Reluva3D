// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>
#include <optional>
#include <string>

// The engine's settings files, .cfg: console variables and key bindings,
// a line each (docs/engines/lithtech/games/mgm2/formats/cfg.md).
namespace reluva::lithtech {

/** The value the text of a .cfg file gives a variable; none if it isn't in it. */
std::optional<std::string> variable(const std::string &text, const std::string &name);

/** Gives a variable a value in the text of a .cfg file, adding it at the end if it isn't in it. */
void setVariable(std::string &text, const std::string &name, const std::string &value);

/**
 * Turns the game's own switch that opens every course on or off, in the
 * player's profile (game.cfg), which is left alone if it's so already.
 * @param saveDir Where the profile is written, and read from first.
 */
Error unlockCourses(const std::filesystem::path &gameDir, const std::filesystem::path &saveDir, bool unlock);

} // namespace reluva::lithtech
