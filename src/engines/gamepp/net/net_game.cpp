// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/net/net_game.h"

#include "engines/gamepp/net/packed.h"

#include <algorithm>
#include <random>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kMagic = 0x31464352; // "RCF1", with the last for these rules
constexpr uint64_t kLookMs = 1000;
constexpr uint64_t kFoundMs = 5000; // a game not heard of for so long has gone
constexpr uint64_t kKnockMs = 250;
constexpr uint64_t kJoinMs = 10000;
constexpr uint64_t kLeaveMs = 5000;
constexpr uint64_t kLobbyQuietMs = 15000;
// A mission can take a slow PC long to load, and the game's own scripts put
// a player out after 60 seconds.
constexpr uint64_t kHostQuietMs = 45000;
constexpr uint64_t kPlayerQuietMs = 90000;
constexpr uint64_t kTakeOverMs = 15000;
constexpr uint32_t kMillisAFrame = 125;
constexpr size_t kMostKept = 128;
constexpr size_t kMostChecks = 64;
constexpr size_t kMostFound = 64;
constexpr size_t kLongestText = 512;
constexpr size_t kMostOrders = 256; // waiting, of this player's

enum class DatagramKind : uint8_t {
    kLook,    ///< Is there a game?
    kGame,    ///< There is.
    kKnock,   ///< Let me in, or, after the host has gone, back in.
    kRefused, ///< No.
    kLink,    ///< A Link's, between two who have met.
};
struct Datagram {
    uint32_t magic = kMagic;
    DatagramKind kind{};
    uint32_t game = 0;
    uint32_t token = 0;
    uint32_t number = 0;
    uint32_t data = 0;
    uint32_t played = 0;
    std::string name = {};
    Bytes bytes = {};
    void keep(Snapshot &s) { s(magic, kind, game, token, number, data, played, name, bytes); }
};

uint32_t randomNumber() {
    static std::random_device source;
    return std::max(1u, uint32_t(source()));
}

template<typename Items, typename Number>
bool contains(const Items &items, const Number &n) {
    return std::find(items.begin(), items.end(), n) != items.end();
}

} // namespace

struct NetGame::Message {
    enum class Kind : uint8_t {
        kWelcome, ///< From the host: a player's number, and the last frame the host has.
        kAgreed,
        kFrame,
        kPlayed,
        kOrder,
        kAskNumber,
        kAskText,
        kChat,
        kCheck,
        kApart,
        kBye,
        kEjected,
    };
    Kind kind{};
    uint32_t number = 0;
    uint32_t other = 0;
    std::string key = {};
    std::string text = {};
    Bytes bytes = {};
    void keep(Snapshot &s) { s(kind, number, other, key, text, bytes); }
};

NetGame::NetGame(std::unique_ptr<net::UdpSocket> socket, uint32_t data) : _socket(std::move(socket)), _data(data) {
}

void NetGame::add(Event::Kind kind, uint32_t who, const std::string &text, uint32_t number) {
    _events.push_back({kind, who, text, number, {}});
}

std::vector<NetGame::Event> NetGame::takeEvents() {
    return std::exchange(_events, {});
}

const NetGame::Player *NetGame::player(uint32_t number) const {
    for (const Player &p : _agreed.players)
        if (p.number == number)
            return &p;
    return nullptr;
}

const NetGame::Player *NetGame::playerIn(uint32_t slot) const {
    for (const Player &p : _agreed.players)
        if (p.slot == slot)
            return &p;
    return nullptr;
}

NetGame::Peer *NetGame::peer(uint32_t number) {
    for (const auto &p : _peers)
        if (p->number == number && !p->leaving)
            return p.get();
    return nullptr;
}

const NetGame::Peer *NetGame::peer(uint32_t number) const {
    for (const auto &p : _peers)
        if (p->number == number && !p->leaving)
            return p.get();
    return nullptr;
}

// Coming and going.

void NetGame::host(const std::string &player, const std::string &game, size_t slots) {
    leave();
    _id = randomNumber();
    _me = _nextNumber = 1;
    ++_nextNumber;
    _agreed.name = game;
    _agreed.host = _me;
    _agreed.players.push_back({_me, 0, player, 0, 0});
    std::fill_n(_agreed.open.begin(), std::min(kMostSlots, slots), true);
    add(Event::Kind::kJoined, _me, player);
}

