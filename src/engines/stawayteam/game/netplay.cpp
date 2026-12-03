// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stawayteam/game/netplay.h"

#include <algorithm>
#include <cstring>
#include <random>

namespace reluva::stawayteam::netplay {

namespace {

// Every datagram starts with these, then its type; the rest is the
// type's. Numbers are little-endian, strings a byte's length and then
// their bytes.
constexpr uint8_t kMagic[4] = {'R', 'S', 'A', 'T'};
enum Type : uint8_t {
    kAsk = 1, // is there a game?
    kHere,    // players, open, the game's name
    kJoin,    // nonce, name
    kWelcome, // nonce
    kRefuse,  // nonce
    kState,   // the lobby: see sendState()
    kChat,    // the first line's number, how many, and the lines
    kBye,     // gone
    kWorld,   // a chunk of the world: see sendChunk()
};
// The host sends the chat's last lines each time: the player takes those
// it hasn't had. A line lost is only lost if more than this many follow it
// before the next state arrives.
constexpr size_t kLinesSent = 16;

class Writer {
public:
    explicit Writer(Type type) : _data(std::begin(kMagic), std::end(kMagic)) { _data.push_back(type); }
    void u8(uint32_t v) { _data.push_back(uint8_t(v)); }
    void u32(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            _data.push_back(uint8_t(v >> (8 * i)));
    }
    void text(const std::string &s) {
        const size_t n = std::min<size_t>(s.size(), 255);
        u8(uint32_t(n));
        _data.insert(_data.end(), s.begin(), s.begin() + std::ptrdiff_t(n));
    }
    void f32(float v) {
        uint32_t bits = 0;
        std::memcpy(&bits, &v, sizeof bits);
        u32(bits);
    }
    void bytes(const uint8_t *p, size_t n) { _data.insert(_data.end(), p, p + n); }
    const std::vector<uint8_t> &data() const { return _data; }

private:
    std::vector<uint8_t> _data;
};

class Reader {
public:
    explicit Reader(const std::vector<uint8_t> &data) : _data(data), _at(5) {}
    bool ok() const { return _ok; }
    uint32_t u8() {
        if (_at + 1 > _data.size()) {
            _ok = false;
            return 0;
        }
        return _data[_at++];
    }
    uint32_t u32() {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i)
            v |= u8() << (8 * i);
        return v;
    }
    float f32() {
        const uint32_t bits = u32();
        float v = 0.0f;
        std::memcpy(&v, &bits, sizeof v);
        return v;
    }
    /** The rest of the datagram. */
    std::vector<uint8_t> rest() {
        std::vector<uint8_t> out(_data.begin() + std::ptrdiff_t(std::min(_at, _data.size())), _data.end());
        _at = _data.size();
        return out;
    }
    std::string text() {
        const size_t n = u8();
        if (!_ok || _at + n > _data.size()) {
            _ok = false;
            return {};
        }
        std::string s(_data.begin() + std::ptrdiff_t(_at), _data.begin() + std::ptrdiff_t(_at + n));
        _at += n;
        return s;
    }

private:
    const std::vector<uint8_t> &_data;
    size_t _at;
    bool _ok = true;
};

void writeCommand(Writer &w, const std::string &map, const Command &c) {
    w.text(map);
    w.u8(uint32_t(c.kind));
    w.u8(uint32_t(c.player));
    w.u32(uint32_t(c.a));
    w.u32(uint32_t(c.b));
    for (float f : {c.x, c.y, c.x2, c.y2})
        w.f32(f);
    w.text(c.text);
}

void readCommand(Reader &r, std::string &map, Command &c) {
    map = r.text();
    c.kind = Command::Kind(r.u8());
    c.player = int(r.u8());
    c.a = int32_t(r.u32());
    c.b = int32_t(r.u32());
    for (float *f : {&c.x, &c.y, &c.x2, &c.y2})
        *f = r.f32();
    c.text = r.text();
}

// A count as the delta keeps it: 7 bits a byte, the top bit set on all
// but the last.
void putCount(std::vector<uint8_t> &out, size_t n) {
    while (n >= 0x80) {
        out.push_back(uint8_t(n | 0x80));
        n >>= 7;
    }
    out.push_back(uint8_t(n));
}

bool getCount(const std::vector<uint8_t> &in, size_t &at, size_t &n) {
    n = 0;
    for (int shift = 0; shift < 35; shift += 7) {
        if (at >= in.size())
            return false;
        const uint8_t b = in[at++];
        n |= size_t(b & 0x7f) << shift;
        if (!(b & 0x80))
            return true;
    }
    return false;
}

// The program names the game for the one who made it (0x511eb7).
std::string gameName(const std::string &host) {
    return host + "'s Game";
}

} // namespace

