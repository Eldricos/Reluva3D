// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::ikusa::galaxyangel {

class GameProcess;

/**
 * Galaxy Angel played: its program (GameProcess) run on a thread of its
 * own, since its main loop never hands back control. The engine's thread
 * passes it events and takes its frames; every call here is for the
 * engine's thread.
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

    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /**
     * Queues an input event for the game (the pointer where it is in the
     * game's picture, buttons, keys); the game takes it at its next frame
     * or when it looks for a message and finds none.
     */
    void input(const Event &event);
    /**
     * The newest frame shown, as 0xAARRGGBB.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height);
    /**
     * Whether the program has stopped.
     * @param error Set to why, unless it ended by itself or was stopped by the player.
     */
    bool finished(std::string &error);
    /** What the program has written (its debug messages), as UTF-8, since last asked, up to 1 MB. */
    std::string takeOutput();
    /**
     * Stops the program, its clock with it, at its next safe point
     * (`suspend`), or lets it go on: System::setPauseHandshake's.
     * @return Whether it stopped, or went on; a program not running counts as gone on, never as stopped.
     */
    bool pause(bool suspend);

private:
    using Clock = std::chrono::steady_clock;

    void work();
    void drain(); // on the game's thread: applies the queued input

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    audio::Mixer *_mixer;
    // The game thread's: what's held, its next frame's time, and the game while it runs.
    std::vector<std::pair<uint32_t, uint32_t>> _heldKeys; // virtual key, scan code
    std::array<bool, 3> _heldButtons{};                   // left, right, middle
    Clock::time_point _nextFrame;
    GameProcess *_game = nullptr;
    std::thread _thread;
    std::mutex _mutex; // guards what follows, and _game's being set
    std::deque<Event> _events;
    std::vector<uint32_t> _frame;
    int _width = 0;
    int _height = 0;
    bool _frameNew = false;
    bool _stopping = false;
    bool _finished = false;
    std::string _error;
    std::string _output;
};

} // namespace reluva::ikusa::galaxyangel
