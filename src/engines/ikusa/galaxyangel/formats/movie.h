// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace reluva::ikusa::galaxyangel {

/** Whether a file is one of the movies, by its name or path ("...\gadat101.pak"): the archives share their ending. */
bool isMovie(std::string_view path);

/** Restores a movie's scrambled start, or scrambles a restored one's. */
void toggleMovie(std::vector<uint8_t> &file);

/** Restores a movie, unless the game left it restored: an MPEG-1 film's file (mpeg1::Film). */
void restoreMovie(std::vector<uint8_t> &file);

} // namespace reluva::ikusa::galaxyangel
