// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "engines/ikusa/galaxyangel/host/controls.h"
#include "engines/ikusa/galaxyangel/host/resumer.h"

#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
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
     * @param saveDir Where what it writes (its saved games) goes.
     * @param settings The game's, for what the player has bound to each control.
     * @param mixer For its sound, if there's one, which must outlive the player.
     * @param resume The saved game to load as it starts, by its row in the game's list; 0 for none.
     */
    Player(std::filesystem::path gameDir, std::filesystem::path saveDir,
           const std::map<std::string, std::string> &settings, audio::Mixer *mixer = nullptr, int resume = 0);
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
    /** The controller as it is now, null if there's none. */
    void gamepad(const GamepadState *pad);
    /** Whether the saved game is still being loaded: no frame is given till then, nor input taken. */
    bool isResuming();
    /** Whether the program shows Windows' own pointer, rather than draw one. */
    bool showsPointer();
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
    void connectControls();
    bool resume(); // what loads the saved game, as a frame is shown; false once that's done

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    audio::Mixer *_mixer;
    // The game thread's: the controls, the loading of a saved game, its next frame's time, and the game while it runs.
    Controls _controls;
    std::optional<Resumer> _resumer;
    bool _pressed = false; // its click, till the next frame
    Clock::time_point _nextFrame;
    Clock::time_point _nextLook; // at the input, if none waits
    GameProcess *_game = nullptr;
    std::thread _thread;
    std::mutex _mutex; // guards what follows, and _game's being set
    std::deque<Event> _events;
    std::optional<GamepadState> _pad;
    bool _resuming = false;
    bool _showsPointer = true;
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