void NetGame::search(const std::string &player, std::vector<net::Address> at) {
    leave();
    _name = player;
    _searching = true;
    _searchAt = std::move(at);
    look();
}

void NetGame::join(uint32_t game) {
    const auto it = std::find_if(_found.begin(), _found.end(), [&](const Found &f) { return f.id == game; });
    if (it == _found.end() || isIn())
        return;
    _knock = {game, it->at, randomNumber(), _nowMs, 0};
    knock();
}

void NetGame::leave() {
    // The host's last frames go to everyone with its leave.
    tell({.kind = Message::Kind::kBye});
    for (const auto &p : _peers)
        if (!p->leaving) {
            p->leaving = true;
            p->sinceMs = _nowMs;
        }
    end();
    _searching = false;
    _found.clear();
}

void NetGame::end() {
    _knock.reset();
    _id = 0;
    _me = kNobody;
    _agreed = {};
    _dirty = _skewed = _started = _waiting = false;
    _newest = _played = 0;
    _frames.clear();
    _kept.clear();
    _next = {};
    _unanswered.clear();
    _orders = 0;
    _ordered.clear();
    _lostHost.reset();
    _takingOver.reset();
    _checks.clear();
    _framesApart = _apartLast = 0;
}

void NetGame::look() {
    _lookedMs = _nowMs;
    for (const net::Address &a : _searchAt)
        send(a, packed(Datagram{.kind = DatagramKind::kLook}));
}

void NetGame::knock() {
    if (!_knock)
        return;
    _knock->sentMs = _nowMs;
    Datagram d{.kind = DatagramKind::kKnock, .game = _knock->game, .token = _knock->token};
    d.number = _me;
    d.data = _data;
    d.played = _newest;
    d.name = _name;
    send(_knock->at, packed(d));
}

void NetGame::send(const net::Address &to, const Bytes &data) {
    // One that can't be sent is as good as lost, and is said again.
    if (_socket)
        _socket->send(to, data);
}

void NetGame::tell(Peer &to, const Message &m) {
    if (!to.leaving)
        to.link.send(packed(m));
}

void NetGame::tell(const Message &m) {
    for (const auto &p : _peers)
        tell(*p, m);
}

// What comes in.

void NetGame::update(uint64_t nowMs) {
    _nowMs = nowMs;
    receive();
    forgetQuiet();
    if (_searching && !isIn() && _nowMs - _lookedMs >= kLookMs)
        look();
    if (_knock && _nowMs - _knock->sentMs >= kKnockMs)
        knock();
    tellChanges();
    if (_takingOver)
        finishTakingOver();
    for (const auto &p : _peers)
        p->link.update(_nowMs, [&](const Bytes &bytes) {
            send(p->at, packed(Datagram{.kind = DatagramKind::kLink, .token = p->token, .bytes = bytes}));
        });
    std::erase_if(_peers,
                  [&](const auto &p) { return p->leaving && (p->link.isDone() || _nowMs - p->sinceMs > kLeaveMs); });
}

void NetGame::tellChanges() {
    if (!std::exchange(_dirty, false))
        return;
    tell({.kind = Message::Kind::kAgreed, .bytes = packed(_agreed)});
    add(Event::Kind::kChanged, _me);
}

void NetGame::receive() {
    if (!_socket)
        return;
    net::Address from;
    Bytes data;
    while (_socket->receive(from, data))
        datagram(from, data);
}