std::vector<uint8_t> encodeDelta(const std::vector<uint8_t> &base, const std::vector<uint8_t> &next) {
    // Its size, then pairs of runs: unchanged bytes, then changed ones as
    // XORed.
    std::vector<uint8_t> out;
    putCount(out, next.size());
    const auto changed = [&](size_t i) { return next[i] ^ (i < base.size() ? base[i] : 0); };
    size_t i = 0;
    while (i < next.size()) {
        size_t same = 0;
        while (i + same < next.size() && changed(i + same) == 0)
            ++same;
        size_t differ = 0;
        // A short run of unchanged bytes inside changed ones costs less
        // kept in it than a pair of counts.
        while (i + same + differ < next.size()) {
            size_t zeros = 0;
            while (i + same + differ + zeros < next.size() && zeros < 3 && changed(i + same + differ + zeros) == 0)
                ++zeros;
            if (zeros >= 3 || i + same + differ + zeros >= next.size())
                break;
            differ += zeros + 1;
        }
        putCount(out, same);
        putCount(out, differ);
        for (size_t k = i + same; k < i + same + differ; ++k)
            out.push_back(changed(k));
        i += same + differ;
    }
    return out;
}

bool decodeDelta(const std::vector<uint8_t> &base, const std::vector<uint8_t> &delta, std::vector<uint8_t> &next) {
    size_t at = 0;
    size_t size = 0;
    if (!getCount(delta, at, size) || size > (size_t(1) << 28))
        return false;
    next.assign(size, 0);
    for (size_t i = 0; i < size && i < base.size(); ++i)
        next[i] = base[i];
    size_t i = 0;
    while (i < size) {
        size_t same = 0;
        size_t differ = 0;
        if (!getCount(delta, at, same) || !getCount(delta, at, differ) || i + same + differ > size ||
            at + differ > delta.size())
            return false;
        i += same;
        for (size_t k = 0; k < differ; ++k, ++i)
            next[i] ^= delta[at++];
    }
    return at == delta.size();
}

std::unique_ptr<Session> Session::host(std::unique_ptr<net::UdpSocket> socket, const std::string &playerName) {
    std::unique_ptr<Session> s(new Session);
    s->_socket = std::move(socket);
    s->_state = State::kLobby;
    s->_host = true;
    s->_players = {playerName};
    return s;
}

std::unique_ptr<Session> Session::join(std::unique_ptr<net::UdpSocket> socket, const net::Address &address,
                                       const std::string &playerName) {
    std::unique_ptr<Session> s(new Session);
    s->_socket = std::move(socket);
    s->_state = State::kConnecting;
    s->_peer = address;
    s->_hasPeer = true;
    s->_players = {playerName};
    s->_nonce = std::random_device{}() | 1u;
    return s;
}

std::unique_ptr<Session> Session::browse(std::unique_ptr<net::UdpSocket> socket, std::vector<net::Address> askAt) {
    std::unique_ptr<Session> s(new Session);
    s->_socket = std::move(socket);
    s->_askAt = std::move(askAt);
    s->refresh();
    return s;
}

void Session::refresh() {
    _found.clear();
    _asksLeft = 3;
    _lastSent = 0;
}

void Session::chooseMission(int number) {
    if (!_host || number == _mission)
        return;
    // A countdown running goes on, to this mission (0x514060).
    _mission = number;
    _changed = true;
}

void Session::chat(const std::string &text) {
    if (text.empty() || (_state != State::kLobby && _state != State::kStarted))
        return;
    const std::string line = text.substr(0, kMostChat);
    if (_host) {
        _log.push_back({0, line});
        _changed = true;
    } else {
        _toSend.push_back(line);
        _lastSent = 0;
    }
}

