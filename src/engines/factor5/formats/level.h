// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/factor5/formats/model.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::factor5 {

/** What's in a level, a `dat` file (docs/engines/factor5/games/rogue/formats/dat.md). */
struct Level {
    /** The lists the file is made of, in its order. */
    enum class List { kObjects, kPlaces, kPaths, kBoxes, kSpheres };
    static constexpr size_t kLists = 5;

    /** One record: the start all of a list's have. What follows it differs by its kind. */
    struct Record {
        uint32_t kind = 0;
        std::string name; // empty in the kinds with none
        Vector position{};
        Vector rotation{}; // in degrees; objects and boxes
        Vector scale{};    // objects; half a box's size; a sphere's radius in all three
        size_t offset = 0; // where the record is in the file, and its size
        size_t size = 0;
    };

    /** A path's course, for the record of the same number in the list of paths. */
    struct Path {
        std::vector<Vector> points; // from the record's position
        std::vector<float> knots;   // how far along it is, from 0 to 1: two fewer than points
        float length = 0;
    };

    std::array<std::vector<Record>, kLists> lists;
    std::vector<Path> paths;

    const std::vector<Record> &of(List list) const { return lists[size_t(list)]; }
};

/** Reads a `dat` file. */
Error parseLevel(std::span<const uint8_t> data, Level &out);

/** The file's sizes, for the tests that build one. */
///@{
constexpr size_t kLevelHeader = 72;
constexpr size_t kLevelNameTable = 1024; // the start of the table of names
///@}

} // namespace reluva::factor5
