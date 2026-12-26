// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/net/session.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <utility>

namespace reluva::zero {

namespace {

constexpr uint16_t kVersion = 1;

// Datagrams that aren't sealed, there being no key yet.
enum Kind : uint8_t {
    kQuery = 1, // the version and the asker's time
    kInfo,      // the version, that time, and a SessionInfo
    kHello,     // the version, the files' fingerprint and the guest's public key
    kAnswer,    // the guest's key again, the link's id and the host's public key
    kRefusal,   // the guest's key again and a SessionProblem
};

// Messages over a link: the host's,
enum HostMessage : uint8_t {
    kWelcome = 1, // the seat, and a SessionInfo
    kMembers,
    kBattle,
    kSaid,
    kVoting,
    kBye,
};
// and a guest's.
enum GuestMessage : uint8_t {
    kEnter = 1, // the name
    kSay,       // whether it's for the side, and a text
    kBoot,      // a seat
    kGone,
};

constexpr uint64_t kGiveUpMs = 15000;   // hearing nothing
constexpr uint64_t kHelloEveryMs = 400; // milliseconds, as all of these
constexpr uint64_t kPendingMs = 5000;   // for a password to be proved
constexpr uint64_t kByeMs = 2000;       // for the last message to arrive
constexpr uint64_t kMembersEveryMs = 2000;
constexpr uint64_t kGuestEveryMs = 100; // with nothing new to say
constexpr uint64_t kStuckMs = 400;      // before beats are sent again
constexpr uint64_t kAskEveryMs = 1000;
constexpr uint64_t kForgetMs = 4000;
constexpr uint64_t kVoteMs = 60000; // (0x533222)
constexpr size_t kMostGuests = 64;  // those still to prove themselves among them
constexpr size_t kMostBytes = 1000; // of beats or moves in a datagram
constexpr int kBurst = 10;          // datagrams at a time to one far behind
constexpr size_t kMostMoves = 45;   // waiting, a second and a half's
constexpr size_t kLongestText = 200;
constexpr size_t kLongestName = 32;

void writeText(MemoryWriteStream &out, const std::string &text, size_t longest) {
    const size_t size = std::min(text.size(), longest);
    out.writeByte(uint8_t(size));
    out.write(text.data(), uint32_t(size));
}

std::string readText(ReadStream &in) {
    return in.readFixedString(in.readByte());
}

void writeRules(MemoryWriteStream &out, const SessionRules &rules) {
    out.writeByte(rules.most);
    out.writeByte(rules.computers);
    out.writeByte(rules.difficulty);
    out.writeByte(rules.startCount);
    out.writeByte(uint8_t(rules.teamDamage | rules.heroes << 1 | rules.autoAssign << 2 | rules.showNames << 3));
}

SessionRules readRules(ReadStream &in) {
    SessionRules out;
    out.most = std::clamp<uint8_t>(in.readByte(), 1, kMostPeople);
    out.computers = in.readByte();
    out.difficulty = std::clamp<uint8_t>(in.readByte(), 1, 3);
    out.startCount = in.readByte();
    const uint8_t flags = in.readByte();
    out.teamDamage = (flags & 1) != 0;
    out.heroes = (flags & 2) != 0;
    out.autoAssign = (flags & 4) != 0;
    out.showNames = (flags & 8) != 0;
    return out;
}

MemoryWriteStream clear(Kind kind) {
    MemoryWriteStream out;
    out.write(kMagic, sizeof(kMagic));
    out.writeByte(kind);
    return out;
}

MemoryWriteStream message(uint8_t kind) {
    MemoryWriteStream out;
    out.writeByte(kind);
    return out;
}

// What a datagram that isn't sealed is; 0 for one that's none of these.
uint8_t kindOf(const std::vector<uint8_t> &data) {
    return data.size() > 3 && std::memcmp(data.data(), kMagic, sizeof(kMagic)) == 0 ? data[2] : 0;
}

// Whatever's sent for one is one.
SessionProblem problemOf(uint8_t sent) {
    return SessionProblem(std::clamp(sent, uint8_t(SessionProblem::kFull), uint8_t(SessionProblem::kApart)));
}

crypto::Key readKey(ReadStream &in) {
    crypto::Key out{};
    in.read(out.data(), uint32_t(out.size()));
    return out;
}

} // namespace

std::vector<uint8_t> SessionInfo::write() const {
    MemoryWriteStream out;
    out.writeUint32LE(id);
    writeText(out, name, kLongestName);
    writeText(out, map, kLongestName);
    out.writeByte(people);
    out.writeByte(uint8_t(locked | dedicated << 1));
    writeRules(out, rules);
    return out.data();
}

bool SessionInfo::read(const std::vector<uint8_t> &data) {
    MemoryReadStream in(data);
    id = in.readUint32LE();
    name = readText(in);
    map = readText(in);
    people = in.readByte();
    const uint8_t flags = in.readByte();
    locked = (flags & 1) != 0;
    dedicated = (flags & 2) != 0;
    rules = readRules(in);
    return !in.eos();
}

HostSession::HostSession(std::unique_ptr<net::UdpSocket> socket, Setup setup, uint64_t nowMs)
    : _socket(std::move(socket)), _password(std::move(setup.password)), _fingerprint(setup.fingerprint),
      _sendEveryMs(uint64_t(1000 / std::clamp(setup.rate, 5, 30))), _nowMs(nowMs) {
    _info = std::move(setup.info);
    _info.locked = !_password.empty();
    _info.dedicated = setup.player.empty();
    const crypto::Key chance = crypto::randomKey();
    std::memcpy(&_info.id, chance.data(), sizeof(_info.id));
    std::memcpy(&_nextId, chance.data() + sizeof(_info.id), sizeof(_nextId));
    if (_info.dedicated)
        return;
    _seat = 0;
    takeSeat(0, setup.player);
}

HostSession::~HostSession() {
    for (const auto &guest : _guests)
        if (guest->leavingMs == 0)
            leave(*guest, SessionProblem::kLost, _nowMs);
    // Nobody answers any more, so it's said more than once.
    for (int i = 0; i < 3; ++i)
        for (const auto &guest : _guests)
            _socket->send(guest->address, guest->link.seal(guest->link.begin(_nowMs)));
}

void HostSession::takeSeat(int seat, const std::string &name) {
    _seats[size_t(seat)] = {true, name, smallerTeam()};
    if (_battle)
        _changes.push_back({uint8_t(seat), true, uint8_t(_seats[size_t(seat)].team), name});
    tellMembers();
}

int HostSession::smallerTeam() const {
    std::array<int, 3> count{};
    for (const Seat &seat : _seats)
        if (seat.isTaken)
            ++count[size_t(seat.team)];
    return count[2] < count[1] ? 2 : 1;
}

void HostSession::setTeam(int seat, int team) {
    if (team == 1 || team == 2)
        _seats[size_t(seat)].team = team;
}

void HostSession::begin(const std::string &map, uint32_t seed) {
    const int number = _battle ? _battle->number + 1 : 1;
    _battle = BattleStart{uint8_t(number), map, seed, _info.rules};
    _info.map = map;
    _beats.clear();
    _dealt.clear();
    _checksums.clear();
    _coder = {};
    _moves = {};
    _newest = _acts = 0;
    _hasBegun = false;
    _changes.clear();
    for (size_t i = 0; i < _seats.size(); ++i)
        if (_seats[i].isTaken)
            _changes.push_back({uint8_t(i), true, uint8_t(_seats[i].team), _seats[i].name});
    MemoryWriteStream out = message(kBattle);
    out.writeByte(_battle->number);
    writeText(out, map, kLongestName);
    out.writeUint32LE(seed);
    writeRules(out, _info.rules);
    for (const auto &guest : _guests) {
        guest->needs = guest->cursor = guest->takenFrom = 0;
        guest->taken.clear();
        guest->moves.clear();
        guest->nextMoves = guest->nextTaken = 0;
        if (guest->seat >= 0)
            guest->link.post(out.data());
    }
}

Moves HostSession::nextOf(Guest &guest) {
    // What waits all the time is only late: two at once then.
    constexpr int kWatched = 30; // beats
    guest.fewest = std::min(guest.fewest, guest.moves.size());
    size_t count = std::min<size_t>(guest.moves.size(), 1);
    if (++guest.sinceFewest >= kWatched) {
        if (guest.fewest >= 2)
            count = 2;
        guest.fewest = guest.moves.size();
        guest.sinceFewest = 0;
    }
    Moves out = _moves[size_t(guest.seat)].held();
    for (size_t i = 0; i < count; ++i) {
        out = i == 0 ? guest.moves.front().second : out.with(guest.moves.front().second);
        guest.nextTaken = guest.moves.front().first + 1;
        guest.moves.pop_front();
    }
    return out;
}

void HostSession::act(const Moves &moves) {
    if (!_battle)
        return;
    Beat beat;
    beat.changes = std::exchange(_changes, {});
    for (const Beat::Change &change : beat.changes)
        _moves[change.seat] = {};
    const auto people = std::count_if(_seats.begin(), _seats.end(), [](const Seat &seat) { return seat.isTaken; });
    _hasBegun = _hasBegun || people >= _info.rules.startCount;
    beat.isStill = !_hasBegun;
    if (_seat >= 0)
        _moves[size_t(_seat)] = moves;
    for (const auto &guest : _guests) {
        if (guest->seat >= 0 && guest->leavingMs == 0)
            _moves[size_t(guest->seat)] = nextOf(*guest);
        guest->taken.push_back(guest->nextTaken);
    }
    // Who's told their side doesn't choose it.
    if (_info.rules.autoAssign)
        for (size_t i = 0; i < _seats.size(); ++i)
            _moves[i].team = uint8_t(_seats[i].isTaken ? _seats[i].team : 1);
    beat.moves = _moves;
    _beats.push_back(_coder.write(beat));
    _newest = uint32_t(_beats.size());
    _dealt.push_back({_beats.back(), ++_acts});
}

void HostSession::report(uint32_t beats, uint32_t checksum) {
    _checksums[beats] = checksum;
}

void HostSession::tellAll(const std::vector<uint8_t> &message, int team) {
    for (const auto &guest : _guests)
        if (guest->seat >= 0 && guest->leavingMs == 0 && (team == 0 || _seats[size_t(guest->seat)].team == team))
            guest->link.post(message);
}

void HostSession::tellMembers() {
    _members.clear();
    for (size_t i = 0; i < _seats.size(); ++i)
        if (_seats[i].isTaken)
            _members.push_back({int(i), _seats[i].name, 0});
    for (const auto &guest : _guests)
        for (Member &member : _members)
            if (member.seat == guest->seat && guest->leavingMs == 0)
                member.ping = guest->link.ping();
    _info.people = uint8_t(_members.size());
    MemoryWriteStream out = message(kMembers);
    out.writeByte(uint8_t(_members.size()));
    for (const Member &member : _members) {
        out.writeByte(uint8_t(member.seat));
        writeText(out, member.name, kLongestName);
        out.writeUint16LE(uint16_t(std::min(member.ping, 0xffff)));
    }
    tellAll(out.data());
}

void HostSession::tell(Said::Kind kind, int seat, const std::string &text) {
    const Said said{kind, _seats[size_t(seat)].name, text.substr(0, kLongestText)};
    MemoryWriteStream out = message(kSaid);
    out.writeByte(uint8_t(kind));
    writeText(out, said.name, kLongestName);
    writeText(out, said.text, kLongestText);
    const int team = kind == Said::Kind::kTeamChat ? _seats[size_t(seat)].team : 0;
    tellAll(out.data(), team);
    if (team == 0 || (_seat >= 0 && _seats[size_t(_seat)].team == team))
        _said.push_back(said);
}

void HostSession::say(const std::string &text, bool toTeam) {
    if (_seat >= 0 && !text.empty())
        tell(toTeam ? Said::Kind::kTeamChat : Said::Kind::kChat, _seat, text);
}

void HostSession::boot(int seat) {
    for (const auto &guest : _guests)
        if (guest->seat == seat && guest->leavingMs == 0)
            leave(*guest, SessionProblem::kBooted, _nowMs);
}

// (0x532fc0)
void HostSession::vote(int by, int about, uint64_t nowMs) {
    if (_vote.seat < 0) {
        if (about < 0 || size_t(about) >= kMostPeople || !_seats[size_t(about)].isTaken || about == _seat)
            return;
        _vote.seat = about;
        _voteEndsMs = nowMs + kVoteMs;
        _voters = 0;
    }
    _voters |= 1u << by;
}

void HostSession::updateVote(uint64_t nowMs) {
    if (_vote.seat < 0)
        return;
    // Only their own side counts.
    const Seat &about = _seats[size_t(_vote.seat)];
    int may = 0;
    int yes = 0;
    for (size_t i = 0; i < _seats.size(); ++i)
        if (_seats[i].isTaken && _seats[i].team == about.team) {
            ++may;
            yes += int(_voters >> i & 1);
        }
    const Vote before = _vote;
    _vote.yes = yes;
    _vote.seconds = nowMs >= _voteEndsMs ? 0 : int((_voteEndsMs - nowMs + 999) / 1000);
    if (yes * 2 >= may)
        boot(std::exchange(_vote.seat, -1));
    else if (!about.isTaken || _vote.seconds == 0)
        _vote.seat = -1;
    if (_vote.seat == before.seat && _vote.yes == before.yes && _vote.seconds == before.seconds)
        return;
    MemoryWriteStream out = message(kVoting);
    out.writeByte(uint8_t(_vote.seat));
    out.writeByte(uint8_t(_vote.yes));
    out.writeByte(uint8_t(_vote.seconds));
    tellAll(out.data());
}

void HostSession::refuse(const net::Address &to, const crypto::Key &guest, SessionProblem why) {
    MemoryWriteStream out = clear(kRefusal);
    out.write(guest.data(), uint32_t(guest.size()));
    out.writeByte(uint8_t(why));
    _socket->send(to, out.data());
}

void HostSession::answer(const net::Address &from, const std::vector<uint8_t> &data, uint64_t nowMs) {
    MemoryReadStream in(data);
    in.skip(3);
    const uint16_t version = in.readUint16LE();
    if (kindOf(data) == kQuery) {
        MemoryWriteStream out = clear(kInfo);
        out.writeUint16LE(kVersion);
        out.writeUint32LE(in.readUint32LE());
        const std::vector<uint8_t> info = _info.write();
        out.write(info.data(), uint32_t(info.size()));
        _socket->send(from, out.data());
        return;
    }
    if (kindOf(data) != kHello)
        return;
    const uint32_t fingerprint = in.readUint32LE();
    const crypto::Key theirs = readKey(in);
    if (version != kVersion || fingerprint != _fingerprint || in.eos()) {
        refuse(from, theirs, SessionProblem::kVersion);
        return;
    }
    auto it = std::find_if(_guests.begin(), _guests.end(), [&](const auto &each) { return each->theirs == theirs; });
    if (it == _guests.end()) {
        if (_info.people >= _info.rules.most || _guests.size() >= kMostGuests) {
            refuse(from, theirs, SessionProblem::kFull);
            return;
        }
        const crypto::Key secret = crypto::randomKey();
        const crypto::Key ours = crypto::x25519Public(secret);
        _nextId += _nextId == 0xffffffffu ? 2 : 1; // 0 is no link's
        auto guest = std::make_unique<Guest>(_nextId, linkKey(secret, theirs, theirs, ours, _password), nowMs);
        guest->address = from;
        guest->theirs = theirs;
        guest->ours = ours;
        it = _guests.insert(_guests.end(), std::move(guest));
    }
    MemoryWriteStream out = clear(kAnswer);
    out.write(theirs.data(), uint32_t(theirs.size()));
    out.writeUint32LE((*it)->link.id());
    out.write((*it)->ours.data(), uint32_t((*it)->ours.size()));
    _socket->send(from, out.data());
}

void HostSession::enter(Guest &guest, const std::string &wanted) {
    if (guest.seat >= 0)
        return;
    int seat = 0;
    while (size_t(seat) < kMostPeople && _seats[size_t(seat)].isTaken)
        ++seat;
    if (size_t(seat) == kMostPeople || _info.people >= _info.rules.most) {
        leave(guest, SessionProblem::kFull, _nowMs);
        return;
    }
    // Everybody is known by their name in the game's lists, so each has another.
    const std::string plain = wanted.empty() ? "?" : wanted.substr(0, kLongestName - 4);
    std::string name = plain;
    for (int i = 2;
         std::any_of(_seats.begin(), _seats.end(), [&](const Seat &each) { return each.isTaken && each.name == name; });
         ++i)
        name = plain + " " + std::to_string(i);
    guest.seat = seat;
    guest.name = name;
    MemoryWriteStream out = message(kWelcome);
    out.writeByte(uint8_t(seat));
    const std::vector<uint8_t> info = _info.write();
    out.write(info.data(), uint32_t(info.size()));
    guest.link.post(out.data());
    takeSeat(seat, name);
    if (_battle) {
        out = message(kBattle);
        out.writeByte(_battle->number);
        writeText(out, _battle->map, kLongestName);
        out.writeUint32LE(_battle->seed);
        writeRules(out, _battle->rules);
        guest.link.post(out.data());
        guest.needs = guest.cursor = 0;
        guest.taken.assign(_beats.size(), 0);
        guest.takenFrom = 0;
    }
    tell(Said::Kind::kJoined, seat, {});
}

void HostSession::leave(Guest &guest, SessionProblem why, uint64_t nowMs) {
    if (guest.leavingMs != 0)
        return;
    MemoryWriteStream out = message(kBye);
    out.writeByte(uint8_t(why));
    guest.link.post(out.data());
    guest.leavingMs = nowMs + kByeMs;
    if (guest.seat < 0)
        return;
    tell(Said::Kind::kLeft, guest.seat, {});
    _seats[size_t(guest.seat)].isTaken = false;
    _voters &= ~(1u << guest.seat);
    if (_battle)
        _changes.push_back({uint8_t(guest.seat), false, 0, {}});
    tellMembers();
}

void HostSession::takeMessage(Guest &guest, const std::vector<uint8_t> &message, uint64_t nowMs) {
    MemoryReadStream in(message);
    const uint8_t kind = in.readByte();
    if (guest.leavingMs != 0)
        return;
    if (kind == kEnter)
        enter(guest, readText(in));
    if (guest.seat < 0)
        return;
    if (kind == kSay) {
        const bool toTeam = in.readByte() != 0;
        if (const std::string text = readText(in); !text.empty())
            tell(toTeam ? Said::Kind::kTeamChat : Said::Kind::kChat, guest.seat, text);
    } else if (kind == kBoot) {
        vote(guest.seat, int(in.readByte()), nowMs);
    } else if (kind == kGone) {
        leave(guest, SessionProblem::kLost, nowMs);
    }
}

void HostSession::takeRest(Guest &guest, const std::vector<uint8_t> &rest, uint64_t nowMs) {
    MemoryReadStream in(rest);
    const uint8_t number = in.readByte();
    const uint32_t needs = in.readUint32LE();
    const uint32_t reported = in.readUint32LE();
    const uint32_t checksum = in.readUint32LE();
    const uint32_t first = in.readUint32LE();
    const uint8_t count = in.readByte();
    if (in.eos() || !_battle || number != _battle->number || guest.seat < 0 || guest.leavingMs != 0)
        return;
    if (needs > guest.needs && needs <= _newest) {
        guest.needs = needs;
        guest.neededMs = nowMs;
        for (; guest.takenFrom < needs && !guest.taken.empty(); ++guest.takenFrom)
            guest.taken.pop_front();
    }
    if (const auto it = _checksums.find(reported); it != _checksums.end() && it->second != checksum) {
        leave(guest, SessionProblem::kApart, nowMs);
        return;
    }
    Moves moves;
    for (uint32_t i = 0; i < count; ++i) {
        if (!moves.read(in, moves))
            return;
        if (first + i < guest.nextMoves)
            continue;
        guest.moves.emplace_back(first + i, moves);
        guest.nextMoves = first + i + 1;
    }
    while (guest.moves.size() > kMostMoves)
        guest.moves.pop_front();
}

void HostSession::receive(const net::Address &from, const std::vector<uint8_t> &data, uint64_t nowMs) {
    const uint8_t kind = kindOf(data);
    if (kind != 0 && kind != kSealed) {
        answer(from, data, nowMs);
        return;
    }
    const uint32_t id = Link::idOf(data);
    const auto it =
        std::find_if(_guests.begin(), _guests.end(), [id](const auto &each) { return each->link.id() == id; });
    if (kind == 0 || it == _guests.end())
        return;
    Guest &guest = **it;
    std::vector<uint8_t> rest;
    if (!guest.link.open(data, nowMs, rest)) {
        // Before they're in, it's another password that the datagram was sealed with.
        if (guest.seat < 0 && from == guest.address && _info.locked)
            refuse(from, guest.theirs, SessionProblem::kPassword);
        return;
    }
    // Routers may move them to another address.
    guest.address = from;
    for (const std::vector<uint8_t> &each : guest.link.takeMessages())
        takeMessage(guest, each, nowMs);
    takeRest(guest, rest, nowMs);
}

void HostSession::sendFrom(Guest &guest, uint32_t &beat, uint64_t nowMs) {
    MemoryWriteStream out = guest.link.begin(nowMs);
    out.writeByte(_battle ? _battle->number : 0);
    out.writeUint32LE(guest.nextMoves);
    out.writeUint32LE(_newest);
    out.writeUint32LE(beat);
    MemoryWriteStream beats;
    uint8_t count = 0;
    for (; beat < _newest && count < 255; ++beat, ++count) {
        const std::vector<uint8_t> &each = _beats[beat];
        if (count > 0 && beats.size() + each.size() > kMostBytes)
            break;
        const size_t at = beat - guest.takenFrom;
        beats.writeUint32LE(beat >= guest.takenFrom && at < guest.taken.size() ? guest.taken[at] : 0);
        beats.writeUint16LE(uint16_t(each.size()));
        beats.write(each.data(), uint32_t(each.size()));
    }
    out.writeByte(count);
    out.write(beats.data().data(), beats.size());
    _socket->send(guest.address, guest.link.seal(out));
}

void HostSession::send(Guest &guest, uint64_t nowMs) {
    if (!_battle || guest.seat < 0) {
        uint32_t none = _newest;
        sendFrom(guest, none, nowMs);
        return;
    }
    // One who has nearly all is told all they may lack, over again; one far
    // behind gets each once, unless that didn't arrive.
    uint32_t beat = guest.needs;
    sendFrom(guest, beat, nowMs);
    if (beat >= _newest) {
        guest.cursor = _newest;
        return;
    }
    if (nowMs - guest.neededMs > kStuckMs + uint64_t(guest.link.ping()))
        guest.cursor = guest.needs;
    guest.cursor = std::max(guest.cursor, beat);
    for (int i = 1; i < kBurst && guest.cursor < _newest; ++i)
        sendFrom(guest, guest.cursor, nowMs);
}

void HostSession::update(uint64_t nowMs) {
    _nowMs = nowMs;
    net::Address from;
    std::vector<uint8_t> data;
    while (_socket->receive(from, data))
        receive(from, data, nowMs);
    for (const auto &guest : _guests)
        if (guest->seat >= 0 && guest->leavingMs == 0 && nowMs - guest->link.heardMs() > kGiveUpMs)
            leave(*guest, SessionProblem::kLost, nowMs);
    std::erase_if(_guests, [nowMs](const auto &guest) {
        if (guest->leavingMs != 0)
            return guest->link.isIdle() || nowMs > guest->leavingMs;
        return guest->seat < 0 && nowMs - guest->link.heardMs() > kPendingMs;
    });
    updateVote(nowMs);
    if (nowMs - _membersMs >= kMembersEveryMs) {
        _membersMs = nowMs;
        tellMembers();
    }
    if (nowMs - _sentMs < _sendEveryMs)
        return;
    _sentMs = nowMs;
    for (const auto &guest : _guests)
        if (guest->seat >= 0 || guest->leavingMs != 0)
            send(*guest, nowMs);
}

GuestSession::GuestSession(std::unique_ptr<net::UdpSocket> socket, Setup setup, uint64_t nowMs)
    : _socket(std::move(socket)), _setup(std::move(setup)), _secret(crypto::randomKey()),
      _public(crypto::x25519Public(_secret)), _beganMs(nowMs) {
}

GuestSession::~GuestSession() {
    if (!_link || _problem != SessionProblem::kNone)
        return;
    _link->post(message(kGone).data());
    for (int i = 0; i < 3; ++i)
        send(_link->heardMs());
}

void GuestSession::sendHello() {
    MemoryWriteStream out = clear(kHello);
    out.writeUint16LE(kVersion);
    out.writeUint32LE(_setup.fingerprint);
    out.write(_public.data(), uint32_t(_public.size()));
    _socket->send(_setup.host, out.data());
}

void GuestSession::say(const std::string &text, bool toTeam) {
    if (!_link || text.empty())
        return;
    MemoryWriteStream out = message(kSay);
    out.writeByte(toTeam);
    writeText(out, text, kLongestText);
    _link->post(out.data());
}

void GuestSession::boot(int seat) {
    if (!_link)
        return;
    MemoryWriteStream out = message(kBoot);
    out.writeByte(uint8_t(seat));
    _link->post(out.data());
}

void GuestSession::act(const Moves &moves) {
    if (!_battle)
        return;
    _moves.push_back(moves);
    if (_moves.size() > kMostMoves) {
        _moves.pop_front();
        ++_firstMoves;
    }
    _isDue = true;
}

void GuestSession::report(uint32_t beats, uint32_t checksum) {
    _reportedBeats = beats;
    _checksum = checksum;
}

void GuestSession::takeMessage(const std::vector<uint8_t> &message) {
    MemoryReadStream in(message);
    switch (in.readByte()) {
    case kWelcome:
        _seat = std::min<int>(in.readByte(), kMostPeople - 1);
        _info.read(in.readAll());
        break;
    case kMembers:
        _members.resize(std::min<size_t>(in.readByte(), kMostPeople));
        for (Member &member : _members) {
            member.seat = std::min<int>(in.readByte(), kMostPeople - 1);
            member.name = readText(in);
            member.ping = in.readUint16LE();
        }
        _info.people = uint8_t(_members.size());
        break;
    case kBattle: {
        BattleStart start;
        start.number = in.readByte();
        start.map = readText(in);
        start.seed = in.readUint32LE();
        start.rules = readRules(in);
        _info.map = start.map;
        _battle = start;
        _moves.clear();
        _firstMoves = 0;
        _early.clear();
        _dealt.clear();
        _needs = _newest = _reportedBeats = 0;
        break;
    }
    case kSaid: {
        Said said;
        said.kind = Said::Kind(std::min<uint8_t>(in.readByte(), uint8_t(Said::Kind::kLeft)));
        said.name = readText(in);
        said.text = readText(in);
        _said.push_back(std::move(said));
        break;
    }
    case kVoting: {
        const uint8_t seat = in.readByte();
        _vote.seat = seat < kMostPeople ? int(seat) : -1;
        _vote.yes = in.readByte();
        _vote.seconds = in.readByte();
        break;
    }
    case kBye:
        _problem = problemOf(in.readByte());
        break;
    default:
        break;
    }
}

void GuestSession::takeRest(const std::vector<uint8_t> &rest) {
    MemoryReadStream in(rest);
    const uint8_t number = in.readByte();
    const uint32_t taken = in.readUint32LE();
    const uint32_t newest = in.readUint32LE();
    const uint32_t first = in.readUint32LE();
    const uint8_t count = in.readByte();
    if (in.eos() || !_battle || number != _battle->number)
        return;
    _newest = std::max(_newest, newest);
    for (; _firstMoves < taken && !_moves.empty(); ++_firstMoves)
        _moves.pop_front();
    for (uint32_t i = 0; i < count; ++i) {
        Dealt dealt;
        dealt.taken = in.readUint32LE();
        dealt.beat.resize(in.readUint16LE());
        if (in.read(dealt.beat.data(), uint32_t(dealt.beat.size())) != dealt.beat.size())
            return;
        if (first + i >= _needs)
            _early.try_emplace(first + i, std::move(dealt));
    }
    for (auto it = _early.begin(); it != _early.end() && it->first == _needs; it = _early.erase(it), ++_needs)
        _dealt.push_back(std::move(it->second));
}

void GuestSession::receive(const std::vector<uint8_t> &data, uint64_t nowMs) {
    const uint8_t kind = kindOf(data);
    if (kind == kSealed && _link) {
        std::vector<uint8_t> rest;
        if (!_link->open(data, nowMs, rest))
            return;
        for (const std::vector<uint8_t> &each : _link->takeMessages())
            takeMessage(each);
        takeRest(rest);
        return;
    }
    if ((kind != kAnswer && kind != kRefusal) || _seat >= 0)
        return;
    MemoryReadStream in(data);
    in.skip(3);
    if (readKey(in) != _public)
        return;
    if (kind == kRefusal) {
        _problem = problemOf(in.readByte());
        return;
    }
    const uint32_t id = in.readUint32LE();
    const crypto::Key host = readKey(in);
    if (_link || in.eos())
        return;
    _link = std::make_unique<Link>(id, linkKey(_secret, host, _public, host, _setup.password), false, nowMs);
    MemoryWriteStream out = message(kEnter);
    writeText(out, _setup.player, kLongestName);
    _link->post(out.data());
    _isDue = true;
}

void GuestSession::send(uint64_t nowMs) {
    MemoryWriteStream out = _link->begin(nowMs);
    out.writeByte(_battle ? _battle->number : 0);
    out.writeUint32LE(_needs);
    out.writeUint32LE(_reportedBeats);
    out.writeUint32LE(_checksum);
    out.writeUint32LE(_firstMoves);
    out.writeByte(uint8_t(_moves.size()));
    Moves before;
    for (const Moves &moves : _moves) {
        moves.write(out, before);
        before = moves;
    }
    _socket->send(_setup.host, _link->seal(out));
    _sentMs = nowMs;
    _isDue = false;
}

void GuestSession::update(uint64_t nowMs) {
    net::Address from;
    std::vector<uint8_t> data;
    while (_problem == SessionProblem::kNone && _socket->receive(from, data))
        receive(data, nowMs);
    if (_problem != SessionProblem::kNone) {
        // So the host needn't say it again.
        if (_link && _sentMs != 0)
            send(nowMs);
        _link.reset();
        return;
    }
    if (nowMs - (_seat >= 0 ? _link->heardMs() : _beganMs) > kGiveUpMs) {
        _problem = _seat >= 0 ? SessionProblem::kLost : SessionProblem::kNotFound;
        return;
    }
    if (!_link) {
        if (_sentMs == 0 || nowMs - _sentMs >= kHelloEveryMs) {
            sendHello();
            _sentMs = std::max<uint64_t>(nowMs, 1);
        }
        return;
    }
    if (_isDue || nowMs - _sentMs >= kGuestEveryMs)
        send(nowMs);
}

void SessionFinder::update(uint64_t nowMs) {
    if (_askedMs == 0 || nowMs - _askedMs >= kAskEveryMs) {
        _askedMs = std::max<uint64_t>(nowMs, 1);
        MemoryWriteStream out = clear(kQuery);
        out.writeUint16LE(kVersion);
        out.writeUint32LE(uint32_t(nowMs));
        std::vector<uint32_t> ips = _broadcasts;
        if (ips.empty())
            ips.push_back(net::Address::broadcast(0).ip);
        for (const uint32_t ip : ips)
            _socket->send({ip, kNetPort}, out.data());
    }
    net::Address from;
    std::vector<uint8_t> data;
    while (_socket->receive(from, data)) {
        MemoryReadStream in(data);
        in.skip(3);
        if (kindOf(data) != kInfo || in.readUint16LE() != kVersion)
            continue;
        Found found;
        found.address = from;
        found.ping = int(std::min(uint32_t(nowMs) - in.readUint32LE(), 60000u));
        found.heardMs = nowMs;
        if (!found.info.read(in.readAll()))
            continue;
        const auto it = std::find_if(_found.begin(), _found.end(),
                                     [&](const Found &each) { return each.info.id == found.info.id; });
        if (it == _found.end())
            _found.push_back(std::move(found));
        else
            *it = std::move(found);
    }
    std::erase_if(_found, [nowMs](const Found &each) { return nowMs - each.heardMs > kForgetMs; });
}

} // namespace reluva::zero
