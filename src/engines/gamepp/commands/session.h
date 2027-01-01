// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/net/net_game.h"
#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/snapshot.h"

#include "common/net.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>

namespace reluva::gamepp {

/** How a game reaches other PCs. */
struct NetAccess {
    /** A UDP socket on a port, or on any for 0; null if it can't be had. */
    std::function<std::unique_ptr<net::UdpSocket>(uint16_t port)> open;
    /** Looks a host's name up; false if there's no such host. */
    std::function<bool(const std::string &host, uint32_t &ip)> resolve;
};

/**
 * The commands of games between players, and what comes of them: a
 * skirmish against the computer is one too, with a single player
 * (docs/engines/gamepp/systems/multiplayer.md).
 */
class SessionCommands {
public:
    /** Gives them to the machine, which this has to outlast. */
    explicit SessionCommands(ScriptMachine &machine);

    /** Without it there's no TCP/IP to choose. @param data A number for the game's files. */
    void setAccess(NetAccess access, uint32_t data);
    const NetAccess &access() const { return _access; }
    uint32_t data() const { return _data; }
    void leave();
    const NetGame &game() const { return _game; }
    /** What has come in since the last step; before each one. */
    void update();
    /** Whether there are other people in the game, so that it can't stop for one of them. */
    bool isBetweenPeople() const { return _game.isIn() && _game.agreed().players.size() > 1; }
    /** Frames that have come and wait to be played: more than a few, and this PC is late. */
    size_t behind() const { return _game.behind(); }

    /** Of a game with nobody else in it. */
    void keep(Snapshot &s) { s(_game, _steps, _hasQuit); }

private:
    struct Said {
        uint32_t who = 0;
        std::string name;
        std::string text;
    };

    void addConnections();
    void addGame();
    void addPlayers();
    void addChoices();
    void addChats();
    void addChecks();
    void hostGame(const std::string &player, const std::string &name, uint32_t slots, bool alone);
    void searchAt(const std::string &player, const std::string &address);
    bool beforeFrame();
    /** Has the scripts add what they have to compare, and gives the host what it comes to. */
    void checkFrame();
    void addToCheck(uint32_t word);
    /** Tells the scripts of what has come in. */
    void tell();
    void tell(const NetGame::Event &event);

    ScriptMachine &_machine;
    NetAccess _access;
    uint32_t _data = 0;
    NetGame _game;
    bool _alone = true;    ///< Hosted with no network, for a skirmish.
    bool _hasQuit = false; ///< A game whose end the scripts haven't been told of.
    std::deque<NetGame::Event> _toTell;
    std::deque<Said> _chats; ///< The newest first.
    uint32_t _steps = 0;     ///< Of time, a 32nd of a second each.
    uint32_t _sinceCheck = 0;
    uint32_t _sum = 0;
};

} // namespace reluva::gamepp
