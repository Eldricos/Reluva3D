// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/net/loopback_play.h"

#include "engines/strata/app/saves.h"

namespace reluva::strata {

namespace {

constexpr uint32_t kLoopbackIp = 0x7f000001u; // 127.0.0.1, every LoopbackNetwork socket's

// Ticks of input ahead: the lag's, a tick for the frame it waits for, and one to spare.
int delayFor(uint64_t lagMillis) {
    return int((lagMillis * kTicRate + 999) / 1000) + 2;
}

} // namespace

LoopbackPlay::LoopbackPlay(World &first, const Level &map, const Setup &setup, const std::function<uint64_t()> &clock)
    : _network(net::LoopbackNetwork::create()), _delay(delayFor(setup.lagMillis)) {
    const int n = first.players();
    _peers.resize(size_t(n));
    std::vector<net::Address> addresses;
    for (int p = 0; p < n; ++p) {
        Peer &peer = _peers[size_t(p)];
        peer.socket = _network->open(0);
        addresses.push_back({kLoopbackIp, peer.socket->port()});
        if (p == 0) {
            peer.world = &first;
            continue;
        }
        peer.level = std::make_unique<Level>(map);
        peer.owned = std::make_unique<World>(*peer.level, *setup.catalog, *setup.textures, setup.skill, setup.rules,
                                             setup.inventories, setup.seed);
        peer.world = peer.owned.get();
        // What the game sets of the first beyond its making, the same for all.
        peer.world->autoaim = first.autoaim;
        peer.world->steadyLights = first.steadyLights;
        peer.world->deafMonsters = first.deafMonsters;
        // Bytes the first was made from fit the same map: nothing to fail.
        if (!setup.start.empty())
            (void)worldFromBytes(setup.start, *peer.world);
    }
    for (int p = 0; p < n; ++p) {
        Peer &peer = _peers[size_t(p)];
        net::UdpSocket *socket = peer.socket.get();
        if (setup.lagMillis > 0) {
            peer.delayed = std::make_unique<DelayedSocket>(*socket, setup.lagMillis, clock);
            socket = peer.delayed.get();
        }
        peer.lockstep = std::make_unique<Lockstep>(*socket, addresses, p, setup.seed, _delay);
    }
}

void LoopbackPlay::give(int player, const TickInput &in) {
    Lockstep &l = *_peers[size_t(player)].lockstep;
    if (l.canGive())
        l.give(in);
}

bool LoopbackPlay::play(size_t p) {
    Peer &peer = _peers[p];
    if (!peer.lockstep->ready())
        return false;
    peer.world->tick(peer.lockstep->take());
    // Only the first world's are heard: the others' would pile up.
    if (p > 0)
        peer.world->takeSounds();
    const uint32_t t = peer.world->time();
    if (t % Lockstep::kCheckTics == 0)
        peer.lockstep->check(t, peer.world->checksum());
    return true;
}

bool LoopbackPlay::step(uint64_t millis) {
    for (Peer &peer : _peers)
        peer.lockstep->pump(millis);
    // The others play what's come, as each machine would at its own pace; the first, the one shown, keeps time.
    for (size_t p = 1; p < _peers.size(); ++p)
        while (play(p)) {}
    const bool played = play(0);
    for (Peer &peer : _peers)
        peer.lockstep->pump(millis);
    return played;
}

std::optional<Desync> LoopbackPlay::desync() const {
    for (const Peer &peer : _peers)
        if (peer.lockstep->desync())
            return peer.lockstep->desync();
    return std::nullopt;
}

} // namespace reluva::strata
