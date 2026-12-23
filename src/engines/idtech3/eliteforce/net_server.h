// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/cvars.h"
#include "engines/idtech3/eliteforce/game_host.h"
#include "engines/idtech3/eliteforce/net_protocol.h"
#include "engines/idtech3/wire/message.h"
#include "engines/idtech3/wire/netchan.h"

#include "common/archive.h"
#include "common/net.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva::idtech3::eliteforce {

/**
 * The commands that tell a client the configstrings that changed from
 * `before` to `now`, as the original's server sends them:
 * `cs <index> "<text>"` (empty for one gone), or for one of 1000
 * characters or more, the pieces bcs0, bcs1..., bcs2 (the client game
 * hears of it at the last).
 */
std::vector<std::string> configstringCommands(const std::map<int32_t, std::string> &before,
                                              const std::map<int32_t, std::string> &now);

/**
 * The server's side of Elite Force's network play (protocol 24, as the
 * retail game patched to 1.2 speaks it: docs/engines/idtech3/games/stvef/systems/network.md): players
 * on other machines find it (getinfo, getstatus), join it (getchallenge,
 * connect) and play, each with a connection of their own. It drives the
 * GameHost the page runs: their commands go to the game as they come,
 * and after each of the game's frames they're sent what changed
 * (configstrings, the game's commands to them) and, at their snapshot
 * rate, snapshots as changes from the last they had.
 *
 * The page's own player isn't one of them: they keep their slot (or
 * slots) in the game directly.
 */
class NetServer {
public:
    /**
     * Serving `game`, which must outlive it, on `socket`, in `protocol`'s
     * messages.
     * @param cvars The server's settings (sv_timeout, sv_pure...), which
     *        must outlive it.
     */
    NetServer(GameHost &game, CvarStore &cvars, std::unique_ptr<reluva::net::UdpSocket> socket,
              const NetProtocol &protocol = eliteForceProtocol());
    /** Tells the masters it's gone (players are told by shutDown()). */
    ~NetServer();
    NetServer(const NetServer &) = delete;
    NetServer &operator=(const NetServer &) = delete;

    /**
     * As the original's server shutting down: every player on another
     * machine sent `reason` to print, then told to disconnect.
     * @param reason the original's words, ending with a newline ("Server quit\n")
     */
    void shutDown(const std::string &reason);

    /**
     * The game's files, for the paks the level uses (which players
     * missing them may download, if sv_allowDownload is on).
     */
    void setFiles(const SearchSet *files) { _files = files; }
    /** Whether this level checks players' paks (sv_pure 1 when it started). */
    bool pure() const { return _pure; }
    /** Slots the network mustn't give out (the page's own player). */
    void reserve(int32_t clientNum) { _reserved.insert(clientNum); }
    /**
     * The level has (re)started: baselines and configstrings taken anew,
     * and every player waits for the new game state.
     */
    void levelStarted();
    /**
     * Another level is loading: keyed protocols (Jedi Outcast's) tell
     * every player, so their client game says so. The original sends it
     * at five steps of the loading, in case some are lost.
     */
    void levelChanging();
    /**
     * Reads and answers everything that has come; `now` in ms.
     * @return An error if the game's code failed running a player's command.
     */
    Error receive(uint64_t now);
    /**
     * After a frame of the game's: what changed, and snapshots to those
     * due one; players not heard from for sv_timeout seconds are dropped.
     */
    Error frame(uint64_t now);

    /** The port it listens on. */
    uint16_t port() const { return _socket->port(); }
    /** The players connected over the network: their slot and name. */
    std::vector<std::pair<int32_t, std::string>> players() const;
    std::function<void(const std::string &)> print;
    // Turns a master server's name into its address (for the heartbeats a
    // public server, dedicated 2, sends them); unset: none are sent.
    std::function<bool(const std::string &host, uint32_t &ip)> resolveHost;

