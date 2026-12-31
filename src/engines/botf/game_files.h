// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_folder_layer.h"

#include <filesystem>
#include <map>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::botf {

/**
 * Stbof.ini's KEY=VALUE lines (docs/engines/botf/systems/game-files.md), keys
 * in upper case. Lines without '=' are skipped.
 */
std::map<std::string, std::string> parseStbofIni(std::string_view text);

/**
 * Stbof.ini's text with `values` (keys in upper case) set as the game sets
 * them: a key already there keeps its line, spelling and place, with the
 * new value; one that isn't goes where the game's own order puts it, after
 * the nearest key before it in that order that's there, or at the end.
 * Every other line, and the line endings (\r\n, or the file's), stay as
 * they are.
 */
std::string updateStbofIni(std::string_view text, const std::map<std::string, std::string> &values);

/**
 * Where the game's files are. A "minimum" install leaves music.snd, the
 * movies and the language folder's files on the CD (Stbof.ini's CDPATH), so
 * a name is looked for, ignoring case, in:
 *   the game folder, its `<LANGUAGE>` folder (a copied ENGLISH/ or GERMAN/),
 *   the CD folder, and the CD's `<LANGUAGE>` folder.
 * A mod profile's layers are over the game folder, each name in a layer
 * found before the folder's (findLayeredPath); the CD has none over it.
 */
class GameFiles {
public:
    /** Reads Stbof.ini, if the game folder has one, for the language and the CD's folder. */
    explicit GameFiles(const std::filesystem::path &gameDir, std::vector<ContentFolderLayer> layers = {});

    /** Where the file is, looked for in the order above, or nothing if it's in none. */
    std::optional<std::filesystem::path> find(std::string_view name) const;

    /** "ENGLISH" unless Stbof.ini says otherwise. */
    const std::string &language() const { return _language; }
    /** The speech archive for the language: english.snd, german.snd. */
    std::string speechFile() const;
    /**
     * A file of stbof.res given loose at a layer's top (a mod's), read in
     * its place; nothing if no layer has one, the game folder's own loose
     * files never counting.
     */
    std::optional<std::filesystem::path> findMember(std::string_view name) const;
    /** The layers over the game folder, lowest first. */
    const std::vector<ContentFolderLayer> &layers() const { return _layers; }
    /** The game folder. */
    const std::filesystem::path &gameDir() const { return _game; }
    /** Stbof.ini's CDPATH, when that folder exists here. */
    const std::optional<std::filesystem::path> &cdDir() const { return _cd; }
    /** Stbof.ini's values, as parseStbofIni() gives them; empty without one. */
    const std::map<std::string, std::string> &ini() const { return _ini; }
    /** Where Stbof.ini is, if there's one. */
    const std::optional<std::filesystem::path> &iniPath() const { return _iniPath; }

private:
    std::filesystem::path _game;
    std::vector<ContentFolderLayer> _layers;
    std::optional<std::filesystem::path> _cd;
    std::string _language = "ENGLISH";
    std::map<std::string, std::string> _ini;
    std::optional<std::filesystem::path> _iniPath;
};

/**
 * stbof.res as the game reads it under a profile: each of its files from
 * the archive, unless a layer has one of that name loose at its top
 * (GameFiles::findMember). The game reads nothing from it but by name, so
 * a mod may add a file it lacks as well.
 */
class StbofArchive : public Archive {
public:
    /** Over `archive`, with `files`' layers; both must outlive it. */
    StbofArchive(const Archive &archive, const GameFiles &files) : _archive(archive), _files(files) {}

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _archive.describe(); }
    const Archive &underlying() const override { return _archive; }
    /** Told each file read from a layer: for the tools, which check what a run reads. */
    void watch(std::function<void(const std::filesystem::path &)> found) { _found = std::move(found); }

private:
    const Archive &_archive;
    const GameFiles &_files;
    std::function<void(const std::filesystem::path &)> _found;
};

} // namespace reluva::botf
