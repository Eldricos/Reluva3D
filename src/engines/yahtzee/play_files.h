// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::yahtzee {

/**
 * The files that decide how the game plays: an edition's program with the
 * DLLs it runs on, and the shapes of the dice, cups and tables. The rest are
 * pictures and sounds, which the game's own FUNSTUFF.TXT invites changing.
 * @param game The folder the program is in.
 * @param executable The edition's program, by its file name.
 */
std::vector<PlayFiles> playFiles(const std::filesystem::path &game, const std::string &executable);

/** What they are in each edition Reluva knows. */
const std::vector<PlayRelease> &playReleases();

} // namespace reluva::yahtzee
