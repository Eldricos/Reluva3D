// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/maps.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>

namespace reluva::gamepp {

class GameFiles;

/**
 * The height of the ground anywhere, between its four nearest points. Past
 * an edge it's as if the ground were folded back there (0x6a8260).
 */
float groundHeight(const HeightMap &map, float x, float z);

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
