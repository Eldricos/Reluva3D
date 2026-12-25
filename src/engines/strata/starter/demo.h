// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/strata/world/level.h"

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace reluva::strata {

class TextureSet;

/**
 * Strata's demo game, "Outpost Strata": a short episode made with the
 * editor's own operations, as a project anyone can play, open in the
 * editor and change.
 */
struct Demo {
    /** The maps, by name, in the order they're played. */
    std::vector<std::pair<std::string, Level>> maps;

    /** Builds the maps; their textures are found in `textures`. */
    static Demo build(TextureSet &textures);
};

/** The readme a new project has, which the launcher offers as its document. */
constexpr const char *kReadmeFile = "readme.txt";

/**
 * Writes a new project into `dir`: the demo's maps with their strata.ini,
 * or with `empty`, one room to start from; with either, a readme and the
 * launcher's icon, a view of its first map.
 * @return An error, writing nothing, if `dir` already has a strata.ini or maps.
 */
Error writeStarterProject(const std::filesystem::path &dir, bool empty);

} // namespace reluva::strata
