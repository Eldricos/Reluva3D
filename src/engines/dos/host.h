// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reluva {

class System;

namespace dos {

/** What running a DOS game's own program needs. */
struct HostOptions {
    /** Its drives: C: the game's folder; a CD's drive, its files' folder. */
    std::map<char, std::filesystem::path> drives;
    std::string cdDrives;
    /** A CD drive's disc: its volume label, for MSCDEX (Mscdex::insertVolume). */
    std::map<char, std::string> labels;
    /** Where what it writes goes, saves among it; may not exist yet. */
    std::filesystem::path saves;
    /** The program, as DOS names it ("C:\FABLE.EXE"), and its command line. */
    std::string program;
    std::string arguments;
    std::vector<std::string> environment;
    /** The processor's pace, for tests; 0 for the wall clock's, as it's played. */
    uint64_t instructionsPerSecond = 0;
    /** Whether to leave after the window was closed, or `toLauncher`. */
    std::function<bool(bool toLauncher)> confirmQuit;
};

/**
 * Runs the program on Reluva's DOS machine (docs/common/dos/machine.md),
 * its screen in the window and the player's keyboard and mouse its own,
 * until it ends or the player leaves.
 */
Error runGame(System &system, const HostOptions &options);

} // namespace dos

} // namespace reluva
