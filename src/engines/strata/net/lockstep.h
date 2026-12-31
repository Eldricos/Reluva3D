// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"
#include "engines/strata/game/world.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <vector>

namespace reluva::strata {

/** A TickInput as it's sent: 19 bytes, its floats by their bits, so every machine plays the same. */
void encodeInput(const TickInput &in, std::vector<uint8_t> &out);
/**
 * One TickInput from `at`, moving it on; false, leaving `out` as it was,
 * if there's too little before `end` or a value is out of its range.
 */
bool decodeInput(const uint8_t *&at, const uint8_t *end, TickInput &out);

/** Two machines' worlds found to differ: the tick, the other player, and each one's checksum. */
struct Desync {
    uint32_t tick = 0;
    int player = kNone;
    uint32_t ours = 0;
    uint32_t theirs = 0;
};

/**
 * One machine's part in a game played in lockstep
 * (docs/engines/strata/formats/lockstep.md): each machine plays one
 * player, sends that player's input for each tick `delay` ticks ahead of
 * playing it, and plays a tick only once it has every player's input for
 * it, so that every machine's world goes through the same ticks. Each
 * packet carries all the input the other hasn't said it has, so a lost
 * one costs nothing but its time; and the worlds' checksums, so that one
 * that comes out differently is found at the tick it did. Over any
 * net::UdpSocket: a net::LoopbackNetwork's, or the network's.
 */
class Lockstep {
public:
    /** Checksums are made of the worlds every this many ticks. */
    static constexpr uint32_t kCheckTics = 15;
    /** The most ticks of input one packet carries. */
    static constexpr uint32_t kMostInPacket = 48;
    /** How long without new input to send before sending again anyway (for a lost packet), in milliseconds. */
    static constexpr uint64_t kResendMillis = 50;

    /**
     * @param peers each player's machine, by player; this one's own, at
     *     `me`, isn't used
     * @param session the game's number, the same on every machine: its
     *     world's seed; packets of another are ignored
     * @param delay ticks between giving an input and playing it, so it can
     *     reach the others in time: at least their round trip
     */
    Lockstep(net::UdpSocket &socket, std::vector<net::Address> peers, int me, uint32_t session, int delay);

    int me() const { return _me; }
    int players() const { return int(_peers.size()); }
    int delay() const { return _delay; }

    /** Whether this machine may give its next input: no more than `delay` ticks ahead of playing. */
    bool canGive() const { return _next <= _taken + uint32_t(_delay); }
    /** This machine's player's input for the next tick it hasn't given. */
    void give(const TickInput &in);
    /** Sends what's due and takes in what's come; `millis` a clock of the caller's. */
    void pump(uint64_t millis);
    /** Whether every player's input for the next tick to play is here. */
    bool ready() const;
    /** The next tick's inputs, by player, when ready(): that tick is then played. */
    std::vector<TickInput> take();
    /** The ticks played. */
    uint32_t taken() const { return _taken; }
    /** Whether every other player has sent input of their own: all of them are playing this game. */
    bool heardFromAll() const;
    /** The first player whose input for the next tick isn't here, or kNone if it's ready. */
    int waitingFor() const;
    /**
     * This machine's world's checksum (World::checksum) after tick `tick`
     * (counted from 1), to compare with the others': every kCheckTics.
     */
    void check(uint32_t tick, uint32_t sum);
    /** The first difference found between this machine's world and another's, if one has been. */
    const std::optional<Desync> &desync() const { return _desync; }
    /** Packets taken in and ignored: not of this game, damaged, or from no player of it. */
    int ignored() const { return _ignored; }

private:
    void send(int player, uint64_t millis);
    void receive(const net::Address &from, const std::vector<uint8_t> &data);
    void compare(int player, uint32_t tick, uint32_t sum);

    net::UdpSocket &_socket;
    std::vector<net::Address> _peers;
    int _me;
    uint32_t _session;
    int _delay;
    // Each player's input by tick, kept until played, and ours until every other has it.
    std::vector<std::map<uint32_t, TickInput>> _inputs;
    std::vector<uint32_t> _received; // by player: the first tick of theirs not here
    std::vector<uint32_t> _acked;    // by player: the first tick of ours they don't have
    std::vector<uint64_t> _sentAt;   // by player: when we last sent to them
    std::vector<uint32_t> _sentUpTo; // by player: _next when we did
    uint32_t _next;                  // our next tick to give
    uint32_t _taken = 0;
    std::map<uint32_t, uint32_t> _sums;                   // ours, by tick: the latest few
    std::vector<std::map<uint32_t, uint32_t>> _theirSums; // by player, waiting for ours
    std::optional<Desync> _desync;
    int _ignored = 0;
};

/**
 * A socket whose datagrams arrive `delayMillis` after they would, by
 * `clock`: the network's lag, for trying lockstep play on one machine.
 */
class DelayedSocket : public net::UdpSocket {
public:
    DelayedSocket(net::UdpSocket &inner, uint64_t delayMillis, std::function<uint64_t()> clock)
        : _inner(inner), _delay(delayMillis), _clock(std::move(clock)) {}
    uint16_t port() const override { return _inner.port(); }
    bool send(const net::Address &to, const std::vector<uint8_t> &data) override { return _inner.send(to, data); }
    bool receive(net::Address &from, std::vector<uint8_t> &data) override;

private:
    struct Held {
        uint64_t due;
        net::Address from;
        std::vector<uint8_t> data;
    };
    net::UdpSocket &_inner;
    uint64_t _delay;
    std::function<uint64_t()> _clock;
    std::deque<Held> _held;
};

} // namespace reluva::strata
