// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>
#include <string>

/** The starter game, which is built into the program. */
namespace reluva::tilepuzzle {

/** What it's called. */
std::string starterTitle();
/** Writes the whole game into a folder, called `title`. */
Error copyStarter(const std::filesystem::path &folder, const std::string &title);

} // namespace reluva::tilepuzzle
