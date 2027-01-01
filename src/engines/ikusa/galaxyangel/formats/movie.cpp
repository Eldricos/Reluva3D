// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/formats/movie.h"

#include "common/text.h"
#include "video/mpeg1_film.h"

#include <algorithm>
#include <cstddef>
#include <string>

namespace reluva::ikusa::galaxyangel {

bool isMovie(std::string_view path) {
    const std::string name = text::toLower(std::string(path.substr(path.find_last_of("\\/") + 1)));
    return name.size() == 12 && name.starts_with("gadat1") && name.ends_with(".pak");
}

// CDShow::CamouflageFile's (0x62081e90).
void toggleMovie(std::vector<uint8_t> &file) {
    constexpr size_t kScrambled = 0x400;
    constexpr size_t kMostRead = 0x10000;
    const size_t last = std::min(file.size(), kMostRead) / 4 * 4;
    if (last < 2 * kScrambled)
        return;
    const auto isZero = [&](size_t at) {
        return std::all_of(file.begin() + std::ptrdiff_t(at), file.begin() + std::ptrdiff_t(at + 4),
                           [](uint8_t v) { return v == 0; });
    };
    size_t key = kScrambled;
    while (key < last - kScrambled && isZero(key))
        key += 4;
    for (size_t i = 0; i < kScrambled; ++i)
        file[i] ^= file[key + i];
}

void restoreMovie(std::vector<uint8_t> &file) {
    if (!mpeg1::Film::matches(file))
        toggleMovie(file);
}

} // namespace reluva::ikusa::galaxyangel
