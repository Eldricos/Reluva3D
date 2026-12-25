// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/joystick.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace reluva::achievements {
class Session;
} // namespace reluva::achievements

namespace reluva::audio {
class Mixer;
}

namespace reluva::legoisland {

class GameProcess;
class IslandProgress;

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
 * LEGO Island played: its program (GameProcess) run on a thread of its own,
 * since its main loop never hands back control. The engine's thread passes
 * it events and takes its frames; every call here is for the engine's
 * thread.
 */
class Player {
public:
    /**
     * What it writes (its saved games) goes to `saveDir`; its sound goes to
     * `mixer`, if there's one, which must outlive the player.
     */
    Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer = nullptr);
    /** Stops the game and waits for its thread. */
    ~Player();

    /**
     * What to judge by how the player registered is getting on, on the
     * game's thread, once for each frame. While it is played fair, so is
     * the game (GameProcess::setFairPlay).
     * @param session May be null. It must outlive this; set it before start().
     */
    void setAchievements(achievements::Session *session) { _achievements = session; }
    /** One of the program's registry settings (GameProcess::setSetting); before start. */
    void setSetting(const std::string &name, const std::string &value) { _settings.emplace_back(name, value); }
    /** Whether the player turns by time (GameProcess::setTurningByTime); before start. */
    void setTurningByTime(bool on) { _turningByTime = on; }
    /** Whether the game is told of a joystick, which the input's joystick events move; before start. */
    void setJoystick(bool present) { _joystick = present; }
    /** Whether the 3D is drawn on the GPU (DirectX::DrawThreads::kGpu); before start. */
    void setGpu(bool on) { _gpu = on; }
    /** At most so many frames a second (0: as many as it draws); before start. */
    void setFrameRate(int framesPerSecond) { _pacer.setRate(framesPerSecond); }
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /**
     * Queues an input event for the game (the pointer where it is in the
     * game's picture, buttons, the wheel, keys); the game takes it at its
     * next frame or when it looks for a message and finds none.
     */
    void input(const Event &event);
    /**
     * The newest frame shown, as 0xAARRGGBB.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height);
    /** How many frames the game has shown so far. */
    uint64_t framesShown();
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise; empty if it was stopped by the player.
     */
    bool finished(bool &ended, std::string &error);
    /** What the program has written (its debug messages) since last asked, up to 1 MB. */
    std::string takeOutput();
    /**
     * Stops the program, its clock with it, at its next safe point
     * (`suspend`), or lets it go on: System::setPauseHandshake's.
     * @return Whether it stopped, or went on; a program not running counts as gone on, never as stopped.
     */
    bool pause(bool suspend);

private:
    void work();
    // On the game's thread:
    void drain(); // applies the queued input
    void judge();

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    audio::Mixer *_mixer;
    achievements::Session *_achievements = nullptr;
    std::unique_ptr<IslandProgress> _progress; // the game thread's, while it runs
    bool _joystick = false;
    x86::Joysticks::State _pad;                           // the joystick as its events have left it
    std::vector<std::pair<uint32_t, uint32_t>> _heldKeys; // the game thread's: virtual key, scan code
    std::array<bool, 3> _heldButtons{};                   // the game thread's: left, right, middle
    bool _gpu = false;
    bool _turningByTime = true;
    std::vector<std::pair<std::string, std::string>> _settings;
    FramePacer _pacer;            // the game thread's
    GameProcess *_game = nullptr; // the game thread's, while it runs
    std::thread _thread;
    std::mutex _mutex;
    std::deque<Event> _events;
    std::vector<uint32_t> _frame;
    int _width = 0;
    int _height = 0;
    uint64_t _frameNumber = 0;
    uint64_t _frameTaken = 0;
    bool _stopping = false;
    bool _finished = false;
    bool _ended = false;
    std::string _error;
    std::string _output;
};

} // namespace reluva::legoisland
