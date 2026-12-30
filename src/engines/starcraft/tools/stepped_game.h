// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/net.h"
#include "common/types.h"
#include "engines/starcraft/host/controls.h"
#include "engines/starcraft/host/player.h"

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace reluva::starcraft {

/**
 * The game played by a tool, the same every time: its clock follows the
 * instructions it runs, its date is fixed, and it's held while the tool
 * decides what to do next. Nothing depends on the computer's speed.
 */
class SteppedGame {
public:
    /**
     * Starts the game, held at its first picture.
     * @param folder An empty one: what the game writes goes there, and it's
     *        run from there, without the players and saves of the install's.
     * @param settings The controls', as the launcher keeps them.
     */
    SteppedGame(const std::filesystem::path &install, const std::filesystem::path &folder,
                const std::map<std::string, std::string> &settings = {}, const Network &network = {});
    ~SteppedGame();
    SteppedGame(const SteppedGame &) = delete;
    SteppedGame &operator=(const SteppedGame &) = delete;

    /** Lets the game run for a time by its own clock; false once it has ended (error()). */
    bool run(uint32_t ms);
    /** Keys as the player presses them, through the controls; each runs the game for a moment. */
    ///@{
    void key(uint32_t key, uint32_t held = 0);
    void type(const std::string &text);
    void click(int x, int y);
    ///@}

    /** Whether the game's keys are commands (GameProcess::takesCommands). */
    bool takesCommands() const;
    /** The last picture, as 0xAARRGGBB. */
    const std::vector<uint32_t> &pixels() const { return _pixels; }
    int width() const { return _width; }
    int height() const { return _height; }
    bool ended() const { return _ended; }
    const std::string &error() const { return _error; }

private:
    uint64_t now() const;
    void hold(); // on the game's thread, which waits here while the tool has its turn
    bool waitUntilHeld();
    void event(EventType type, uint32_t key, int x = 0, int y = 0);

    GameProcess *_game = nullptr;
    uint64_t _idle = 0; // milliseconds passed with every thread of the game's waiting
    uint64_t _until = 0;
    std::vector<uint32_t> _pixels;
    int _width = 0;
    int _height = 0;
    bool _ended = false;
    std::string _error;

    std::mutex _mutex; // guards what follows
    std::condition_variable _changed;
    bool _held = false;
    bool _leaving = false;

    std::unique_ptr<Player> _player;
    std::unique_ptr<Controls> _controls;
};

/** Datagrams between games that take turns on one thread, with no network. */
class Wire {
public:
    /** The network a game at this address sees. */
    std::shared_ptr<net::Sockets> connect(uint32_t address);
    /** While cut, everything sent is lost. */
    bool cut = false;

private:
    class End;
    std::vector<std::weak_ptr<End>> _ends;
};

} // namespace reluva::starcraft
