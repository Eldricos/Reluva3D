// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Everything in an install, read.

#include "common/types.h"
#include "engines/testdrive/formats/car.h"
#include "engines/testdrive/formats/pictures.h"
#include "engines/testdrive/formats/program.h"
#include "engines/testdrive/formats/scores.h"
#include "engines/testdrive/formats/tunes.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::testdrive {

/** The game's files, all of them, as there are only 330 KB. */
struct GameData {
    /** A picture file. */
    struct Pictures {
        std::string file;
        std::vector<Shape> shapes;
    };
    /** A car, but for its pictures. */
    struct Car {
        std::string name; ///< As its files' names start, in upper case.
        CarFigures figures;
        PageAnimation page;
    };

    Program program;
    std::vector<Pictures> pictures;
    std::vector<Car> cars; ///< In CARS.TXT's order.
    std::vector<Tune> tunes;
    std::vector<Score> scores;

    /** Reads the install in `dir`. The error names the file it's in. */
    Error open(const std::filesystem::path &dir);

    /** A file's shape by its name, or null. */
    const Shape *shape(std::string_view file, std::string_view name) const;
    /** One of the 16 colours, as the screen shows it. */
    Color color(uint8_t index) const { return egaColor(program.palette[index & 15]); }
};

} // namespace reluva::testdrive