bool Session::nextChat(ChatLine &line) {
    if (_host && _linesHad < _log.size())
        _inbox.push_back(_log[_linesHad++]);
    if (_inbox.empty())
        return false;
    line = std::move(_inbox.front());
    _inbox.pop_front();
    return true;
}

void Session::setTeam(std::vector<std::string> team) {
    if (!_host || team == _team)
        return;
    _team = std::move(team);
    _changed = true;
}

void Session::goToMission() {
    if (!_host || _go)
        return;
    _go = true;
    _changed = true;
}

void Session::beginRound(int mission) {
    if (!_host)
        return;
    ++_round;
    _mission = mission;
    _team.clear();
    _go = false;
    _changed = true;
}

void Session::askRestart() {
    if (_host)
        return;
    ++_restartsAsked;
    _lastSent = 0;
}

bool Session::takeRestart() {
    if (_restartsTaken >= _peerRestarts)
        return false;
    _restartsTaken = _peerRestarts;
    return true;
}

void Session::askTeam(TeamRequest request) {
    if (_host || request.officer.empty())
        return;
    _toAsk.push_back(std::move(request));
    _lastSent = 0;
}

bool Session::nextRequest(TeamRequest &out) {
    if (_requests.empty())
        return false;
    out = std::move(_requests.front());
    _requests.pop_front();
    return true;
}

void Session::sendCommand(const std::string &map, const Command &command) {
    if (_host)
        return;
    _commands.emplace_back(map, command);
    _sent.push_back({++_commandsMade, map, command});
    _lastSent = 0;
}

bool Session::nextCommand(std::string &map, Command &command) {
    if (_commandInbox.empty())
        return false;
    map = std::move(_commandInbox.front().first);
    command = std::move(_commandInbox.front().second);
    _commandInbox.pop_front();
    ++_commandsGiven;
    return true;
}

void Session::sendWorld(const std::vector<uint8_t> &world) {
    if (!_host || !_hasPeer || _worldSeq != 0)
        return;
    _worldNext = world;
    _worldDelta = encodeDelta(_worldBase, _worldNext);
    _worldSeq = _worldBaseSeq + 1;
    _worldApplied = _commandsGiven;
    _worldHeard = false;
    const uint32_t count = uint32_t((_worldDelta.size() + kChunk - 1) / kChunk);
    for (uint32_t i = 0; i < count; ++i)
        sendChunk(i);
    _worldSentAt = _now;
}

void Session::sendChunk(uint32_t index) {
    // The world's number, the one it's the change from, the delta's size,
    // the other's commands it has had, then the chunk's number and its
    // bytes.
    Writer w(kWorld);
    w.u32(_worldSeq);
    w.u32(_worldBaseSeq);
    w.u32(uint32_t(_worldDelta.size()));
    w.u32(_worldApplied);
    w.u32(index);
    const size_t from = size_t(index) * kChunk;
    if (from < _worldDelta.size())
        w.bytes(_worldDelta.data() + from, std::min(kChunk, _worldDelta.size() - from));
    _socket->send(_peer, w.data());
}

bool Session::takeWorld(std::vector<uint8_t> &out) {
    if (!_newWorld)
        return false;
    _newWorld = false;
    out = _have;
    return true;
}

std::vector<std::pair<std::string, Command>> Session::commandsAfterWorld() {
    while (!_sent.empty() && _sent.front().number <= _haveApplied)
        _sent.pop_front();
    std::vector<std::pair<std::string, Command>> out;
    for (const Sent &s : _sent)
        out.emplace_back(s.map, s.command);
    return out;
}

