// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/pc/mpu401.h"
#include "emulation/pc/sound_blaster.h"
#include "graphics/glide/pipeline.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reluva {

class System;

namespace audio {
class Mixer;
class MidiInstruments;
} // namespace audio

namespace dos {

/** What running a DOS game's own program needs. */
struct HostOptions {
    /** Its drives: C: the game's folder; a CD's drive, its files' folder. */
    std::map<char, std::filesystem::path> drives;
    std::string cdDrives;
    /** A CD drive's disc: its volume label, for MSCDEX (Mscdex::insertVolume). */
    std::map<char, std::string> labels;
    /** Or its image, a cue sheet or an .iso, for its sectors and its audio tracks. */
    std::map<char, std::filesystem::path> discs;
    /** Where what it writes goes, saves among it; may not exist yet. */
    std::filesystem::path saves;
    /** The program, as DOS names it ("C:\FABLE.EXE"), and its command line. */
    std::string program;
    std::string arguments;
    std::vector<std::string> environment;
    /** The machine's sound card; none, silent. */
    std::optional<pc::SoundBlaster::Settings> soundBlaster;
    /** Its MPU-401, and what its MIDI plays on: null, Reluva's own General MIDI set. */
    std::optional<pc::Mpu401::Settings> mpu401;
    std::shared_ptr<const audio::MidiInstruments> midiInstruments;
    /** A Voodoo, for a program that imports Glide (Machine::Settings::glide); none, no Voodoo. */
    std::optional<glide::Board> glide;
    /**
     * The game port's joysticks, from the player's first controller: 0
     * none; 1 its left stick and two buttons; 2 both sticks, as A and B,
     * and four buttons.
     */
    int joysticks = 0;
    /** Where its sound plays (not owned); null, nowhere. */
    audio::Mixer *mixer = nullptr;
    /** Sees the sound as the machine makes it, stereo frames at Machine::kSoundRate: for tests. */
    std::function<void(std::span<const int16_t> samples)> onSound;
    /** The processor's pace, for tests; 0 for the wall clock's, as it's played. */
    uint64_t instructionsPerSecond = 0;
    /** At the wall clock, the processor's instructions a second at most; 0 for as many as the host runs. */
    uint64_t speedLimit = 0;
    /** The machine's memory, the VGA's 2 MiB at its top among it. */
    uint32_t memoryBytes = 32u << 20;
    /** Whether to leave after the window was closed, or `toLauncher`. */
    std::function<bool(bool toLauncher)> confirmQuit;
    /** Whether the player asked for the machine to be kept on quitting (`dos_keep_machine`). */
    bool keepMachine = false;
    /** Where it's kept: written on quitting where keepMachine is set, read at the start where resume is. */
    std::filesystem::path machineFile;
    /** Whether to start from machineFile, as the player left it, rather than from the program's start. */
    bool resume = false;
};

/** Where the machine is kept for a game whose saves are in `saves`: beside its drives' writes. */
std::filesystem::path machineFile(const std::filesystem::path &saves);
/** Whether a kept machine's file is whole and of this build's layout. */
bool machineFileUsable(const std::filesystem::path &file);

/**
 * Runs the program on Reluva's DOS machine (docs/common/dos/machine.md),
 * its screen in the window and the player's keyboard and mouse its own,
 * until it ends or the player leaves.
 */
Error runGame(System &system, const HostOptions &options);

} // namespace dos

} // namespace reluva