void NetGame::datagram(const net::Address &from, const Bytes &data) {
    Datagram d;
    if (!unpack(data, d) || d.magic != kMagic)
        return;
    switch (d.kind) {
    case DatagramKind::kLook:
        if (isHost() && !_started && !_next.number)
            send(from, packed(Datagram{.kind = DatagramKind::kGame, .game = _id, .name = _agreed.name}));
        return;
    case DatagramKind::kGame: {
        if (!_searching || isIn() || d.name.size() > kLongestText)
            return;
        const auto it = std::find_if(_found.begin(), _found.end(), [&](const Found &f) { return f.id == d.game; });
        if (it != _found.end()) {
            it->heardMs = _nowMs;
        } else if (_found.size() < kMostFound) {
            _found.push_back({d.game, from, d.name, _nowMs});
            add(Event::Kind::kFound, d.game, d.name);
        }
        return;
    }
    case DatagramKind::kKnock:
        if (isHost() && d.game == _id && d.token && d.name.size() <= kLongestText)
            knocked(from, d.token, d.played, d.name, d.number, d.data);
        return;
    case DatagramKind::kRefused:
        if (_knock && _knock->token == d.token && !isIn())
            _knock.reset();
        return;
    case DatagramKind::kLink:
        break;
    }
    const auto it = std::find_if(_peers.begin(), _peers.end(), [&](const auto &p) { return p->token == d.token; });
    Peer *who = it != _peers.end() ? it->get() : nullptr;
    if (!who) {
        // The first from the host is its answer to a knock.
        if (!_knock || _knock->token != d.token)
            return;
        who = _peers.emplace_back(std::make_unique<Peer>()).get();
        who->token = d.token;
        who->link = Link(_nowMs);
    }
    who->at = from;
    std::vector<Bytes> messages;
    if (!who->link.receive(d.bytes, _nowMs, messages))
        return;
    const uint32_t token = d.token;
    for (const Bytes &m : messages) {
        Message message;
        // What's done about one can be the end of who sent it.
        const auto still =
            std::find_if(_peers.begin(), _peers.end(), [&](const auto &p) { return p->token == token && !p->leaving; });
        if (still == _peers.end() || !unpack(m, message))
            return;
        handle(**still, message);
    }
}

void NetGame::knocked(const net::Address &from, uint32_t token, uint32_t played, const std::string &name,
                      uint32_t number, uint32_t data) {
    if (std::any_of(_peers.begin(), _peers.end(), [&](const auto &p) { return p->token == token; }))
        return;
    const auto meet = [&](uint32_t who) -> Peer & {
        Peer &p = *_peers.emplace_back(std::make_unique<Peer>());
        p.number = who;
        p.at = from;
        p.token = token;
        p.link = Link(_nowMs);
        p.played = played;
        return p;
    };
    if (_takingOver) {
        if (!contains(_takingOver->missing, number))
            return;
        std::erase(_takingOver->missing, number);
        _takingOver->newest = std::max(_takingOver->newest, played);
        tell(meet(number), {.kind = Message::Kind::kWelcome, .number = number, .other = _newest});
        return;
    }
    uint32_t slot = 0;
    while (slot < kMostSlots && (!_agreed.open[slot] || playerIn(slot)))
        ++slot;
    if (_started || _next.number || slot == kMostSlots) {
        send(from, packed(Datagram{.kind = DatagramKind::kRefused, .token = token}));
        return;
    }
    Peer &p = meet(_nextNumber++);
    _skewed = _skewed || data != _data;
    tell(p, {.kind = Message::Kind::kWelcome, .number = p.number, .other = uint32_t(data != _data)});
    Agreed now = _agreed;
    now.players.push_back({p.number, slot, name, from.ip, from.port});
    agree(now);
    _dirty = true;
}