void Session::receivedWorld(const std::vector<uint8_t> &data) {
    Reader r(data);
    const uint32_t seq = r.u32();
    const uint32_t base = r.u32();
    const uint32_t size = r.u32();
    const uint32_t applied = r.u32();
    const uint32_t index = r.u32();
    std::vector<uint8_t> bytes = r.rest();
    // Only one newer than what's had, and the change from what's had.
    if (!r.ok() || seq <= _haveSeq || base != _haveSeq || size > (uint32_t(1) << 28))
        return;
    const uint32_t count = (size + uint32_t(kChunk) - 1) / uint32_t(kChunk);
    if (seq != _buildSeq || size != _buildSize) {
        _buildSeq = seq;
        _buildSize = size;
        _buildApplied = applied;
        _chunks.assign(count, {});
        _chunksGot = 0;
    }
    if (index >= count || !_chunks[index].empty())
        return;
    const size_t expected = std::min<size_t>(kChunk, size - size_t(index) * kChunk);
    if (bytes.size() != expected)
        return;
    _chunks[index] = std::move(bytes);
    if (++_chunksGot < count)
        return;
    std::vector<uint8_t> delta;
    for (std::vector<uint8_t> &chunk : _chunks)
        delta.insert(delta.end(), chunk.begin(), chunk.end());
    _chunks.clear();
    std::vector<uint8_t> next;
    if (!decodeDelta(_have, delta, next))
        return;
    _have = std::move(next);
    _haveSeq = seq;
    _haveApplied = _buildApplied;
    _newWorld = true;
    _lastSent = 0;
}

void Session::start() {
    if (!_host || _mission == 0 || _state != State::kLobby || counting())
        return;
    _countdownEnd = _now + kCountdownMs;
    _changed = true;
}

void Session::leave() {
    if (_socket && _hasPeer)
        _socket->send(_peer, Writer(kBye).data());
    _socket.reset();
    _state = State::kLost;
}

void Session::sendState() {
    // Players, the mission, whether it's started and the countdown's ms
    // left (0: none), how many of the player's lines it has taken, and the
    // chat's last lines.
    Writer w(kState);
    w.u8(uint32_t(_players.size()));
    for (const std::string &name : _players)
        w.text(name);
    w.u8(uint32_t(_mission));
    w.u8(_state == State::kStarted ? 1 : 0);
    w.u32(uint32_t(countdownLeft()));
    w.u32(_peerSent);
    const size_t first = _log.size() > kLinesSent ? _log.size() - kLinesSent : 0;
    w.u32(uint32_t(first));
    w.u8(uint32_t(_log.size() - first));
    for (size_t i = first; i < _log.size(); ++i) {
        w.u8(uint32_t(_log[i].from));
        w.text(_log[i].text);
    }
    // Then the team selection: the team, whether the mission's begun, and
    // how many of the player's requests it has taken in.
    w.u8(uint32_t(_team.size()));
    for (const std::string &officer : _team)
        w.text(officer);
    w.u8(_go ? 1 : 0);
    w.u32(_peerRequests);
    w.u32(_peerCommands);
    w.u32(_round);
    _socket->send(_peer, w.data());
}

