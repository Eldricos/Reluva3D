// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Away Team over a network: Reluva's own protocol over UDP, in place of the
// program's DirectPlay sessions over IPX or TCP/IP, which a Reluva copy
// can't speak (docs/engines/stawayteam/systems/network.md). Two players: the
// one who made the game keeps the lobby (its players, the mission, the chat
// and the start's countdown) and sends it to the other as it changes.

#include "common/net.h"
#include "engines/stawayteam/game/command.h"

#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::stawayteam::netplay {

/** The UDP port games are made on and looked for at (Reluva's). */
constexpr uint16_t kDefaultPort = 23418;
/** How many play a network game: the program keeps two players (0x72e738). */
constexpr int kPlayers = 2;
/** The longest name a player can type: its field takes 16 (0x511aae). */
constexpr size_t kMostName = 16;
/**
 * The longest chat line, Reluva's: the program's field has no limit
 * (0x515365), but Reluva's messages need one.
 */
constexpr size_t kMostChat = 200;
/** The start's countdown, in ms (0x515c6c). */
constexpr uint64_t kCountdownMs = 5000;

/**
 * The world as the host sends it: `next` as what's changed since `base`,
 * which the other has: each byte XORed with the base's (0 past its end),
 * then runs of zeros and of bytes as they are, each a count before it
 * (docs/engines/stawayteam/systems/network.md#reluvas-protocol).
 */
std::vector<uint8_t> encodeDelta(const std::vector<uint8_t> &base, const std::vector<uint8_t> &next);
/** `next` again from `base` and its delta; false if the delta's damaged. */
bool decodeDelta(const std::vector<uint8_t> &base, const std::vector<uint8_t> &delta, std::vector<uint8_t> &next);

/** A game found on the local network. */
struct Found {
    net::Address address;
    std::string gameName; // "<host>'s Game" (0x640e10)
    int players = 0;
    bool open = false; // not full or started: it can be joined
};

/** The player who joined asking the host to put an officer on the team or take them off. */
struct TeamRequest {
    std::string officer; // their roster id ("Chad Verax")
    bool add = true;

    bool operator==(const TeamRequest &) const = default;
};

/** A line of the lobby's chat: who said it (their place in players()) and what. */
struct ChatLine {
    int from = 0;
    std::string text;
};

/**
 * This machine's part in a network game: making it, joining it or looking
 * for one, then its lobby. Nothing happens but in update(), which the
 * caller runs often; it isn't for several threads.
 */
class Session {
public:
    /** Making a game on `socket` (bound, as a rule, to kDefaultPort), named for `playerName`. */
    static std::unique_ptr<Session> host(std::unique_ptr<net::UdpSocket> socket, const std::string &playerName);
    /** Joining the game at `address`. */
    static std::unique_ptr<Session> join(std::unique_ptr<net::UdpSocket> socket, const net::Address &address,
                                         const std::string &playerName);
    /**
     * Looking for games: asks at each address (broadcasts), and again every
     * kAskAgainMs, and lists those that answer in found().
     */
    static std::unique_ptr<Session> browse(std::unique_ptr<net::UdpSocket> socket, std::vector<net::Address> askAt);

    /**
     * Where it is: looking, joining, in the lobby, the countdown run out,
     * refused by the game (or no answer), or cut off from it.
     */
    enum class State { kBrowsing, kConnecting, kLobby, kStarted, kRefused, kLost };
    State state() const { return _state; }
    bool isHost() const { return _host; }
    /** This machine's place in players(): the host 0. */
    int me() const { return _me; }

    /** Browsing: the games that answered. */
    const std::vector<Found> &found() const { return _found; }
    /** Browsing: forgets the games found and asks again. */
    void refresh();

    /** The lobby: its players' names, the host's first. */
    const std::vector<std::string> &players() const { return _players; }
    /** The mission chosen (1 to 18); 0 for none yet. */
    int mission() const { return _mission; }
    /** The host chooses the mission; that stops a countdown. */
    void chooseMission(int number);
    /** Says `text` to the lobby. */
    void chat(const std::string &text);
    /** The next line of the chat not taken yet; false when there's none. */
    bool nextChat(ChatLine &line);
    /** The host starts the countdown to the mission, if one's chosen. */
    void start();
    /** Whether the countdown's running, and the ms it has left. */
    ///@{
    bool counting() const { return _countdownEnd != 0; }
    uint64_t countdownLeft() const { return _countdownEnd > _now ? _countdownEnd - _now : 0; }
    ///@}

    /**
     * The mission's team selection, which the host decides as the program
     * does (0x5eb540, 0x5ebc92): the team as the host has it, by the
     * officers' roster ids, and whether the host has started the mission.
     */
    ///@{
    const std::vector<std::string> &team() const { return _team; }
    bool going() const { return _go; }
    ///@}
    /** The host's team, sent to the other as it changes. */
    void setTeam(std::vector<std::string> team);
    /** The host starts the mission with its team; the other's goes with it. */
    void goToMission();
    /**
     * The host begins `mission` again or another after it: a new round,
     * its team to choose again. The other begins it as it comes.
     */
    void beginRound(int mission);
    /** The rounds begun since the lobby's countdown: the other's copy follows the host's. */
    uint32_t round() const { return _round; }
    /** The player who joined asks the host to restart the mission, as its RESTART does (0x50d8f6). */
    void askRestart();
    /** The host: whether the other's asked to restart since last asked here. */
    bool takeRestart();
    /** The player who joined asks for an officer on the team or off it. */
    void askTeam(TeamRequest request);
    /** The host: the next request of the player who joined; false when there's none. */
    bool nextRequest(TeamRequest &out);

