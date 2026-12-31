// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/strata/world/level.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace reluva::strata {

class TextureSet;

/** The first line of every map file, with the format's version. */
constexpr const char *kMapMagic = "strata-map 1";
/** A map file's ending. */
constexpr const char *kMapExtension = ".smap";
/** A map's script file's, beside its .smap (docs/engines/strata/formats/script.md). */
constexpr const char *kScriptFileExtension = ".script";

/**
 * Reads a map from the text of a .smap file (docs/engines/strata/formats/smap.md),
 * its textures found in `textures` (a name none has is added, as missing).
 * @return An error naming the line at fault; `out` is then empty.
 */
Error parseMap(std::string_view text, TextureSet &textures, Level &out);

/** The text of a .smap file for the map; parseMap() reads it back the same. */
std::string writeMap(const Level &level, const TextureSet &textures);

/** parseMap() of a file, with the file's name in an error. */
Error loadMap(const std::filesystem::path &file, TextureSet &textures, Level &out);

/** The script file beside a map's file, which loadMap() reads into Level::script. */
std::filesystem::path scriptFile(const std::filesystem::path &mapFile);

/** The text of the script beside a map's file: empty when there's none, or it can't be read. */
std::string readScript(const std::filesystem::path &mapFile);

/** writeMap() to a file, replacing it only once the whole map is written. */
Error saveMap(const std::filesystem::path &file, const Level &level, const TextureSet &textures);

/**
 * loadMap() of a prefab (docs/engines/strata/formats/smap.md#prefabs),
 * refusing one with nothing to insert: no sectors, a sector with no
 * walls, or a thing further out than a corner may be.
 * @return An error naming the file and what's wrong; `out` is then empty.
 */
Error loadPrefab(const std::filesystem::path &file, TextureSet &textures, Level &out);

} // namespace reluva::strata