void Session::received(const net::Address &from, const std::vector<uint8_t> &data) {
    if (data.size() < 5 || !std::equal(std::begin(kMagic), std::end(kMagic), data.begin()))
        return;
    Reader r(data);
    const uint8_t type = data[4];
    const bool fromPeer = _hasPeer && from == _peer;
    if (_state == State::kBrowsing) {
        if (type != kHere)
            return;
        Found f;
        f.address = from;
        f.players = int(r.u8());
        f.open = r.u8() != 0;
        f.gameName = r.text();
        if (!r.ok())
            return;
        const auto it = std::find_if(_found.begin(), _found.end(), [&](const Found &o) { return o.address == from; });
        if (it == _found.end())
            _found.push_back(f);
        else
            *it = f;
        return;
    }
    if (_host) {
        const bool open = !_hasPeer && _state == State::kLobby && !counting();
        if (type == kAsk) {
            Writer w(kHere);
            w.u8(uint32_t(_players.size()));
            w.u8(open ? 1 : 0);
            w.text(gameName(_players[0]));
            _socket->send(from, w.data());
        } else if (type == kJoin) {
            const uint32_t nonce = r.u32();
            std::string name = r.text().substr(0, kMostName);
            if (!r.ok())
                return;
            // The same join asked again (the welcome lost) is welcomed again.
            if (!fromPeer && !open) {
                Writer w(kRefuse);
                w.u32(nonce);
                _socket->send(from, w.data());
                return;
            }
            if (!fromPeer) {
                _peer = from;
                _hasPeer = true;
                _peerSent = 0;
                _players.push_back(name.empty() ? "?" : name);
                _changed = true;
            }
            _heard = _now;
            Writer w(kWelcome);
            w.u32(nonce);
            _socket->send(from, w.data());
        } else if (fromPeer && type == kChat) {
            _heard = _now;
            const uint32_t first = r.u32();
            const uint32_t count = r.u8();
            for (uint32_t i = 0; i < count && r.ok(); ++i) {
                const std::string text = r.text().substr(0, kMostChat);
                if (r.ok() && first + i == _peerSent + 1) {
                    _log.push_back({1, text});
                    ++_peerSent;
                    _changed = true;
                }
            }
            const uint32_t firstRequest = r.u32();
            const uint32_t requests = r.u8();
            for (uint32_t i = 0; i < requests && r.ok(); ++i) {
                TeamRequest request;
                request.add = r.u8() != 0;
                request.officer = r.text();
                if (r.ok() && firstRequest + i == _peerRequests + 1) {
                    _requests.push_back(std::move(request));
                    ++_peerRequests;
                    _changed = true;
                }
            }
            const uint32_t firstCommand = r.u32();
            const uint32_t commands = r.u8();
            for (uint32_t i = 0; i < commands && r.ok(); ++i) {
                std::string map;
                Command command;
                readCommand(r, map, command);
                if (r.ok() && firstCommand + i == _peerCommands + 1) {
                    _commandInbox.emplace_back(std::move(map), std::move(command));
                    ++_peerCommands;
                    _changed = true;
                }
            }
            // The world the other has, and of the one coming, the chunks it
            // lacks: sent again.
            const uint32_t have = r.u32();
            const uint32_t building = r.u32();
            std::vector<uint32_t> lacking(r.u8());
            for (uint32_t &index : lacking)
                index = r.u32();
            const uint32_t restarts = r.u32();
            if (r.ok() && restarts > _peerRestarts) {
                _peerRestarts = restarts;
                _changed = true;
            }
            if (r.ok() && _worldSeq != 0) {
                if (have == _worldSeq) {
                    _worldBase = std::move(_worldNext);
                    _worldBaseSeq = _worldSeq;
                    _worldSeq = 0;
                } else if (building == _worldSeq) {
                    _worldHeard = true;
                    for (uint32_t index : lacking)
                        sendChunk(index);
                }
            }
        } else if (fromPeer && type == kBye) {
            // The one who joined has gone: the game's open again, unless
            // counting, which goes on without them (0x51617a).
            _hasPeer = false;
            _players.resize(1);
            _changed = true;
        }
        return;
    }
    if (!fromPeer)
        return;
    _heard = _now;
    if (_state == State::kConnecting) {
        if ((type == kWelcome || type == kRefuse) && r.u32() == _nonce)
            _state = type == kWelcome ? State::kLobby : State::kRefused;
        return;
    }
    if (type == kBye) {
        _state = State::kLost;
        return;
    }
    if (type == kWorld) {
        receivedWorld(data);
        return;
    }
    if (type != kState)
        return;
    std::vector<std::string> players(r.u8());
    for (std::string &name : players)
        name = r.text();
    const int mission = int(r.u8());
    const bool started = r.u8() != 0;
    const uint32_t left = r.u32();
    const uint32_t taken = r.u32();
    const uint32_t first = r.u32();
    std::vector<ChatLine> lines(r.u8());
    for (ChatLine &line : lines) {
        line.from = int(r.u8());
        line.text = r.text();
    }
    std::vector<std::string> team(r.u8());
    for (std::string &officer : team)
        officer = r.text();
    const bool go = r.u8() != 0;
    const uint32_t requestsTaken = r.u32();
    const uint32_t commandsTaken = r.u32();
    const uint32_t round = r.u32();
    if (!r.ok())
        return;
    _round = round;
    while (_commandsTaken < commandsTaken && !_commands.empty()) {
        _commands.pop_front();
        ++_commandsTaken;
    }
    _team = std::move(team);
    _go = go;
    while (_requestsTaken < requestsTaken && !_toAsk.empty()) {
        _toAsk.pop_front();
        ++_requestsTaken;
    }
    _players = std::move(players);
    _me = 1;
    _mission = mission;
    if (started) {
        _countdownEnd = 0;
        _state = State::kStarted;
    } else if (_state == State::kLobby) {
        _countdownEnd = left ? _now + left : 0;
    }
    while (_taken < taken && !_toSend.empty()) {
        _toSend.pop_front();
        ++_taken;
    }
    for (size_t i = 0; i < lines.size(); ++i)
        if (first + i == _linesHad) {
            _inbox.push_back(std::move(lines[i]));
            ++_linesHad;
        }
}

