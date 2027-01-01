// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Galaxy Angel's movies: which files they are, and their scrambled starts,
// on a file made here.
//
//   reluva-tests ikusa.unit.movies

#include "engines/ikusa/galaxyangel/formats/movie.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <vector>

using namespace reluva;
using namespace reluva::ikusa::galaxyangel;

namespace {

void testNames() {
    CHECK(isMovie("C:\\GAME\\Dat\\gadat101.pak"));
    CHECK(isMovie("GADAT132.PAK"));
    CHECK(isMovie("Dat/gadat100.pak"));
    CHECK(!isMovie("gadat001.pak"));
    CHECK(!isMovie("gadat010.p00"));
    CHECK(!isMovie("gadat101.pak.txt"));
    CHECK(!isMovie("gadat1\\other.pak"));
}

void testStart() {
    // The numbers from 0x400 on are 0 for the first two, so the start is
    // mixed with those after them.
    std::vector<uint8_t> file(0x1000);
    for (size_t i = 0; i < file.size(); ++i)
        file[i] = uint8_t(i * 7 + i / 256);
    for (size_t i = 0x400; i < 0x408; ++i)
        file[i] = 0;
    const std::vector<uint8_t> original = file;
    toggleMovie(file);
    CHECK(file[0] == (original[0] ^ original[0x408]));
    CHECK(file[0x3ff] == (original[0x3ff] ^ original[0x807]));
    CHECK(std::vector<uint8_t>(file.begin() + 0x400, file.end()) ==
          std::vector<uint8_t>(original.begin() + 0x400, original.end()));
    toggleMovie(file);
    CHECK(file == original);

    // One with nothing to mix it with is left alone.
    std::vector<uint8_t> tiny(0x600, 1);
    toggleMovie(tiny);
    CHECK(tiny == std::vector<uint8_t>(0x600, 1));
}

const test::Suite kSuite("ikusa.unit.movies", {
                                                  {"names", [](const std::filesystem::path &) { testNames(); }},
                                                  {"start", [](const std::filesystem::path &) { testStart(); }},
                                              });

} // namespace
