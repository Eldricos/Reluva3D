// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/level.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** The folder of a game's stamps, each `<name>.txt` (docs/engines/platformer/formats/stamp.md). */
constexpr const char *kStampsFolder = "stamps";
/** The most letters a stamp's name has. */
constexpr int kMaxStampName = 32;

/**
 * A piece of a level kept to paste again: a region's tiles, both planes,
 * and the objects whose tiles are in it, or objects alone.
 */
struct Stamp {
    Level piece;       // its size, its planes, and its objects by their tiles in it; nothing else of a level's used
    bool tiles = true; // its planes pasted; false: objects alone, the planes empty

    /** Equal when the parts a stamp file holds are. */
    bool operator==(const Stamp &o) const {
        return tiles == o.tiles && piece.width == o.piece.width && piece.height == o.piece.height &&
               piece.objects == o.piece.objects && (!tiles || piece.planes == o.piece.planes);
    }
};

/**
 * Reads a stamp from its text: a [stamp] section of its width, height and
 * whether it has tiles, then a level's [background], [foreground] and
 * [objects] for its piece.
 * @param tiles How many tiles the tileset has: a larger number is refused.
 * @return An error naming the line at fault; `out` is then empty.
 */
Error parseStamp(std::string_view text, Stamp &out, int tiles = kMaxTiles);
/** A stamp as parseStamp reads it back. */
std::string writeStamp(const Stamp &stamp);

/** Whether a name can be a stamp's: 1 to kMaxStampName letters, digits, `-` and `_`. */
bool stampName(std::string_view name);
/** A stamp's file in a game's folder, by its name. */
std::filesystem::path stampPath(const std::filesystem::path &gameDir, const std::string &name);
/** The names of a game's stamps, files in stamps/ of a name stampName takes and .txt, in order. */
std::vector<std::string> stampNames(const std::filesystem::path &gameDir);

/** The .txt files in stamps/ whose names a stamp can't have, so that they aren't listed, in order. */
std::vector<std::string> badlyNamedStamps(const std::filesystem::path &gameDir);

/** Reads a game's stamp by its name; the message starts "the stamp <name>". */
Error loadStamp(const std::filesystem::path &gameDir, const std::string &name, Stamp &out, int tiles = kMaxTiles);
/** Writes a game's stamp, stamps/ made if it isn't there. */
Error saveStamp(const std::filesystem::path &gameDir, const std::string &name, const Stamp &stamp);

/** Renames a game's stamp; refused when `to` is taken or isn't a name a stamp can have. */
Error renameStamp(const std::filesystem::path &gameDir, const std::string &from, const std::string &to);
/** Deletes a game's stamp. */
Error deleteStamp(const std::filesystem::path &gameDir, const std::string &name);

} // namespace reluva::platformer