void NetGame::handle(Peer &from, const Message &m) {
    const bool fromHost = from.number == _agreed.host || (from.number == kNobody && _knock);
    switch (m.kind) {
    case Message::Kind::kWelcome: {
        if (!_knock)
            return;
        const Knock with = *_knock;
        _knock.reset();
        if (_started) {
            // Another has taken over from a host who went, and may not have all the frames.
            from.number = _agreed.host;
            _lostHost.reset();
            for (const Frame &f : _kept)
                if (f.number > m.other)
                    tell(from, {.kind = Message::Kind::kFrame, .bytes = packed(f)});
            for (const Order &o : _unanswered)
                tell(from, {.kind = Message::Kind::kOrder, .number = o.number, .bytes = o.what});
            _next = {};
            return;
        }
        _id = with.game;
        _me = m.number;
        _skewed = m.other != 0;
        from.number = 1;
        _agreed.host = 1;
        _searching = false;
        _found.clear();
        return;
    }
    case Message::Kind::kAgreed: {
        Agreed now;
        if (fromHost && !isHost() && !_started && unpack(m.bytes, now)) {
            agree(now);
            add(Event::Kind::kChanged, now.host);
        }
        return;
    }
    case Message::Kind::kFrame: {
        Frame f;
        if ((fromHost || _takingOver) && unpack(m.bytes, f) && f.number == _newest + 1)
            keepFrame(f);
        return;
    }
    case Message::Kind::kPlayed:
        from.played = m.number;
        return;
    case Message::Kind::kOrder:
        if (isHost())
            _next.orders.push_back({from.number, m.number, m.bytes});
        return;
    case Message::Kind::kAskNumber:
    case Message::Kind::kAskText:
        if (isHost()) {
            add(m.kind == Message::Kind::kAskText ? Event::Kind::kAskText : Event::Kind::kAskNumber, from.number, m.key,
                m.number);
            _events.back().asked = m.text;
        }
        return;
    case Message::Kind::kChat:
        if (m.text.size() > kLongestText)
            return;
        if (!isHost()) {
            add(Event::Kind::kChat, m.other, m.text);
        } else if (m.number == _me) {
            add(Event::Kind::kChat, from.number, m.text);
        } else if (Peer *to = peer(m.number)) {
            tell(*to, {.kind = Message::Kind::kChat, .number = m.number, .other = from.number, .text = m.text});
        }
        return;
    case Message::Kind::kCheck:
        // One of a frame that's been forgotten can't be compared.
        if (isHost() && m.number + kMostChecks > _played && m.number <= _newest) {
            _checks[m.number].theirs[from.number] = m.other;
            compare(m.number);
        }
        return;
    case Message::Kind::kApart:
        if (fromHost) {
            _framesApart = m.number;
            _apartLast = m.other;
        }
        return;
    case Message::Kind::kBye:
        if (isHost() && from.number != _me)
            lose(from.number, Event::Kind::kLeft);
        else if (fromHost)
            loseHost(Event::Kind::kLeft);
        return;
    case Message::Kind::kEjected:
        if (fromHost && !isHost()) {
            _peers.clear();
            end();
            add(Event::Kind::kEnded);
        }
        return;
    }
}

void NetGame::forgetQuiet() {
    std::erase_if(_found, [&](const Found &f) {
        if (_nowMs - f.heardMs <= kFoundMs)
            return false;
        add(Event::Kind::kGone, f.id, f.name);
        return true;
    });
    if (_knock && !isIn() && _nowMs - _knock->sinceMs > kJoinMs)
        _knock.reset();
    const uint64_t most = !_started ? kLobbyQuietMs : isHost() ? kPlayerQuietMs : kHostQuietMs;
    std::vector<uint32_t> quiet;
    for (const auto &p : _peers)
        if (!p->leaving && _nowMs - p->link.heardMs() > most)
            quiet.push_back(p->number);
    for (const uint32_t n : quiet) {
        if (isHost())
            lose(n, Event::Kind::kVanished);
        else
            loseHost(Event::Kind::kVanished);
    }
    // The one who should have taken over doesn't answer either.
    if (_lostHost && _knock && _nowMs - _knock->sinceMs > kTakeOverMs)
        loseHost(Event::Kind::kVanished);
}

// What's agreed on.

NetGame::Agreed &NetGame::changing() {
    if (!_started)
        return _agreed;
    if (!_next.agreed)
        _next.agreed = _agreed;
    return *_next.agreed;
}

void NetGame::agree(const Agreed &now) {
    const std::vector<Player> before = std::move(_agreed.players);
    _agreed = now;
    const auto isIn = [](const std::vector<Player> &in, uint32_t number) {
        return std::any_of(in.begin(), in.end(), [&](const Player &p) { return p.number == number; });
    };
    for (const Player &p : before)
        if (!isIn(_agreed.players, p.number))
            add(Event::Kind::kLeft, p.number, p.name);
    for (const Player &p : _agreed.players)
        if (!isIn(before, p.number))
            add(Event::Kind::kJoined, p.number, p.name);
}

void NetGame::askNumber(const std::string &key, uint32_t value) {
    if (isHost())
        add(Event::Kind::kAskNumber, _me, key, value);
    else if (Peer *host = peer(_agreed.host))
        tell(*host, {.kind = Message::Kind::kAskNumber, .number = value, .key = key});
}

