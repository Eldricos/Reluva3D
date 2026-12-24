// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"
#include "engines/nfs/folders.h"

#include <string>
#include <vector>

namespace reluva::nfs::nfs2se {

/**
 * The files that decide how the game plays, in groups that are always the
 * same: its programs, its tracks (most of them on the CD), its cars and
 * drivers, and the folders it is told to read them from. One missing or
 * added counts. The pictures, the skies, the lights, the sounds and the
 * menus aren't among them.
 */
std::vector<PlayFiles> playFiles(const GameFolders &folders);

/** The releases whose files are known. */
const std::vector<PlayRelease> &playReleases();

/**
 * What a fair session of the game isn't shown of its install
 * (x86::Win32Process::Drive::leftOut): what was won and saved in it
 * before, which nothing says was done fairly.
 */
std::vector<std::string> earlierProgress();

} // namespace reluva::nfs::nfs2se
