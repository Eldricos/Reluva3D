// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/general_midi.h"
#include "common/types.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/hosted_program.h"
#include "graphics/glide/pipeline.h"
#include "engines/hosted_machine.h"
#include "engines/windows/records.h"

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace reluva::audio {
class Mixer;
}

namespace reluva::windows {

/** How a game's program is run (docs/engines/windows/README.md#how-it-runs). */
struct HostSetup {
    std::filesystem::path game;  // its folder: drive C:
    std::filesystem::path saves; // where what it writes goes; empty, nothing may be written
    std::string program;         // from the game's folder: "FLIGHT.EXE"
    uint32_t parts = 0;          // Part, or'd
    std::string driveLabel;
    // A disc image (a cue sheet or an .iso) for drive D:, its files laid out
    // in saves/discs/D as they're read; none, no CD drive.
    std::filesystem::path disc;
    std::string windowsVersion; // a windows_version id, used where `machine` gives none
    std::string cpu;            // a cpu id, the same
    uint32_t memoryMb = 64;
    uint32_t natives = x86::Cpu::kUsualNatives;
    // For a developer: each stand-in called, with its first four arguments
    // and where it was called from, written to this file (none if empty).
    std::filesystem::path traceFile;
    std::vector<std::pair<std::string, std::pair<std::string, std::string>>> registry;
    uint32_t exitListCall = 0;                               // GameRecord's
    std::vector<x86::FunctionReplacement> replacedFunctions; // GameRecord's; none, for a developer's comparison
    HostedMachine machine;                                   // what the player's settings ask of it
    x86::DirectX::TextureDetail textures;                    // the Graphics page's, the same
    std::optional<glide::Board> voodoo;                      // with kVoodooOpenGl: voodooBoard's
    bool voodooPipeline = false;                             // the MiniGL drawn by its pipeline
    audio::Mixer *mixer = nullptr;                           // where its sound goes; none, unheard
    std::shared_ptr<const audio::MidiInstruments> midi;      // what its MIDI plays on; none, Reluva's set
};

/** The setup a record gives, for a game in `game` with its saves in `saves`. */
HostSetup setupFor(const GameRecord &record, std::filesystem::path game, std::filesystem::path saves);

/**
 * The program, made, hosted on `runner` and run until it ends; for
 * HostedProgram::start's body, on the program's thread.
 */
Error runHosted(x86::HostedProgram &runner, const HostSetup &setup);

/** The Graphics page's texture rows among `settings`, for DirectX::textureDetail. */
x86::DirectX::TextureDetail textureDetail(const std::map<std::string, std::string> &settings);

/**
 * The Voodoo a game with kVoodooOpenGl among `parts` has: the board
 * settings::kGlideBoard names, or a Voodoo Graphics, the MiniGL's own
 * card, with the player's Glide options (glide::playerOptions), of which
 * the MiniGL takes the video filter; none without the part.
 */
std::optional<glide::Board> voodooBoard(uint32_t parts, const std::map<std::string, std::string> &settings);

/** Whether `settings` have the MiniGL's triangles drawn by the Voodoo's pipeline. */
bool miniGlByPipeline(const std::map<std::string, std::string> &settings);

/** The runner's options a game's program is played with. */
x86::HostedProgram::Options runnerOptions();

} // namespace reluva::windows