    /**
     * The mission, the host running it (docs/engines/stawayteam/systems/network.md#a-mission-over-the-network):
     * the other's commands go to the host, each once and in order, with
     * the map they're for; the world goes back, the host's state of the
     * game as the main menu writes it, sent as what's changed since the
     * last the other has.
     */
    ///@{
    void sendCommand(const std::string &map, const Command &command);
    bool nextCommand(std::string &map, Command &command);
    /** The host: whether the other has the world last sent, so another can go. */
    bool worldWanted() const { return _worldSeq == 0; }
    void sendWorld(const std::vector<uint8_t> &world);
    /** The player who joined: the newest world come whole since it was last taken; false if none has. */
    bool takeWorld(std::vector<uint8_t> &out);
    /**
     * The player who joined: its own commands the world last taken hasn't
     * had carried out yet, oldest first, to be carried out again over it,
     * so an order isn't undone till the host has it.
     */
    std::vector<std::pair<std::string, Command>> commandsAfterWorld();
    ///@}
    /** The world's bytes in each datagram. */
    static constexpr size_t kChunk = 1000;

    /** Sends and receives what's due. */
    void update(uint64_t nowMs);
    /** Tells the other it's gone; the session is kLost. */
    void leave();

    /** How long the other may stay silent before it's taken to have gone, and how often each speaks, in ms. */
    ///@{
    static constexpr uint64_t kTimeoutMs = 10000;
    static constexpr uint64_t kSendMs = 250;
    static constexpr uint64_t kJoinTimeoutMs = 5000;
    static constexpr uint64_t kWorldAgainMs = 1000;
    static constexpr uint64_t kAskAgainMs = 2000; // browsing, after the first three asks
    ///@}

private:
    Session() = default;
    void received(const net::Address &from, const std::vector<uint8_t> &data);
    void sendState();
    void sendChunk(uint32_t index);
    void receivedWorld(const std::vector<uint8_t> &data);

    std::unique_ptr<net::UdpSocket> _socket;
    State _state = State::kBrowsing;
    bool _host = false;
    int _me = 0;
    uint64_t _now = 0;
    uint64_t _lastSent = 0;
    uint64_t _heard = 0; // when the other was last heard from; 0 before
    bool _changed = false;

    std::vector<net::Address> _askAt;
    int _asksLeft = 0; // asked again in case they're lost
    std::vector<Found> _found;

    net::Address _peer; // the host, or the player who joined
    bool _hasPeer = false;
    uint32_t _nonce = 0; // the join's, so an answer to an old one isn't taken
    std::vector<std::string> _players;
    int _mission = 0;
    uint64_t _countdownEnd = 0;

    // The host's: the whole chat; each line's number its place in it plus
    // one. The player's: those it has had, and its own not yet taken in.
    std::vector<ChatLine> _log;
    uint32_t _linesHad = 0;
    std::deque<std::string> _toSend; // the first numbered _taken + 1
    uint32_t _taken = 0;             // the player's lines the host has taken in
    uint32_t _peerSent = 0;          // the host's: of the player's, it has taken so many
    std::deque<ChatLine> _inbox;

    // The team selection: the host's team and go-ahead, as the other has
    // them too. The player's requests not yet taken in, the first numbered
    // _requestsTaken + 1; the host's count of those it has, and its inbox.
    std::vector<std::string> _team;
    bool _go = false;
    std::deque<TeamRequest> _toAsk;
    uint32_t _requestsTaken = 0;
    uint32_t _peerRequests = 0;
    std::deque<TeamRequest> _requests;
    uint32_t _round = 0;
    uint32_t _restartsAsked = 0; // the other's, all told, sent each time
    uint32_t _restartsTaken = 0; // the host's of them
    uint32_t _peerRestarts = 0;

    // The other's commands: its own not yet taken in, the first numbered
    // _commandsTaken + 1; the host's count of those it has, and its inbox.
    std::deque<std::pair<std::string, Command>> _commands;
    uint32_t _commandsTaken = 0;
    uint32_t _peerCommands = 0;
    std::deque<std::pair<std::string, Command>> _commandInbox;
    uint32_t _commandsGiven = 0; // the host's: of the other's, carried out (by nextCommand)
    struct Sent {
        uint32_t number = 0; // from 1
        std::string map;
        Command command;
    };
    std::deque<Sent> _sent; // the other's own, till a world's had them
    uint32_t _commandsMade = 0;

    // The world, the host's: the last the other has (by number, 0 for
    // none: empty), and the one being sent with its delta, the chunks the
    // other's said it lacks, and when it was last sent whole.
    std::vector<uint8_t> _worldBase;
    uint32_t _worldBaseSeq = 0;
    std::vector<uint8_t> _worldNext;
    std::vector<uint8_t> _worldDelta;
    uint32_t _worldSeq = 0;
    uint64_t _worldSentAt = 0;
    uint32_t _worldApplied = 0; // the other's commands carried out as it was written
    bool _worldHeard = false;   // the other's said it's had some of it
    // The other's: the last it has whole, and the one coming in chunk by
    // chunk; whether a newer's come since taken.
    std::vector<uint8_t> _have;
    uint32_t _haveSeq = 0;
    uint32_t _buildSeq = 0;
    uint32_t _buildSize = 0;
    uint32_t _buildApplied = 0;
    uint32_t _haveApplied = 0;
    std::vector<std::vector<uint8_t>> _chunks;
    size_t _chunksGot = 0;
    bool _newWorld = false;
};

} // namespace reluva::stawayteam::netplay
