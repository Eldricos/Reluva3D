// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/session.h"

#include "engines/gamepp/formats/script.h"
#include "engines/gamepp/formats/script_libraries.h"

#include <algorithm>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr size_t kPart = 3; // the words of one

// The events, by their numbers in project.gam, and their values.
constexpr int32_t kGameStarting = 16;
constexpr int32_t kNewPlayer = 18;
constexpr int32_t kRequest = 21;
constexpr int32_t kGameEnded = 27;
constexpr int32_t kChange = 32;
constexpr uint32_t kByPlayer = 10;
constexpr uint32_t kWithText = 20;
constexpr uint32_t kWithValue = 30;

void nothing(ScriptCall &) {
}

} // namespace

SessionCommands::SessionCommands(ScriptMachine &machine) : _machine(machine) {
    addAnswers();
    addSession();
    addSlots();
}

void SessionCommands::addAnswers() {
    // Launched from a lobby; and there being TCP/IP, IPX, a modem, a serial
    // port and the Gaming Zone; the chats received; an object booted by this
    // PC for the net.
    for (const uint32_t command : {0xa000au, 0xa000fu, 0xa0010u, 0xa0011u, 0xa0012u, 0xa0028u, 0x2800b1u, 0x5a01c3u})
        _machine.setCommand(kNetwork, command, [](ScriptCall &c) { *c.at(0) = 0; });
    _machine.setCommand(kNetwork, 0x5a0000, [](ScriptCall &c) {
        c.machine.setString(c.at(0), textIn(c.words.subspan(std::min(kPart, c.words.size()))));
    });
    // Setting it up, and copying what's agreed to the others.
    for (const uint32_t command : {0xa0000u, 0xa0002u, 0xa0007u, 0x64012cu, 0x640136u})
        _machine.setCommand(kNetwork, command, nothing);
    // The program has no function for these, which are the makers' notes and
    // checks, and passes over them (0x596250).
    for (const uint32_t command :
         {0x3c0000u, 0x3c0001u, 0x3c0014u, 0x3c012bu, 0x3c0140u, 0x46005au, 0x460064u, 0x46006eu, 0x460078u, 0x460082u,
          0x46008cu, 0x460104u, 0x46010eu, 0x460118u, 0x460122u, 0x460131u, 0x460136u, 0x46015eu, 0x460168u})
        _machine.setCommand(kNetwork, command, nothing);
}

void SessionCommands::addSession() {
    _machine.setCommand(kNetwork, 0xa000d, [this](ScriptCall &c) {
        clear();
        _playerName = c.string(0);
        _name = c.string(kPart);
        _running = true;
        _joined = true;
        std::fill_n(_open.begin(), std::min<size_t>(kMostSlots, c.bits(2 * kPart)), true);
    });
    _machine.setCommand(kNetwork, 0xa000e, [this](ScriptCall &c) { *c.at(0) = _running; });
    _machine.setCommand(kNetwork, 0x23000a, [this](ScriptCall &) {
        if (!_running || std::exchange(_started, true))
            return;
        send(kGameStarting, kHost, {}, 0);
    });
    // The makers' checks that players' games agree.
    for (const uint32_t check : {0x5a000au, 0x5a0014u})
        _machine.setCommand(kNetwork, check, [](ScriptCall &) {});
    _machine.setCommand(kNetwork, 0x230014, [this](ScriptCall &c) { *c.at(0) = _started; });
    _machine.setCommand(kNetwork, 0x23001e, [this](ScriptCall &) {
        const bool was = _running;
        clear();
        if (was)
            send(kGameEnded, kHost, {}, 0);
    });
    _machine.setCommand(kNetwork, 0x6400ca, [this](ScriptCall &c) {
        *c.at(0) = _running;
        c.machine.setString(c.at(kPart), _name);
    });

    // Choices: the scripts ask for one, and their own answer to the event
    // it comes back as says whether it's so.
    _machine.setCommand(kNetwork, 0x6400c3, [this](ScriptCall &c) {
        const Request request{c.string(0), c.bits(kPart)};
        answerRequest();
        if (_running)
            _requests.push_back(request);
    });
    _machine.setCommand(kNetwork, 0x6400c9, [this](ScriptCall &c) {
        _numbers[c.string(0)] = c.bits(kPart);
        _changed = true;
    });
    _machine.setCommand(kNetwork, 0x6400c5, [this](ScriptCall &c) {
        const auto it = _numbers.find(c.string(0));
        *c.at(kPart) = it == _numbers.end() ? 0 : it->second;
    });
}

void SessionCommands::addSlots() {
    _machine.setCommand(kNetwork, 0x280096, [this](ScriptCall &c) { *c.at(0) = _running; });
    // Which player this is, and which is the host.
    for (const uint32_t command : {0x280098u, 0x280099u})
        _machine.setCommand(kNetwork, command, [this](ScriptCall &c) { *c.at(0) = _running ? kHost : kNobody; });
    _machine.setCommand(kNetwork, 0x28009a, [](ScriptCall &c) { *c.at(0) = 1; });
    _machine.setCommand(kNetwork, 0x280097, [this](ScriptCall &c) {
        c.machine.setString(c.at(kPart), c.bits(0) == kHost ? _playerName : std::string());
    });
    // A player's slot, and a slot's player.
    _machine.setCommand(kNetwork, 0x2800ce,
                        [this](ScriptCall &c) { *c.at(kPart) = _running && c.bits(0) == kHost ? 0 : UINT32_MAX; });
    const auto playerIn = [this](uint32_t slot) { return _running && slot == 0 ? kHost : kNobody; };
    _machine.setCommand(kNetwork, 0x2800cf, [playerIn](ScriptCall &c) { *c.at(kPart) = playerIn(c.bits(0)); });
    _machine.setCommand(kNetwork, 0x2800cb, [this, playerIn](ScriptCall &c) {
        const uint32_t slot = c.bits(0);
        *c.at(kPart) = slot < kMostSlots && _open[slot];
        *c.at(2 * kPart) = playerIn(slot);
    });
    _machine.setCommand(kNetwork, 0x2800cc, [this](ScriptCall &c) {
        const uint32_t slot = c.bits(0);
        const bool open = c.bits(kPart) != 0;
        answerRequest();
        if (slot < kMostSlots)
            _open[slot] = open;
    });
}

void SessionCommands::clear() {
    _running = _started = _joined = _changed = false;
    _name.clear();
    _playerName.clear();
    _numbers.clear();
    _requests.clear();
    _open.fill(false);
}

void SessionCommands::send(int32_t event, uint32_t player, const std::string &text, uint32_t value) {
    ScriptEventValue name{kString, {}};
    _machine.setString(name.value.data(), text);
    _machine.event(event, {{kByPlayer, {kInt, {player}}}, {kWithText, name}, {kWithValue, {kInt, {value}}}});
}

void SessionCommands::answerRequest() {
    if (_requests.empty())
        return;
    const Request request = std::move(_requests.front());
    _requests.pop_front();
    send(kRequest, kHost, request.key, request.value);
}

void SessionCommands::update() {
    if (std::exchange(_joined, false))
        send(kNewPlayer, kHost, _playerName, 0);
    while (!_requests.empty())
        answerRequest();
    if (std::exchange(_changed, false))
        send(kChange, kHost, {}, 0);
}

} // namespace reluva::gamepp
