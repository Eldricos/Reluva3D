// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/general_midi.h"
#include "audio/mixer.h"
#include "common/types.h"

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace reluva {

class System;

namespace simant {

/** What running the game's own program needs. */
struct HostOptions {
    std::filesystem::path game;
    std::filesystem::path saves; ///< Where it writes; may not exist yet.
    int width = 640;             ///< The screen's size.
    int height = 480;
    std::map<std::string, std::string> settings;               ///< For the controls' bindings.
    audio::Mixer *mixer = nullptr;                             ///< Null for a computer with no sound card.
    std::shared_ptr<const audio::MidiInstruments> instruments; ///< What its music plays on; none: FM voices.
    /** Whether to leave after the window was closed, or `toLauncher`. */
    std::function<bool(bool toLauncher)> confirmQuit;
};

/** The program's file name. */
constexpr const char *kProgram = "SIMANTW.EXE";

/**
 * Runs the program from the player's copy on a Windows 3.1 of Reluva's
 * (docs/common/x86/win16.md), until it ends or the player leaves.
 */
Error runGame(System &system, const HostOptions &options);

} // namespace simant

} // namespace reluva
