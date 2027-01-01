// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <string>

namespace reluva::gamepp {

/**
 * The commands of games between players, on a PC without a network: a
 * skirmish against the computer is one of them with a single player, whose
 * choices go through the same requests
 * (docs/engines/gamepp/systems/scripts.md).
 */
class SessionCommands {
public:
    /** Gives them to the machine, which this has to outlast. */
    explicit SessionCommands(ScriptMachine &machine);

    /** What has come in since the last step; before each one. */
    void update();

    void keep(Snapshot &s) { s(_running, _started, _joined, _changed, _name, _playerName, _numbers, _requests, _open); }

private:
    static constexpr size_t kMostSlots = 16;
    static constexpr uint32_t kNobody = 0;
    static constexpr uint32_t kHost = 1; ///< The only player's number.

    struct Request {
        std::string key;
        uint32_t value = 0;
        void keep(Snapshot &s) { s(key, value); }
    };

    void addAnswers();
    void addSession();
    void addSlots();
    void clear();
    /** Asks the scripts about one that's waiting, if any is. */
    void answerRequest();
    /** An event of a player's, with a name or a value's. */
    void send(int32_t event, uint32_t player, const std::string &text, uint32_t value);

    ScriptMachine &_machine;
    bool _running = false; ///< A session, being set up or played.
    bool _started = false;
    bool _joined = false; ///< The scripts haven't been told of the player yet.
    bool _changed = false;
    std::string _name;
    std::string _playerName;
    std::map<std::string, uint32_t> _numbers;
    std::deque<Request> _requests;
    std::array<bool, kMostSlots> _open{}; ///< For a player to join in.
};

} // namespace reluva::gamepp
