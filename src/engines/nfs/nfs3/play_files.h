// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::nfs::nfs3 {

/**
 * The files that decide how the game in `install` plays, in groups that
 * are always the same: its programs, its own renderers, its tracks, its
 * cars and the folders it is told to read them from. One missing or added
 * counts. The pictures, the skies, the sounds and the menus aren't among
 * them.
 */
std::vector<PlayFiles> playFiles(const std::filesystem::path &install);

/** The releases whose files are known, each with and without the CD's Voodoo3 patch. */
const std::vector<PlayRelease> &playReleases();

/**
 * What a fair session of the game isn't shown of its `install`
 * (x86::Win32Process::Drive::leftOut): what was won and saved in it
 * before, which nothing says was done fairly, and its track records if
 * they aren't the release's own any more.
 */
std::vector<std::string> earlierProgress(const std::filesystem::path &install);

} // namespace reluva::nfs::nfs3
