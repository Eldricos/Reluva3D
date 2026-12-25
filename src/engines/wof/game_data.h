// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/wof/formats/champions.h"
#include "engines/wof/formats/pictures.h"
#include "engines/wof/formats/program.h"
#include "engines/wof/formats/puzzles.h"

#include <array>
#include <filesystem>
#include <vector>

namespace reluva::wof {

/** The wheel's pictures in each round, two to a wedge. */
constexpr int kWheelPictures = kWedges * 2;

/** The wedge at the pointer when the wheel shows picture `wheel` (0x0c8c). */
constexpr int wedgeAt(int wheel) {
    return wheel / 2;
}

/** Everything the game reads from its folder. */
struct GameData {
    Program program;
    std::array<std::vector<Surface>, kRounds> wheels; // turning through them backwards is how it spins
    std::array<std::vector<Surface>, kRounds> wedges; // each the picture of Program::wheels' same one
    Surface championsHeading;
    std::vector<HostessPicture> hostess;
    Puzzles puzzles;
    std::vector<Champion> champions; // none until someone has won

    /** Reads a copy of the game. @return An error that names the file at fault. */
    Error open(const std::filesystem::path &folder);
};

} // namespace reluva::wof
