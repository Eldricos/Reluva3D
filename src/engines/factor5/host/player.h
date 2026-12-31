// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/frame_pacer.h"
#include "emulation/x86/directx/directx.h"
#include "engines/factor5/host/flight_controls.h"
#include "engines/factor5/host/menu_pointer.h"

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
#include <string_view>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::factor5 {

class GameProcess;

/** The frames a second flight is shown at, at most, for the `framerate` setting; 60 if it isn't one of its choices. */
int flightRate(std::string_view setting);

/**
 * The game played: its program (GameProcess) run on a thread of its own,
 * since its main loop never hands back control. The engine's thread passes
 * it events and takes its frames; every call here is for the engine's
 * thread.
 */
class Player {
public:
    /**
     * What the game writes (its pilots and settings) goes to `saveFolder`;
     * its sound card plays through `mixer`, if there's one, which must
     * outlive the player.
     * @param settings The game's: its `commandline`, its `framerate` in flight, its `forcefeedback`, and the controls set
     * in the launcher.
     */
    Player(std::filesystem::path install, std::filesystem::path cdData, std::filesystem::path saveFolder,
           audio::Mixer *mixer, const std::map<std::string, std::string> &settings);
    /** In flight closes the game's window, as Windows would, and stops it if it hasn't ended in a few seconds. */
    ~Player();

    /**
     * Whether the game's 3D comes with its frames, to be drawn on the
     * graphics card, rather than drawn in them
     * (x86::DirectX::SceneCapture::kInstead). Before start().
     */
    void keepScenes(bool keep) { _keepScenes = keep; }
    /** Flies `width` by 480 (GameProcess::flyWide); 0 for the game's own 4:3. Before start(). */
    void setWidescreen(int width) { _wideWidth = width; }
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /** Stops the game where it is, or lets it go on; false if it didn't stop in time. */
    bool pause(bool suspend);
    /**
     * Queues an input event for the game: a key, or the mouse, in the
     * frame's pixels. The game takes them at its next frame, or when it
     * looks for a message and finds none.
     */
    void input(const Event &event);
    /** The player's controller now, at rest if there's none; the game always has one connected. */
    void controller(const GamepadState &pad);
    /** The forces the game has the player's controller give now; none once it has ended. */
    GamepadForce force();
    /**
     * The newest frame shown, as 0xAARRGGBB, and the 3D to draw under it
     * where its alpha is less than 255 (keepScenes); null if it has none.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height,
               std::shared_ptr<const x86::DirectX::Scene> &scene);
    /** Waits for a frame not yet taken (frame()) or the game's end, for at most `most`. */
    void waitForFrame(std::chrono::milliseconds most);
    /**
     * Whether the game takes only the mouse's movement: in flight, and all
     * through for a release whose menus' pointer can't be followed.
     */
    bool mouseSteers();
    /** Whether the program has stopped; `error` is why, if it wasn't by itself. */
    bool finished(std::string &error);
    /** What the program has said since last asked, up to 1 MB. */
    std::string takeOutput();

private:
    void work();
    // On the game's thread: gives the game the queued input, and once a
    // frame works the controls set in the launcher.
    void drain(bool frameShown);
    void updateControls();
    void pressKey(uint8_t code, bool down); // DirectInput's code for it
    void apply(const Event &event);
    void followPointer();
    void releaseHeld();
    void write(const std::string &text);

    std::filesystem::path _install;
    std::filesystem::path _cdData;
    std::filesystem::path _saveFolder;
    std::string _commandLine;
    bool _keepScenes = false;
    int _wideWidth = 0;
    int _flightRate = 60; // frames a second
    bool _forces = true;
    audio::Mixer *_mixer;
    std::thread _thread;
    std::mutex _mutex;            // guards what follows, up to the game thread's own
    GameProcess *_game = nullptr; // the game thread's, while it runs
    std::deque<Event> _events;
    GamepadState _pad;
    std::vector<uint32_t> _frame;
    std::shared_ptr<const x86::DirectX::Scene> _scene; // the frame's
    int _width = 0;
    int _height = 0;
    bool _frameWaiting = false;
    std::condition_variable _frameReady; // a frame shown, or the game ended
    bool _mouseSteers = false;
    bool _closing = false; // the game's window is to be closed, by the game's thread
    bool _closeSent = false;
    bool _stopping = false;
    bool _finished = false;
    std::string _error;
    std::string _output;
    // The game thread's own.
    std::map<uint32_t, uint32_t> _heldKeys; // Windows key code to scan code
    std::array<bool, 3> _heldButtons{};
    FlightControls _controls;
    GamepadState _playersPad;      // the player's own, before the controls
    uint16_t _controlsButtons = 0; // the mouse's, held for the controls
    bool _menuSeen = false;        // the game has got as far as its menus
    MenuPointer _pointer;
    std::array<float, 2> _movement{}; // of the mouse, less than a pixel of it, not yet given
    FramePacer _pacer;
};

} // namespace reluva::factor5
