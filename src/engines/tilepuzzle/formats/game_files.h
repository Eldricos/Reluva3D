// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/** The files a game's own files name: in its folder, '/' between the parts of their names, in UTF-8. */
namespace reluva::tilepuzzle {

/** What stands for silence where a tune's file would be. */
constexpr const char *kNoMusic = "none";

/**
 * Whether a name leads to a file inside the game's folder, and is no longer
 * or deeper than one of filesIn. A game may come from anyone, and the editor
 * writes to the files it names.
 */
bool staysInFolder(std::string_view file);
/**
 * The path of a file that stays in the folder: the one that's there, though
 * its name's case may differ, if the folders on the way to it hold no more
 * than 2000 files.
 */
std::filesystem::path pathOf(const std::filesystem::path &folder, std::string_view file);
/** Reads a whole file, of `most` bytes at most. */
Error readGameFile(const std::filesystem::path &file, std::uintmax_t most, std::vector<uint8_t> &out);
/** Whether there's a file of that name. */
bool isThere(const std::filesystem::path &folder, std::string_view file);
/** Whether a name ends in one of `endings` (".mid"), whatever its case. */
bool endsIn(std::string_view file, std::span<const std::string_view> endings);
/**
 * The files with one of those endings in the folder and the folders in it,
 * in order; but for `without`, a folder of it. Leaves out those whose names
 * a game's list couldn't hold.
 */
std::vector<std::string> filesIn(const std::filesystem::path &folder, std::span<const std::string_view> endings,
                                 std::string_view without = {});

} // namespace reluva::tilepuzzle
