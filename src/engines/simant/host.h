// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_player.h"
#include "common/content_folders.h"
#include "common/text.h"
#include "common/types.h"

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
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
    std::map<std::string, std::string> settings; ///< For the controls' bindings.
    /** A mod profile's folders over `game`, and the patches agreed to for the program. */
    ContentFolderStart content;
    /** The help's words in a translation's place of its English, by their keys (common/help_translation.h); empty: its own. */
    std::map<std::string, std::string, std::less<>> helpWords;
    /// The program to run in place of the release's, as a translation
    /// rewrites its words and dialogs; empty for the release's own. A mod's
    /// patches are still checked against the release's.
    std::vector<uint8_t> program;
    /// A translation's code page, for the program's Windows text and what's
    /// typed into it (Translated::codePage); unset without one.
    std::optional<text::CodePage> codePage;
    /** Told of each file the program opens to read, as a path in `game` or a layer; may be null. */
    std::function<void(const std::filesystem::path &file)> opened;
    audio::Mixer *mixer = nullptr;          ///< Null for a computer with no sound card.
    audio::MidiPlayer::MakeSynth makeSynth; ///< What its music plays on; without one, the FM synthesizer.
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

/**
 * The program loaded as runGame loads it, a mod's patches applied, and not
 * run: its byte at `address`, a segment's number in its upper 16 bits and
 * the offset in its lower, as a patch gives it.
 */
Error loadedByte(System &system, const HostOptions &options, uint32_t address, uint8_t &out);

} // namespace simant

} // namespace reluva
