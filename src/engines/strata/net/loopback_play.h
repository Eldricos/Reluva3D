// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"
#include "engines/strata/net/lockstep.h"

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace reluva::strata {

/**
 * A game of several players played in lockstep on one machine, as it
 * would be on one machine each: each player's world played on its own,
 * from its own copy of the map, by its own Lockstep, kept in step with
 * the others only by what they send over a net::LoopbackNetwork, with
 * the network's lag if asked. The first player's world is the caller's:
 * the one shown.
 */
class LoopbackPlay {
public:
    /** What makes each world, as the first was made. */
    struct Setup {
        const ThingCatalog *catalog = nullptr;
        const TextureSet *textures = nullptr;
        int skill = kStandard;
        GameRules rules;
        std::vector<Inventory> inventories;
        uint32_t seed = 1;      // the first world's, and the game's number (Lockstep's session)
        uint64_t lagMillis = 0; // each packet's, one way
        // The first world as play begins (worldBytes), for the others to begin from: what was carried, or a floor
        // come back to. Empty if it's as it was made.
        std::vector<uint8_t> start;
    };

    /**
     * @param first the first player's world, made from `map` as it was
     *     loaded (the others are made the same, from copies of `map`), with
     *     `setup`'s seed
     * @param clock the milliseconds lag is counted in
     */
    LoopbackPlay(World &first, const Level &map, const Setup &setup, const std::function<uint64_t()> &clock);

    int players() const { return int(_peers.size()); }
    /** The ticks of input given ahead of playing them: enough for the lag. */
    int delay() const { return _delay; }
    /** Player `player`'s world, as their machine has it. */
    World &world(int player) { return *_peers[size_t(player)].world; }
    /** Player `player`'s input for the next tick, if their machine can take one now. */
    void give(int player, const TickInput &in);
    /**
     * Sends and takes in what's due, and plays every world as far as it
     * can: the others as far as their input has come, the first one tick
     * at most. Whether the first played one.
     */
    bool step(uint64_t millis);
    /** The player whose input the first world is waiting for, or kNone. */
    int waitingFor() const { return _peers[0].lockstep->waitingFor(); }
    /** The first difference any machine found between its world and another's. */
    std::optional<Desync> desync() const;
    /** The Lockstep of player `player`'s machine (for tests). */
    const Lockstep &lockstep(int player) const { return *_peers[size_t(player)].lockstep; }

private:
    struct Peer {
        std::unique_ptr<Level> level; // the others'; the first world's is the caller's
        std::unique_ptr<World> owned;
        World *world = nullptr;
        std::unique_ptr<net::UdpSocket> socket;
        std::unique_ptr<DelayedSocket> delayed;
        std::unique_ptr<Lockstep> lockstep;
    };
    // Plays a tick of peer `p`'s world, if its inputs are here; whether it did.
    bool play(size_t p);

    std::shared_ptr<net::LoopbackNetwork> _network;
    std::vector<Peer> _peers;
    int _delay = 1;
};

} // namespace reluva::strata
