// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/pause_gate.h"

#include <chrono>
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
#include <vector>

namespace reluva::achievements {
class Session;
} // namespace reluva::achievements

namespace reluva::audio {
class Mixer;
} // namespace reluva::audio

namespace reluva::scoobydoo {

class GameProcess;
class MysteryProgress;

/**
 * Jinx at the Sphinx played: its program (GameProcess) on a thread of its
 * own, as its message loop never hands back control. The engine's thread
 * passes it events and takes its frames; every call here is for the
 * engine's thread.
 */
class Player {
public:
    /** The picture's size: the program's frame window fills the screen. */
    static constexpr int kWidth = 640;
    static constexpr int kHeight = 480;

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
     * and one more for each wait with every thread idle; its date and time
     * zone are fixed, as its C runtime seeds `rand` from the date
     * (0x461fcf). Before start().
     */
    void setFixedClock(uint64_t instructionsPerMs) { _instructionsPerMs = instructionsPerMs; }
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
     * Has `session`, which must outlive the player, judge the game as it
     * goes, on the game's thread. Before start().
     */
    void setAchievements(achievements::Session *session) { _achievements = session; }
    /** Called on the game's thread each time the game is judged, for tools. Before start(). */
    void setOnJudged(std::function<void(const MysteryProgress &)> onJudged) { _onJudged = std::move(onJudged); }
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /**
     * Queues an input event (the pointer where it is in the picture,
     * buttons, keys); the game takes it when it next finds no message.
     */
    void input(const Event &event);
    /**
     * Holds the game where it is, for the launcher's pause: the program's
     * threads stop at their next change-over, and its clock with them.
     * The buttons and keys held are let go first, as their releases
     * during the pause never come.
     * @return False if it didn't stop within `timeout`, or isn't running.
     */
    bool suspend(std::chrono::milliseconds timeout);
    /** Lets the game go on after suspend(). */
    void resume();
    /**
     * The picture, kWidth x kHeight, 0x00rrggbb.
     * @return False, leaving `pixels` alone, if nothing was drawn since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels);
    /**
     * The Windows cursor the program shows over the picture, as its
     * resource number (IDC_ARROW is 32512), or 0 for none: where the game
     * draws its own pointer, it sets none.
     */
    uint32_t cursor();
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise, or, if it exited, what
     *        its last message box said (the program shows one for what
     *        stops it); empty if the player stopped it, or it quit.
     */
    bool finished(bool &ended, std::string &error);

private:
    // A window's client area as last drawn, in the program's memory.
    struct Drawn {
        const uint32_t *pixels = nullptr;
        int width = 0;
        int height = 0;
    };

    void work();
    // On the game's thread: what achievements are judged by, followed from here on.
    void follow(GameProcess &game);
    void judge(uint32_t ms);
    // On the game's thread: the picture made again from every window
    // shown, parents under their children.
    void compose();
    // On the game's thread: the queued input given to the program, `idle`
    // when it has found no message.
    void drain(bool idle);

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    audio::Mixer *_mixer;
    std::function<void(GameProcess &)> _setup;
    uint64_t _instructionsPerMs = 0;
    std::function<bool(uint32_t, const std::vector<uint32_t> &)> _onTurn;
    achievements::Session *_achievements = nullptr;
    std::function<void(const MysteryProgress &)> _onJudged;
    std::unique_ptr<MysteryProgress> _progress; // the game thread's, while its program is followed
    uint32_t _judgedAt = 0;                     // the program's milliseconds
    GameProcess *_game = nullptr;               // the game thread's, while it runs
    std::map<uint32_t, Drawn> _windows;         // the game thread's
    std::vector<uint32_t> _picture;             // the game thread's
    // The game thread's: a button or key was given that the game hasn't
    // polled for yet (it keeps only the latest state, LazyPollInputStrategy
    // at 0x431610, and polls when it finds no message).
    bool _changeNotPolled = false;
    uint32_t _changeTakenAt = 0; // the program's milliseconds when it had
    std::thread _thread;

    std::mutex _mutex; // guards what follows
    std::deque<Event> _events;
    std::vector<uint32_t> _frame;
    bool _fresh = false;
    uint32_t _cursor = 32512;               // IDC_ARROW, until the program has had its say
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

} // namespace reluva::scoobydoo
