// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's files as the program finds them: the install's folders, the
// item cache's search by bare name, and db.pak's object definitions over
// the loose ones. See docs/engines/stlegacy/systems/game-files.md.

#include "common/types.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/formats/pak.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reluva::stlegacy {

/**
 * The folders the item cache lists, in the order it searches them, each
 * from the install, '/' between its parts: the 20 of 0x751a48 (".",
 * "addon", the ODF folders...), then each of the 30 names from 0x751a20
 * under "sounds/voiceover/" (0x628a90), as the English edition has them.
 */
const std::vector<std::string> &itemFolders();

/** An object definition read by name, with what it includes. */
struct OdfObject {
    OdfTable table;
    /** Whether it came from db.pak, its includes with it. */
    bool fromPak = false;
    /** What was read, in order, its own first: pak entries' names, or loose files' paths under the install. */
    std::vector<std::string> files;
    /** Includes found nowhere, which the program passes over. */
    std::vector<std::string> missing;
    /**
     * Includes of a file already being read for this one, passed over: the
     * program would follow them until its stack ran out.
     */
    std::vector<std::string> cycles;
};

/** An install's files. */
class GameFiles {
public:
    /**
     * Lists the install, and reads db.pak and the setting that says whether
     * to use it. Fails when `install` isn't a folder, or db.pak can't be read.
     */
    Error open(const std::filesystem::path &install);

    const std::filesystem::path &install() const { return _install; }
    /** db.pak, read; null when the install has none. */
    const Pak *pak() const { return _pak ? &*_pak : nullptr; }
    /**
     * Whether object definitions come from db.pak: its `g_bUsePackFile`,
     * 1 unless config.cfg or then myconfig.cfg sets it (0x6a41c0, read at
     * 0x4679c0), and 0 when there's no db.pak (0x62df3d).
     */
    bool usesPak() const { return _usesPak && _pak; }
    /** Changes it, for a tool or test; the pak must still be there to be used. */
    void setUsesPak(bool use) { _usesPak = use; }

    /**
     * Every file in the install, its path from there with '/', in the
     * order the program's scan of the install lists them (0x6519d0): a
     * folder's files, then each folder in it, depth first, each in the order
     * Windows lists them on NTFS.
     */
    const std::vector<std::string> &files() const { return _files; }
    /** A file by its path from the install, in any case ("ui/MainMenu.xml"); its path as listed. */
    std::optional<std::string> find(std::string_view relative) const;
    /**
     * A file by its bare name, in any case, as the program's file system
     * opens one (0x650d70): the first of that name its scan lists. db.pak,
     * config.cfg and the tables are opened so.
     */
    std::optional<std::string> findByName(std::string_view name) const;
    /**
     * A file by its bare name as the item cache finds one (0x628780): the
     * first of itemFolders() to hold one of that name, in any case, their
     * subfolders not searched. Loose object definitions are found so.
     */
    std::optional<std::string> findItem(std::string_view name) const;
    /** Every file of a bare name the item cache holds, the one findItem() gives first. */
    std::vector<std::string> findItems(std::string_view name) const;
    /**
     * A texture by its name, as the program looks for one (0x591330): the
     * name with each of .dds, .mip, .tga, .bmp, .jpg, .png and .dib in turn,
     * by findByName(). The loader that reads it (0x591530) passes over a
     * .mip whatever it finds; the install has none.
     */
    std::optional<std::string> findTexture(std::string_view name) const;
    /** A model by its name, as the program opens one (0x56f200): given ".M3D" if it has no '.', by findByName(). */
    std::optional<std::string> findModel(std::string_view name) const;
    /** A file's bytes, by its path as find() takes it. */
    Error read(std::string_view relative, std::vector<uint8_t> &out) const;

    /**
     * An object definition by its name, as ParameterDB opens one
     * (0x62e3d0), given ".odf" if it has no '.': from db.pak, when it's used and the name ends in "odf",
     * with the entries it includes; else the loose file the item cache
     * finds, with the loose files its includes name (0x62e100), never the
     * pak's.
     */
    Error readOdf(std::string_view name, OdfObject &out) const;

private:
    void addPakEntry(uint32_t index, std::vector<uint32_t> &chain, OdfObject &out) const;
    Error addLoose(const std::string &path, std::vector<std::string> &chain, OdfObject &out) const;

    std::filesystem::path _install;
    std::vector<std::string> _files;
    std::unordered_map<std::string, size_t> _byPath;             // lowercased path -> _files index
    std::unordered_map<std::string, size_t> _byName;             // lowercased bare name -> the first such in _files
    std::unordered_map<std::string, std::vector<size_t>> _items; // lowercased bare name -> the item cache's files
    std::optional<Pak> _pak;
    bool _usesPak = true;
};

} // namespace reluva::stlegacy
