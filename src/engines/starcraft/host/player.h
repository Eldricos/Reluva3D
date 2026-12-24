// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/pause_gate.h"
#include "emulation/x86/winsock.h"

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::starcraft {

class GameProcess;

/**
 * The game played: its program (GameProcess) run on a thread of its own,
 * since its main loop never hands back control. Every call here is for the
 * engine's thread.
 */
class Player {
public:
    /** `mixer` plays the sound; may be null, and outlives the player. The folders and the network are GameProcess's. */
    Player(std::filesystem::path install, std::filesystem::path cd, std::filesystem::path saveFolder,
           audio::Mixer *mixer, x86::Winsock::Options network = {});
    /** Closes the game's window and waits for it to end; stops it if it hasn't in a few seconds. */
    ~Player();

    /** Called on the game's thread before the program is loaded; for tools. Before start(). */
    void setSetup(std::function<void(GameProcess &)> setup) { _setup = std::move(setup); }
    /** Loads and runs the program; call once. */
    void start();
    /** Queues a key, or the mouse's place in the picture and its buttons, for the game. */
    void input(const Event &event);
    /** Holds the program where it is, with every key and button let go; false if it doesn't stop within `timeout`. */
    bool suspend(std::chrono::milliseconds timeout);
    void resume();
    /** The newest picture, as 0xAARRGGBB; false, changing nothing, if there's none since the last asked for. */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height);
    /** Waits for a picture not yet taken, or for the game's end, for at most `most`. */
    void waitForFrame(std::chrono::milliseconds most);
    /** Whether Windows' pointer is shown; the game draws its own. */
    bool pointerShown();
    /** Whether the game's keys are commands (GameProcess::takesCommands), as of the last input it took. */
    bool takesCommands();
    /** Whether it's on the network (GameProcess::onNetwork), as of the last input it took. */
    bool onNetwork();
    /**
     * Whether the program has stopped.
     * @param error Set to why, if it didn't end as it should: the last message it showed, or what the emulator
     *        couldn't do; else empty.
     */
    bool finished(std::string &error);

private:
    void work();
    void drain(); // on the game's thread: gives it the queued input
    void give(const Event &event);
    void releaseHeld();

    std::filesystem::path _install;
    std::filesystem::path _cd;
    std::filesystem::path _saveFolder;
    audio::Mixer *_mixer;
    x86::Winsock::Options _network;
    std::function<void(GameProcess &)> _setup;
    std::thread _thread;
    // The game thread's own.
    std::map<uint32_t, uint32_t> _heldKeys; // virtual key to scan code
    std::array<bool, 3> _heldButtons{};
    bool _closeSent = false;

    std::mutex _mutex; // guards what follows
    std::condition_variable _changed;
    GameProcess *_game = nullptr; // while it runs
    std::shared_ptr<x86::PauseGate> _gate;
    std::deque<Event> _events;
    std::vector<uint32_t> _frame;
    int _width = 0;
    int _height = 0;
    bool _fresh = false;
    bool _pointerShown = true;
    bool _takesCommands = false;
    bool _onNetwork = false;
    bool _closing = false;
    bool _stopping = false;
    bool _finished = false;
    std::string _lastMessage;
    std::string _error;
};

} // namespace reluva::starcraft
