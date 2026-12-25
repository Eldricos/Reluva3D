// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Dark Forces folder made up for tests: its files by name, the archives
// with no files in them.

#include "tests/engines/jedi/fixtures.h"

#include <filesystem>
#include <string>

namespace reluva::test {

/** The cut scene archives the game came with, without their `.LFD`. */
inline const char *const kDarkForcesFilms[] = {
    "1E",      "AGENTMNU", "ARCEXT", "ARCFLY",  "AWARD1",   "AWARD2",   "AWARD3",  "AWARD4",   "BOBA",
    "BRIEF1",  "BRIEF2",   "CARGO1", "CARGO3",  "DARKLOGO", "DFBRIEF",  "ENDFLY",  "EXECCOMP", "EXECX",
    "EXITNEB", "EXP1XX",   "EXP2X",  "EXP3XX",  "FTEXTCRA", "FULLCRED", "GROMAS1", "GROMASX",  "HOLOCU",
    "JABBA1",  "JABBA2",   "JABBA3", "JABESCP", "JEDISFX",  "KFLYBY",   "LOGO",    "MADINE1",  "MENU",
    "NEB1",    "PIT",      "ROB1",   "ROBOTX",  "STANDARD", "SUCCES",   "SWLOGO",  "TUBECOMP"};

/** Makes the folder; `film` adds the demo's scene to the opening, as players do. */
inline void makeDarkForces(const std::filesystem::path &dir, bool film = false) {
    writeBytes(dir / "DARK.EXE", bytesOf("MZ made up"));
    for (const char *name : {"DARK.GOB", "SOUNDS.GOB", "SPRITES.GOB", "TEXTURES.GOB"})
        writeBytes(dir / name, makeGob({}));
    writeBytes(dir / "LOCAL.MSG", bytesOf("MSG 1.0\r\nMSGS 0\r\nEND\r\n"));
    for (const std::string name : kDarkForcesFilms)
        writeBytes(dir / "LFD" / (name + ".LFD"), makeLfd({}));
    if (film) {
        writeBytes(dir / "CUTSCENE.LST", bytesOf("CUT 1.0\r\nCUTS 0\r\n"));
        writeBytes(dir / "LFD" / "GEARUP.LFD", makeLfd({}));
    }
}

} // namespace reluva::test
