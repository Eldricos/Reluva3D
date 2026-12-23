// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/eliteforce/game_host.h"
#include "engines/idtech3/eliteforce/net_protocol.h"
#include "engines/idtech3/wire/message.h"
#include "engines/idtech3/wire/netchan.h"

#include "common/net.h"

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::idtech3::eliteforce {

/**
 * The player's side of Elite Force's network play (protocol 24,
 * docs/engines/idtech3/games/stvef/systems/network.md): it joins a server (getchallenge, connect),
 * takes its game state and snapshots, and sends the player's commands
 * and what they type. The page runs the client game with what it
 * gathers, as with its own server.
 */
class NetClient {
public:
    /**
     * Quake III's connection states, which the menus' connecting screen
     * shows (uiClientState_t).
     */
    enum class State : int32_t {
        kDisconnected = 1,
        kConnecting = 3,  // asking for a challenge
        kChallenging = 4, // asking to connect
        kConnected = 5,   // waiting for the game state
        kPrimed = 7,      // has it; loading the level
        kActive = 8,      // playing
    };

    /**
     * Joins `server` through `socket`, starting at the next frame().
     * @param userinfo The player's settings (name, model...); the
     *        protocol, qport and challenge are added.
     */
    NetClient(std::unique_ptr<reluva::net::UdpSocket> socket, const reluva::net::Address &server, std::string userinfo,
              uint16_t qport, const NetProtocol &protocol = eliteForceProtocol());
    /**
     * Playing a recorded match instead (a .efdemo or .dm_15 file, as the
     * original's client writes it: each message the server sent, after its
     * sequence number and length, ending with -1 -1), in `protocol`'s
     * messages. Nothing is sent; the messages are taken in as the time
     * shown reaches them, and the state goes to Disconnected at the end.
     */
    explicit NetClient(std::vector<uint8_t> demo, const NetProtocol &protocol = eliteForceProtocol());
    /** Whether it's playing a demo, and whether that has ended. */
    ///@{
    bool playingDemo() const { return _demo; }
    bool demoFinished() const { return _demo && _state == State::kDisconnected; }
    ///@}

    /**
     * Reads what has come and sends what's due; `now` in ms. A server not
     * heard from for a while counts as gone (Disconnected).
     */
    void frame(uint64_t now);
    /**
     * The player's command for this moment (its serverTime from
     * serverTime()); they go out at most cl_maxpackets a second, each
     * packet with the ones since the one before the last.
     */
    void addCommand(const GameHost::UserCommand &cmd);
    /**
     * Something the player typed for the server ("say hi"...), sent until
     * it's acknowledged.
     */
    void addClientCommand(const std::string &text);
    /** The player's settings changed (sent as a userinfo command). */
    void setUserinfo(const std::string &userinfo);
    /** Leaving: the server is told (three times, in case some are lost). */
    void disconnect();
    /** The player has loaded the level: from now on its moves are sent. */
    void setLoaded() {
        if (_state == State::kPrimed)
            _state = State::kActive;
    }

    /**
     * Downloading a pak the server has and this player hasn't (the
     * name as the server lists it: "baseEF/name.pk3"): asked for, then
     * its blocks taken and acknowledged one by one. Snapshots are ignored
     * meanwhile.
     */
    void download(const std::string &remoteName);
    /** The download going on: whether there's one, its name, its size (-1 until known) and the bytes so far. */
    ///@{
    bool downloading() const { return !_downloadName.empty(); }
    const std::string &downloadName() const { return _downloadName; }
    int32_t downloadSize() const { return _downloadSize; }
    size_t downloadCount() const { return _downloadData.size(); }
    ///@}
    /** A download that has finished: its name and bytes (false if none). */
    bool takeDownload(std::string &name, std::vector<uint8_t> &data);

    /** Where joining (or the demo) has got to. */
    State state() const { return _state; }
    /** The server it joins. */
    const reluva::net::Address &server() const { return _server; }
    /** How many times it has asked in the step of joining it's at. */
    int connectPackets() const { return _connectPackets; }
    /** Why it isn't connected, or what the server said ("print"). */
    const std::string &message() const { return _message; }
    /// How the connection ended, for a game that words it itself
    /// (kDropped: told out of band, which shows no error).
    enum class Ending { kNone, kTold, kTimedOut, kDropped };
    Ending ending() const { return _ending; }
    // What the server printed just before it said to disconnect, which the
    // client game had no snapshot to read ("Server quit\n"); or empty.
    const std::string &farewell() const { return _farewell; }

    /**
     * The game state: configstrings, the command sequence it started at
     * and the incoming message it came with (for the client game's
     * Init); a new one means a new level.
     */
    ///@{
    const std::map<int32_t, std::string> &configstrings() const { return _configstrings; }
    int32_t gamestateCommandSequence() const { return _gamestateSequence; }
    int32_t gamestateMessage() const { return _gamestateMessage; }
    ///@}
    /** The number the server's pure check seeds pak checksums with. */
    int32_t checksumFeed() const { return _checksumFeed; }
    /**
     * The game state's entity states by number, which new entities in
     * snapshots are changes from.
     */
    const std::map<int32_t, std::vector<uint8_t>> &baselines() const { return _baselines; }
    /**
     * The player's number, as Quake III's game state gives it (-1 where
     * the protocol doesn't: Elite Force's).
     */
    int32_t clientNum() const { return _clientNum; }
    /** Whether a new game state has come since the last call. */
    bool takeNewGamestate() {
        const bool got = _newGamestate;
        _newGamestate = false;
        return got;
    }
    /**
     * Whether the server said (Jedi Outcast's svc_mapchange) it's about to
     * load another level, since the last call.
     */
    bool takeMapChange() {
        const bool got = _mapChange;
        _mapChange = false;
        return got;
    }
    /** Snapshots that came since the last call, oldest first. */
    std::vector<GameHost::Snapshot> takeSnapshots() { return std::move(_newSnapshots); }
    /**
     * The commands the server sent, by sequence from 1 (those before the
     * game state's are empty).
     */
    const std::vector<std::string> &serverCommands() const { return _serverCommands; }
    /**
     * The time to show the level at, following the server's clock as
     * the original's client does (a little behind the newest snapshot).
     */
    int32_t serverTime() const { return _serverTime; }
    /** Whether a snapshot has come, so serverTime() means something. */
    bool hasSnapshot() const { return _haveSnapshot; }

private:
    void sendText(const std::string &text);
    void outOfBand(const std::string &text, uint64_t now);
    void parseMessage(wire::MessageReader &r, uint64_t now);
    void readDemo(uint64_t now);
    bool readDemoMessage(uint64_t now);
    void parseGamestate(wire::MessageReader &r);
    void parseSnapshot(wire::MessageReader &r, uint64_t now);
    void parseDownload(wire::MessageReader &r, uint64_t now);
    std::string _downloadName;
    std::string _finishedName;
    std::vector<uint8_t> _downloadData;
    std::vector<uint8_t> _finishedData;
    int32_t _downloadSize = -1;
    int32_t _downloadBlock = 0;
    bool _finished = false;
    void serverCommand(int32_t sequence, const std::string &text);
    void sendPacket(uint64_t now);
    void adjustTime(int32_t snapshotTime, uint64_t now);

    const NetProtocol &_protocol;
    std::unique_ptr<reluva::net::UdpSocket> _socket;
    reluva::net::Address _server;
    std::string _userinfo;
    uint16_t _qport;
    State _state = State::kConnecting;
    std::string _message;
    Ending _ending = Ending::kNone;
    std::string _farewell;
    uint64_t _lastSent = 0;
    uint64_t _lastReceived = 0;
    uint64_t _lastPacket = 0;
    int _connectPackets = 0;
    int32_t _challenge = 0;
    wire::Netchan _chan;
    int32_t _incoming = 0; // the sequence of the message being read
    // A demo being played, and how far.
    bool _demo = false;
    std::vector<uint8_t> _demoData;
    size_t _demoAt = 0;

    // From the server.
    std::map<int32_t, std::string> _configstrings;
    std::map<int32_t, std::vector<uint8_t>> _baselines;
    int32_t _gamestateSequence = 0;
    int32_t _gamestateMessage = 0;
    int32_t _checksumFeed = 0;
    int32_t _clientNum = -1;
    // The server's commands by sequence & 63, as the original keeps them:
    // keyed protocols key what's sent with them.
    std::array<std::string, 64> _commandRing;
    bool _newGamestate = false;
    bool _mapChange = false;
    std::vector<std::string> _serverCommands;
    std::string _bigConfigstring;       // one coming in pieces (bcs0, bcs1, bcs2)
    int32_t _serverCommandSequence = 0; // the last received
    struct Snap {
        bool valid = false;
        int32_t message = 0;
        int32_t serverTime = 0;
        std::vector<uint8_t> playerState;
        std::map<int32_t, std::vector<uint8_t>> entities;
        std::array<uint8_t, 32> areaMask{};
    };
    std::array<Snap, 32> _snaps;
    int32_t _lastSnapMessage = -1; // the newest valid snapshot's message
    std::vector<GameHost::Snapshot> _newSnapshots;

    // To the server.
    std::array<std::string, 64> _reliable;
    int32_t _reliableSequence = 0;
    int32_t _reliableAcknowledge = 0;
    std::deque<GameHost::UserCommand> _commands; // not yet sent twice
    size_t _commandsInLastPacket = 0;

    // The clock.
    bool _haveSnapshot = false;
    int64_t _timeDelta = 0;
    int32_t _serverTime = 0;
    int32_t _newestSnapshotTime = 0;
    bool _extrapolated = false;
};

} // namespace reluva::idtech3::eliteforce
