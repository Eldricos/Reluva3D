// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/maps.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace reluva::gamepp {

class GameFiles;

/**
 * The height of the ground anywhere, between its four nearest points. Past
 * an edge it's as if the ground were folded back there (0x6a8260).
 */
float groundHeight(const HeightMap &map, float x, float z);

/**
 * Where a line first goes under the ground (0x6a8600): `by` at a time, for
 * as far as the map is across, and then halved so many times. Nothing for
 * one that stays over it.
 */
std::optional<std::array<float, 3>> groundMet(const HeightMap &map, const std::array<float, 3> &from,
                                              const std::array<float, 3> &by, int32_t halvings);
/** Whether the ground isn't between two places, looked at each `step` along (0x6a8c10). */
bool isOverGround(const HeightMap &map, const std::array<float, 3> &from, const std::array<float, 3> &to, float step);

/** The column and row of the cell a place is in, which there may be none of. */
std::array<int32_t, 2> cellOf(const PassabilityMap &map, float x, float z);
/** A cell's kind of ground: 0, nowhere, off the map. */
uint32_t groundKind(const PassabilityMap &map, int32_t column, int32_t row);

/** The game's maps of its landscapes, each read the first time it's asked for. */
class Landscapes {
public:
    /** @param files Outlives this. */
    explicit Landscapes(const GameFiles &files) : _files(files) {}

    /** By a file's path in the archive; nullptr for one that can't be read. */
    ///@{
    const HeightMap *heights(const std::string &path);
    const GradeMap *grades(const std::string &path);
    const PassabilityMap *ways(const std::string &path);
    const VisibleMap *views(const std::string &path);
    ///@}

private:
    template<typename Map, typename Read>
    const Map *read(std::map<std::string, std::unique_ptr<Map>> &have, const std::string &path, Read &&how);

    const GameFiles &_files;
    std::map<std::string, std::unique_ptr<HeightMap>> _heights;
    std::map<std::string, std::unique_ptr<GradeMap>> _grades;
    std::map<std::string, std::unique_ptr<PassabilityMap>> _ways;
    std::map<std::string, std::unique_ptr<VisibleMap>> _views;
};

} // namespace reluva::gamepp
