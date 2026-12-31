// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/hosted_program.h"
#include "engines/hosted_machine.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::legoisland {

class GameProcess;

/**
 * Holds frames to a rate: when each may be shown. A frame that came late
 * doesn't make the next ones hurry.
 */
class FramePacer {
public:
    /** The clock it paces by. */
    using Clock = std::chrono::steady_clock;

    /** At most so many frames a second; 0 (the default), no limit. */
    void setRate(int framesPerSecond) { _rate = framesPerSecond; }
    /** When the frame ready at `now` may be shown: `now`, or later. */
    Clock::time_point next(Clock::time_point now);

private:
    int _rate = 0;
    Clock::time_point _next;
};

/**
 * LEGO Island played: its program (GameProcess) run by x86::HostedProgram,
 * on a thread of its own. Every call here is for the engine's thread.
 */
class Player {
public:
    /**
     * What it writes (its saved games) goes to `saveDir`; its sound goes to
     * `mixer`, if there's one, which must outlive the player.
     */
    Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer = nullptr);
    /** Stops the game and waits for its thread. */
    ~Player() = default;

    /** One of the program's registry settings (GameProcess::setSetting); before start. */
    void setSetting(const std::string &name, const std::string &value) { _settings.emplace_back(name, value); }
    /** Whether the player turns by time (GameProcess::setTurningByTime); before start. */
    void setTurningByTime(bool on) { _turningByTime = on; }
    /** Whether the game is told of a joystick, which the input's joystick events move; before start. */
    void setJoystick(bool present) { _joystick = present; }
    /** Whether the 3D is drawn on the GPU (DirectX::DrawThreads::kGpu); before start. */
    void setGpu(bool on) { _gpu = on; }
    /** On the GPU, each pixel as this many samples each way (DirectX::supersampling); before start. */
    void setSupersampling(int k) { _supersampling = k; }
    /** Its 16 bits dithered where it asks (DirectX::dither); before start. */
    void setDither(bool on) { _dither = on; }
    /** Whether frames say which pixels the GPU drew (DirectX::markDrawn); before start. */
    void setMarking(bool on) { _marking = on; }
    /** At most so many frames a second (0: as many as it draws); before start. */
    void setFrameRate(int framesPerSecond) { _pacer.setRate(framesPerSecond); }
    /** The processor and Windows the program is told of (GameProcess's); before start. */
    void setMachine(const HostedMachine &machine) { _machine = machine; }
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /**
     * Queues an input event for the game (the pointer where it is in the
     * game's picture, buttons, the wheel, keys); the game takes it at its
     * next frame or when it looks for a message and finds none.
     */
    void input(const Event &event) { _program.input(event); }
    /**
     * The newest frame shown; with supersampling, its samples too, and the
     * gamma ramp left to the window (DirectX::presentDetail).
     * @return False, leaving `out` alone, if none was shown since the last asked for.
     */
    bool frame(x86::HostedProgram::Frame &out);
    /** How many frames the game has shown so far. */
    uint64_t framesShown() { return _program.framesShown(); }
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise; empty if it was stopped by the player.
     */
    bool finished(bool &ended, std::string &error) { return _program.finished(ended, error); }
    /** What the program has written (its debug messages) since last asked, up to 1 MB. */
    std::string takeOutput() { return _program.takeOutput(); }
    /**
     * Stops the program, its clock with it, at its next safe point
     * (`suspend`), or lets it go on: System::setPauseHandshake's.
     * @return Whether it stopped, or went on; a program not running counts as gone on, never as stopped.
     */
    bool pause(bool suspend) { return _program.pause(suspend); }

private:
    Error work(); // on the game's thread

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    audio::Mixer *_mixer;
    bool _joystick = false;
    bool _gpu = false;
    int _supersampling = 1;
    bool _dither = false;
    bool _marking = false;
    bool _turningByTime = true;
    std::vector<std::pair<std::string, std::string>> _settings;
    HostedMachine _machine;
    FramePacer _pacer; // the game thread's
    // Last: stopped, and its thread joined, before the rest goes.
    x86::HostedProgram _program;
};

} // namespace reluva::legoisland
