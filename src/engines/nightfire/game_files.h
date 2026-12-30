// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/types.h"

#include <filesystem>

namespace reluva::nightfire {

/**
 * The game's files as its engine finds them, in `files`: every loose file
 * under the install's `bond/` first, the archive and the game's DLLs
 * among them, then those in `bond/assets.007`. Without the archive, the
 * loose files alone, as the engine goes on without it. Fails, leaving
 * `files` empty, without a `bond/` folder or with a damaged archive.
 */
Error openGameFiles(const std::filesystem::path &install, SearchSet &files);

} // namespace reluva::nightfire
