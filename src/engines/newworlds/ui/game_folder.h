// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the game and its data viewer both read from the game folder first
// (the .cat archives, the main menu's mission list and the game's own
// game.ini), and the pointer as both take it.

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/game_files.h"
#include "engines/newworlds/render/model_textures.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::newworlds {

class Mission;

// Every .cat archive of `files` (GameFiles::archives), sorted by name. One
// that won't open (unreadable, or not the game's) is left out, the rest
// kept; an error only when none is left. With layers, each reads a mod's
// files over its members, so `files` must outlive the archives.
Error openArchives(const GameFiles &files, Archives &out);

// The main menu's mission list, if the game folder has one; a missing or
// unreadable level.dat only loses the missions' names, a line in it that
// isn't a mission only that line.
std::vector<Level> readLevels(const GameFiles &files);

// The game's game.ini (docs/engines/newworlds/formats/level.md: the campaign's progress and the screen
// size), which the game writes as it goes. Reluva writes it in the
// player's saves folder, never the install: the copy there once there is
// one, else the install's own as the game came.
struct GameIni {
    std::filesystem::path install; // the install's (found in any case); it may not be there
    std::filesystem::path saved;   // the saves folder's; empty: nowhere to write it
    // The one read: the saves folder's if it's there, else the install's.
    const std::filesystem::path &current() const;
    // Its text; empty if there's none.
    std::string read() const;
    // The whole text written to the saves folder's, the folder made if it
    // must be; false if it couldn't be (or there's no saves folder).
    bool write(const std::string &text) const;
};
GameIni findGameIni(const std::filesystem::path &dir, const std::filesystem::path &savePath);

// The campaign's progress is the game's own, in its game.ini; missions are
// played at the game's own screen size there (GAMEXRES, GAMEYRES).
void useGameIni(const GameIni &ini, Mission &missions);

// Puts a mouse event's pointer inside `screen`, the frame shown; true if it
// was outside (over the bars round the frame, where the pointer is the
// system's).
bool clampPointer(Event &ev, const Surface &screen);

} // namespace reluva::newworlds