void Session::update(uint64_t nowMs) {
    _now = nowMs;
    if (!_socket)
        return;
    net::Address from;
    std::vector<uint8_t> data;
    while (_socket && _socket->receive(from, data))
        received(from, data);
    if (!_socket)
        return;
    if (_state == State::kLobby && _countdownEnd && _now >= _countdownEnd) {
        _countdownEnd = 0;
        _state = State::kStarted;
    }
    if (_state == State::kBrowsing) {
        // Three asks half a second apart, then one every kAskAgainMs, so a
        // game made meanwhile is found without waiting for the screen's
        // refresh; what's found is kept till it refreshes.
        const uint64_t every = _asksLeft > 0 ? 500 : kAskAgainMs;
        if (_lastSent == 0 || _now - _lastSent >= every) {
            for (const net::Address &at : _askAt)
                _socket->send(at, Writer(kAsk).data());
            _lastSent = _now;
            if (_asksLeft > 0)
                --_asksLeft;
        }
        return;
    }
    if (!_hasPeer)
        return;
    if (_heard == 0)
        _heard = _now;
    if (_state == State::kConnecting && _now - _heard > kJoinTimeoutMs) {
        _state = State::kRefused;
        return;
    }
    if (_now - _heard > kTimeoutMs) {
        if (_host) {
            _hasPeer = false;
            _players.resize(1);
        } else {
            _state = State::kLost;
        }
        return;
    }
    if (!_changed && _lastSent != 0 && _now - _lastSent < kSendMs)
        return;
    _changed = false;
    _lastSent = _now;
    if (_host) {
        sendState();
        // A world none of which has been heard of: sent again whole.
        if (_worldSeq != 0 && !_worldHeard && _now - _worldSentAt >= kWorldAgainMs) {
            const uint32_t count = uint32_t((_worldDelta.size() + kChunk - 1) / kChunk);
            for (uint32_t i = 0; i < count; ++i)
                sendChunk(i);
            _worldSentAt = _now;
        }
    } else if (_state == State::kConnecting) {
        Writer w(kJoin);
        w.u32(_nonce);
        w.text(_players[0]);
        _socket->send(_peer, w.data());
    } else {
        // The lines the host hasn't taken in yet, or none: it hears from
        // the player either way.
        Writer w(kChat);
        w.u32(_taken + 1);
        const size_t count = std::min<size_t>(_toSend.size(), 8);
        w.u8(uint32_t(count));
        for (size_t i = 0; i < count; ++i)
            w.text(_toSend[i]);
        // And its team requests not taken in yet, as its lines.
        w.u32(_requestsTaken + 1);
        const size_t asks = std::min<size_t>(_toAsk.size(), 8);
        w.u8(uint32_t(asks));
        for (size_t i = 0; i < asks; ++i) {
            w.u8(_toAsk[i].add ? 1 : 0);
            w.text(_toAsk[i].officer);
        }
        // Its commands not taken in yet, as its lines.
        w.u32(_commandsTaken + 1);
        const size_t commands = std::min<size_t>(_commands.size(), 16);
        w.u8(uint32_t(commands));
        for (size_t i = 0; i < commands; ++i)
            writeCommand(w, _commands[i].first, _commands[i].second);
        // The world it has, and of the one coming, up to 32 chunks it lacks.
        w.u32(_haveSeq);
        w.u32(_buildSeq > _haveSeq ? _buildSeq : 0);
        std::vector<uint32_t> lacking;
        for (size_t i = 0; i < _chunks.size() && lacking.size() < 32; ++i)
            if (_chunks[i].empty())
                lacking.push_back(uint32_t(i));
        w.u8(uint32_t(lacking.size()));
        for (uint32_t index : lacking)
            w.u32(index);
        // How many restarts it's asked for, all told.
        w.u32(_restartsAsked);
        _socket->send(_peer, w.data());
    }
}

} // namespace reluva::stawayteam::netplay
