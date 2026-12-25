// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The files of an install: which there are, which the game needs, and
// whether each is whole.

#include "common/types.h"
#include "common/verify.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::testdrive {

/** The EGA game's program, which also holds the roads. */
constexpr const char *kProgram = "TDEGA.EXE";
/** The names of the cars there are. */
constexpr const char *kCarList = "CARS.TXT";
/** The title's pictures. */
constexpr const char *kTitlePictures = "TESTDRV.PES";
/** The tunes. */
constexpr const char *kTunes = "TDSND.SND";
/** The best scores, which the game is played without if there are none. */
constexpr const char *kScores = "SCORES";

/** Every picture file: those that aren't one car's, then two for each of `cars`, as CARS.TXT names them. */
std::vector<std::string> pictureFiles(const std::vector<std::string> &cars);

/** Reads a file of the install in `dir`, its name in any case. The error names it. */
Error readGameFile(const std::filesystem::path &dir, const std::string &name, std::vector<uint8_t> &out);

/** Every file the game needs of the install in `dir`, those of the cars its list names among them. */
std::vector<FileCheck> neededFiles(const std::filesystem::path &dir);

} // namespace reluva::testdrive
