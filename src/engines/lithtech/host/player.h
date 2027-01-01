// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/pause_gate.h"
#include "engines/lithtech/controls.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace reluva::x86 {
class Win32Process;
} // namespace reluva::x86

namespace reluva::audio {
class Mixer;
} // namespace reluva::audio

namespace reluva::lithtech {

class GameProcess;

/**
 * Mini Golf Master 2 played: its program (GameProcess) on a thread of its
 * own, as its main loop never hands back control. The engine's thread
 * passes it events and takes its frames; every call here is for the
 * engine's thread.
 */
class Player {
public:
    /**
     * What the game writes goes to `saveDir`; its sound goes to `mixer`,
     * if there's one, which must outlive the player.
     */
    Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer = nullptr);
    /**
     * Has the game quit, so that it saves its settings, and waits for its
     * thread; stops it if it hasn't ended in a few seconds.
     */
    ~Player();

    /**
     * Called on the game's thread with the process set up, before the
     * program loads: for tools to watch it. Before start().
     */
    void setSetup(std::function<void(GameProcess &)> setup) { _setup = std::move(setup); }
    /**
     * For runs that repeat exactly: the program's milliseconds become the
     * instructions run over `instructionsPerMs`, and one more for each wait
     * with every thread idle, and its date is fixed. Before start().
     */
    void setFixedClock(uint64_t instructionsPerMs) { _instructionsPerMs = instructionsPerMs; }
    /**
     * Called on the game's thread at each frame shown, before the input
     * waiting is given: input queued from it lands at the same frame of
     * every run. Before start().
     */
    void
    setOnFrame(std::function<void(uint64_t number, const std::vector<uint32_t> &pixels, int width, int height)> f) {
        _onFrame = std::move(f);
    }
    /** The controls chosen in Game Controls. Before start(). */
    void setControls(const std::map<std::string, std::string> &settings) { _controls.configure(settings); }
    /** Whether the game has the controller as its joystick too (it has). Before start(). */
    void setJoystick(bool on) { _joystick = on; }
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /**
     * Queues an input event: keys, buttons, and the mouse's movement, which
     * is all the game takes of it. The game gets them at its next frame.
     */
    void input(const Event &event);
    /**
     * The controller as it is now, or none (nullptr): for the controls
     * chosen, and as the game's joystick. It looks for a joystick only as
     * it starts: call it before start() for the first time.
     */
    void gamepad(const GamepadState *pad);
    /**
     * Holds the game where it is, for the launcher's pause: the program's
     * threads stop at their next change-over, and its clock with them. The
     * keys and buttons held are let go first, as their releases during the
     * pause never come.
     * @return False if it didn't stop within `timeout`, or isn't running.
     */
    bool suspend(std::chrono::milliseconds timeout);
    /** Lets the game go on after suspend(). */
    void resume();
    /**
     * The newest frame shown, 0x00rrggbb.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height);
    /** Waits until there's a frame not yet taken, or the game ends, for at most `most`. */
    void waitForFrame(std::chrono::milliseconds most);
    /**
     * Whether the program has stopped.
     * @param error Set to why, if it failed, or to what its last message
     *        box said (it shows one for what stops it); empty if it quit.
     */
    bool finished(std::string &error);

private:
    void work();
    // On the game's thread: waits until the next frame is due.
    void pace();
    // On the game's thread: the queued input given to the program.
    void drain();
    void letGo();   // under _mutex: releases queued for what's held
    void givePad(); // under _mutex: the game's joystick made the controller's
    void move(x86::Win32Process &process, float across, float down);
    bool _joystick = true;

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    audio::Mixer *_mixer;
    std::function<void(GameProcess &)> _setup;
    std::function<void(uint64_t, const std::vector<uint32_t> &, int, int)> _onFrame;
    uint64_t _instructionsPerMs = 0;
    // The game thread's.
    GameProcess *_game = nullptr;
    double _nextFrame = 0; // when it's due, in the program's milliseconds
    float _moveX = 0;      // parts of a pixel not passed on yet
    float _moveY = 0;
    Controls _controls;
    std::thread _thread;

    std::mutex _mutex;                // guards what follows, and _game's being there
    std::condition_variable _changed; // a frame shown, or the game ended
    std::deque<Event> _events;
    std::set<uint32_t> _keysHeld;
    std::set<MouseButton> _buttonsHeld;
    std::optional<GamepadState> _pad;
    std::shared_ptr<x86::PauseGate> _pause;
    std::vector<uint32_t> _frame;
    int _width = 0;
    int _height = 0;
    bool _fresh = false;
    bool _closing = false;
    bool _stopping = false;
    bool _finished = false;
    std::string _error;
    std::string _lastMessage;
};

} // namespace reluva::lithtech
