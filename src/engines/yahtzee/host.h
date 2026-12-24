// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/achievements.h"
#include "common/types.h"
#include "engines/yahtzee/progress.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace reluva {
class System;
}

namespace reluva::audio {
class Mixer;
}

namespace reluva::yahtzee {

/** Folders, edition, and diagnostics for running the retail executable. */
struct HostOptions {
    std::filesystem::path game;
    std::filesystem::path disc;
    std::filesystem::path saves;
    uint64_t instructionLimit = 0;
    int displayBits = 8;
    std::function<void(const std::string &)> log;
    std::function<void(const Surface &)> present;
    bool traceCalls = false;
    std::function<void(std::string_view)> renderWareTrace;
    System *system = nullptr;
    audio::Mixer *mixer = nullptr;
    std::string executable = "YAHTZEE.EXE";
    std::string_view language = "en";
    const char *help = "YAHTZEE.HLP";
    const char *contents = "YAHTZEE.CNT";
    achievements::Session *achievements = nullptr;    ///< Judged as the match goes on; null: no achievements.
    std::function<void(const Progress &)> progressed; ///< Called as they're judged, for the tools.
};

/** Selects the executable and Help files for a supported retail language code. */
bool selectRetailEdition(HostOptions &options, std::string_view language);

/** Runs the retail executable using the original DLLs from the player's copy. */
Error runRetail(const HostOptions &options);

} // namespace reluva::yahtzee
