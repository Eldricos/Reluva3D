// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once
#include <map>

#include "common/events.h"
#include "common/frame_pacer.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/joystick.h"
#include "engines/sith/folders.h"

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace reluva::audio {
class Mixer;
}
namespace reluva::achievements {
class Session;
}

namespace reluva::sith {

class EpisodeProgress;
class GameProcess;

/**
 * A game played: its program (GameProcess) run on a thread of its own,
 * since its main loop never hands back control. The engine's thread passes
 * it events and takes its frames; every call here is for the engine's
 * thread.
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
    ~Player();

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
    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /**
     * What to judge by how the player is getting on, at each frame on the
     * game's thread, and whether the game is played fairly (GameProcess::setFairPlay);
     * null for neither. Before start(); must outlive the player.
     */
    void setAchievements(achievements::Session *session) { _achievements = session; }
    /** Request acknowledged suspension or release it. Only for offline sessions. */
    bool pause(bool suspend);
    /**
     * Queues an input event for the game: keys; the mouse's place in the
     * frame while the game shows its pointer, its movement while it hides
     * it (in play, where it turns the view); buttons. The game takes them
     * at its next frame or when it looks for a message and finds none.
     */
    void input(const Event &event);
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
    bool waitForFrame(std::chrono::milliseconds most);
    /** How many frames the game has shown so far. */
    uint64_t framesShown();
    /** Whether the game shows the mouse pointer: the menus do, play doesn't. */
    bool pointerShown();
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise; empty if it was stopped by the player.
     */
    bool finished(bool &ended, std::string &error);
    /** What the program has written for a debugger since last asked, up to 1 MB. */
    std::string takeOutput();

private:
    void work();
    void judge();                      // on the game's thread: the achievements, as things stand
    void drain();                      // on the game's thread: applies the queued input
    void offerPads(GameProcess &game); // on the game's thread: the controllers as they are now

    GameFolders _folders;
    std::filesystem::path _saveFolder;
    std::string _commandLine;
    audio::Mixer *_mixer;
    x86::DirectPlay::Network _network;
    GameProcess *_game = nullptr; // the game thread's, while it runs
    achievements::Session *_achievements = nullptr;
    std::unique_ptr<EpisodeProgress> _progress; // the game thread's, while it runs
    std::thread _thread;
    std::mutex _mutex;
    std::deque<Event> _events;
    std::map<uint32_t, uint32_t> _heldGuestKeys; // worker only: VK -> scan
    std::array<bool, 3> _heldGuestButtons{};
    bool _keepScenes = false;
    int _framesPerSecond = 60;
    bool _updateEveryFrame = false;
    int _wideWidth = 0;
    std::vector<uint32_t> _frame;
    std::shared_ptr<const x86::DirectX::Scene> _scene; // the frame's
    int _width = 0;
    int _height = 0;
    uint64_t _frameNumber = 0;
    std::condition_variable _frameReady; // a frame shown, or the game ended
    // Where the frame shown is on the program's screen (the game thread's):
    // the pointer, given on the frame, is moved there.
    int _frameX = 0;
    int _frameY = 0;
    uint64_t _frameTaken = 0;
    bool _pointerShown = true;
    FramePacer _flipPacer;   // worker only: native virtual display cadence
    bool _closing = false;   // the game's window is to be closed (by the game's thread)
    bool _closeSent = false; // and has been
    bool _forced = false;    // it didn't end, and was stopped
    bool _stopping = false;
    bool _finished = false;
    bool _ended = false;
    std::string _error;
    std::string _output;
    // fractions of a pixel of movement not passed on yet
    float _pendingX = 0;
    float _pendingY = 0;
    // Each controller to offer, and what the game was last given.
    struct Pad {
        bool connected = false;
        GamepadState state;
        bool given = false;
        std::string givenName;
    };
    std::array<Pad, x86::Joysticks::kConnectable> _pads;
};

} // namespace reluva::sith
