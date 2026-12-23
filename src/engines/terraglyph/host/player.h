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
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace reluva::audio {
class Mixer;
} // namespace reluva::audio

namespace reluva::terraglyph {

class GameProcess;

/**
 * Phantom of the Knight played: its program (GameProcess) on a thread of
 * its own, as its loop never hands back control. The engine's thread
 * passes it events and takes its frames; every call here is for the
 * engine's thread.
 */
class Player {
public:
    /** The picture's size: the program takes the screen at this mode. */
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
     * For the developer tools: `hook` is called on each game's thread with
     * its process once it's made, before it's loaded; empty for none. Set
     * before start().
     */
    static void setProcessHook(std::function<void(GameProcess &)> hook);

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
     * @return False, leaving `pixels` alone, if nothing was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels);
    /** Whether the program shows the Windows cursor: it draws its own pointer, and hides that one. */
    bool cursorShown();
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise, or, if it exited, what
     *        its last message box said; empty if the player stopped it, or
     *        it quit.
     */
    bool finished(bool &ended, std::string &error);

private:
    void work();
    // On the game's thread: the queued input given to the program; a
    // button's or key's change only once a frame has been shown.
    void drain(bool frameShown);

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    audio::Mixer *_mixer;
    GameProcess *_game = nullptr; // the game thread's, while it runs
    std::thread _thread;

    std::mutex _mutex; // guards what follows
    std::deque<Event> _events;
    std::vector<uint32_t> _frame;
    bool _fresh = false;
    bool _cursorShown = true;
    std::shared_ptr<x86::PauseGate> _pause; // the program's, from when it's made
    std::set<uint32_t> _keysHeld;
    std::set<MouseButton> _buttonsHeld;
    bool _pointerMoved = false; // since the last frame shown
    int _pointerX = 0;
    int _pointerY = 0;
    bool _stopping = false;
    bool _finished = false;
    bool _ended = false;
    std::string _error;
    std::string _lastMessage;
};

} // namespace reluva::terraglyph
