// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Test Drive install made up for tests: its files by name, with just
// enough in each to pass for whole.

#include <filesystem>
#include <fstream>
#include <string>

namespace reluva::test {

/** Two cars: Alpha, whose dashboard has needles, and Beta, whose hasn't. */
inline void makeTestDrive(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir);
    const auto write = [&](const std::string &name, const std::string &data) {
        std::ofstream(dir / name, std::ios::binary) << data;
    };
    const std::string pictures("Pckd\4\0\0\0\4\0\0\0\10\0\0\0data", 20);
    write("TDEGA.EXE", "MZ");
    write("CARS.TXT", "alpha\r\nbeta\r\n\x1a");
    write("TDSND.SND", std::string("\0\0\0\0\1\0sng1", 10));
    for (const char *name : {"ACCOLADE.PES", "SLOGO.PES", "LLOGO.PES", "TESTDRV.PES", "GAS.PES", "XROADA.PES",
                             "XROADB.PES", "XROADC.PES", "ALPHA.PES", "ALPHASB.PES", "BETA.PES", "BETASB.PES"})
        write(name, pictures);
    std::string car(1238, '\0');
    car[0x16c] = 1;
    write("ALPHA.BIN", car);
    write("BETA.BIN", std::string(816, '\0'));
    for (const char *name : {"ALPHA.SS", "BETA.SS"})
        write(name, "1 1\r\n");
}

} // namespace reluva::test
