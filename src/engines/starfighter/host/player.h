// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/frame_pacer.h"
#include "engines/starfighter/host/controls.h"
#include "engines/starfighter/host/registry.h"

#include <array>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::starfighter {

class GameProcess;

/**
 * Starfighter played: its program (GameProcess) run on a thread of its own,
 * since its main loop never hands back control. The engine's thread passes
 * it input and takes its frames; every call here is for that thread.
 */
class Player {
public:
    /**
     * @param installDir The folder with Game in it.
     * @param saveDir Where what the game writes goes: its saves, and its registry values.
     * @param mixer Where its sound goes; null for none. It must outlive the player.
     */
    Player(std::filesystem::path installDir, std::filesystem::path saveDir, const Picture &picture,
           audio::Mixer *mixer);
    /** Stops the game and waits for its thread. */
    ~Player();

    /** Whether the 3D is drawn on the GPU (DirectX::DrawThreads::kGpu), the processor where there's none; before start(). */
    void setGpu(bool on) { _gpu = on; }
    /** The player's settings, for the bindings in them (Controls); before start(). */
    void controls(std::map<std::string, std::string> settings) { _settings = std::move(settings); }
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /** Queues an input event, which the game takes at its next frame or when it finds no message. */
    void input(const Event &event);
    /**
     * The controller as it is now, or null for none. The game looks for one
     * only as it starts, so one whose sticks are to steer is given before start().
     */
    void gamepad(const GamepadState *pad);
    /**
     * The newest frame shown, as 0xAARRGGBB.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height);
    /** How many frames the game has shown so far. */
    uint64_t framesShown();
    /** Whether the game holds the mouse, reading its movement, rather than Windows' pointer being shown. */
    bool mouseHeld();
    /** Whether the player is flying, rather than in a menu (GameProcess::inFlight). */
    bool inFlight();
    /**
     * Whether the program has stopped.
     * @param error Set to why, if it neither left by itself nor was stopped.
     */
    bool finished(std::string &error);
    /** What the program has said (its debug messages) since last asked, up to 1 MB. */
    std::string takeOutput();
    /**
     * Stops the program, its clock with it, at its next safe point
     * (`suspend`), or lets it go on: System::setPauseHandshake's.
     * @return Whether it stopped, or went on; a program not running counts as gone on, never as stopped.
     */
    bool pause(bool suspend);

private:
    void work();
    // On the game's threads:
    void drain();
    void press(uint32_t code, bool down);
    void letGo();
    void moveMouse(const Event &event);

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    Picture _picture;
    audio::Mixer *_mixer;
    bool _gpu = false;
    std::map<std::string, std::string> _settings;
    std::thread _thread;

    // The game's threads' alone, a drain at a time (_draining).
    std::mutex _draining;
    Controls _controls;
    bool _sticks = false;                   // whether the game started with a controller
    std::map<uint32_t, uint32_t> _heldKeys; // virtual key, scan code
    std::array<bool, 3> _heldButtons{};     // left, right, middle
    float _pendingX = 0;                    // movement of less than a pixel, kept for later
    float _pendingY = 0;
    FramePacer _pacer;

    std::mutex _mutex;            // for what's below
    GameProcess *_game = nullptr; // while it runs
    std::deque<Event> _events;
    std::optional<GamepadState> _pad;
    std::vector<uint32_t> _frame;
    int _width = 0;
    int _height = 0;
    uint64_t _frameNumber = 0;
    uint64_t _frameTaken = 0;
    bool _mouseHeld = false;
    bool _inFlight = false;
    bool _stopping = false;
    bool _finished = false;
    std::string _error;
    std::string _output;
};

} // namespace reluva::starfighter
