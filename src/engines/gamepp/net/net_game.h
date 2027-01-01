// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/net/link.h"
#include "engines/gamepp/snapshot.h"

#include "common/net.h"

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::gamepp {

/**
 * A game between up to 16 copies of Reluva, or one alone: who is in it,
 * what they've agreed on, and the frames they all play the same
 * (docs/engines/gamepp/systems/multiplayer.md). One copy is the host: it
 * puts everyone's orders in frames, which each copy plays in turn. If it
 * goes while they play, another takes over.
 *
 * Nothing happens but in update(), and what has is in takeEvents().
 */
class NetGame {
public:
    /** Where a game is hosted: the first of these that's free. Our own; DirectPlay's were others. */
    static constexpr uint16_t kFirstPort = 23410;
    static constexpr uint16_t kPorts = 4;
    static constexpr size_t kMostSlots = 16;
    static constexpr uint32_t kNobody = 0;
    static constexpr uint32_t kNoSlot = UINT32_MAX;
    /** How many frames the host goes on before the slowest copy, and a copy before the host's. */
    static constexpr uint32_t kMostAhead = 8;

    struct Player {
        uint32_t number = kNobody; ///< From 1, the one who made the game; never another's.
        uint32_t slot = 0;
        std::string name;
        uint32_t ip = 0; ///< As the host sees it; 0 for the host's own.
        uint16_t port = 0;
        void keep(Snapshot &s) { s(number, slot, name, ip, port); }
    };
    /** What everyone has been told of the game. */
    struct Agreed {
        std::string name;
        uint32_t host = kNobody;
        std::vector<Player> players; ///< In the order they came.
        std::array<bool, kMostSlots> open{};
        std::map<std::string, uint32_t> numbers;
        std::map<std::string, std::string> texts;
        void keep(Snapshot &s) { s(name, host, players, open, numbers, texts); }
    };

    struct Event {
        enum class Kind : uint8_t {
            kFound,     ///< A game to join: its number and name.
            kGone,      ///< One that was.
            kJoined,    ///< A player.
            kLeft,      ///< One who quit,
            kEjected,   ///< was put out,
            kVanished,  ///< or hasn't been heard from.
            kAskNumber, ///< A player asks the host for a change.
            kAskText,
            kChanged, ///< What's agreed on.
            kChat,
            kStarted,
            kEnded,
        };
        Kind kind{};
        uint32_t who = 0;
        std::string text; ///< A name, a key or what was said.
        uint32_t number = 0;
        std::string asked; ///< kAskText's.
    };

    struct Order {
        uint32_t player = kNobody;
        uint32_t number = 0; ///< Of this player's, from 1.
        Bytes what;
        void keep(Snapshot &s) { s(player, number, what); }
    };
    /** One frame of the game: what every copy does before it. */
    struct Frame {
        uint32_t number = 0; ///< From 1, the one that starts it.
        uint32_t seed = 0;   ///< For its random numbers, with the first.
        std::vector<Order> orders;
        std::vector<std::pair<uint32_t, Event::Kind>> gone;
        std::optional<Agreed> agreed; ///< If it changes.
        void keep(Snapshot &s) { s(number, seed, orders, gone, agreed); }
    };

    /** @param socket What it's played over; none for a game alone. @param data A number for the game's files: who has others can't keep in step. */
    explicit NetGame(std::unique_ptr<net::UdpSocket> socket = nullptr, uint32_t data = 0);

    void host(const std::string &player, const std::string &game, size_t slots);
    /** Looks for games at these addresses, until one's joined. */
    void search(const std::string &player, std::vector<net::Address> at);
    void join(uint32_t game);
    /** Leaves, or stops looking. update() still has to be called, for the others to hear of it. */
    void leave();

    /** Lets time go by, sends what's due and takes in what has come. @param nowMs Only ever goes on. */
    void update(uint64_t nowMs);
    std::vector<Event> takeEvents();
    /** Tells everyone of the host's changes now, rather than at the next update(). */
    void tellChanges();

    bool isIn() const { return _me != kNobody && !_agreed.players.empty(); }
    bool isSearching() const { return _searching; }
    bool isStarted() const { return _started; }
    bool isHost() const { return isIn() && _agreed.host == _me; }
    uint32_t me() const { return _me; }
    const Agreed &agreed() const { return _agreed; }
    const Player *player(uint32_t number) const;
    const Player *playerIn(uint32_t slot) const;
    /** Whether a player's files aren't the same as the others'. */
    bool isSkewed() const { return _skewed; }

    /** Asks the host for a change, which its scripts then agree to or not. */
    ///@{
    void askNumber(const std::string &key, uint32_t value);
    void askText(const std::string &key, const std::string &value);
    ///@}
    /** The host's alone; nothing for another. In a game being played they come with the next frame. */
    ///@{
    void setNumber(const std::string &key, uint32_t value);
    void setText(const std::string &key, const std::string &value);
    void setOpen(uint32_t slot, bool open);
    void eject(uint32_t player);
    void start(uint32_t seed);
    ///@}
    void chat(uint32_t to, const std::string &text);

    /** For every copy to do before the same frame. */
    void order(const Bytes &what);
    /** The next frame, if it can be played now: another copy may have to catch up first. */
    std::optional<Frame> nextFrame();
    /** The last that nextFrame() gave. */
    uint32_t frame() const { return _played; }
    /** How many frames have come and wait to be played. */
    size_t behind() const { return _frames.size(); }
    /** Whether the last nextFrame() had to wait. */
    bool isWaiting() const { return _waiting; }

    /** What this copy's game comes to at a frame, for the host to compare. */
    void check(uint32_t sum);
    /** In how many frames the copies differed, and how many of them did in the last that was compared. */
    ///@{
    uint32_t framesApart() const { return _framesApart; }
    uint32_t apartLast() const { return _apartLast; }
    ///@}

    /** Since a player was last heard from. */
    uint64_t quietMs(uint32_t player) const;
    /** About how many frames an order takes to be done. */
    uint32_t delay() const;

    /** A game alone, to be played on later. */
    void keep(Snapshot &s) {
        s(_id, _me, _nextNumber, _agreed, _dirty, _started, _newest, _played, _frames, _next, _unanswered, _orders,
          _ordered);
    }

private:
    struct Message;
    struct Peer {
        uint32_t number = kNobody;
        net::Address at;
        uint32_t token = 0;
        Link link;
        uint32_t played = 0;
        bool leaving = false; ///< Only to be told what it hasn't been.
        uint64_t sinceMs = 0; ///< When it began to leave.
    };
    struct Found {
        uint32_t id = 0;
        net::Address at;
        std::string name;
        uint64_t heardMs = 0;
    };
    /** Joining a game, or, when the host has gone, the one who takes over. */
    struct Knock {
        uint32_t game = 0;
        net::Address at;
        uint32_t token = 0;
        uint64_t sinceMs = 0;
        uint64_t sentMs = 0;
    };
    /** While a host who has gone is being replaced. */
    struct TakingOver {
        std::vector<uint32_t> missing; ///< Who the new host, this one, hasn't heard from yet.
        uint64_t sinceMs = 0;
        uint32_t newest = 0; ///< The last frame that anyone has.
    };
    struct Check {
        std::optional<uint32_t> mine;
        std::map<uint32_t, uint32_t> theirs;
    };

    void receive();
    void datagram(const net::Address &from, const Bytes &data);
    void knocked(const net::Address &from, uint32_t token, uint32_t played, const std::string &name, uint32_t number,
                 uint32_t data);
    void handle(Peer &from, const Message &m);
    void look();
    void forgetQuiet();
    void knock();
    void tell(const Message &m);
    void tell(Peer &to, const Message &m);
    void add(Event::Kind kind, uint32_t who = 0, const std::string &text = {}, uint32_t number = 0);
    /** What the host is changing: now, or with the next frame. */
    Agreed &changing();
    /** Makes it what's agreed on, and says what that changes. */
    void agree(const Agreed &now);
    void lose(uint32_t player, Event::Kind how);
    void loseHost(Event::Kind how);
    void finishTakingOver();
    void makeFrame();
    void keepFrame(const Frame &f);
    void play(const Frame &f);
    void compare(uint32_t frame);
    void end();
    Peer *peer(uint32_t number);
    const Peer *peer(uint32_t number) const;
    void send(const net::Address &to, const Bytes &data);

    std::unique_ptr<net::UdpSocket> _socket;
    uint32_t _data;
    uint64_t _nowMs = 0;
    std::vector<Event> _events;

    std::string _name;
    bool _searching = false;
    std::vector<net::Address> _searchAt;
    uint64_t _lookedMs = 0;
    std::vector<Found> _found;
    std::optional<Knock> _knock;

    uint32_t _id = 0; ///< The game's.
    uint32_t _me = kNobody;
    Agreed _agreed;
    bool _dirty = false; ///< What's agreed on has still to be told.
    bool _skewed = false;
    std::vector<std::unique_ptr<Peer>> _peers;
    uint32_t _nextNumber = 1;

    bool _started = false;
    bool _waiting = false;
    uint32_t _newest = 0; ///< Of the frames made, that have come here.
    uint32_t _played = 0;
    std::deque<Frame> _frames;             ///< To be played.
    std::deque<Frame> _kept;               ///< The last ones, for a copy that hasn't had them when the host goes.
    Frame _next;                           ///< The host's, being put together.
    std::deque<Order> _unanswered;         ///< This player's that haven't come back in a frame.
    uint32_t _orders = 0;                  ///< How many this player has given.
    std::map<uint32_t, uint32_t> _ordered; ///< The last of each player's that's in a frame.
    std::optional<std::pair<uint32_t, Event::Kind>> _lostHost;
    std::optional<TakingOver> _takingOver;

    std::map<uint32_t, Check> _checks; ///< By frame.
    uint32_t _framesApart = 0;
    uint32_t _apartLast = 0;
};

} // namespace reluva::gamepp
