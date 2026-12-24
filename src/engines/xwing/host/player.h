// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/frame_pacer.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/joystick.h"
#include "engines/xwing/detection.h"

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::xwing {

class GameProcess;

/**
 * The game played: its program (GameProcess) run on a thread of its own,
 * since its main loop never hands back control. The engine's thread passes
 * it events and takes its frames; every call here is for the engine's
 * thread.
 */
class Player {
public:
    /** The CDs' folders, as findCds() gives them. */
    using CdFolders = std::array<std::filesystem::path, size_t(kCdCount)>;

    /**
     * What the game writes (its pilots and settings) goes to `saveFolder`;
     * its sound card plays through `mixer`, if there's one, which must
     * outlive the player.
     */
    Player(std::filesystem::path install, CdFolders cds, std::filesystem::path saveFolder, audio::Mixer *mixer,
           std::string commandLine);
    /**
     * Ends the game: out of flight by closing its window, as Windows would,
     * and stops it if it hasn't ended in a few seconds.
     */
    ~Player();

    /**
     * Before start(): whether the game's Direct3D scenes are kept for the
     * engine to draw on the GPU (x86::DirectX::SceneCapture::kInstead), its
     * own Direct3D option then being turned on.
     */
    void keepScenes(bool keep) { _keepScenes = keep; }
    /** Before start(): flight in a wide picture, `across` by `down` (GameProcess::useWidescreen). */
    void setWidescreen(int across, int down) { _across = across, _down = down; }
    /** Before start(): the network its multiplayer is played over; without one it has none. */
    void setNetwork(x86::DirectPlay::Network network) { _network = std::move(network); }
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /**
     * Stops the game where it is, or lets it go on; false if it didn't stop
     * in time, or it's in a multiplayer session, which can't wait for it.
     */
    bool pause(bool suspend);
    /**
     * Queues an input event for the game: a key, or the mouse at its place in
     * the frame. The game takes them at its next frame, or when it looks for
     * a message and finds none.
     */
    void input(const Event &event);
    /** The game's joystick now (FlightStick); it sees it at its next frame. */
    void joystick(const x86::Joysticks::State &state);
    /** Whether the player's controller can be given forces: the game looks for one as each flight starts. */
    void setForceFeedback(bool given);
    /** The forces the game asks of it now. */
    GamepadForce force();
    /**
     * The newest frame shown, as 0xAARRGGBB. With keepScenes(), `scene` is
     * the 3D under it, showing through where its alpha is 0; else null.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height,
               std::shared_ptr<const x86::DirectX::Scene> &scene);
    /** Waits for a frame not yet taken (frame()) or the game's end, for at most `most`. */
    void waitForFrame(std::chrono::milliseconds most);
    /** Whether the player is flying, not in the game's screens (GameProcess::flying). */
    bool flying();
    /** Whether the program has stopped; `error` is why, if it wasn't by itself. */
    bool finished(std::string &error);
    /** What the program has written for a debugger since last asked, up to 1 MB. */
    std::string takeOutput();

private:
    void work();
    void drain(); // on the game's thread: applies the queued input
    void apply(const Event &event);
    void releaseHeld();
    void write(const std::string &text);

    std::filesystem::path _install;
    CdFolders _cds;
    std::filesystem::path _saveFolder;
    std::string _commandLine;
    audio::Mixer *_mixer;
    bool _keepScenes = false;
    int _across = 0;
    int _down = 0;
    x86::DirectPlay::Network _network;
    std::thread _thread;
    std::mutex _mutex;            // guards what follows, up to the game thread's own
    GameProcess *_game = nullptr; // the game thread's, while it runs
    std::deque<Event> _events;
    x86::Joysticks::State _joystick;
    bool _forceFeedback = false;
    std::vector<uint32_t> _frame;
    std::shared_ptr<const x86::DirectX::Scene> _scene;
    int _width = 0;
    int _height = 0;
    bool _frameWaiting = false;
    std::condition_variable _frameReady; // a frame shown, or the game ended
    bool _closing = false;               // the game's window is to be closed, by the game's thread
    bool _closeSent = false;
    bool _stopping = false;
    bool _finished = false;
    std::string _error;
    std::string _output;
    // The game thread's own.
    std::map<uint32_t, uint32_t> _heldKeys; // Windows key code to scan code
    std::array<bool, 3> _heldButtons{};
    // Where the frame shown is on the program's screen: the pointer, given
    // on the frame, is moved there.
    int _frameX = 0;
    int _frameY = 0;
    FramePacer _pacer;
};

} // namespace reluva::xwing
