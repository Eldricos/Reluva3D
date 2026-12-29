// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/joystick.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::surfacethunder {

class GameProcess;

/**
 * Battleship: Surface Thunder played: its program (GameProcess) run on a
 * thread of its own, since its main loop never hands back control. The
 * engine's thread passes it events and takes its frames; every call here
 * is for the engine's thread.
 */
class Player {
public:
    /**
     * What it writes (its settings and saved games) goes to `saveDir`; its
     * sound goes to `mixer`, if there's one, which must outlive the player.
     * With a `network` that can open sockets, the game's network play goes
     * over it, through DirectPlay's stand-in.
     */
    Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer = nullptr,
           x86::DirectPlay::Network network = {});
    /** Stops the game and waits for its thread. */
    ~Player();

    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /**
     * Queues an input event for the game: the pointer's place in its
     * picture, buttons, the wheel and keys. The game takes it at its next
     * frame, or when it looks for a message and finds none.
     */
    void input(const Event &event);
    /**
     * Controller `index` (below x86::Joysticks::kConnectable) as it is now,
     * or unplugged (nullptr): offered to the game as a DirectInput
     * joystick (x86::Joysticks::fromGamepad), taken as its input is.
     */
    void gamepad(int index, const GamepadState *pad);
    /**
     * The newest frame shown, as 0xAARRGGBB.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height);
    /** How many frames the game has shown so far. */
    uint64_t framesShown();
    /** Whether the game shows the system's mouse pointer (ShowCursor), as of its last frame. */
    bool pointerShown();
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise; empty if it was stopped by the player.
     */
    bool finished(bool &ended, std::string &error);
    /** What the program has written (its debug messages) since last asked, up to 1 MB. */
    std::string takeOutput();

private:
    void work();
    void drain();     // on the game's thread: applies the queued input
    void offerPads(); // on the game's thread: passes on the controllers

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    audio::Mixer *_mixer;
    x86::DirectPlay::Network _network;
    GameProcess *_game = nullptr; // the game thread's, while it runs
    std::thread _thread;
    std::mutex _mutex;
    std::deque<Event> _events;
    // The controllers as the engine last gave them, and (on the game's
    // thread) as the game has been given them.
    struct Pad {
        bool connected = false;
        GamepadState state;
        bool given = false;
        std::string givenName;
    };
    std::array<Pad, x86::Joysticks::kConnectable> _pads;
    // When each key and mouse button held was pressed (keys by their code,
    // the buttons as 0x10000 + button), on the game's thread.
    std::map<uint32_t, std::chrono::steady_clock::time_point> _pressedAt;
    std::vector<uint32_t> _frame;
    int _width = 0;
    int _height = 0;
    uint64_t _frameNumber = 0;
    uint64_t _frameTaken = 0;
    bool _pointerShown = true;
    std::chrono::steady_clock::time_point _nextFrame{}; // the earliest the next frame may be shown
    bool _stopping = false;
    bool _finished = false;
    bool _ended = false;
    std::string _error;
    std::string _output;
};

} // namespace reluva::surfacethunder
