// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The files a game reads, by their names from its folder's top
// ("System/DS9.ini", "Maps/Title.dsm"): its own, with a mod profile's
// folders over them (P7.7), the highest that has a name giving it.

#include "common/content_folder_layer.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::unreal {

/**
 * The game's text files' text (its .int files and dialogue tables are
 * Windows-1252) as UTF-8, as the scripts get it: the typographic quotes,
 * dashes and ellipsis as ASCII, which the game's fonts have, and every other
 * letter as itself.
 */
std::string gameText(std::string_view windows1252);

/**
 * Whether a text file's bytes are UTF-8, by the byte order mark they start
 * with: a translation's in another script (T24); the game's are
 * Windows-1252.
 */
bool utf8File(std::string_view bytes);

/** UTF-8 text as the scripts get it, as gameText: its typographic quotes, dashes and ellipsis as ASCII. */
std::string gameTextUtf8(std::string_view utf8);

/**
 * A text file's text as the scripts get it: a UTF-8 file's (utf8File)
 * without its mark, as gameTextUtf8; any other's as gameText.
 */
std::string gameFileText(std::string_view bytes);

/** A game folder, and the folders read over it (see the top of this file). */
class GameFiles {
public:
    GameFiles() = default;
    /** `game`'s files, under `layers` (lowest first). */
    explicit GameFiles(std::filesystem::path game, std::vector<ContentFolderLayer> layers = {});

    const std::filesystem::path &game() const { return _game; }
    const std::vector<ContentFolderLayer> &layers() const { return _layers; }

    /**
     * Where a file is read from: the highest layer's of that name (any
     * case, '/' or '\\' between folders), unless it hides it, else the
     * game's. A layer's Reluva manifest and staging files aren't the
     * game's to find.
     */
    std::optional<std::filesystem::path> find(std::string_view name) const;
    /**
     * The files directly in a folder (from the top, any case; empty for
     * the top), with an extension (lower case, with the dot; empty for
     * any): each name once, from where find() reads it, sorted by name in
     * lower case.
     */
    std::vector<std::filesystem::path> list(std::string_view folder, std::string_view extension = {}) const;
    /** Whether the game or a layer has the folder (from the top, any case). */
    bool hasFolder(std::string_view folder) const;

private:
    std::filesystem::path _game;
    std::vector<ContentFolderLayer> _layers;
};

} // namespace reluva::unreal
