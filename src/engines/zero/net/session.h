// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"
#include "engines/zero/net/beats.h"
#include "engines/zero/net/link.h"

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero {

/** Where a host listens, unless that port is taken. */
constexpr uint16_t kNetPort = 28540;

/** What a host sets for the battles of a session. */
struct SessionRules {
    uint8_t most = 32;      ///< People.
    uint8_t computers = 16; ///< On each side, at most.
    uint8_t difficulty = 2; ///< 1 to 3.
    uint8_t startCount = 0; ///< No time passes before there are so many people.
    bool teamDamage = true;
    bool heroes = false;
    bool autoAssign = true; ///< The host says who is on which side.
    bool showNames = true;  ///< Over people's soldiers.
};

/** A session, as those who look for one are told of it. */
struct SessionInfo {
    uint32_t id = 0; ///< By chance, to know it by when it's found in more ways than one.
    std::string name;
    std::string map; ///< "nab1c".
    uint8_t people = 0;
    bool locked = false; ///< It has a password.
    bool dedicated = false;
    SessionRules rules;

    std::vector<uint8_t> write() const;
    bool read(const std::vector<uint8_t> &data);
};

/** A battle, as every machine starts it. */
struct BattleStart {
    uint8_t number = 0; ///< In its session, over again after 255.
    std::string map;
    uint32_t seed = 0;
    SessionRules rules;
};

/** Why somebody isn't in a session, or no longer is. */
enum class SessionProblem : uint8_t {
    kNone,
    kFull,
    kPassword,
    kVersion, ///< Another protocol, or other game files.
    kBooted,
    kLost,     ///< Nothing is heard of the host, or it left.
    kNotFound, ///< Nothing ever was.
    kApart,    ///< The battle here isn't the host's any more.
};

/**
 * One end of a session: the people in it, what they say, and the beats of
 * the battle they fight. Time is given to it, in milliseconds
 * (docs/engines/zero/games/swbf/systems/network-protocol.md).
 */
class Session {
public:
    /** Somebody in it. */
    struct Member {
        int seat = 0;
        std::string name;
        int ping = 0; ///< Milliseconds to the host and back.
    };
    /** Something to show: what somebody said, or that they came or went. */
    struct Said {
        enum class Kind : uint8_t { kChat, kTeamChat, kJoined, kLeft };
        Kind kind = Kind::kChat;
        std::string name;
        std::string text;
    };
    /** Whether somebody is to be sent away. */
    struct Vote {
        int seat = -1; ///< Whom it's about; -1 for no vote.
        int yes = 0;
        int seconds = 0; ///< Left.
    };
    /** A beat as it comes, and the number of the player's first moves, from 0, that are in a later one. */
    struct Dealt {
        std::vector<uint8_t> beat;
        uint32_t taken = 0;
    };

    virtual ~Session() = default;
    Session() = default;
    Session(const Session &) = delete;
    Session &operator=(const Session &) = delete;

    /** Takes what came, and sends what's due. */
    virtual void update(uint64_t nowMs) = 0;
    virtual bool isHost() const = 0;
    /** The player's seat; -1 before they have one, or for a host who doesn't play. */
    int seat() const { return _seat; }
    const SessionInfo &info() const { return _info; }
    /** Everybody, by seat. */
    const std::vector<Member> &members() const { return _members; }
    /** The battle that's fought; none before the first. */
    const std::optional<BattleStart> &battle() const { return _battle; }
    /** Why it's over; kNone while it isn't. */
    SessionProblem problem() const { return _problem; }

    /** Tells everybody, or one's own side. */
    virtual void say(const std::string &text, bool toTeam) = 0;
    /** Votes to send somebody away, or begins a vote; a host's player just does it. */
    virtual void boot(int seat) = 0;
    const Vote &vote() const { return _vote; }
    std::vector<Said> takeSaid() { return std::exchange(_said, {}); }

    /** What the player does, once every kBeat. */
    virtual void act(const Moves &moves) = 0;
    /** The beats that came since this was last asked, in order and without gaps. */
    std::vector<Dealt> takeBeats() { return std::exchange(_dealt, {}); }
    /** How many beats the battle has had, as far as is known. */
    uint32_t newest() const { return _newest; }
    /** What the battle comes to after so many beats (Engagement::checksum), now and then. */
    virtual void report(uint32_t beats, uint32_t checksum) = 0;

protected:
    int _seat = -1;
    SessionInfo _info;
    std::vector<Member> _members;
    std::optional<BattleStart> _battle;
    SessionProblem _problem = SessionProblem::kNone;
    Vote _vote;
    std::vector<Said> _said;
    std::vector<Dealt> _dealt;
    uint32_t _newest = 0;
};

/** The host's end: it puts what everybody does into beats, and tells everybody. */
class HostSession : public Session {
public:
    /** What it's begun with. */
    struct Setup {
        SessionInfo info;
        std::string password;
        std::string player;       ///< The host's own name; empty for one who doesn't play.
        uint32_t fingerprint = 0; ///< Of the game's files, which must be the same for all.
        int rate = 20;            ///< How often everybody is told, a second.
    };
    HostSession(std::unique_ptr<net::UdpSocket> socket, Setup setup, uint64_t nowMs);
    /** Tells everybody that it's over. */
    ~HostSession() override;

    void update(uint64_t nowMs) override;
    bool isHost() const override { return true; }
    void say(const std::string &text, bool toTeam) override;
    void boot(int seat) override;
    /** Makes the next beat, with the host's own moves. */
    void act(const Moves &moves) override;
    void report(uint32_t beats, uint32_t checksum) override;

    /** Has everybody begin a battle. */
    void begin(const std::string &map, uint32_t seed);
    /** Which side somebody is on, for what's said to a side and for votes. */
    void setTeam(int seat, int team);
    net::UdpSocket &socket() { return *_socket; }

private:
    // Somebody else's end, as the host sees it.
    struct Guest {
        Guest(uint32_t id, const crypto::Key &key, uint64_t nowMs) : link(id, key, true, nowMs) {}
        net::Address address;
        crypto::Key theirs{}; // their public key, and the host's for them
        crypto::Key ours{};
        Link link;
        int seat = -1; // before they've proved the password
        std::string name;
        uint64_t leavingMs = 0;                       // until when their last message is sent; 0 while they stay
        uint32_t needs = 0;                           // the first beat they haven't
        uint32_t cursor = 0;                          // the next to send
        uint64_t neededMs = 0;                        // when that last went on
        std::deque<std::pair<uint32_t, Moves>> moves; // by number
        uint32_t nextMoves = 0;                       // the number of the next to come
        uint32_t nextTaken = 0;                       // and of the next for a beat
        size_t fewest = 0;                            // moves that waited, lately
        int sinceFewest = 0;                          // beats
        std::deque<uint32_t> taken;                   // nextTaken, after each beat
        uint32_t takenFrom = 0;                       // the beat of the first of those
    };
    struct Seat {
        bool isTaken = false;
        std::string name;
        int team = 1;
    };

    void receive(const net::Address &from, const std::vector<uint8_t> &data, uint64_t nowMs);
    void answer(const net::Address &from, const std::vector<uint8_t> &data, uint64_t nowMs);
    void takeMessage(Guest &guest, const std::vector<uint8_t> &message, uint64_t nowMs);
    void takeRest(Guest &guest, const std::vector<uint8_t> &rest, uint64_t nowMs);
    void refuse(const net::Address &to, const crypto::Key &guest, SessionProblem why);
    void enter(Guest &guest, const std::string &name);
    void leave(Guest &guest, SessionProblem why, uint64_t nowMs);
    Moves nextOf(Guest &guest);
    void send(Guest &guest, uint64_t nowMs);
    void sendFrom(Guest &guest, uint32_t &beat, uint64_t nowMs);
    void tellAll(const std::vector<uint8_t> &message, int team = 0);
    void tellMembers();
    void tell(Said::Kind kind, int seat, const std::string &text);
    void takeSeat(int seat, const std::string &name);
    int smallerTeam() const;
    void vote(int by, int about, uint64_t nowMs);
    void updateVote(uint64_t nowMs);

    std::unique_ptr<net::UdpSocket> _socket;
    std::string _password;
    uint32_t _fingerprint;
    uint64_t _sendEveryMs;
    uint64_t _nowMs;
    uint64_t _sentMs = 0;
    uint64_t _membersMs = 0;
    uint32_t _nextId;
    std::vector<std::unique_ptr<Guest>> _guests;
    std::array<Seat, kMostPeople> _seats;
    std::vector<Beat::Change> _changes; // for the next beat
    bool _hasBegun = false;             // enough people have come
    BeatCoder _coder;
    std::array<Moves, kMostPeople> _moves;
    std::vector<std::vector<uint8_t>> _beats; // all of the battle's, for who comes late
    std::map<uint32_t, uint32_t> _checksums;
    uint64_t _voteEndsMs = 0;
    uint32_t _acts = 0;
    uint32_t _voters = 0; // a bit for each seat that said yes
};

/** The end of somebody who joins. */
class GuestSession : public Session {
public:
    /** Whom they are and what they join with. */
    struct Setup {
        net::Address host;
        std::string player;
        std::string password;
        uint32_t fingerprint = 0;
    };
    GuestSession(std::unique_ptr<net::UdpSocket> socket, Setup setup, uint64_t nowMs);
    /** Tells the host they're gone. */
    ~GuestSession() override;

    void update(uint64_t nowMs) override;
    bool isHost() const override { return false; }
    void say(const std::string &text, bool toTeam) override;
    void boot(int seat) override;
    void act(const Moves &moves) override;
    void report(uint32_t beats, uint32_t checksum) override;

private:
    void receive(const std::vector<uint8_t> &data, uint64_t nowMs);
    void takeMessage(const std::vector<uint8_t> &message);
    void takeRest(const std::vector<uint8_t> &rest);
    void sendHello();
    void send(uint64_t nowMs);

    std::unique_ptr<net::UdpSocket> _socket;
    Setup _setup;
    crypto::Key _secret;
    crypto::Key _public;
    std::unique_ptr<Link> _link;
    uint64_t _beganMs;
    uint64_t _sentMs = 0;
    std::deque<Moves> _moves; // that the host hasn't said it has
    uint32_t _firstMoves = 0;
    bool _isDue = false; // something new to send
    uint32_t _needs = 0;
    std::map<uint32_t, Dealt> _early; // beats that came before others
    uint32_t _reportedBeats = 0;
    uint32_t _checksum = 0;
};

/** Finds the sessions on the local networks, and asks how far they are. */
class SessionFinder {
public:
    /** One that answered. */
    struct Found {
        net::Address address;
        SessionInfo info;
        int ping = 0; ///< Milliseconds; -1 if not known.
        uint64_t heardMs = 0;
    };
    explicit SessionFinder(std::unique_ptr<net::UdpSocket> socket) : _socket(std::move(socket)) {}
    /** The networks' broadcast addresses, where more than one is known. */
    void setBroadcasts(std::vector<uint32_t> ips) { _broadcasts = std::move(ips); }
    /** Asks again now and then, and takes the answers. */
    void update(uint64_t nowMs);
    const std::vector<Found> &found() const { return _found; }
    net::UdpSocket &socket() { return *_socket; }

private:
    std::unique_ptr<net::UdpSocket> _socket;
    std::vector<uint32_t> _broadcasts;
    std::vector<Found> _found;
    uint64_t _askedMs = 0;
};

} // namespace reluva::zero
