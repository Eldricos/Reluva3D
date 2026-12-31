// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"
#include "engines/strata/net/lockstep.h"

#include <cstdint>
#include <deque>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva::strata {

/** Where a host listens for players, and where the network is asked for games. */
constexpr uint16_t kNetPort = 27990;
/** The longest name a player goes by, in bytes. */
constexpr size_t kMaxNetName = 24;
/** The longest line a player can say, in bytes. */
constexpr size_t kMaxChat = 120;

/** What every machine makes the game's worlds from, as the host chose it. */
struct NetStart {
    GameRules rules;
    std::string map;
    int skill = kStandard;
    bool autoaim = true;
    uint32_t seed = 1; // the first world's is made from it, and each one after
    int delay = 4;     // Lockstep's: the host chooses it from the players' round trips
};

/** A game a host offers, as it answers a question on the network or a meeting server lists it. */
struct NetFound {
    net::Address address;
    uint32_t meetingId = 0; // listed by a meeting server: its session there, joined through it (0: on the network)
    std::string name;       // the host's
    std::string project;
    bool sameProject = true; // the same project and files as this machine's: one that isn't can't be joined
    int players = 0;
    bool playing = false;
    uint64_t heardMs = 0;
};

/** A host's answer to the network's question, or its listing at a meeting server: the bytes, and what's in them. */
///@{
std::vector<uint8_t> netInfo(const std::string &name, const std::string &project, uint32_t check, int players,
                             bool playing);
bool parseNetInfo(const std::vector<uint8_t> &data, const std::string &project, uint32_t check, NetFound &out);
///@}

/**
 * A game over the network (docs/engines/strata/formats/network.md): its
 * players found and named in a lobby, the game the host chose sent to
 * all, then played in lockstep (Lockstep), every packet of it through
 * the host, so that each player needs only a way to the host and back,
 * as a meeting server gives. Over any net::UdpSocket; driven by update().
 */
class NetSession {
public:
    enum class State {
        kJoining, // asking the host
        kLobby,   // in, waiting for the host to start
        kPlaying,
        kEnded, // refused, left, or lost: reason() says
    };

    /** Hosts on `socket`, as player 1 called `name`; `project` and `check` say which game's files it plays. */
    static std::unique_ptr<NetSession> host(std::unique_ptr<net::UdpSocket> socket, const std::string &name,
                                            const std::string &project, uint32_t check);
    /** Asks the host at `host` to join, over `socket`. */
    static std::unique_ptr<NetSession> join(std::unique_ptr<net::UdpSocket> socket, const net::Address &host,
                                            const std::string &name, const std::string &project, uint32_t check);
    /** Says goodbye, if it hasn't. */
    ~NetSession();

    /** Takes in and answers what's come, sends what's due, and passes play's packets on; `ms` a steady clock. */
    void update(uint64_t ms);
    bool hosting() const { return _hosting; }
    State state() const { return _state; }
    /** Why it ended, or was refused, for the player to read. */
    const std::string &reason() const { return _reason; }
    /** This machine's player, from 0 (the host). */
    int me() const { return _me; }
    /** The players' names, by player. */
    const std::vector<std::string> &names() const { return _names; }
    /** The game the host chooses, as the lobby shows it; on a host, what it's set to. */
    ///@{
    const NetStart &settings() const { return _settings; }
    void setSettings(const NetStart &s) { _settings = s; }
    ///@}
    /**
     * Starts the game, on a host with another player: `settings()`, with
     * the player count and a seed `seed`. False if there's no one to play.
     */
    bool start(uint32_t seed);
    /** The game being played, once it's started. */
    const NetStart &started() const { return _started; }
    /**
     * A new world begins (the game's first, or the next map's): its seed,
     * the same on every machine, and play's Lockstep made afresh for it.
     */
    uint32_t newWorld();
    /** The current world's Lockstep, once newWorld() has made one. */
    Lockstep *lockstep() { return _lockstep.get(); }
    /** A line said, by whom: a player's number. */
    struct ChatLine {
        int from = 0;
        std::string text;
    };
    /** Says `text` to everyone, at most kMaxChat bytes: in the lobby or in play. */
    void say(const std::string &text);
    /** What's been said since last asked, this machine's own included, oldest first. */
    std::vector<ChatLine> takeChat();
    /** Player `player`'s round trip to the host in milliseconds (the host's 0), or -1 while it isn't known. */
    int ping(int player) const;
    /** Whether play goes straight between this machine and player `player`, not through the host. */
    bool direct(int player) const;
    /**
     * The lockstep delay for players with round trips `pings` to the host
     * (by player, -1 for one not known): enough for the slowest two's
     * inputs to reach each other through it.
     */
    static int delayFor(const std::vector<int> &pings);
    /** Leaves: tells the others, and ends. */
    void leave();
    /** The socket it's on (a MeetingSocket, to keep a meeting server's listing). */
    net::UdpSocket &socket() { return *_socket; }
    /** Packets of no game of ours, or not as they should be, taken in and ignored. */
    int ignored() const { return _ignored; }