void NetGame::askText(const std::string &key, const std::string &value) {
    if (isHost()) {
        add(Event::Kind::kAskText, _me, key);
        _events.back().asked = value;
    } else if (Peer *host = peer(_agreed.host)) {
        tell(*host, {.kind = Message::Kind::kAskText, .key = key, .text = value});
    }
}

void NetGame::setNumber(const std::string &key, uint32_t value) {
    if (!isHost())
        return;
    changing().numbers[key] = value;
    _dirty = !_started;
}

void NetGame::setText(const std::string &key, const std::string &value) {
    if (!isHost())
        return;
    changing().texts[key] = value;
    _dirty = !_started;
}

void NetGame::setOpen(uint32_t slot, bool open) {
    if (!isHost() || slot >= kMostSlots)
        return;
    changing().open[slot] = open;
    _dirty = !_started;
}

void NetGame::eject(uint32_t number) {
    Peer *p = peer(number);
    if (!isHost() || !p)
        return;
    tell(*p, {.kind = Message::Kind::kEjected});
    lose(number, Event::Kind::kEjected);
}

void NetGame::chat(uint32_t to, const std::string &text) {
    if (!isIn())
        return;
    const std::string said = text.substr(0, kLongestText);
    if (to == _me)
        add(Event::Kind::kChat, _me, said);
    else if (Peer *p = peer(isHost() ? to : _agreed.host))
        tell(*p, {.kind = Message::Kind::kChat, .number = to, .other = _me, .text = said});
}

// The frames.

void NetGame::start(uint32_t seed) {
    if (!isHost() || _started || _next.number)
        return;
    _next.number = 1;
    _next.seed = seed;
}

void NetGame::order(const Bytes &what) {
    if (!_started || _unanswered.size() >= kMostOrders)
        return;
    const Order o = _unanswered.emplace_back(Order{_me, ++_orders, what});
    if (isHost())
        _next.orders.push_back(o);
    else if (Peer *host = peer(_agreed.host))
        tell(*host, {.kind = Message::Kind::kOrder, .number = o.number, .bytes = what});
}

void NetGame::makeFrame() {
    Frame f = std::exchange(_next, {});
    f.number = _newest + 1;
    // After a host has gone its orders are given again, and some may have been in its last frames.
    std::map<uint32_t, uint32_t> ordered = _ordered;
    std::erase_if(f.orders, [&](const Order &o) {
        uint32_t &last = ordered[o.player];
        const bool isOld = o.number <= last;
        last = std::max(last, o.number);
        return isOld;
    });
    tell({.kind = Message::Kind::kFrame, .bytes = packed(f)});
    keepFrame(f);
}

void NetGame::keepFrame(const Frame &f) {
    _newest = f.number;
    _frames.push_back(f);
    _kept.push_back(f);
    if (_kept.size() > kMostKept)
        _kept.pop_front();
    for (const Order &o : f.orders)
        _ordered[o.player] = std::max(_ordered[o.player], o.number);
    while (!_unanswered.empty() && _unanswered.front().number <= _ordered[_me])
        _unanswered.pop_front();
}

std::optional<NetGame::Frame> NetGame::nextFrame() {
    _waiting = false;
    if (_frames.empty() && isHost() && !_takingOver && (_started || _next.number)) {
        const bool isBehind = std::any_of(_peers.begin(), _peers.end(), [&](const auto &p) {
            return !p->leaving && p->played + kMostAhead <= _newest;
        });
        if (!isBehind)
            makeFrame();
    }
    if (_frames.empty()) {
        _waiting = _started;
        return std::nullopt;
    }
    const Frame f = std::move(_frames.front());
    _frames.pop_front();
    play(f);
    return f;
}

void NetGame::play(const Frame &f) {
    _played = f.number;
    if (!std::exchange(_started, true))
        add(Event::Kind::kStarted, _me);
    for (const auto &[who, how] : f.gone) {
        const Player *p = player(who);
        if (!p)
            continue;
        add(how, who, p->name);
        std::erase_if(_agreed.players, [&who = who](const Player &q) { return q.number == who; });
    }
    if (f.agreed) {
        // The players are as the frames have them; a host who took over stays so.
        const uint32_t host = _agreed.host;
        std::vector<Player> players = std::move(_agreed.players);
        _agreed = *f.agreed;
        _agreed.host = host;
        _agreed.players = std::move(players);
        add(Event::Kind::kChanged, host);
    }
    if (Peer *host = isHost() ? nullptr : peer(_agreed.host))
        tell(*host, {.kind = Message::Kind::kPlayed, .number = f.number});
}

