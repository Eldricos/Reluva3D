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
#include "engines/newworlds/render/model_textures.h"

#include <filesystem>
#include <vector>

namespace reluva::newworlds {

class MissionViewer;

// Every .cat archive in `dir`, sorted by name. One that won't open
// (unreadable, or not the game's) is left out, the rest kept; an error
// only when none is left.
Error openArchives(const std::filesystem::path &dir, Archives &out);

// The main menu's mission list, if the game folder has one; a missing or
// unreadable level.dat only loses the missions' names, a line in it that
// isn't a mission only that line.
std::vector<Level> readLevels(const std::filesystem::path &dir);

// The campaign's progress is the game's own, in its game.ini; missions are
// played at the game's own screen size there (GAMEXRES, GAMEYRES).
void useGameIni(const std::filesystem::path &dir, MissionViewer &missions);

// Puts a mouse event's pointer inside `screen`, the frame shown; true if it
// was outside (over the bars round the frame, where the pointer is the
// system's).
bool clampPointer(Event &ev, const Surface &screen);

} // namespace reluva::newworlds