    static constexpr int kPacketBackup = 32;
    static constexpr int kMaxReliable = 64;

private:
    enum class State { kFree, kZombie, kConnected, kPrimed, kActive };
    struct Frame {
        int32_t message = -1; // the netchan sequence it went out with
        uint64_t sentMs = 0;
        std::vector<uint8_t> playerState;
        std::map<int32_t, std::vector<uint8_t>> entities; // by number
        int32_t serverTime = 0;
    };
    struct Client {
        State state = State::kFree;
        int32_t number = -1;
        reluva::net::Address address;
        uint16_t qport = 0;
        wire::Netchan chan{false, 0};
        std::string userinfo;
        std::string name;
        int snapMs = 50;
        uint64_t lastReceived = 0;
        uint64_t zombieSince = 0;
        int32_t nextSnapshotTime = 0;
        // The commands for it, by sequence & 63, from reliableAcknowledge + 1
        // to reliableSequence.
        std::array<std::string, kMaxReliable> reliable;
        int32_t reliableSequence = 0;
        int32_t reliableAcknowledge = 0;
        int32_t lastClientCommand = 0;  // the last of its commands run
        int32_t messageAcknowledge = 0; // the last of our messages it has
        int32_t deltaMessage = -1;      // what to make the next snapshot a change from (-1: nothing)
        int32_t gamestateMessage = -1;
        uint64_t gamestateMs = 0;
        GameHost::UserCommand lastCommand;
        // Keyed protocols: the challenge it connected with, and the text of
        // its last command run, which key what it's sent.
        int32_t challenge = 0;
        std::string lastCommandText;
        bool begun = false; // put in the level (ClientBegin) since it last loaded
        // The rate (bytes a second; `unlimited` on the local network), the
        // last datagram sent, and those waiting for the rate.
        int rate = 3000;
        bool unlimited = false;
        bool rateDelayed = false;
        size_t lastSentSize = 0;
        uint64_t lastSentMs = 0;
        std::deque<std::vector<uint8_t>> queued;
        /**
         * A pak being downloaded: its name and bytes, the blocks the
         * client has (clientBlock) and the next to send (xmitBlock).
         */
        struct Download {
            std::string name;
            bool opened = false;
            std::vector<uint8_t> data;
            int clientBlock = 0;
            int xmitBlock = 0;
            uint64_t sendTime = 0;
        };
        Download download;
        int ping = 0;
        std::array<Frame, kPacketBackup> frames;
        // A pure server's check: whether it has answered this level's
        // (cp), and whether rightly.
        bool pureAnswered = false;
        bool pureValid = false;
    };

    void outOfBand(const reluva::net::Address &from, const std::string &text, uint64_t now);
    void sendText(const reluva::net::Address &to, const std::string &text);
    void connect(const reluva::net::Address &from, const std::string &userinfo, uint64_t now);
    std::string infoString(const std::string &challenge) const;
    Error packet(Client &c, const std::vector<uint8_t> &datagram, uint64_t now);
    Error clientCommand(Client &c, const std::string &text);
    void addReliable(Client &c, const std::string &text);
    void writeReliable(Client &c, wire::MessageWriter &w);
    // A message to `c` begun: (keyed) the last command it sent that was
    // run, then the commands it hasn't acknowledged.
    wire::MessageWriter startMessage(Client &c);
    void sendGamestate(Client &c, uint64_t now);
    void sendSnapshot(Client &c, uint64_t now);
    void transmit(Client &c, const wire::MessageWriter &w);
    void sendQueued(Client &c, uint64_t now, bool first);
    int rateWait(const Client &c, uint64_t now) const;
    void drop(Client &c, const std::string &reason, uint64_t now);
    void finalMessage(Client &c, const std::vector<std::string> &commands, uint64_t now);
    void noteServerId();
    // A download block's message begun.
    wire::MessageWriter downloadMessage(Client &c);
    void writeDummySnapshot(Client &c, wire::MessageWriter &w);
    void sendDownload(Client &c, uint64_t now);
    bool downloadAllowed(const std::string &name, std::string &why) const;
    const SearchSet *_files = nullptr;
    // Pure for this level (sv_pure as it started): what clients' answers
    // are checked against, with this level's checksum feed.
    bool _pure = false;
    int32_t _pureCgame = 0;
    int32_t _pureUi = 0;
    std::set<int32_t> _purePaks;
    std::vector<std::string> _referencedNames; // gamedir/name, without .pk3
    void heartbeat(uint64_t now, bool force);
    std::vector<reluva::net::Address> _masters;
    bool _mastersResolved = false;
    // Jedi Outcast's: each sv_masterN as last looked up, and where it is.
    struct MasterSlot {
        std::string name;
        bool resolved = false;
        reluva::net::Address address{};
    };
    std::array<MasterSlot, 5> _masterSlots;
    void resolveMasters();
    uint64_t _nextHeartbeat = 0;
    int _lastPlayerCount = -1;
    void applyUserinfo(Client &c);
    Client *clientFor(const reluva::net::Address &from, uint16_t qport);

    const NetProtocol &_protocol;
    GameHost &_game;
    CvarStore &_cvars;
    std::unique_ptr<reluva::net::UdpSocket> _socket;
    std::vector<Client> _clients;
    std::set<int32_t> _reserved;
    struct Challenge {
        int32_t value = 0;
        uint64_t time = 0;
    };
    std::map<reluva::net::Address, Challenge> _challenges;
    std::map<int32_t, std::vector<uint8_t>> _baselines;
    std::map<int32_t, std::string> _configstrings; // as last sent
    size_t _serverCommandsSeen = 0;
    size_t _dropsSeen = 0;
    int32_t _checksumFeed = 0;
    int _levelCount = 0;
    int _restartsSeen = 0;           // of the game's map_restarts
    int32_t _serverId = 0;           // the level's id (sv_serverid)
    std::set<int32_t> _restartedIds; // its ids before each map_restart
    uint64_t _lastNow = 0;
    uint32_t _random = 0x1234567u;
    uint32_t nextRandom();
};

} // namespace reluva::idtech3::eliteforce
