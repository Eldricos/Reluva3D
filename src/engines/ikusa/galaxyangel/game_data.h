// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/ikusa/galaxyangel/formats/pak.h"
#include "engines/ikusa/galaxyangel/formats/script.h"
#include "engines/ikusa/galaxyangel/formats/table.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::ikusa::galaxyangel {

/** What an archive's entry is, by its first bytes. */
enum class EntryKind : uint8_t { kTable, kScript, kPicture, kAnimation, kSound, kModel, kBitmap, kDds, kOther };
EntryKind kindOf(const std::vector<uint8_t> &data);
/** "table", "script"... */
const char *kindName(EntryKind kind);

/**
 * Galaxy Angel's data for the viewer and the tools: its archives, with the
 * names of what's in them, and lists of its scenes, movies and battles.
 */
class GameData {
public:
    struct Archive {
        std::string name; ///< "gadat000.pak"
        Pak pak;
        /** Each entry's name, in lower case; empty if nothing in the game's files has it. */
        std::vector<std::string> names;

        /** An entry's name, or its id as eight hex digits. */
        std::string label(size_t entry) const;
    };
    struct ScriptFile {
        std::string name; ///< "0101.scn"
        std::vector<Statement> statements;
    };
    /** A block of a script. */
    struct Scene {
        std::string block; ///< "IDS0101"
        size_t script = 0; ///< in scripts()
        size_t first = 0;  ///< its first statement, and the one after its last
        size_t end = 0;
        int texts = 0;
        int choices = 0;
        int voices = 0;
        std::vector<std::string> next; ///< the blocks it goes to or runs
        std::vector<int> movies;
        std::vector<int> battles;
        std::vector<std::string> places; ///< on the map: "2_0 of tbi_02.tbl, 23:30 to 23:00"
        bool reached = false;            ///< whether another scene, the map or the program leads to it
    };
    struct Movie {
        int number = 0;
        std::string file;                ///< "gadat100.pak"
        bool there = false;              ///< in the install
        std::vector<std::string> scenes; ///< the blocks that show it
    };
    struct Battle {
        int number = 0;                  ///< as a script gives it: the table's four digits, in hexadecimal
        std::string table;               ///< "mp01_1_1.tbl"
        std::vector<std::string> scenes; ///< the blocks that start it
        int friends = 0;
        int enemies = 0;
        int others = 0;
        std::vector<std::string> toWin; ///< as the game says it
        std::vector<std::string> toLose;
        std::string music;
    };

    /** Opens an install's archives and reads the lists. Voices that aren't there are left out. */
    Error open(const std::filesystem::path &game);

    const std::vector<Archive> &archives() const { return _archives; }
    /** By its name, with or without its ending; null if it isn't there. */
    const Archive *archive(std::string_view name) const;
    /** An entry by "gadat000.pak+ga_base.tbl", as the game names it, or by "gadat000.pak+32829922", its id. */
    Error read(std::string_view name, std::vector<uint8_t> &out) const;

    /** By name. */
    const std::vector<ScriptFile> &scripts() const { return _scripts; }
    const std::vector<Scene> &scenes() const { return _scenes; }
    /** By number. */
    ///@{
    const std::vector<Movie> &movies() const { return _movies; }
    const std::vector<Battle> &battles() const { return _battles; }
    ///@}

private:
    Error nameEntries();
    Error readScripts();
    Error readScenes();
    Error readMovies(const std::filesystem::path &game);
    Error readBattles();

    std::vector<Archive> _archives;
    std::vector<ScriptFile> _scripts;
    std::vector<Scene> _scenes;
    std::vector<Movie> _movies;
    std::vector<Battle> _battles;
};

} // namespace reluva::ikusa::galaxyangel
