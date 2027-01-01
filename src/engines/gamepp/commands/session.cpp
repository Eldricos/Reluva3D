// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/session.h"

#include "engines/gamepp/formats/script.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/net/packed.h"

#include <algorithm>
#include <bit>
#include <utility>

namespace reluva::gamepp {

namespace {

using Kind = NetGame::Event::Kind;

constexpr size_t kPart = 3; // the words of one

// The events, by their numbers in project.gam, and their values.
constexpr int32_t kSyncCheck = 15;
constexpr int32_t kGameStarting = 16;
constexpr int32_t kChat = 17;
constexpr int32_t kNewPlayer = 18;
constexpr int32_t kLostPlayer = 19;
constexpr int32_t kAskText = 20;
constexpr int32_t kAskNumber = 21;
constexpr int32_t kNewSession = 24;
constexpr int32_t kLostSession = 25;
constexpr int32_t kGameEnded = 27;
constexpr int32_t kPlayerQuit = 29;
constexpr int32_t kPlayerEjected = 30;
constexpr int32_t kPlayerVanished = 31;
constexpr int32_t kChange = 32;
constexpr uint32_t kByPlayer = 10;
constexpr uint32_t kWithText = 20;
constexpr uint32_t kWithValue = 30;

constexpr uint32_t kMillisASecond = 1000;
constexpr uint32_t kStepsASecond = ScriptMachine::kFramesASecond * ScriptMachine::kStepsAFrame;
// The program's own is 0, never, and the command its scripts set it with
// isn't in it; this is a second.
constexpr uint32_t kFramesACheck = 8;
constexpr size_t kMostChats = 64;

void nothing(ScriptCall &) {
}

// "$0" is the first of them, and a "$" before anything else is passed over (0x483890).
std::string filledIn(const std::string &format, const std::vector<std::string> &with) {
    std::string out;
    for (size_t i = 0; i < format.size(); ++i) {
        if (format[i] == '$' && ++i == format.size())
            break;
        const auto n = size_t(format[i] - '0');
        if (i && format[i - 1] == '$' && n < with.size())
            out += with[n];
        else
            out += format[i];
    }
    return out;
}

} // namespace

SessionCommands::SessionCommands(ScriptMachine &machine) : _machine(machine) {
    addConnections();
    addGame();
    addPlayers();
    addChoices();
    addChats();
    addChecks();
    _machine.beforeFrame = [this] { return beforeFrame(); };
    _machine.sendOrder = [this](const ScriptOrder &order) { _game.order(packed(order)); };
}

void SessionCommands::setAccess(NetAccess access, uint32_t data) {
    _access = std::move(access);
    _data = data;
}

void SessionCommands::addConnections() {
    // Launched from a lobby; IPX, a modem, a serial port and the Gaming
    // Zone; and dialling, or having failed to get through.
    for (const uint32_t command : {0xa000au, 0xa0010u, 0xa0011u, 0xa0012u, 0xa0028u, 0xa0008u, 0xa0009u, 0xa0064u})
        _machine.setCommand(kNetwork, command, [](ScriptCall &c) { *c.at(0) = 0; });
    _machine.setCommand(kNetwork, 0xa0065, [](ScriptCall &c) { c.machine.setString(c.at(kPart), {}); });
    // Setting DirectPlay and its lobby up, and what only those could start.
    for (const uint32_t command :
         {0xa0000u, 0xa0002u, 0xa0007u, 0xa000bu, 0xa0020u, 0xa0021u, 0xa0022u, 0xa0023u, 0xa0024u, 0xa0025u, 0xa0029u})
        _machine.setCommand(kNetwork, command, nothing);
    _machine.setCommand(kNetwork, 0xa000f, [this](ScriptCall &c) { *c.at(0) = _access.open != nullptr; });
    _machine.setCommand(kNetwork, 0xa0005, [this](ScriptCall &c) { *c.at(0) = _game.isIn() || _game.isSearching(); });
    _machine.setCommand(kNetwork, 0xa0006, [this](ScriptCall &c) { *c.at(0) = _game.isIn(); });
    _machine.setCommand(kNetwork, 0xa000e, [this](ScriptCall &c) { *c.at(0) = _game.isIn() && _alone; });
    _machine.setCommand(kNetwork, 0xa000d,
                        [this](ScriptCall &c) { hostGame(c.string(0), c.string(kPart), c.bits(2 * kPart), true); });
    _machine.setCommand(kNetwork, 0xa001e,
                        [this](ScriptCall &c) { hostGame(c.string(0), c.string(kPart), c.bits(2 * kPart), false); });
    _machine.setCommand(kNetwork, 0xa001f, [this](ScriptCall &c) { searchAt(c.string(0), c.string(kPart)); });
    _machine.setCommand(kNetwork, 0xa0034, [this](ScriptCall &c) { _game.join(c.bits(0)); });
}

void SessionCommands::hostGame(const std::string &player, const std::string &name, uint32_t slots, bool alone) {
    std::unique_ptr<net::UdpSocket> socket;
    for (uint16_t i = 0; !alone && !socket && _access.open && i < NetGame::kPorts; ++i)
        socket = _access.open(uint16_t(NetGame::kFirstPort + i));
    if (!alone && !socket)
        return;
    const std::string who = player;
    const std::string what = name;
    leave();
    _alone = alone;
    _game = NetGame(std::move(socket), _data);
    _game.update(uint64_t(_steps) * kMillisASecond / kStepsASecond);
    _game.host(who, what, slots);
}

void SessionCommands::searchAt(const std::string &player, const std::string &address) {
    std::unique_ptr<net::UdpSocket> socket = _access.open ? _access.open(0) : nullptr;
    if (!socket)
        return;
    std::vector<net::Address> at;
    const auto addPorts = [&](uint32_t ip) {
        for (uint16_t i = 0; i < NetGame::kPorts; ++i)
            at.push_back({ip, uint16_t(NetGame::kFirstPort + i)});
    };
    net::Address one;
    if (address.find_first_not_of(' ') == std::string::npos) {
        addPorts(net::Address::broadcast(0).ip);
        constexpr uint32_t kThisPc = 0x7f000001;
        addPorts(kThisPc);
    } else if (net::parseAddress(address, 0, one)) {
        if (one.port)
            at.push_back(one);
        else
            addPorts(one.ip);
    } else {
        const auto [host, port] = net::splitHostPort(address, 0);
        uint32_t ip = 0;
        if (_access.resolve && _access.resolve(host, ip)) {
            if (port)
                at.push_back({ip, port});
            else
                addPorts(ip);
        }
    }
    const std::string who = player;
    leave();
    _alone = false;
    _game = NetGame(std::move(socket), _data);
    _game.update(uint64_t(_steps) * kMillisASecond / kStepsASecond);
    _game.search(who, std::move(at));
}

void SessionCommands::leave() {
    _game.leave();
    _machine.stopSharing();
    // So the others hear of it before the socket goes, if they're ever to.
    _game.update(uint64_t(_steps) * kMillisASecond / kStepsASecond);
    _toTell.clear();
    _chats.clear();
}

void SessionCommands::addGame() {
    _machine.setCommand(kNetwork, 0x23000a, [this](ScriptCall &) { _game.start(_steps + 1); });
    _machine.setCommand(kNetwork, 0x230014, [this](ScriptCall &c) { *c.at(0) = _game.isStarted(); });
    // Quitting leaves what's on the screen to be ended by the scripts.
    for (const uint32_t command : {0x230019u, 0x280019u})
        _machine.setCommand(kNetwork, command, [this](ScriptCall &) {
            _hasQuit = _game.isIn();
            leave();
        });
    _machine.setCommand(kNetwork, 0x23001e, [this](ScriptCall &) {
        const bool was = _game.isIn() || _hasQuit;
        _hasQuit = false;
        leave();
        if (was)
            tell({Kind::kEnded, 0, {}, 0, {}});
    });
    _machine.setCommand(kNetwork, 0x6400ca, [this](ScriptCall &c) {
        *c.at(0) = _game.isIn();
        c.machine.setString(c.at(kPart), _game.agreed().name);
    });
}

void SessionCommands::addPlayers() {
    _machine.setCommand(kNetwork, 0x280096,
                        [this](ScriptCall &c) { *c.at(0) = uint32_t(_game.agreed().players.size()); });
    _machine.setCommand(kNetwork, 0x2800b3, [this](ScriptCall &c) {
        const uint32_t n = c.bits(0);
        const std::vector<NetGame::Player> &players = _game.agreed().players;
        *c.at(kPart) = n < players.size() ? players[n].number : NetGame::kNobody;
    });
    _machine.setCommand(kNetwork, 0x280097, [this](ScriptCall &c) {
        const NetGame::Player *p = _game.player(c.bits(0));
        c.machine.setString(c.at(kPart), p ? p->name : std::string());
    });
    _machine.setCommand(kNetwork, 0x280098, [this](ScriptCall &c) { *c.at(0) = _game.me(); });
    _machine.setCommand(kNetwork, 0x280099, [this](ScriptCall &c) { *c.at(0) = _game.agreed().host; });
    // Without a game this PC is its own host.
    _machine.setCommand(kNetwork, 0x28009a, [this](ScriptCall &c) { *c.at(0) = !_game.isIn() || _game.isHost(); });
    _machine.setCommand(kNetwork, 0x2800ce, [this](ScriptCall &c) {
        const NetGame::Player *p = _game.player(c.bits(0));
        *c.at(kPart) = p ? p->slot : NetGame::kNoSlot;
    });
    const auto playerIn = [this](uint32_t slot) {
        const NetGame::Player *p = _game.playerIn(slot);
        return p ? p->number : NetGame::kNobody;
    };
    _machine.setCommand(kNetwork, 0x2800cf, [playerIn](ScriptCall &c) { *c.at(kPart) = playerIn(c.bits(0)); });
    _machine.setCommand(kNetwork, 0x2800cb, [this, playerIn](ScriptCall &c) {
        const uint32_t slot = c.bits(0);
        *c.at(kPart) = slot < NetGame::kMostSlots && _game.agreed().open[slot];
        *c.at(2 * kPart) = playerIn(slot);
    });
    _machine.setCommand(kNetwork, 0x2800cc, [this](ScriptCall &c) {
        const uint32_t slot = c.bits(0);
        const bool open = c.bits(kPart) != 0;
        tell();
        _game.setOpen(slot, open);
    });
    _machine.setCommand(kNetwork, 0x2800ca, [this](ScriptCall &c) { _game.eject(c.bits(0)); });
    _machine.setCommand(kNetwork, 0x2800fa, [this](ScriptCall &c) {
        *c.at(kPart) = std::bit_cast<uint32_t>(float(_game.quietMs(c.bits(0))) / float(kMillisASecond));
    });
}

// The scripts ask for one, and their own answer to the event it comes back
// as says whether it's so.
void SessionCommands::addChoices() {
    _machine.setCommand(kNetwork, 0x6400c3, [this](ScriptCall &c) {
        const std::string key = c.string(0);
        const uint32_t value = c.bits(kPart);
        tell();
        _game.askNumber(key, value);
    });
    _machine.setCommand(kNetwork, 0x6400c2, [this](ScriptCall &c) {
        const std::string key = c.string(0);
        const std::string value = c.string(kPart);
        tell();
        _game.askText(key, value);
    });
    _machine.setCommand(kNetwork, 0x6400c9, [this](ScriptCall &c) { _game.setNumber(c.string(0), c.bits(kPart)); });
    _machine.setCommand(kNetwork, 0x6400c7, [this](ScriptCall &c) { _game.setText(c.string(0), c.string(kPart)); });
    _machine.setCommand(kNetwork, 0x6400c5, [this](ScriptCall &c) {
        const auto it = _game.agreed().numbers.find(c.string(0));
        *c.at(kPart) = it == _game.agreed().numbers.end() ? 0 : it->second;
    });
    _machine.setCommand(kNetwork, 0x6400c4, [this](ScriptCall &c) {
        const auto it = _game.agreed().texts.find(c.string(0));
        c.machine.setString(c.at(kPart), it == _game.agreed().texts.end() ? std::string() : it->second);
    });
    // Copying what's agreed to the others, which is done anyway.
    for (const uint32_t command : {0x64012cu, 0x640136u})
        _machine.setCommand(kNetwork, command, nothing);
}

void SessionCommands::addChats() {
    _machine.setCommand(kNetwork, 0x2800b0, [this](ScriptCall &c) { _game.chat(c.bits(0), c.string(kPart)); });
    _machine.setCommand(kNetwork, 0x2800b1, [this](ScriptCall &c) { *c.at(0) = uint32_t(_chats.size()); });
    _machine.setCommand(kNetwork, 0x2800b2, [this](ScriptCall &c) {
        const uint32_t n = c.bits(0);
        const Said said = n < _chats.size() ? _chats[n] : Said();
        *c.at(kPart) = said.who;
        // The chat screen of a battle has a line from before there was a
        // name, and wants the text where that goes.
        const bool hasName = c.words.size() > 3 * kPart;
        c.machine.setString(c.at(2 * kPart), hasName ? said.name : said.text);
        if (hasName)
            c.machine.setString(c.at(3 * kPart), said.text);
    });
    _machine.setCommand(kNetwork, 0x5a0000, [](ScriptCall &c) {
        c.machine.setString(c.at(0), textIn(c.words.subspan(std::min(kPart, c.words.size()))));
    });
    _machine.setCommand(kNetwork, 0x5a0005, [](ScriptCall &c) {
        std::vector<std::string> with;
        for (size_t i = 2 * kPart; i < c.words.size(); i += kPart)
            with.push_back(c.string(i));
        c.machine.setString(c.at(0), filledIn(c.string(kPart), with));
    });
}

void SessionCommands::addChecks() {
    // The program has no function for these, which are the makers' notes and
    // checks, and passes over them (0x596250).
    for (const uint32_t command :
         {0x3c0000u, 0x3c0001u, 0x3c0014u, 0x3c012bu, 0x3c0140u, 0x46005au, 0x460064u, 0x46006eu, 0x460078u, 0x460082u,
          0x46008cu, 0x4600d2u, 0x460104u, 0x46010eu, 0x460118u, 0x460122u, 0x460131u, 0x460136u, 0x46015eu, 0x460168u})
        _machine.setCommand(kNetwork, command, nothing);
    // The makers' checks of what runs where, and a log of the command line.
    for (const uint32_t check : {0x5a000au, 0x5a0014u, 0x5a0078u})
        _machine.setCommand(kNetwork, check, nothing);
    _machine.setCommand(kNetwork, 0x5a01c2, [](ScriptCall &c) {
        const ScriptObject *o = c.machine.object(c.bits(0));
        *c.at(kPart) = o && o->isShared();
    });
    _machine.setCommand(kNetwork, 0x5a01c3, [](ScriptCall &c) { *c.at(0) = c.frame.object->isShared(); });
    _machine.setCommand(kNetwork, 0x5a01c9, [this](ScriptCall &c) { *c.at(0) = _game.isWaiting(); });
    _machine.setCommand(kNetwork, 0x3200fa, [this](ScriptCall &c) {
        *c.at(0) = _game.isWaiting() ? UINT32_MAX : _game.delay(); // (0x491ca0)
    });
    _machine.setCommand(kNetwork, 0x3200fc, [this](ScriptCall &c) { *c.at(0) = _game.frame(); });

    _machine.setCommand(kNetwork, 0x460140, [this](ScriptCall &c) { *c.at(0) = _game.isSkewed(); });
    // As in the program, whose scripts show the makers a note when it isn't 0.
    _machine.setCommand(kNetwork, 0x460163, [](ScriptCall &c) { *c.at(0) = 0; });
    _machine.setCommand(kNetwork, 0x5a01ca, [this](ScriptCall &c) { *c.at(0) = _game.framesApart(); });
    _machine.setCommand(kNetwork, 0x5a01cb, [this](ScriptCall &c) { *c.at(0) = _game.apartLast(); });
    _machine.setCommand(kNetwork, 0x4601f4, [this](ScriptCall &c) {
        for (const ScriptThread &t : c.frame.object->threads) {
            addToCheck(t.running);
            addToCheck(t.cursor.line);
        }
    });
    for (const uint32_t command : {0x460208u, 0x460212u})
        _machine.setCommand(kNetwork, command, [this](ScriptCall &c) { addToCheck(c.bits(0)); });
    _machine.setCommand(kNetwork, 0x460276, [this](ScriptCall &c) {
        // The place as it's set; what's between two frames is the picture's.
        constexpr size_t kAxes = 3;
        const uint32_t *position = c.at(0);
        for (size_t i = 0; i < kAxes; ++i)
            addToCheck(position[i]);
    });
}

void SessionCommands::addToCheck(uint32_t word) {
    constexpr uint32_t kPrime = 16777619; // FNV-1a's
    for (int i = 0; i < 4; ++i)
        _sum = (_sum ^ (word >> (8 * i) & 0xff)) * kPrime;
}

void SessionCommands::update() {
    ++_steps;
    _game.update(uint64_t(_steps) * kMillisASecond / kStepsASecond);
    tell();
    _game.tellChanges();
    tell();
}

bool SessionCommands::beforeFrame() {
    if (!_game.isIn())
        return true;
    const std::optional<NetGame::Frame> frame = _game.nextFrame();
    if (!frame)
        return !_game.isStarted();
    if (frame->seed)
        _machine.startSharing(frame->seed);
    tell();
    for (const NetGame::Order &o : frame->orders) {
        ScriptOrder order;
        if (unpack(o.what, order))
            _machine.giveOrder(order);
    }
    checkFrame();
    return true;
}

void SessionCommands::checkFrame() {
    if (!isBetweenPeople() || ++_sinceCheck < kFramesACheck)
        return;
    _sinceCheck = 0;
    _sum = 2166136261u; // FNV-1a's start
    addToCheck(_machine.sharedSum());
    _machine.event(kSyncCheck);
    _game.check(_sum);
}

void SessionCommands::tell() {
    for (NetGame::Event &e : _game.takeEvents())
        _toTell.push_back(std::move(e));
    while (!_toTell.empty()) {
        const NetGame::Event event = std::move(_toTell.front());
        _toTell.pop_front();
        tell(event);
    }
}

void SessionCommands::tell(const NetGame::Event &event) {
    const auto send = [&](int32_t which, uint32_t who, const std::string &text, uint32_t value) {
        ScriptEventValue name{kString, {}};
        _machine.setString(name.value.data(), text);
        _machine.event(which, {{kByPlayer, {kInt, {who}}}, {kWithText, name}, {kWithValue, {kInt, {value}}}});
    };
    const auto lost = [&](int32_t how) {
        send(how, event.who, event.text, 0);
        send(kLostPlayer, event.who, event.text, 0);
    };
    switch (event.kind) {
    case Kind::kFound:
        return send(kNewSession, event.who, event.text, 0);
    case Kind::kGone:
        return send(kLostSession, event.who, event.text, 0);
    case Kind::kJoined:
        return send(kNewPlayer, event.who, event.text, 0);
    case Kind::kLeft:
        return lost(kPlayerQuit);
    case Kind::kEjected:
        return lost(kPlayerEjected);
    case Kind::kVanished:
        return lost(kPlayerVanished);
    case Kind::kAskNumber:
        return send(kAskNumber, event.who, event.text, event.number);
    case Kind::kAskText: {
        ScriptEventValue key{kString, {}};
        ScriptEventValue value{kString, {}};
        _machine.setString(key.value.data(), event.text);
        _machine.setString(value.value.data(), event.asked);
        return _machine.event(kAskText, {{kByPlayer, {kInt, {event.who}}}, {kWithText, key}, {kWithValue, value}});
    }
    case Kind::kChanged:
        return send(kChange, event.who, {}, 0);
    case Kind::kChat:
        // Kept with it, as they may have left when it's read.
        _chats.push_front({event.who, _game.player(event.who) ? _game.player(event.who)->name : "", event.text});
        if (_chats.size() > kMostChats)
            _chats.pop_back();
        return send(kChat, event.who, event.text, 0);
    case Kind::kStarted:
        return send(kGameStarting, event.who, {}, 0);
    case Kind::kEnded:
        _machine.stopSharing();
        return send(kGameEnded, event.who, {}, 0);
    }
}

} // namespace reluva::gamepp
