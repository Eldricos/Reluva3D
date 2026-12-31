// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_player.h"
#include "common/types.h"
#include "emulation/x86/win16_bindings.h"

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reluva {

class System;

namespace x86 {

/** What running a game's own 16-bit program needs. */
struct Win16HostOptions {
    std::string name;            ///< The game's, for its help's title and messages.
    std::string program;         ///< The program's file name.
    std::string arguments;       ///< Its command line, without its own name.
    std::filesystem::path game;  ///< The player's copy.
    std::filesystem::path saves; ///< Where it writes; may not exist yet.
    int width = 640;             ///< The screen's size: at least 640 x 480, for the help.
    int height = 480;
    std::vector<Win16Control> controls;          ///< As Game Controls lists them.
    std::map<std::string, std::string> settings; ///< For the controls' bindings.
    audio::Mixer *mixer = nullptr;               ///< Null for a computer with no sound card.
    audio::MidiPlayer::MakeSynth makeSynth;      ///< What its music plays on; without one, the FM synthesizer.
    /** A help topic's title as it's to be shown, from the file's; empty for as it is. */
    std::function<std::string(const std::string &title)> editHelpTopic;
    /** Whether to leave after the window was closed, or `toLauncher`. */
    std::function<bool(bool toLauncher)> confirmQuit;
};

/**
 * Runs the program from the player's copy on a Windows 3.1 of Reluva's
 * (docs/common/x86/win16-host.md), until it ends or the player leaves.
 */
Error runWin16Program(System &system, const Win16HostOptions &options);

} // namespace x86

} // namespace reluva
