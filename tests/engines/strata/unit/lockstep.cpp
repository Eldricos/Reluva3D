// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's lockstep play: inputs sent as they are, machines that play
// each tick only with every player's input for it, lost and late packets,
// packets of no player of the game, and the demo's maps played by two to
// four worlds at once that must stay the same, or be found not to.

#include "common/net.h"
#include "common/random.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/net/lockstep.h"
#include "engines/strata/net/loopback_play.h"
#include "engines/strata/starter/demo.h"

#include "tests/support/test.h"

#include <cmath>
#include <limits>
#include <memory>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

constexpr uint32_t kLoopbackIp = 0x7f000001u;

// A player's input made up from `rng`: walking, turning, firing and using, and now and then a weapon.
TickInput madeUp(Rng &rng) {
    TickInput in;
    in.forward = float(random::between(rng, -100, 100)) / 100.0f;
    in.strafe = float(random::between(rng, -100, 100)) / 100.0f;
    in.turn = float(random::between(rng, -50, 50)) / 1000.0f;
    in.look = float(random::between(rng, -10, 10)) / 1000.0f;
    in.run = random::below(rng, 2) == 0;
    in.fire = random::below(rng, 4) == 0;
    in.use = random::below(rng, 8) == 0;
    in.jump = random::below(rng, 30) == 0;
    if (random::below(rng, 60) == 0)
        in.weapon = int(random::below(rng, kWeapons));
    return in;
}

bool same(const TickInput &a, const TickInput &b) {
    std::vector<uint8_t> x;
    std::vector<uint8_t> y;
    encodeInput(a, x);
    encodeInput(b, y);
    return x == y;
}

// An input sent comes back as it was, to the bit; one out of its ranges is refused.
void testInputBytes(const std::filesystem::path &) {
    TickInput in;
    in.forward = 0.1f;
    in.strafe = -1;
    in.turn = 1e-7f;
    in.look = -0.013f;
    in.run = true;
    in.use = true;
    in.centre = true;
    in.weapon = kLauncher;
    in.cycle = -1;
    in.useItem = true;
    in.itemCycle = -1;
    in.crouch = true;
    std::vector<uint8_t> bytes;
    encodeInput(in, bytes);
    CHECK(bytes.size() == 20);
    const uint8_t *at = bytes.data();
    TickInput back;
    CHECK(decodeInput(at, bytes.data() + bytes.size(), back));
    CHECK(at == bytes.data() + bytes.size());
    CHECK(back.forward == 0.1f && back.turn == 1e-7f && back.look == -0.013f && back.run && !back.fire && back.use &&
          back.centre && back.weapon == kLauncher && back.cycle == -1 && back.useItem && back.itemCycle == -1 &&
          back.crouch);

    const auto refused = [](const TickInput &bad, size_t keep = 20) {
        std::vector<uint8_t> b;
        encodeInput(bad, b);
        b.resize(keep);
        const uint8_t *p = b.data();
        TickInput out;
        out.forward = 0.5f;
        return !decodeInput(p, b.data() + b.size(), out) && out.forward == 0.5f && p == b.data();
    };
    TickInput nan;
    nan.turn = std::numeric_limits<float>::quiet_NaN();
    TickInput fast;
    fast.forward = 2;
    TickInput weapon;
    weapon.weapon = kWeapons;
    CHECK(refused(nan) && refused(fast) && refused(weapon) && refused(TickInput(), 19));
    std::vector<uint8_t> flags;
    encodeInput(TickInput(), flags);
    // The pack's next item and the one before, both at once.
    flags[16] = 0xc0;
    const uint8_t *p = flags.data();
    TickInput out;
    CHECK(!decodeInput(p, flags.data() + flags.size(), out));
    // A button of the second byte that isn't one.
    flags[16] = 0;
    flags[19] = 2;
    p = flags.data();
    CHECK(!decodeInput(p, flags.data() + flags.size(), out));
}

