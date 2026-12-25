// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::netimmerse::alphateam {

/**
 * The files that decide how LEGO Alpha Team plays: its program with the
 * DLLs, and every archive, as any of them can hold a file another has and
 * the newest one is what the program reads.
 * @param save The save folder, whose files the program finds before the game's; may be empty.
 */
std::vector<PlayFiles> playFiles(const std::filesystem::path &game, const std::filesystem::path &save);

/** What they are in each release Reluva knows. */
const std::vector<PlayRelease> &playReleases();

/**
 * Files outside the archives, by name, that the program could read in
 * place of its own puzzles, models and layout.
 */
std::vector<std::string> looseFiles(const std::filesystem::path &game, const std::filesystem::path &save);

/**
 * What the Config.txt the program would read sets, by name, that the
 * installer's doesn't: its makers' settings, their Puzzle Editor's among
 * them.
 */
std::vector<std::string> makersSettings(const std::filesystem::path &game, const std::filesystem::path &save);

} // namespace reluva::netimmerse::alphateam
