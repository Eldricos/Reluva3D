// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "engines/sparkal/host/game_process.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/pause_gate.h"
#include "emulation/x86/win32.h"
#include "graphics/cursor.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::sparkal {

/**
 * Streets of SimCity played: Streets.exe (GameProcess) run on a thread of
 * its own, since it never hands back control. The engine's thread passes
 * it the player's input and takes its frames; every call here is for the
 * engine's thread unless it says otherwise.
 */
class Player {
public:
    /**
     * The game in `gameDir`, an import's; what it writes goes to
     * `saveFolder`. Its DirectSound plays through `mixer` if there's one,
     * which must outlive the player. `renderer` is what it draws its
     * drives with: Glide's frames are shown while Glide's window is open,
     * OpenGL's while it has a context current, DirectDraw's otherwise.
     * Network play goes over `network`, if it has one. With `glideOnGpu`,
     * Glide's pixels are drawn on the GPU when there's one that can
     * (GameProcess::drawGlideOnGpu), else in software, saying why.
     */
    Player(std::filesystem::path gameDir, std::filesystem::path saveFolder, audio::Mixer *mixer = nullptr,
           Renderer renderer = Renderer::kSoftware, x86::DirectPlay::Network network = {}, bool glideOnGpu = false);
    /**
     * Closes the game's window, as Windows would when the player closes it,
     * and waits for its thread; stops it if it hasn't ended in a few seconds.
     */
    ~Player();

    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /**
     * Closes the game's window, as Windows would when the player closes it,
     * and leaves the game to answer: it asks whether to quit, and if so
     * saves its settings and ends.
     */
    void askToClose();
    /**
     * Queues an input event: keys, and the mouse's place on the frame and
     * its buttons. The game takes them at its next frame, or when it looks
     * for a message and finds none.
     */
    void input(const Event &event);
    /**
     * Holds the game where it is (`hold`), or lets it go on: the launcher's
     * pause, for focus lost or the Pause key. Keys and buttons held are let
     * go of first, so none is down when it goes on; its clock stops meanwhile.
     * @return False if it can't be held: it's in a network session, where
     *         the others would wait on it (the game's readme, Multiplayer),
     *         or it didn't stop in half a second.
     */
    bool suspend(bool hold);
    /**
     * Game controller `index` now, offered to the game as that joystick
     * (x86::Joysticks::fromGamepad); nullptr when none is connected. The
     * game sees it at its next frame.
     */
    void gamepad(int index, const GamepadState *pad);
    /**
     * The newest frame shown, as 0xAARRGGBB.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height);
    /**
     * Waits until the game shows a frame not yet taken, asks for a file
     * dialog or its help, or ends, for at most `most`.
     * @return Whether one of them happened.
     */
    bool waitForFrame(std::chrono::milliseconds most);
    /** How many frames the game has shown so far. */
    uint64_t framesShown();
    /**
     * Whether the player is driving: the game asked for a key's state in
     * the last half second, as only a drive does (GetKeyState; its menus
     * take keys as messages).
     */
    bool driving() const;
    /** Whether the game shows the mouse pointer (ShowCursor's count, SetCursor's cursor). */
    bool pointerShown();
    /**
     * The game's own pointer, the cursor SetCursor last set; empty for
     * Windows' own.
     * @param changes Set to how many times it has changed, to see a new one.
     */
    Cursor pointerPicture(uint64_t &changes);
    /**
     * Whether the program has stopped.
     * @param ended Set to whether it stopped by itself, exiting.
     * @param error Set to why it stopped otherwise; empty if the player stopped it.
     */
    bool finished(bool &ended, std::string &error);
    /** What the program has written for a debugger since last asked, up to 1 MB. */
    std::string takeOutput();
    /**
     * An Open or Save dialog the game waits on, given once; the game
     * stands still until it's answered (answerFileDialog), as behind
     * Windows' own.
     */
    std::optional<x86::Win32Process::FileDialog> fileDialog();
    /** The name chosen in the dialog fileDialog() gave, or nothing for Cancel. */
    void answerFileDialog(std::optional<std::string> name);
    /**
     * The help file the game asked Windows' viewer to show (F1), on this
     * machine, given once; the game stands still until helpClosed().
     */
    std::optional<std::filesystem::path> helpFile();
    /** The help helpFile() gave was closed: the game goes on. */
    void helpClosed();
    /**
     * On the game's thread, for WinHelpA: `file` offered by helpFile(),
     * and waited on until it's closed or the player goes.
     */
    void showHelp(std::filesystem::path file);

private:
    void work();
    void drain();                      // on the game's thread: the queued input passed on
    void offerPads(GameProcess &game); // on the game's thread
    void show(std::vector<uint32_t> pixels, int width, int height, int x, int y); // on the game's thread

    std::filesystem::path _gameDir;
    std::filesystem::path _saveFolder;
    audio::Mixer *_mixer;
    Renderer _renderer;
    x86::DirectPlay::Network _network;
    bool _glideOnGpu = false;
    std::thread _thread;
    std::mutex _mutex;                          // what follows, but for what says it's the game thread's
    GameProcess *_game = nullptr;               // while it runs
    std::shared_ptr<x86::PauseGate> _pauseGate; // the process's, kept past it
    bool _inSession = false;                    // in a network session, as drain last saw
    std::deque<Event> _events;
    std::map<uint32_t, Event> _keysDown; // by key: let go of before a pause
    std::map<MouseButton, Event> _buttonsDown;
    std::vector<uint32_t> _frame;
    int _width = 0;
    int _height = 0;
    uint64_t _frameNumber = 0;
    uint64_t _frameTaken = 0;
    std::condition_variable _frameReady; // a frame shown, or the game ended
    // Where the frame is on the program's screen: the pointer is put there.
    int _frameX = 0;
    int _frameY = 0;
    bool _pointerShown = true;
    Cursor _pointerPicture;
    uint64_t _pointerChanges = 0;
    const Cursor *_pointerSeen = nullptr;              // the game thread's: the process's, last copied
    std::chrono::steady_clock::time_point _nextFlip{}; // the game thread's
    bool _closing = false;                             // the player is going
    unsigned _closesAsked = 0;                         // times the game's window is to be closed
    unsigned _closesSent = 0;                          // and the game thread has asked it to
    bool _stopping = false;
    bool _finished = false;
    bool _ended = false;
    std::atomic<int64_t> _keysAsked{-1}; // when the game last called GetKeyState, steady milliseconds
    std::string _error;
    std::string _output;
    std::optional<x86::Win32Process::FileDialog> _dialog; // waiting to be given to the engine
    bool _dialogOpen = false;                             // the game waits for its answer
    std::optional<std::string> _dialogAnswer;
    std::condition_variable _dialogAnswered;    // or the help closed
    std::optional<std::filesystem::path> _help; // waiting to be given to the engine
    bool _helpOpen = false;                     // the game waits for it to close
    struct Pad {
        bool connected = false;
        GamepadState state;
        bool given = false; // given and givenName: what the game was last offered, the game thread's
        std::string givenName;
    };
    std::array<Pad, x86::Joysticks::kConnectable> _pads;
};

} // namespace reluva::sparkal
