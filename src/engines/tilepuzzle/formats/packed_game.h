// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>

/**
 * A whole game in one file, to send to someone: a zip archive of its
 * folder, as docs/engines/tilepuzzle/formats/pack.md describes.
 */
namespace reluva::tilepuzzle {

/** What such a file's name ends in, and the same as the launcher asks for it. */
///@{
constexpr const char *kPackedEnding = ".tilepuzzle";
constexpr const char *kPackedType = "tilepuzzle";
///@}

/**
 * Writes the folder's game, as it's saved, to `file`, over one that's
 * there. Only what the game uses goes in, whatever else is in its folder.
 */
Error packGame(const std::filesystem::path &folder, const std::filesystem::path &file);
/**
 * Makes `folder`, which is empty or not there yet, into the game packed in
 * `file`. A zip made of the game's folder by another program will do, too.
 * After an error, the folder may hold part of it.
 */
Error unpackGame(const std::filesystem::path &file, const std::filesystem::path &folder);

} // namespace reluva::tilepuzzle
