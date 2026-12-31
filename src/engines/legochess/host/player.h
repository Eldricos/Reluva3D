// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/dplay.h"
#include "engines/legochess/host/input_queue.h"
#include "engines/legochess/play_settings.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace reluva::audio {
class MidiInstruments;
class Mixer;
} // namespace reluva::audio

namespace reluva::legochess {

class GameProcess;

/**
 * LEGO Chess played: its program (GameProcess) on a thread of its own, as
 * its main loop never hands back control. The engine's thread passes it
 * events and takes its frames; every call here is for the engine's thread.
 */
class Player {
public:
    /**
     * What it writes goes to `saveDir`; its sound goes to `mixer`, if
     * there's one, which must outlive the player, the music on
     * `instruments`, or Reluva's own if null.
     */
    Player(std::filesystem::path gameDir, std::filesystem::path saveDir, const PlaySettings &settings,
           audio::Mixer *mixer = nullptr, std::shared_ptr<const audio::MidiInstruments> instruments = nullptr);
    /** Stops the game and waits for its thread. */
    ~Player();

    /** Where network games are played; set before start(). Without it there are none. */
    x86::DirectPlay::Network network;

    /** Starts the game's thread, which loads and runs the program; call once. */
    void start();
    /** Queues an input event; the game takes it as InputQueue says. */
    void input(const Event &event);
    /**
     * The newest frame shown, as 0xAARRGGBB.
     * @return False, leaving the arguments alone, if none was shown since the last asked for.
     */
    bool frame(std::vector<uint32_t> &pixels, int &width, int &height);
    /** Whether the program shows Windows' pointer: it draws its own in play. */
    bool pointerShown();
    /** Whether the program has a text field open (GameProcess::typing). */
    bool typing();
    /** Whether a network game is open, which a pause would lose. */
    bool inNetworkGame();
    /**
     * Whether the program has stopped.
     * @param error Set to why it stopped, if it wasn't by quitting: what its
     *        last message box said if it exited after one; empty if the
     *        player stopped it.
     */
    bool finished(std::string &error);
    /** What the program and its stand-ins have reported since last asked, up to 1 MB. */
    std::string takeOutput();
    /**
     * Stops the program, its clock with it, at its next safe point
     * (`suspend`), or lets it go on: System::setPauseHandshake's. What's
     * held is let go, as its release may not come.
     * @return Whether it stopped, or went on.
     */
    bool pause(bool suspend);

private:
    void work();
    // On the game's thread: gives it the input due, `idle` as it has found no message.
    void drain(bool idle);

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    PlaySettings _settings;
    audio::Mixer *_mixer;
    std::shared_ptr<const audio::MidiInstruments> _instruments;
    std::thread _thread;

    std::mutex _mutex;            // guards what follows
    GameProcess *_game = nullptr; // while it runs
    InputQueue _input;
    std::vector<uint32_t> _frame;
    int _width = 0;
    int _height = 0;
    bool _fresh = false;
    bool _pointer = false;
    bool _typing = false;
    bool _networkGame = false;
    bool _stopping = false;
    bool _finished = false;
    std::string _error;
    std::string _lastMessage;
    std::string _output;
};

} // namespace reluva::legochess
