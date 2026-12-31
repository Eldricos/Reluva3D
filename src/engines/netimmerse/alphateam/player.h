// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/display_modes.h"
#include "emulation/x86/hosted_program.h"
#include "engines/hosted_machine.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::netimmerse::alphateam {

class GameProcess;

/**
 * LEGO Alpha Team played: its program (GameProcess) run by
 * x86::HostedProgram, on a thread of its own. Every call here is for the
 * engine's thread.
 */
class Player {
public:
    /**
     * What it writes (its settings and progress) goes to `saveDir`; its
     * sound goes to `mixer`, if there's one, which must outlive the player.
     * Its Options screen chooses from `modes`; it's told it runs on
     * `machine`.
     */
    Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer = nullptr,
           x86::DisplayModeChoice modes = {}, const HostedMachine &machine = {});
    /** Stops the game and waits for its thread. */
    ~Player() = default;

    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /** Request acknowledged worker suspension, or release it. */
    bool pause(bool suspend) { return _program.pause(suspend); }
    /**
     * Queues an input event for the game (mouse movement as relative
     * movement, buttons, the wheel, keys); the game takes it at its next
     * frame or when it looks for a message and finds none.
     */
    void input(const Event &event) { _program.input(event); }
    /**
     * The newest frame shown, as 0xAARRGGBB.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height);
    /** Whether the frame taken last has a card's look already (System::setFrameLooked). */
    bool frameLooked() const { return _frameLooked; }
    /** How many frames the game has shown (flipped) so far. */
    uint64_t framesShown() { return _program.framesShown(); }
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise; empty if it was stopped by the player.
     */
    bool finished(bool &ended, std::string &error) { return _program.finished(ended, error); }
    /** What the program has written (its debug messages) since last asked, up to 1 MB. */
    std::string takeOutput() { return _program.takeOutput(); }

private:
    Error work(); // on the game's thread

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    audio::Mixer *_mixer;
    x86::DisplayModeChoice _modes;
    HostedMachine _machine;
    // Last: stopped, and its thread joined, before the rest goes.
    x86::HostedProgram _program;
    bool _frameLooked = false; // frameLooked's, on the thread that takes frames
};

} // namespace reluva::netimmerse::alphateam