// Two machines, each playing a tick only with both inputs for it: both play the same inputs, lost packets or not.
void testTwoMachines(const std::filesystem::path &) {
    for (const bool lossy : {false, true}) {
        auto network = net::LoopbackNetwork::create();
        if (lossy)
            network->setDropFilter([](const net::Address &, const net::Address &, size_t i) { return i % 3 == 0; });
        auto a = network->open(0);
        auto b = network->open(0);
        const std::vector<net::Address> peers{{kLoopbackIp, a->port()}, {kLoopbackIp, b->port()}};
        Lockstep la(*a, peers, 0, 99, 3);
        Lockstep lb(*b, peers, 1, 99, 3);
        Rng ra;
        Rng rb;
        rb.state = 7;
        std::vector<std::vector<TickInput>> playedA;
        std::vector<std::vector<TickInput>> playedB;
        std::vector<TickInput> givenA;
        std::vector<TickInput> givenB;
        uint64_t millis = 0;
        for (int frame = 0; frame < 2000 && (playedA.size() < 300 || playedB.size() < 300); ++frame) {
            millis += 16;
            if (la.canGive())
                givenA.push_back(madeUp(ra)), la.give(givenA.back());
            if (lb.canGive())
                givenB.push_back(madeUp(rb)), lb.give(givenB.back());
            la.pump(millis);
            lb.pump(millis);
            if (la.ready() && playedA.size() < 300)
                playedA.push_back(la.take());
            if (lb.ready() && playedB.size() < 300)
                playedB.push_back(lb.take());
        }
        CHECK(playedA.size() == 300 && playedB.size() == 300);
        bool alike = true;
        for (size_t t = 0; t < playedA.size() && t < playedB.size(); ++t)
            for (size_t p = 0; p < 2; ++p)
                alike = alike && same(playedA[t][p], playedB[t][p]);
        CHECK(alike);
        // Each tick's input is the one its machine gave, after the first ticks of nothing.
        CHECK(same(playedA[3][0], givenA[0]) && same(playedB[3][0], givenA[0]) && same(playedA[10][1], givenB[7]));
        CHECK(same(playedA[0][1], TickInput()));
        CHECK(la.ignored() == 0 && lb.ignored() == 0);
    }
}

// A machine that hears nothing from another waits for it, no further than its delay ahead.
void testWaiting(const std::filesystem::path &) {
    auto network = net::LoopbackNetwork::create();
    auto a = network->open(0);
    auto b = network->open(0);
    const std::vector<net::Address> peers{{kLoopbackIp, a->port()}, {kLoopbackIp, b->port()}};
    Lockstep la(*a, peers, 0, 5, 4);
    for (int i = 0; i < 20; ++i) {
        la.give(TickInput());
        la.pump(uint64_t(i) * 16);
        if (la.ready())
            la.take();
    }
    CHECK(la.taken() == 4 && la.waitingFor() == 1 && !la.ready());
    CHECK(!la.canGive());
}

// Packets of another game, damaged, or from no player of this one change nothing.
void testForeignPackets(const std::filesystem::path &) {
    auto network = net::LoopbackNetwork::create();
    auto a = network->open(0);
    auto b = network->open(0);
    auto stranger = network->open(0);
    const std::vector<net::Address> peers{{kLoopbackIp, a->port()}, {kLoopbackIp, b->port()}};
    Lockstep la(*a, peers, 0, 5, 2);
    // A real packet of b's, caught by a socket of our own to copy: b sends to where peers says a is.
    const std::vector<net::Address> toStranger{{kLoopbackIp, stranger->port()}, {kLoopbackIp, b->port()}};
    Lockstep lb(*b, toStranger, 1, 5, 2);
    TickInput fire;
    fire.fire = true;
    lb.give(fire);
    lb.pump(0);
    net::Address from;
    std::vector<uint8_t> real;
    CHECK(stranger->receive(from, real));
    CHECK(real.size() == 19 + 20 + 1);

    const auto fromB = [&](const std::vector<uint8_t> &d) { b->send(peers[0], d); };
    std::vector<uint8_t> other = real;
    other[4] ^= 1; // another game's
    fromB(other);
    std::vector<uint8_t> cut(real.begin(), real.end() - 3);
    fromB(cut);
    std::vector<uint8_t> bad = real;
    bad[19 + 16] = 0xff; // input flags no machine sends
    fromB(bad);
    fromB({1, 2, 3});
    stranger->send(peers[0], real); // b's packet, from elsewhere
    la.give(TickInput());
    la.pump(1);
    CHECK(la.ignored() == 5);
    la.take();
    la.take();
    CHECK(!la.ready() && la.waitingFor() == 1);
    // The real one, from b, is taken.
    fromB(real);
    la.pump(2);
    CHECK(la.ready());
    CHECK(la.take()[1].fire);
}

// One of the demo's maps, played in lockstep by `players`, each in their own world.
struct Game {
    Palette palette;
    TextureSet textures{palette};
    ThingCatalog things;
    Level map;
    Level level;
    std::unique_ptr<World> first;
    std::unique_ptr<LoopbackPlay> play;
    uint64_t millis = 0;