    /** How long a player may be silent before they're taken for gone, in milliseconds. */
    static constexpr uint64_t kSilentMillis = 10000;

private:
    class PlaySocket;
    struct Peer {
        net::Address address;
        uint64_t heardMs = 0;
        bool started = false; // has said it has the game's start (a host's joiners)
        int pingMs = -1;      // the round trip (a host's joiners)
        bool hearsUs = false; // has said it hears this machine straight (a joiner's others)
    };

    NetSession(std::unique_ptr<net::UdpSocket> socket, bool hosting, const std::string &name,
               const std::string &project, uint32_t check);
    void handle(const net::Address &from, const std::vector<uint8_t> &data);
    void handleAsHost(const net::Address &from, uint8_t kind, const uint8_t *at, const uint8_t *stop);
    void handleAsJoiner(uint8_t kind, const uint8_t *at, const uint8_t *stop);
    // A joiner's packet from another player, straight: a Probe, or play.
    void handleDirect(const net::Address &from, uint8_t kind, const uint8_t *at, const uint8_t *stop);
    // Sends a line said, to the host, or from the host to everyone but player `except`.
    void sendChat(int from, uint32_t seq, const std::string &text, int except);
    void heardChat(int from, uint32_t seq, const std::string &text);
    void sendLobby();
    void sendStart(int player);
    // Ends with `why`; on a host, telling the others player `who` has gone (0: the host itself).
    void end(const std::string &why, int who = 0);
    // The game's packets: to player `to`, from this machine's or (on a host) another's.
    void relay(int from, int to, const std::vector<uint8_t> &data);
    int playerAt(const net::Address &a) const;

    std::unique_ptr<net::UdpSocket> _socket;
    bool _hosting;
    std::string _project;
    uint32_t _check;
    State _state;
    std::string _reason;
    int _me = 0;
    std::vector<std::string> _names;
    // By player: on a host, the joiners'; on a joiner, the host's (0), then the others' straight, once started.
    std::vector<Peer> _peers;
    std::vector<int> _pings; // by player, as ping() says
    std::deque<ChatLine> _chat;
    std::set<std::pair<int, uint32_t>> _chatSeen; // each line taken, by player and number, so a copy isn't again
    uint32_t _chatSeq = 0;
    NetStart _settings;
    NetStart _started;
    // Each Lockstep's socket, made before it and gone after it.
    std::unique_ptr<PlaySocket> _play;
    std::unique_ptr<PlaySocket> _previousPlay;
    std::unique_ptr<Lockstep> _lockstep;
    std::unique_ptr<Lockstep> _previous; // the last world's, still sending till all have gone on from it
    uint32_t _worlds = 0;
    uint64_t _now = 0;
    uint64_t _sentMs = 0;       // the last of what's sent every half second
    uint64_t _joiningSince = 0; // when a joiner first asked the host
    int _ignored = 0;
    bool _said = false; // goodbye
};

/**
 * Looks for games on the network: asks every second, by broadcast and of
 * each address asked after, and keeps those that answer, until they've
 * been quiet for four seconds. A meeting server's are listed by
 * net::MeetingSocket::listed().
 */
class NetBrowser {
public:
    NetBrowser(std::unique_ptr<net::UdpSocket> socket, std::string project, uint32_t check)
        : _socket(std::move(socket)), _project(std::move(project)), _check(check) {}
    /** Where else to ask (System::broadcastAddresses). */
    void setBroadcasts(std::vector<uint32_t> addresses) { _broadcasts = std::move(addresses); }
    /** Asks after a game at `address` too, every second from then on. */
    void ask(const net::Address &address) { _asked.push_back(address); }
    void update(uint64_t ms);
    const std::vector<NetFound> &found() const { return _found; }
    /** The socket, to join on: a game answers the one that asked. */
    std::unique_ptr<net::UdpSocket> release() { return std::move(_socket); }

private:
    std::unique_ptr<net::UdpSocket> _socket;
    std::string _project;
    uint32_t _check;
    std::vector<uint32_t> _broadcasts;
    std::vector<net::Address> _asked;
    std::vector<NetFound> _found;
    uint64_t _askedMs = 0;
    bool _asking = false;
};

} // namespace reluva::strata
