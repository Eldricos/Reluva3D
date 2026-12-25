// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Dark Forces folder made up for tests: its files by name, each with only
// the mark its kind begins with, holding nothing of the game's.

#include <filesystem>
#include <fstream>
#include <string>

namespace reluva::test {

/** The cut scene archives the game came with, without their `.LFD`. */
inline const char *const kDarkForcesFilms[] = {
    "1E",      "AGENTMNU", "ARCEXT", "ARCFLY",  "AWARD1",   "AWARD2",   "AWARD3",  "AWARD4",   "BOBA",
    "BRIEF1",  "BRIEF2",   "CARGO1", "CARGO3",  "DARKLOGO", "DFBRIEF",  "ENDFLY",  "EXECCOMP", "EXECX",
    "EXITNEB", "EXP1XX",   "EXP2X",  "EXP3XX",  "FTEXTCRA", "FULLCRED", "GROMAS1", "GROMASX",  "HOLOCU",
    "JABBA1",  "JABBA2",   "JABBA3", "JABESCP", "JEDISFX",  "KFLYBY",   "LOGO",    "MADINE1",  "MENU",
    "NEB1",    "PIT",      "ROB1",   "ROBOTX",  "STANDARD", "SUCCES",   "SWLOGO",  "TUBECOMP"};

/** Writes a made-up file, making its folder. */
inline void writeMadeUp(const std::filesystem::path &file, const std::string &data) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << data;
}

/** Makes the folder; `film` adds the demo's scene to the opening, as players do. */
inline void makeDarkForces(const std::filesystem::path &dir, bool film = false) {
    writeMadeUp(dir / "DARK.EXE", "MZ made up");
    for (const char *name : {"DARK.GOB", "SOUNDS.GOB", "SPRITES.GOB", "TEXTURES.GOB"})
        writeMadeUp(dir / name, "GOB\nmade up");
    writeMadeUp(dir / "LOCAL.MSG", "made up");
    for (const std::string name : kDarkForcesFilms)
        writeMadeUp(dir / "LFD" / (name + ".LFD"), "RMAP made up");
    if (film) {
        writeMadeUp(dir / "CUTSCENE.LST", "made up");
        writeMadeUp(dir / "LFD" / "GEARUP.LFD", "RMAP made up");
    }
}

} // namespace reluva::test
