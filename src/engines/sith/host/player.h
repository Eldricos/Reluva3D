// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once
#include <map>

#include "common/events.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/hosted_program.h"
#include "emulation/x86/joystick.h"
#include "engines/hosted_machine.h"
#include "engines/sith/folders.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::sith {

class GameProcess;

/**
 * A game played: its program (GameProcess) run by x86::HostedProgram, on a
 * thread of its own. Every call here is for the engine's thread.
 */
class Player {
public:
    /**
     * What the game writes (its players, saves and settings) goes to
     * `saveFolder`; its sound card plays through `mixer`, if there's one,
     * which must outlive the player; its multiplayer sessions over
     * `network`, if it has one. `commandLine` follows the program's name in its
     * command line (`-windowGUI`, say).
     */
    Player(GameFolders folders, std::filesystem::path saveFolder, audio::Mixer *mixer = nullptr,
           x86::DirectPlay::Network network = {}, std::string commandLine = {});
    /**
     * Closes the game's window, so it ends as it would on Windows (saving its
     * settings), and waits for its thread; stops it if it hasn't ended in
     * a few seconds.
     */
    ~Player() = default;

    /**
     * Whether the game's Direct3D scenes come with its frames, for the
     * engine to draw on the GPU (x86::DirectX::SceneCapture::kInstead),
     * rather than drawn in the frames; Setup's 3D acceleration is then
     * turned on if it's off (GameProcess::useDirect3D). Before start().
     */
    void keepScenes(bool keep) { _keepScenes = keep; }
    /**
     * At most `framesPerSecond` frames a second (60 by default: the game's
     * flips waited for a display's vertical blank), and whether the game
     * moves its world at every frame, up to 100 times a second, rather
     * than as it does, only more than 20 ms after the last
     * (GameProcess::updateEveryFrame). Before start().
     */
    void setPacing(int framesPerSecond, bool updateEveryFrame) {
        _framesPerSecond = framesPerSecond > 0 ? framesPerSecond : 60;
        _updateEveryFrame = updateEveryFrame;
    }
    /**
     * Widescreen: the game played in a mode `width` by 480, its view
     * widened to fill it (GameProcess::useWidescreen): through Direct3D
     * when its scenes are kept (keepScenes) or Setup's 3D acceleration is
     * on, else by the game's own renderer; 0 for none. Before start().
     */
    void setWidescreen(int width) { _wideWidth = width; }
    /** The processor and Windows the program is told of (GameProcess's). Before start(). */
    void setMachine(const HostedMachine &machine) { _machine = machine; }
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /** Request acknowledged suspension or release it. Only for offline sessions. */
    bool pause(bool suspend);
    /**
     * Queues an input event for the game: keys; the mouse's place in the
     * frame while the game shows its pointer, its movement while it hides
     * it (in play, where it turns the view); buttons. The game takes them
     * at its next frame or when it looks for a message and finds none.
     */
    void input(const Event &event) { _program.input(event); }
    /**
     * Game controller `index` (0 or 1) now, offered to the game as that
     * joystick (x86::Joysticks::fromGamepad); nullptr when none is
     * connected. Any thread; the game sees it at its next frame.
     */
    void gamepad(int index, const GamepadState *pad);
    /**
     * The newest frame shown, as 0xAARRGGBB.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height);
    /** Whether the frame taken last has a card's look already (System::setFrameLooked). */
    bool frameLooked() const { return _frameLooked; }
    /**
     * The same, with the scene to draw under it (keepScenes); none if the
     * frame has none, its alpha then 255 throughout.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height,
               std::shared_ptr<const x86::DirectX::Scene> &scene);
    /**
     * Waits until the game shows a frame not yet taken (frame()) or ends,
     * for at most `most`.
     * @return Whether one is waiting (or the game has ended).
     */
    bool waitForFrame(std::chrono::milliseconds most) { return _program.waitForFrame(most); }
    /** How many frames the game has shown so far. */
    uint64_t framesShown() { return _program.framesShown(); }
    /** Whether the game shows the mouse pointer: the menus do, play doesn't. */
    bool pointerShown() { return _pointerShown; }
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise; empty if it was stopped by the player.
     */
    bool finished(bool &ended, std::string &error) { return _program.finished(ended, error); }
    /** What the program has written for a debugger since last asked, up to 1 MB. */
    std::string takeOutput() { return _program.takeOutput(); }

private:
    Error work();                      // on the game's thread
    void offerPads(GameProcess &game); // on the game's thread: the controllers as they are now

    GameFolders _folders;
    std::filesystem::path _saveFolder;
    std::string _commandLine;
    HostedMachine _machine;
    audio::Mixer *_mixer;
    x86::DirectPlay::Network _network;
    bool _keepScenes = false;
    int _framesPerSecond = 60;
    bool _updateEveryFrame = false;
    int _wideWidth = 0;
    GameProcess *_game = nullptr; // the game thread's, while it runs
    std::atomic<bool> _pointerShown{true};
    std::mutex _padMutex; // _pads' connected and state
    // Each controller to offer, and what the game was last given.
    struct Pad {
        bool connected = false;
        GamepadState state;
        bool given = false;
        std::string givenName;
    };
    std::array<Pad, x86::Joysticks::kConnectable> _pads;
    // Last: stopped, and its thread joined, before the rest goes.
    x86::HostedProgram _program;
    bool _frameLooked = false; // frameLooked's, on the thread that takes frames
};

} // namespace reluva::sith
