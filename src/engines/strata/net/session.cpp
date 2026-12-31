// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/net/session.h"

#include <algorithm>
#include <deque>

namespace reluva::strata {

namespace {

constexpr uint8_t kVersion = 1;
enum Kind : uint8_t {
    kQuery = 1,
    kInfo = 2,
    kJoin = 3,
    kWelcome = 4,
    kRefuse = 5,
    kLobby = 6,
    kStart = 7,
    kStarted = 8,
    kHello = 9,
    kBye = 10,
    kPlay = 11,
};
constexpr uint64_t kEveryMillis = 500;
constexpr uint64_t kForgetFoundMillis = 4000;
constexpr size_t kMaxText = 200;

struct Writer {
    std::vector<uint8_t> out;
    explicit Writer(uint8_t kind) : out{'S', 'N', kVersion, kind} {}
    void u8(uint32_t v) { out.push_back(uint8_t(v)); }
    void u16(uint32_t v) {
        u8(v);
        u8(v >> 8);
    }
    void u32(uint32_t v) {
        u16(v);
        u16(v >> 16);
    }
    void str(const std::string &s) {
        const size_t n = std::min(s.size(), kMaxText);
        u8(uint32_t(n));
        out.insert(out.end(), s.begin(), s.begin() + std::ptrdiff_t(n));
    }
};

struct Reader {
    const uint8_t *at;
    const uint8_t *end;
    bool ok = true;
    bool has(size_t n) {
        ok = ok && size_t(end - at) >= n;
        return ok;
    }
    uint32_t u8() {
        if (!has(1))
            return 0;
        return *at++;
    }
    uint32_t u16() {
        const uint32_t lo = u8();
        return lo | u8() << 8;
    }
    uint32_t u32() {
        const uint32_t lo = u16();
        return lo | u16() << 16;
    }
    std::string str() {
        const size_t n = u8();
        if (!has(n))
            return {};
        std::string s(reinterpret_cast<const char *>(at), n);
        at += n;
        return s;
    }
    // Whether all was there, and nothing more.
    bool done() const { return ok && at == end; }
};

void writeSettings(Writer &w, const NetStart &s) {
    w.u8(uint32_t(s.rules.mode));
    w.u8(uint32_t(s.rules.players));
    w.u8(s.rules.monsters ? 1 : 0);
    w.u16(uint32_t(s.rules.fragLimit));
    w.u16(uint32_t(s.rules.timeLimit));
    w.str(s.map);
    w.u8(uint32_t(s.skill));
    w.u8(s.autoaim ? 1 : 0);
    w.u32(s.seed);
    w.u8(uint32_t(s.delay));
}

bool readSettings(Reader &r, NetStart &out) {
    NetStart s;
    const uint32_t mode = r.u8();
    s.rules.players = int(r.u8());
    s.rules.monsters = r.u8() != 0;
    s.rules.fragLimit = int(r.u16());
    s.rules.timeLimit = int(r.u16());
    s.map = r.str();
    s.skill = int(r.u8());
    s.autoaim = r.u8() != 0;
    s.seed = r.u32();
    s.delay = int(r.u8());
    if (!r.ok || mode > uint32_t(PlayMode::kDeathmatch) || s.rules.players < 1 || s.rules.players > kMaxPlayers ||
        s.skill >= kSkills || s.delay < 1 || s.delay > 60)
        return false;
    s.rules.mode = PlayMode(mode);
    out = s;
    return true;
}

// Players' own addresses, as their machines' Locksteps know each other: nothing real sends from address 0.
net::Address playAddress(int player) {
    return {0, uint16_t(1 + player)};
}

// Each world's seed after the first, mixed from the game's so that each differs, and never 0.
uint32_t worldSeed(uint32_t seed, uint32_t n) {
    uint32_t h = seed ^ (n * 0x9e3779b9u);
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    return h ? h : 1;
}

} // namespace

std::vector<uint8_t> netInfo(const std::string &name, const std::string &project, uint32_t check, int players,
                             bool playing) {
    Writer w(kInfo);
    w.str(name);
    w.str(project);
    w.u32(check);
    w.u8(uint32_t(players));
    w.u8(playing ? 1 : 0);
    return w.out;
}

bool parseNetInfo(const std::vector<uint8_t> &data, const std::string &project, uint32_t check, NetFound &out) {
    if (data.size() < 4 || data[0] != 'S' || data[1] != 'N' || data[2] != kVersion || data[3] != kInfo)
        return false;
    Reader r{data.data() + 4, data.data() + data.size()};
    NetFound f;
    f.name = r.str();
    f.project = r.str();
    const uint32_t theirs = r.u32();
    f.players = int(r.u8());
    f.playing = r.u8() != 0;
    if (!r.done() || f.players < 1 || f.players > kMaxPlayers)
        return false;
    f.sameProject = f.project == project && theirs == check;
    out = f;
    return true;
}

/** What a Lockstep sends and takes in: the session's, passed on through the host. */
class NetSession::PlaySocket : public net::UdpSocket {
public:
    PlaySocket(NetSession &session, uint32_t game) : _session(session), _game(game) {}
    uint16_t port() const override { return 0; }
    bool send(const net::Address &to, const std::vector<uint8_t> &data) override {
        _session.relay(_session._me, int(to.port) - 1, data);
        return true;
    }
    bool receive(net::Address &from, std::vector<uint8_t> &data) override {
        if (_in.empty())
            return false;
        from = _in.front().first;
        data = std::move(_in.front().second);
        _in.pop_front();
        return true;
    }
    // Whether a Lockstep packet is of this world's game: its number, at bytes 4 to 7.
    bool ours(const std::vector<uint8_t> &data) const {
        return data.size() >= 8 && (uint32_t(data[4]) | uint32_t(data[5]) << 8 | uint32_t(data[6]) << 16 |
                                    uint32_t(data[7]) << 24) == _game;
    }
    void deliver(int from, std::vector<uint8_t> data) { _in.emplace_back(playAddress(from), std::move(data)); }

private:
    NetSession &_session;
    uint32_t _game;
    std::deque<std::pair<net::Address, std::vector<uint8_t>>> _in;
};

NetSession::NetSession(std::unique_ptr<net::UdpSocket> socket, bool hosting, const std::string &name,
                       const std::string &project, uint32_t check)
    : _socket(std::move(socket)), _hosting(hosting), _project(project), _check(check),
      _state(hosting ? State::kLobby : State::kJoining) {
    _names.push_back(name.substr(0, kMaxNetName));
    _peers.resize(1);
    _settings.rules = {PlayMode::kCoop, 2};
}

NetSession::~NetSession() {
    leave();
    // The Locksteps hold their sockets, so go first.
    _lockstep.reset();
    _previous.reset();
}

std::unique_ptr<NetSession> NetSession::host(std::unique_ptr<net::UdpSocket> socket, const std::string &name,
                                             const std::string &project, uint32_t check) {
    return std::unique_ptr<NetSession>(new NetSession(std::move(socket), true, name, project, check));
}

std::unique_ptr<NetSession> NetSession::join(std::unique_ptr<net::UdpSocket> socket, const net::Address &host,
                                             const std::string &name, const std::string &project, uint32_t check) {
    auto s = std::unique_ptr<NetSession>(new NetSession(std::move(socket), false, name, project, check));
    s->_peers[0].address = host;
    return s;
}

void NetSession::update(uint64_t ms) {
    _now = ms;
    if (_state == State::kEnded)
        return;
    net::Address from;
    std::vector<uint8_t> data;
    for (int n = 0; n < 1024 && _state != State::kEnded && _socket->receive(from, data); ++n)
        handle(from, data);
    if (_state == State::kEnded)
        return;
    if (_previous) {
        _previous->pump(ms);
        if (_lockstep && _lockstep->heardFromAll())
            _previous.reset();
    }
    if (_lockstep)
        _lockstep->pump(ms);

    if (_sentMs && ms < _sentMs + kEveryMillis && ms >= _sentMs)
        return;
    _sentMs = ms;
    if (_hosting) {
        for (int p = 1; p < int(_peers.size()); ++p) {
            if (ms > _peers[size_t(p)].heardMs + kSilentMillis) {
                if (_state == State::kPlaying) {
                    end("Lost touch with " + _names[size_t(p)] + ".", p);
                    return;
                }
                _peers.erase(_peers.begin() + p);
                _names.erase(_names.begin() + p);
                --p;
                continue;
            }
            if (_state == State::kPlaying && !_peers[size_t(p)].started)
                sendStart(p);
        }
        if (_state == State::kLobby)
            sendLobby();
        return;
    }
    if (_state == State::kJoining) {
        if (!_joiningSince)
            _joiningSince = ms;
        if (ms > _joiningSince + kSilentMillis) {
            end("The host at " + _peers[0].address.toString() + " doesn't answer.");
            return;
        }
        Writer w(kJoin);
        w.str(_names[0]);
        w.str(_project);
        w.u32(_check);
        _socket->send(_peers[0].address, w.out);
        return;
    }
    if (ms > _peers[0].heardMs + kSilentMillis) {
        end("Lost touch with the host.");
        return;
    }
    _socket->send(_peers[0].address, Writer(kHello).out);
}

int NetSession::playerAt(const net::Address &a) const {
    for (size_t p = 1; p < _peers.size(); ++p)
        if (_peers[p].address == a)
            return int(p);
    return kNone;
}

void NetSession::handle(const net::Address &from, const std::vector<uint8_t> &data) {
    if (data.size() < 4 || data[0] != 'S' || data[1] != 'N' || data[2] != kVersion) {
        ++_ignored;
        return;
    }
    const uint8_t *at = data.data() + 4;
    const uint8_t *stop = data.data() + data.size();
    if (_hosting) {
        handleAsHost(from, data[3], at, stop);
        return;
    }
    if (from != _peers[0].address) {
        ++_ignored;
        return;
    }
    _peers[0].heardMs = _now;
    handleAsJoiner(data[3], at, stop);
}

void NetSession::handleAsHost(const net::Address &from, uint8_t kind, const uint8_t *at, const uint8_t *stop) {
    Reader r{at, stop};
    const int player = playerAt(from);
    if (kind == kQuery) {
        _socket->send(from, netInfo(_names[0], _project, _check, int(_names.size()), _state == State::kPlaying));
        return;
    }
    if (kind == kJoin) {
        const std::string name = r.str().substr(0, kMaxNetName);
        const std::string project = r.str();
        const uint32_t check = r.u32();
        if (!r.done()) {
            ++_ignored;
            return;
        }
        const auto refuse = [&](const std::string &why) {
            Writer w(kRefuse);
            w.str(why);
            _socket->send(from, w.out);
        };
        int you = player;
        if (you == kNone) {
            if (project != _project || check != _check)
                return refuse("The host plays another game, or other files of it.");
            if (_state != State::kLobby)
                return refuse("The game has started.");
            if (int(_names.size()) >= kMaxPlayers)
                return refuse("The game is full.");
            _peers.push_back({from, _now, false});
            _names.push_back(name.empty() ? "Player " + std::to_string(_names.size() + 1) : name);
            you = int(_names.size()) - 1;
        }
        _peers[size_t(you)].heardMs = _now;
        Writer w(kWelcome);
        w.u8(uint32_t(you));
        _socket->send(from, w.out);
        if (_state == State::kLobby)
            sendLobby();
        return;
    }
    if (player == kNone) {
        ++_ignored;
        return;
    }
    Peer &peer = _peers[size_t(player)];
    peer.heardMs = _now;
    switch (kind) {
    case kHello:
        break;
    case kStarted:
        peer.started = true;
        break;
    case kBye:
        if (_state == State::kPlaying) {
            end(_names[size_t(player)] + " left the game.", player);
            return;
        }
        _peers.erase(_peers.begin() + player);
        _names.erase(_names.begin() + player);
        sendLobby();
        break;
    case kPlay: {
        const int sender = int(r.u8());
        const int to = int(r.u8());
        if (!r.ok || sender != player || _state != State::kPlaying || to < 0 || to >= int(_peers.size()) ||
            to == player) {
            ++_ignored;
            return;
        }
        peer.started = true;
        relay(player, to, std::vector<uint8_t>(r.at, stop));
        break;
    }
    default:
        ++_ignored;
    }
}

void NetSession::handleAsJoiner(uint8_t kind, const uint8_t *at, const uint8_t *stop) {
    Reader r{at, stop};
    switch (kind) {
    case kWelcome: {
        const int you = int(r.u8());
        if (!r.done() || you < 1 || you >= kMaxPlayers)
            break;
        _me = you;
        if (_state == State::kJoining)
            _state = State::kLobby;
        return;
    }
    case kRefuse: {
        const std::string why = r.str();
        if (_state == State::kJoining)
            end(why.empty() ? "The host said no." : why);
        return;
    }
    case kLobby: {
        const int you = int(r.u8());
        const int count = int(r.u8());
        std::vector<std::string> names;
        for (int i = 0; i < count && r.ok; ++i)
            names.push_back(r.str());
        NetStart s;
        if (!readSettings(r, s) || !r.done() || count < 1 || count > kMaxPlayers || you < 1 || you >= count)
            break;
        if (_state == State::kJoining)
            _state = State::kLobby;
        if (_state != State::kLobby)
            return;
        _me = you;
        _names = std::move(names);
        _settings = s;
        return;
    }
    case kStart: {
        const int you = int(r.u8());
        const int count = int(r.u8());
        std::vector<std::string> names;
        for (int i = 0; i < count && r.ok; ++i)
            names.push_back(r.str());
        NetStart s;
        if (!readSettings(r, s) || !r.done() || count != s.rules.players || you < 1 || you >= count)
            break;
        if (_state == State::kJoining || _state == State::kLobby) {
            _me = you;
            _names = std::move(names);
            _started = s;
            _state = State::kPlaying;
        }
        _socket->send(_peers[0].address, Writer(kStarted).out);
        return;
    }
    case kBye: {
        const int who = int(r.u8());
        if (!r.done())
            break;
        _said = true;
        end(who == 0 || who >= int(_names.size()) ? "The host left the game."
                                                  : _names[size_t(who)] + " left the game.");
        return;
    }
    case kPlay: {
        const int sender = int(r.u8());
        const int to = int(r.u8());
        if (!r.ok || to != _me || sender < 0 || sender >= int(_names.size()) || sender == _me ||
            _state != State::kPlaying)
            break;
        relay(sender, _me, std::vector<uint8_t>(r.at, stop));
        return;
    }
    default:
        break;
    }
    ++_ignored;
}

void NetSession::relay(int from, int to, const std::vector<uint8_t> &data) {
    if (to == _me) {
        // Play of this world's goes to its Lockstep; of the last one's, to that; of one not begun here yet, nowhere:
        // it comes again.
        if (_play && _play->ours(data))
            _play->deliver(from, data);
        else if (_previousPlay && _previousPlay->ours(data))
            _previousPlay->deliver(from, data);
        return;
    }
    if (to < 0 || to >= int(_names.size()))
        return;
    Writer w(kPlay);
    w.u8(uint32_t(from));
    w.u8(uint32_t(to));
    w.out.insert(w.out.end(), data.begin(), data.end());
    // A joiner's go to the host, which passes them on.
    _socket->send(_hosting ? _peers[size_t(to)].address : _peers[0].address, w.out);
}

void NetSession::sendLobby() {
    for (int p = 1; p < int(_peers.size()); ++p) {
        Writer w(kLobby);
        w.u8(uint32_t(p));
        w.u8(uint32_t(_names.size()));
        for (const std::string &n : _names)
            w.str(n);
        NetStart s = _settings;
        s.rules.players = int(_names.size());
        writeSettings(w, s);
        _socket->send(_peers[size_t(p)].address, w.out);
    }
}

void NetSession::sendStart(int player) {
    Writer w(kStart);
    w.u8(uint32_t(player));
    w.u8(uint32_t(_names.size()));
    for (const std::string &n : _names)
        w.str(n);
    writeSettings(w, _started);
    _socket->send(_peers[size_t(player)].address, w.out);
}

bool NetSession::start(uint32_t seed) {
    if (!_hosting || _state != State::kLobby || _names.size() < 2)
        return false;
    _started = _settings;
    _started.rules.players = int(_names.size());
    _started.seed = seed ? seed : 1;
    _state = State::kPlaying;
    for (int p = 1; p < int(_peers.size()); ++p)
        sendStart(p);
    return true;
}

uint32_t NetSession::newWorld() {
    const uint32_t seed = worldSeed(_started.seed, _worlds++);
    _previous = std::move(_lockstep);
    _previousPlay = std::move(_play);
    _play = std::make_unique<PlaySocket>(*this, seed);
    std::vector<net::Address> peers;
    for (int p = 0; p < _started.rules.players; ++p)
        peers.push_back(playAddress(p));
    _lockstep = std::make_unique<Lockstep>(*_play, peers, _me, seed, _started.delay);
    return seed;
}

void NetSession::leave() {
    if (_state == State::kEnded)
        return;
    end("You left the game.");
}

void NetSession::end(const std::string &why, int who) {
    if (!_said) {
        _said = true;
        // The host tells everyone who's gone (the one gone too, should they still listen); a joiner, the host.
        Writer w(kBye);
        w.u8(uint32_t(_hosting ? who : _me));
        if (_hosting)
            for (size_t p = 1; p < _peers.size(); ++p)
                _socket->send(_peers[p].address, w.out);
        else if (_state != State::kJoining)
            _socket->send(_peers[0].address, w.out);
    }
    _state = State::kEnded;
    _reason = why;
}

void NetBrowser::update(uint64_t ms) {
    net::Address from;
    std::vector<uint8_t> data;
    for (int n = 0; n < 256 && _socket && _socket->receive(from, data); ++n) {
        NetFound f;
        if (!parseNetInfo(data, _project, _check, f))
            continue;
        f.address = from;
        f.heardMs = ms;
        const auto it =
            std::find_if(_found.begin(), _found.end(), [&](const NetFound &o) { return o.address == from; });
        if (it != _found.end())
            *it = f;
        else
            _found.push_back(f);
    }
    std::erase_if(_found, [ms](const NetFound &f) { return ms > f.heardMs + kForgetFoundMillis; });
    if (!_socket || (_asking && ms >= _askedMs && ms < _askedMs + 1000))
        return;
    _asking = true;
    _askedMs = ms;
    const std::vector<uint8_t> query = Writer(kQuery).out;
    _socket->send(net::Address::broadcast(kNetPort), query);
    for (const uint32_t b : _broadcasts)
        _socket->send({b, kNetPort}, query);
    for (const net::Address &a : _asked)
        _socket->send(a, query);
}

} // namespace reluva::strata