    Game(const char *name, int players, PlayMode mode, uint64_t lag) {
        for (auto &[n, l] : Demo::build(textures).maps)
            if (n == name)
                map = std::move(l);
        level = map;
        LoopbackPlay::Setup s;
        s.catalog = &things;
        s.textures = &textures;
        s.rules = {mode, players};
        s.seed = 4321;
        s.lagMillis = lag;
        first = std::make_unique<World>(level, things, textures, s.skill, s.rules, s.inventories, s.seed);
        play = std::make_unique<LoopbackPlay>(*first, map, s, [this] { return millis; });
    }

    // Frames of 16 ms, each with a tick of every player's made-up input.
    void frames(int n, Rng &rng) {
        for (int i = 0; i < n; ++i) {
            millis += 16;
            for (int p = 0; p < play->players(); ++p)
                play->give(p, madeUp(rng));
            play->step(millis);
        }
    }

    // Every world as far as the first, then whether they're all the same.
    bool alike() {
        for (int i = 0; i < 200; ++i) {
            millis += 16;
            play->step(millis);
        }
        for (int p = 1; p < play->players(); ++p)
            if (play->world(p).time() != first->time() || play->world(p).checksum() != first->checksum())
                return false;
        return true;
    }
};

// Two to four players, co-op and deathmatch: every world stays the same, and none finds otherwise.
void testWorldsInStep(const std::filesystem::path &) {
    for (int players = 2; players <= kMaxPlayers; ++players)
        for (const PlayMode mode : {PlayMode::kCoop, PlayMode::kDeathmatch}) {
            Game g("map01", players, mode, 0);
            Rng rng;
            rng.state = uint32_t(players * 31 + int(mode));
            g.frames(20 * 60, rng);
            CHECK(!g.play->desync());
            CHECK(g.first->time() > 20 * 60 - 10);
            CHECK(g.alike());
        }
}

// With the network's lag, play waits for input the lag holds back, keeps the delay it needs, and stays in step.
void testLag(const std::filesystem::path &) {
    Game g("map01", 2, PlayMode::kCoop, 100);
    CHECK(g.play->delay() == 8);
    Rng rng;
    g.frames(10 * 60, rng);
    CHECK(!g.play->desync());
    // At 16 ms a frame against the tick's 16.7, it plays nearly every frame.
    CHECK(g.first->time() > 10 * 60 - 40);
    CHECK(g.alike());
}

// A world changed on one machine alone is found out at the next check, with the tick and the player.
void testDesyncFound(const std::filesystem::path &) {
    Game g("map01", 3, PlayMode::kCoop, 0);
    Rng rng;
    g.frames(100, rng);
    CHECK(!g.play->desync());
    World &second = g.play->world(1);
    second.placePlayer(second.player(1).pos + Vec2{0.5f, 0}, second.player(1).angle, 1);
    const uint32_t changedAt = second.time();
    g.frames(3 * Lockstep::kCheckTics, rng);
    const auto d = g.play->desync();
    CHECK(d.has_value());
    if (d) {
        CHECK(d->tick > changedAt && d->tick <= changedAt + Lockstep::kCheckTics + g.play->delay());
        CHECK(d->tick % Lockstep::kCheckTics == 0 && d->ours != d->theirs);
    }
}

// What only shows isn't counted: a message one machine alone shows.
void testShownOnlyNotCounted(const std::filesystem::path &) {
    Game g("map01", 2, PlayMode::kCoop, 0);
    Rng rng;
    g.frames(50, rng);
    g.first->message("Only here.");
    g.first->steadyLights = !g.first->steadyLights;
    g.frames(10 * 60, rng);
    CHECK(!g.play->desync());
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.lockstep",
           {
               {"input bytes", [](const std::filesystem::path &tmp) { testInputBytes(tmp); }},
               {"two machines", [](const std::filesystem::path &tmp) { testTwoMachines(tmp); }},
               {"waiting", [](const std::filesystem::path &tmp) { testWaiting(tmp); }},
               {"foreign packets", [](const std::filesystem::path &tmp) { testForeignPackets(tmp); }},
               {"worlds in step", [](const std::filesystem::path &tmp) { testWorldsInStep(tmp); }},
               {"lag", [](const std::filesystem::path &tmp) { testLag(tmp); }},
               {"desync found", [](const std::filesystem::path &tmp) { testDesyncFound(tmp); }},
               {"shown only not counted", [](const std::filesystem::path &tmp) { testShownOnlyNotCounted(tmp); }},
           });
