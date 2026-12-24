// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/frame_pacer.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/pause_gate.h"
#include "emulation/x86/winsock.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace reluva::audio {
class Mixer;
} // namespace reluva::audio

namespace reluva::stacademy {

class GameProcess;
struct CommandTurn;

/** A picture the program has shown. */
struct Picture {
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels; ///< 0xaarrggbb, row by row from the top.
};

/**
 * The game played: its program (GameProcess) on a thread of its own, as
 * its loop never hands back control. The engine's thread passes it events
 * and takes its frames; every call here is for the engine's thread.
 */
class Player {
public:
    /**
     * What it writes goes to `saveDir`; its sound goes to `mixer`, if
     * there's one, which must outlive the player.
     */
    Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer = nullptr);
    /** Stops the game and waits for its thread. */
    ~Player();

    /**
     * Called on the game's thread with the process set up, before the
     * program loads: for tools to watch it. Before start().
     */
    void setSetup(std::function<void(GameProcess &)> setup) { _setup = std::move(setup); }
    /**
     * For runs that repeat: the program's milliseconds become the
     * instructions run over `instructionsPerMs`, moved on by each wait with
     * every thread idle and by the frame rate's limit, and its date is
     * fixed. Before start().
     */
    void setFixedClock(uint64_t instructionsPerMs) { _instructionsPerMs = instructionsPerMs; }
    /**
     * Called on the game's thread each time it is about to take the input
     * queued, with the program's milliseconds and the picture. It returns
     * false to stop the game. Before start().
     */
    void setOnTurn(std::function<bool(uint32_t ms, const Picture &picture)> onTurn) { _onTurn = std::move(onTurn); }
    /** The program played (GameProcess), kProgram unless set. Before start(). */
    void setProgram(std::string program) { _program = std::move(program); }
    /** At most `framesPerSecond` frames a second, 60 unless set. Before start(). */
    void setFrameRate(int framesPerSecond) { _framesPerSecond = framesPerSecond; }
    /** Continues saved game `slot` (savedMissions()), past the opening films. Before start(). */
    void setResumeSlot(int slot) { _resumeSlot = slot; }
    /** The commands (game/controls.h) the game's own keys no longer give. Before start(). */
    void setTakenCommands(std::set<int> commands) { _taken = std::move(commands); }
    /** The network for the game's play over one; none unless set. Before start(). */
    void setNetwork(x86::Winsock::Options network) { _network = std::move(network); }
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /** Queues an input event: keys, the mouse's movement and its buttons. */
    void input(const Event &event);
    /** Whether the game is taking commands, rather than showing a menu or a film. */
    bool inPlay();
    /**
     * Whether a menu of the bridge's is open in play: the typed keys are
     * its own then.
     */
    bool submenuOpen();
    /**
     * Has the game do a command once, in play. With a menu of the bridge's
     * open, it does instead what the key `typedCode` does there, if anything.
     */
    void press(int command, int typedCode);
    /** The commands held down from now on, in place of those before. A new one is done at least once. */
    void hold(const std::set<int> &commands);
    /**
     * Game controller `index` (0 or 1) now, offered to the game as that
     * joystick; nullptr when none is connected.
     */
    void gamepad(int index, const GamepadState *pad);
    /** Whether the game is in a network game, or looking for one. */
    bool networked();
    /**
     * Holds the game where it is, for the launcher's pause: the program's
     * threads stop at their next change-over, and its clock with them. The
     * keys and buttons held are let go first, as their releases during the
     * pause never come.
     * @return False if it didn't stop within `timeout`, isn't running, or is
     *         networked(): the others' game would go on without it.
     */
    bool suspend(std::chrono::milliseconds timeout);
    /** Lets the game go on after suspend(). */
    void resume();
    /** The newest picture; false, leaving `picture` alone, if none was shown since the last asked for. */
    bool frame(Picture &picture);
    /** Waits until there's a picture frame() hasn't given, or the game has ended, for at most `most`. */
    void waitForFrame(std::chrono::milliseconds most);
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise, or, if it exited, what
     *        its last message box said; empty if it quit, or was stopped.
     */
    bool finished(bool &ended, std::string &error);

private:
    // One of the program's inputs to give it.
    struct Input {
        enum class Kind { kMove, kButton, kKey } kind = Kind::kMove;
        float moveX = 0;
        float moveY = 0;
        int button = 0;
        uint32_t virtualKey = 0;
        uint32_t scan = 0;
        bool down = false;
    };
    struct Pad {
        bool connected = false;
        GamepadState state;
        bool given = false; // the game thread's, and the name
        std::string givenName;
    };

    // Each on the game's thread.
    void work();
    void shown(int width, int height, const std::vector<uint32_t> &pixels);
    void pace();
    void drain(); // the queued input given to the program
    CommandTurn commandsDue(bool heldDue);
    void skipFilms(uint32_t now);
    void offerPads();
    void queue(const Input &input); // with _mutex held

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    std::string _program;
    audio::Mixer *_mixer;
    std::function<void(GameProcess &)> _setup;
    std::function<bool(uint32_t, const Picture &)> _onTurn;
    uint64_t _instructionsPerMs = 0;
    int _framesPerSecond = 60;
    int _resumeSlot = -1;
    x86::Winsock::Options _network;
    std::set<int> _taken;
    GameProcess *_game = nullptr; // the game thread's, while it runs
    std::thread _thread;

    // The game thread's:
    Picture _picture; // kept only for _onTurn
    FramePacer _pacer;
    std::atomic<uint64_t> _addedMs{0}; // the fixed clock's, besides instructions
    uint32_t _drainedAt = 0;           // in the program's milliseconds, as the next
    bool _buttonGiven = false;
    uint32_t _buttonGivenAt = 0;
    float _moveX = 0; // fractions of a pixel not given yet
    float _moveY = 0;
    uint32_t _commandsAt = 0; // when it last took commands
    bool _skipping = false;   // on its way to a saved game
    uint32_t _skippedAt = 0;

    std::mutex _mutex; // guards what follows
    std::condition_variable _changed;
    std::deque<Input> _inputs;
    std::map<uint32_t, uint32_t> _keysHeld; // virtual key to scan code
    std::array<bool, 3> _buttonsHeld{};
    std::deque<std::pair<int, int>> _pressed; // commands, and their typed keys' codes
    std::set<int> _held;
    std::set<int> _newlyHeld; // not done yet
    bool _inPlay = false;
    bool _submenu = false;
    std::array<Pad, x86::Joysticks::kConnectable> _pads;
    Picture _frame;
    bool _fresh = false;
    std::shared_ptr<x86::PauseGate> _pause; // the program's, from when it's made
    bool _stopping = false;
    bool _finished = false;
    bool _ended = false;
    std::string _error;
    std::string _lastMessage;
};

} // namespace reluva::stacademy
