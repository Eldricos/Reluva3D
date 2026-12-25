// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What there is of a car besides its pictures: the list of cars (CARS.TXT),
// a car's figures (*.BIN) and its page's animation (*.SS). See
// docs/engines/testdrive/formats/car-bin.md and car-text.md.

#include "common/types.h"
#include "graphics/draw.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::testdrive {

/**
 * The cars named in a CARS.TXT, in upper case: each is what its files'
 * names start with ("COUNTA" for COUNTA.PES). A line that can't be part of
 * a DOS file's name is left out.
 */
std::vector<std::string> readCarList(std::span<const uint8_t> text);

/** A needle on a dashboard: where it turns, and its end at each position. */
struct Needle {
    static constexpr size_t kPositions = 215;
    Point pivot;
    std::array<Point, kPositions> end;
};

/** How a car drives, and what moves on its dashboard. Places are on the screen. */
struct CarFigures {
    static constexpr size_t kMostGears = 6;
    static constexpr size_t kLeverPlaces = 16;
    static constexpr size_t kDirections = 9;

    int gears = 0;
    int redLine = 0; ///< The revs a minute above which the engine blows.
    int grip = 0;
    int slide = 0;                                 ///< How much a skid turns the car.
    Point steeringMark;                            ///< The middle of what the mark on the steering wheel goes round.
    std::array<int, kMostGears + 1> ratios{};      ///< By gear, neutral first; 0 for a gear it hasn't.
    std::array<Point, kMostGears + 1> leverInGear; ///< By gear, as ratios.
    std::array<Point, kLeverPlaces> leverAt;       ///< At each place the joystick can move it to.
    /** The place each direction takes the lever to, by where it was; the first direction is none. */
    std::array<std::array<uint8_t, kLeverPlaces>, kDirections> leverMoves{};
    std::array<uint8_t, kLeverPlaces> gearAt{}; ///< The gear at each place, 0 for neutral.
    std::array<uint8_t, 80> torque{};           ///< For each 128 revs.
    bool hasNeedles = false;                    ///< Digits instead if not, and no needles below.
    Needle speedometer;                         ///< By miles an hour, but the 911's from 18 (0x371a).
    Needle tachometer;                          ///< By 64 revs.
};

/** Reads a car's figures; fails if they're cut short, or not such a file's. */
Error readCar(std::span<const uint8_t> file, CarFigures &out);

/** How the picture on a car's page moves: the names of shapes in the file for that page. */
struct PageAnimation {
    int windowSteps = 0; ///< How many of `window` are shown.
    int leavesAfter = 0; ///< How many of them, when the car drives off.
    std::vector<std::string> frontWheel;
    std::vector<std::string> rearWheel;
    std::vector<std::string> window;
};

/** Reads one; fails if there's less in it than it says. */
Error readPageAnimation(std::span<const uint8_t> file, PageAnimation &out);

} // namespace reluva::testdrive