void NetGame::check(uint32_t sum) {
    if (_agreed.players.size() < 2)
        return;
    if (!isHost()) {
        if (Peer *host = peer(_agreed.host))
            tell(*host, {.kind = Message::Kind::kCheck, .number = _played, .other = sum});
        return;
    }
    _checks[_played].mine = sum;
    compare(_played);
    while (_checks.size() > kMostChecks)
        _checks.erase(_checks.begin());
}

void NetGame::compare(uint32_t frame) {
    const Check &c = _checks[frame];
    if (!c.mine || c.theirs.size() + 1 < _agreed.players.size())
        return;
    _apartLast = uint32_t(
        std::count_if(c.theirs.begin(), c.theirs.end(), [&](const auto &their) { return their.second != *c.mine; }));
    _framesApart += _apartLast != 0;
    _checks.erase(frame);
    tell({.kind = Message::Kind::kApart, .number = _framesApart, .other = _apartLast});
}

uint64_t NetGame::quietMs(uint32_t number) const {
    const Peer *p = peer(number);
    return p ? _nowMs - p->link.heardMs() : 0;
}

uint32_t NetGame::delay() const {
    const Peer *host = isHost() ? nullptr : peer(_agreed.host);
    return 1 + (host ? uint32_t(host->link.roundTripMs() / kMillisAFrame) : 0);
}

// Players who go.

void NetGame::lose(uint32_t number, Event::Kind how) {
    if (Peer *p = peer(number)) {
        p->leaving = true;
        p->sinceMs = _nowMs;
    }
    if (_takingOver)
        std::erase(_takingOver->missing, number);
    if (_started || _next.number) {
        _next.gone.push_back({number, how});
        return;
    }
    const Player *p = player(number);
    if (!p)
        return;
    add(how, number, p->name);
    std::erase_if(_agreed.players, [&](const Player &q) { return q.number == number; });
    _dirty = true;
}

void NetGame::loseHost(Event::Kind how) {
    _peers.clear();
    if (!_started) {
        end();
        add(Event::Kind::kEnded);
        return;
    }
    // Every copy knows the same players, so they all turn to the same one.
    if (_lostHost)
        _next.gone.push_back(*_lostHost);
    _lostHost = {_agreed.host, how};
    std::vector<uint32_t> left;
    for (const Player &p : _agreed.players)
        if (p.number != _agreed.host && std::none_of(_next.gone.begin(), _next.gone.end(),
                                                     [&](const auto &gone) { return gone.first == p.number; }))
            left.push_back(p.number);
    if (left.empty()) {
        end();
        add(Event::Kind::kEnded);
        return;
    }
    const uint32_t next = *std::min_element(left.begin(), left.end());
    _agreed.host = next;
    if (next == _me) {
        std::erase(left, _me);
        _knock.reset();
        _takingOver = {left, _nowMs, _newest};
        _next.orders.assign(_unanswered.begin(), _unanswered.end());
        return;
    }
    const Player *p = player(next);
    _knock = {_id, {p->ip, p->port}, randomNumber(), _nowMs, 0};
    knock();
}

void NetGame::finishTakingOver() {
    if (!_takingOver->missing.empty() && _nowMs - _takingOver->sinceMs > kTakeOverMs)
        for (const uint32_t n : std::vector<uint32_t>(_takingOver->missing))
            lose(n, Event::Kind::kVanished);
    const bool isShort = _newest < _takingOver->newest && _nowMs - _takingOver->sinceMs <= 2 * kTakeOverMs;
    if (!_takingOver->missing.empty() || isShort)
        return;
    for (const auto &p : _peers)
        for (const Frame &f : _kept)
            if (f.number > p->played)
                tell(*p, {.kind = Message::Kind::kFrame, .bytes = packed(f)});
    for (const auto &p : _peers)
        p->played = std::max(p->played, _played);
    _takingOver.reset();
    _checks.clear();
    if (_lostHost)
        _next.gone.push_back(*_lostHost);
    _lostHost.reset();
}

} // namespace reluva::gamepp
