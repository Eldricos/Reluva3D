// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The files of an install: which the game needs, and whether each is whole.

#include "common/verify.h"

#include <cstdint>
#include <filesystem>
#include <span>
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

/**
 * The cars named in a CARS.TXT, in upper case: each is what its files'
 * names start with ("COUNTA" for COUNTA.PES). A line that can't be part of
 * a DOS file's name is left out.
 */
std::vector<std::string> readCarList(std::span<const uint8_t> text);

/** Every file the game needs of the install in `dir`, those of the cars its list names among them. */
std::vector<FileCheck> neededFiles(const std::filesystem::path &dir);

} // namespace reluva::testdrive
