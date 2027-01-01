// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/events.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/pause_gate.h"
#include "engines/hasbroclassic/formats/saves.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace reluva::hasbroclassic {

class GameProcess;
class Resuming;

/**
 * Parker Brothers Classic Card Games played: its program (GameProcess) on
 * a thread of its own, as its main loop never hands back control. The
 * engine's thread passes it events and takes its pictures; every call here
 * is for the engine's thread.
 */
class Player {
public:
    /** The picture's size: the screen the program is set to play on. */
    static constexpr int kWidth = 800;
    static constexpr int kHeight = 600;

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
     * For runs that repeat exactly, as tests need: the program's
     * milliseconds become the instructions run over `instructionsPerMs`,
     * and one more for each wait with every thread idle, and its date is
     * fixed, as it deals by the clock. Before start().
     */
    void setFixedClock(uint64_t instructionsPerMs) { _instructionsPerMs = instructionsPerMs; }
    /**
     * Has each turn of the program's main loop take a step of its
     * animations, with no waiting: as fast as it can be played, for tests
     * of whole games. Before start().
     */
    void setHurried() { _hurried = true; }
    /** Leaves the CD out, so that a run is the same with its files there or not. Before start(). */
    void setWithoutCd() { _withCd = false; }
    /** Leaves out the movies the program begins with. Before start(). */
    void setSkipOpeningMovies() { _skipOpeningMovies = true; }
    /**
     * Goes on with a saved game (Resuming), whose files are to be where
     * the program will look for them: until it's loaded nothing is shown
     * and no input is taken. finished() says if it can't be. Before start().
     * @param player Its player's number in the program's list.
     */
    void setSavedGame(SavedGame save, int player);
    /**
     * Called on the game's thread each time it is about to take the input
     * queued, with the program's milliseconds and the picture: input given
     * from it lands at the same point of every run on a fixed clock. It
     * returns false to stop the game. Before start().
     */
    void setOnTurn(std::function<bool(uint32_t ms, const std::vector<uint32_t> &picture)> onTurn) {
        _onTurn = std::move(onTurn);
    }
    /**
     * Play over the network: where DirectPlay's sessions are played, and the
     * machine's sockets, by which the program finds its address. Without,
     * it has no network. Before start().
     */
    void setNetwork(x86::DirectPlay::Network network, std::shared_ptr<net::Sockets> sockets) {
        _network = std::move(network);
        _sockets = std::move(sockets);
    }
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /**
     * Queues an input event (the pointer where it is in the picture,
     * buttons, keys); the game takes it when it next looks for a message
     * and finds none.
     */
    void input(const Event &event);
    /**
     * Holds the game where it is, for the launcher's pause: the program's
     * threads stop at their next change-over, and its clock with them. The
     * buttons and keys held are let go first, as their releases during the
     * pause never come.
     * @return False if it didn't stop within `timeout`, isn't running, or is
     *         in a session on the network, which wouldn't wait for it.
     */
    bool suspend(std::chrono::milliseconds timeout);
    /** Whether it hosts or has joined a game on the network. */
    bool inSession();
    /** Lets the game go on after suspend(). */
    void resume();
    /**
     * The newest picture, kWidth x kHeight, 0xAARRGGBB.
     * @return False, leaving `pixels` alone, if there's none newer than the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels);
    /** Whether the program shows Windows' own pointer over the picture; not where it draws one. */
    bool pointerShown();
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise, or, if it exited with
     *        a code other than 0, what its last message box said; empty if
     *        the player stopped it, or it quit.
     */
    bool finished(bool &ended, std::string &error);

private:
    void work();
    // Under the lock: releases queued for the keys and buttons held.
    void letGo();
    // On the game's thread: the screen as it is now kept for the engine, if
    // it has changed, and `since` has passed since the last was kept.
    void keepPicture(std::chrono::milliseconds since);
    // On the game's thread: the queued input given to the program.
    void drain();
    // On the game's thread: a turn towards the saved game; false while it isn't loaded.
    bool resumed();

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    audio::Mixer *_mixer;
    std::function<void(GameProcess &)> _setup;
    x86::DirectPlay::Network _network;
    std::shared_ptr<net::Sockets> _sockets;
    uint64_t _instructionsPerMs = 0;
    audio::SoundHandle _sound = audio::kNoSound;
    bool _withCd = true;
    bool _hurried = false;
    bool _skipOpeningMovies = false;
    std::unique_ptr<Resuming> _resuming; // the game thread's, until the saved game is loaded
    std::atomic<uint32_t> _ahead{0};     // milliseconds the program's clock has been moved on by meanwhile
    std::string _resumeError;            // the game thread's
    std::function<bool(uint32_t, const std::vector<uint32_t> &)> _onTurn;
    GameProcess *_game = nullptr; // the game thread's, while it runs
    // The game thread's: the number of the frame kept last, and when.
    uint64_t _keptNumber = 0;
    std::chrono::steady_clock::time_point _keptAt;
    std::chrono::steady_clock::time_point _turnedAt; // when its main loop last looked for a message
    std::thread _thread;

    std::mutex _mutex; // guards what follows
    std::deque<Event> _events;
    std::vector<uint32_t> _frame;
    bool _fresh = false;
    bool _pointerShown = true;
    std::shared_ptr<x86::PauseGate> _pause; // the program's, from when it's made
    std::set<uint32_t> _keysHeld;
    std::set<MouseButton> _buttonsHeld;
    int _pointerX = 0;
    int _pointerY = 0;
    bool _stopping = false;
    bool _finished = false;
    bool _ended = false;
    std::string _error;
    std::string _lastMessage;
};

} // namespace reluva::hasbroclassic
