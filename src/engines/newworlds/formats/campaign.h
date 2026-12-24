// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/formats/levels.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// Campaign progress as STNW.exe keeps it in the game folder's game.ini
// (the [STNW] section's FedLevel, KliLevel, RomLevel, TauLevel, MetLevel
// and HubLevel, one per alignment 0-5).
//
// A level's number is its place in level.dat, counting from 1 and skipping
// comment lines (F1 1, K1 2, R1 3, F2 4, ...); the exe's level-flow table
// numbers levels the same way. A value is the furthest level its side has
// reached, and the game's mission list offers that side only the levels
// numbered up to it (0x419480); the tutorials are always offered. After a
// win the next level's number is written, if it is higher (0x4de3b0, from
// 0x4ded6c). The installed game.ini starts at 1, 2 and 3: each race's first
// level.
struct CampaignProgress {
    std::array<int, 6> reached{}; // by alignment; 0 where game.ini has no line
    bool read = false;            // whether a game.ini was found
};

// "FedLevel" ... "HubLevel" for alignment 0-5; null for another.
const char *progressKey(int alignment);
// 0 Federation, 1 Klingon, 2 Romulan; -1 for another side.
int sideAlignment(char side);
// The level's number (1-based, comment lines skipped); 0 if it isn't listed.
int levelNumber(const std::vector<Level> &levels, std::string_view shortName);

// Reads game.ini's text as the exe does: the first line holding a key, its
// value after the "=".
CampaignProgress parseProgress(std::string_view gameIni);
// game.ini's text with the alignment's value raised to `number`, if that's
// higher, keeping its other lines and line endings. (Where the file has no
// line for it, one is added after [STNW]; the exe would leave it out.)
std::string recordProgress(std::string_view gameIni, int alignment, int number);

// The game's screen while a mission is played, as STNW.exe reads it from
// game.ini's [STNW] GAMEXRES and GAMEYRES (0x5c0b90; 640 by 480 where
// there's no value). Its briefings and menus are 640 by 480 pictures.
struct GameResolution {
    int width = 640;
    int height = 480;
};
GameResolution parseResolution(std::string_view gameIni);

// Whether the game's mission list offers the level to the side: tutorials
// (C levels) always, campaign levels up to the side's value. True too when
// the side or level isn't one the campaign tracks.
bool levelReached(const CampaignProgress &progress, const std::vector<Level> &levels, std::string_view shortName,
                  char side);

} // namespace reluva::newworlds
