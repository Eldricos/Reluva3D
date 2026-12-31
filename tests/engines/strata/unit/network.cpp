// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's network games: a host found by asking the network, players
// joining and leaving its lobby, those refused, the game started on
// every machine and played in lockstep through the host, with packets
// lost and without, one map after another, a player leaving or going
// quiet, and a game joined through a meeting server.

#include "common/meeting.h"
#include "common/net.h"
#include "common/random.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/net/session.h"
#include "engines/strata/starter/demo.h"

#include "tests/support/test.h"

#include <memory>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

constexpr uint32_t kLoopbackIp = 0x7f000001u;
constexpr uint32_t kCheck = 0x5eed;
const net::Address kHostAt{kLoopbackIp, kNetPort};

TickInput madeUp(Rng &rng) {
    TickInput in;
    in.forward = float(random::between(rng, -100, 100)) / 100.0f;
    in.strafe = float(random::between(rng, -100, 100)) / 100.0f;
    in.turn = float(random::between(rng, -50, 50)) / 1000.0f;
    in.run = random::below(rng, 2) == 0;
    in.fire = random::below(rng, 4) == 0;
    in.use = random::below(rng, 8) == 0;
    return in;
}

// The demo's maps, and what's needed to make worlds of them.
struct Content {
    Palette palette;
    TextureSet textures{palette};
    ThingCatalog things;
    std::vector<std::pair<std::string, Level>> maps = Demo::build(textures).maps;
    const Level &map(const std::string &name) const {
        for (const auto &[n, l] : maps)
            if (n == name)
                return l;
        return maps[0].second;
    }
};

// One player's machine: its session, and its world once the game has started.
struct Machine {
    std::unique_ptr<NetSession> session;
    std::unique_ptr<Level> level;
    std::unique_ptr<World> world;
    Rng rng;

    // A world of `map` for the session's game, as the game makes one.
    void begin(const Content &c, const std::string &map) {
        const NetStart &s = session->started();
        const uint32_t seed = session->newWorld();
        level = std::make_unique<Level>(c.map(map));
        world = std::make_unique<World>(*level, c.things, c.textures, s.skill, s.rules, std::vector<Inventory>(), seed);
        world->autoaim = s.autoaim;
    }

    // A frame: the session's news, then this player's input and what can be played of it.
    void frame(const Content &c, uint64_t ms) {
        session->update(ms);
        if (session->state() == NetSession::State::kPlaying && !world)
            begin(c, session->started().map);
        Lockstep *l = session->lockstep();
        if (!world || !l || session->state() != NetSession::State::kPlaying)
            return;
        if (l->canGive())
            l->give(madeUp(rng));
        l->pump(ms);
        while (l->ready()) {
            world->tick(l->take());
            if (world->time() % Lockstep::kCheckTics == 0)
                l->check(world->time(), world->checksum());
        }
    }
};

// A host and joiners on one loopback network, run 16 ms a frame.
struct Net {
    std::shared_ptr<net::LoopbackNetwork> network = net::LoopbackNetwork::create();
    Content content;
    std::vector<Machine> machines;
    uint64_t ms = 1000;

    explicit Net(int joiners, uint32_t check = kCheck) {
        machines.resize(size_t(1 + joiners));
        machines[0].session = NetSession::host(network->open(kNetPort), "Host", "Outpost", kCheck);
        for (int j = 1; j <= joiners; ++j) {
            machines[size_t(j)].session =
                NetSession::join(network->open(0), kHostAt, "Joiner " + std::to_string(j), "Outpost", check);
            machines[size_t(j)].rng.state = uint32_t(j * 977);
        }
    }
    NetSession &host() { return *machines[0].session; }
    void run(int frames) {
        for (int i = 0; i < frames; ++i) {
            ms += 16;
            for (Machine &m : machines)
                m.frame(content, ms);
        }
    }
    // Every world as far as the slowest, then whether all are the same.
    bool alike() {
        uint32_t least = ~0u;
        for (Machine &m : machines)
            least = std::min(least, m.world ? m.world->time() : 0u);
        for (Machine &m : machines)
            if (!m.world || m.world->time() < least)
                return false;
        // Each world's checksum at that tick, from its Lockstep's checks: compared there, a desync would show.
        for (Machine &m : machines)
            if (m.session->lockstep()->desync())
                return false;
        return least > 0;
    }
};

// A host's answer read back; one of another project or other files can't be joined; damaged bytes aren't one.
void testInfo(const std::filesystem::path &) {
    NetFound f;
    CHECK(parseNetInfo(netInfo("Ann", "Outpost", 7, 3, true), "Outpost", 7, f));
    CHECK(f.name == "Ann" && f.project == "Outpost" && f.players == 3 && f.playing && f.sameProject);
    CHECK(parseNetInfo(netInfo("Ann", "Outpost", 7, 3, false), "Outpost", 8, f) && !f.sameProject);
    CHECK(parseNetInfo(netInfo("Ann", "Other", 7, 3, false), "Outpost", 7, f) && !f.sameProject);
    std::vector<uint8_t> cut = netInfo("Ann", "Outpost", 7, 3, false);
    cut.pop_back();
    CHECK(!parseNetInfo(cut, "Outpost", 7, f));
    CHECK(!parseNetInfo(netInfo("Ann", "Outpost", 7, 9, false), "Outpost", 7, f));
}

// Asked by broadcast, the host answers; quiet four seconds, it's forgotten.
void testBrowse(const std::filesystem::path &) {
    Net n(0);
    NetBrowser b(n.network->open(0), "Outpost", kCheck);
    for (int i = 0; i < 20; ++i) {
        n.ms += 100;
        b.update(n.ms);
        n.host().update(n.ms);
    }
    CHECK(b.found().size() == 1);
    if (!b.found().empty())
        CHECK(b.found()[0].address == kHostAt && b.found()[0].name == "Host" && b.found()[0].players == 1 &&
              b.found()[0].sameProject && !b.found()[0].playing);
    n.machines.clear();
    for (int i = 0; i < 50; ++i) {
        n.ms += 100;
        b.update(n.ms);
    }
    CHECK(b.found().empty());
}

// Players join the lobby and see each other and the host's choices; the game starts on all and stays in step.
void testPlayTogether(const std::filesystem::path &) {
    for (const bool lossy : {false, true}) {
        Net n(2);
        if (lossy)
            n.network->setDropFilter([](const net::Address &, const net::Address &, size_t i) { return i % 4 == 1; });
        NetStart s;
        s.rules = {PlayMode::kDeathmatch, 2, false, 10, 0};
        s.map = "map01";
        s.skill = 1;
        n.host().setSettings(s);
        n.run(120);
        for (const Machine &m : n.machines) {
            CHECK(m.session->state() == NetSession::State::kLobby);
            CHECK(m.session->names() == std::vector<std::string>({"Host", "Joiner 1", "Joiner 2"}));
        }
        CHECK(n.machines[1].session->me() == 1 && n.machines[2].session->me() == 2);
        CHECK(n.machines[2].session->settings().rules.mode == PlayMode::kDeathmatch &&
              n.machines[2].session->settings().map == "map01" && n.machines[2].session->settings().rules.players == 3);
        CHECK(n.host().start(4242));
        n.run(60 * 20);
        for (const Machine &m : n.machines) {
            CHECK(m.session->state() == NetSession::State::kPlaying);
            CHECK(m.world && m.world->players() == 3 && m.world->rules().fragLimit == 10 && m.world->skill() == 1);
        }
        CHECK(n.alike());
        // A quarter of the packets lost, play waits now and then for them to come again.
        CHECK(n.machines[0].world->time() > (lossy ? 60 * 20 * 3 / 4 : 60 * 20 - 120));
        for (const Machine &m : n.machines)
            CHECK(m.session->ignored() == 0);
    }
}

// The next map: every machine makes its next world, plays on it, and its last is let go.
void testNextWorld(const std::filesystem::path &) {
    Net n(1);
    NetStart s;
    s.map = "map01";
    n.host().setSettings(s);
    n.run(30);
    CHECK(n.host().start(99));
    n.run(300);
    const uint32_t firstSeed = n.machines[0].world->checksum();
    for (Machine &m : n.machines)
        m.begin(n.content, "map02");
    n.run(600);
    CHECK(n.alike());
    CHECK(n.machines[0].world->level().info.title == n.machines[1].world->level().info.title);
    CHECK(n.machines[0].world->checksum() != firstSeed);
}

// Refused: a machine with other files, and one too many; and once the game's started, anyone.
void testRefused(const std::filesystem::path &) {
    Net other(1, kCheck + 1);
    other.run(60);
    CHECK(other.machines[1].session->state() == NetSession::State::kEnded);
    CHECK(other.machines[1].session->reason() == "The host plays another game, or other files of it.");
    CHECK(other.host().names().size() == 1);

    Net full(4);
    full.run(60);
    CHECK(full.host().names().size() == 4 && full.machines[4].session->state() == NetSession::State::kEnded &&
          full.machines[4].session->reason() == "The game is full.");

    Net late(1);
    late.run(30);
    NetStart s;
    s.map = "map01";
    late.host().setSettings(s);
    CHECK(late.host().start(5));
    late.machines.push_back({});
    late.machines.back().session = NetSession::join(late.network->open(0), kHostAt, "Late", "Outpost", kCheck);
    late.run(60);
    CHECK(late.machines.back().session->reason() == "The game has started.");
    // With no one to play, there's no game to start.
    Net alone(0);
    CHECK(!alone.host().start(1));
}

// Leaving: from the lobby, the others go on without them; from play, the game ends for all, saying who left.
void testLeaving(const std::filesystem::path &) {
    Net n(2);
    n.run(30);
    n.machines[1].session->leave();
    n.run(30);
    CHECK(n.host().names() == std::vector<std::string>({"Host", "Joiner 2"}));
    CHECK(n.machines[2].session->me() == 1 && n.machines[2].session->names().size() == 2);

    Net p(2);
    NetStart s;
    s.map = "map01";
    p.host().setSettings(s);
    p.run(30);
    CHECK(p.host().start(77));
    p.run(120);
    p.machines[2].session->leave();
    p.run(30);
    CHECK(p.host().state() == NetSession::State::kEnded && p.host().reason() == "Joiner 2 left the game.");
    CHECK(p.machines[1].session->state() == NetSession::State::kEnded &&
          p.machines[1].session->reason() == "Joiner 2 left the game.");
    CHECK(p.machines[2].session->reason() == "You left the game.");

    // The host gone quiet: each joiner finds it after ten seconds.
    Net q(1);
    q.run(30);
    q.machines[0].session.reset();
    q.machines.erase(q.machines.begin());
    q.run(int(NetSession::kSilentMillis / 16) + 40);
    CHECK(q.machines[0].session->state() == NetSession::State::kEnded &&
          q.machines[0].session->reason() == "The host left the game.");

    // A joiner gone quiet, no goodbye said: the host ends the game, after ten seconds.
    Net r(1);
    r.host().setSettings(s);
    r.run(30);
    CHECK(r.host().start(78));
    r.run(60);
    r.network->setDropFilter([](const net::Address &from, const net::Address &, size_t) { return from != kHostAt; });
    r.run(int(NetSession::kSilentMillis / 16) + 80);
    CHECK(r.host().state() == NetSession::State::kEnded && r.host().reason() == "Lost touch with Joiner 1.");
}

// Through a meeting server: the host listed there, a player joining it from the list, and the two playing.
void testMeeting(const std::filesystem::path &) {
    Net n(0);
    const net::Address serverAt{kLoopbackIp, net::kMeetingPort};
    net::MeetingServer server(n.network->open(net::kMeetingPort));
    n.machines[0].session.reset();
    auto hostSocket = std::make_unique<net::MeetingSocket>(n.network->open(kNetPort), serverAt, "strata");
    net::MeetingSocket *listing = hostSocket.get();
    listing->setClock([&] { return n.ms; });
    n.machines[0].session = NetSession::host(std::move(hostSocket), "Host", "Outpost", kCheck);
    auto joinSocket = std::make_unique<net::MeetingSocket>(n.network->open(0), serverAt, "strata");
    net::MeetingSocket *asking = joinSocket.get();
    asking->setClock([&] { return n.ms; });
    for (int i = 0; i < 30; ++i) {
        n.ms += 100;
        if (i % 10 == 0)
            listing->publish("Host", netInfo("Host", "Outpost", kCheck, 1, false));
        server.update(n.ms);
        n.host().update(n.ms);
        if (i == 15)
            asking->requestList();
        net::Address from;
        std::vector<uint8_t> data;
        while (asking->receive(from, data)) {}
    }
    CHECK(asking->listed().size() == 1);
    if (asking->listed().empty())
        return;
    NetFound f;
    CHECK(parseNetInfo(asking->listed()[0].info, "Outpost", kCheck, f) && f.sameProject && f.name == "Host");
    const net::Address at = asking->connect(asking->listed()[0].id);
    n.machines.push_back({});
    n.machines[1].session = NetSession::join(std::move(joinSocket), at, "Far", "Outpost", kCheck);
    NetStart s;
    s.map = "map01";
    n.host().setSettings(s);
    for (int i = 0; i < 200; ++i) {
        n.ms += 16;
        server.update(n.ms);
        for (Machine &m : n.machines)
            m.frame(n.content, n.ms);
    }
    CHECK(n.host().names() == std::vector<std::string>({"Host", "Far"}));
    CHECK(n.host().start(31));
    for (int i = 0; i < 900; ++i) {
        n.ms += 16;
        server.update(n.ms);
        for (Machine &m : n.machines)
            m.frame(n.content, n.ms);
    }
    CHECK(n.alike() && n.machines[1].world->time() > 700);
}

// A second player of the same name has their number added, and one with none is a player.
void testNames(const std::filesystem::path &) {
    Net n(0);
    for (const char *name : {"Host", "", "Host"}) {
        n.machines.push_back({});
        n.machines.back().session = NetSession::join(n.network->open(0), kHostAt, name, "Outpost", kCheck);
        n.run(30);
    }
    CHECK(n.host().names() == std::vector<std::string>({"Host", "Host 2", "Player", "Host 4"}));
    CHECK(n.machines[3].session->names() == n.host().names() && n.machines[3].session->me() == 3);
}

// Said in the lobby and in play, a line reaches every machine once, a quarter of the packets lost or not.
void testChat(const std::filesystem::path &) {
    Net n(2);
    n.network->setDropFilter([](const net::Address &, const net::Address &, size_t i) { return i % 4 == 2; });
    n.run(120);
    n.host().say("Ready?");
    n.machines[2].session->say(std::string(300, 'x'));
    n.run(60);
    for (const Machine &m : n.machines) {
        const std::vector<NetSession::ChatLine> lines = m.session->takeChat();
        CHECK(lines.size() == 2);
        if (lines.size() != 2)
            continue;
        const auto &ready = lines[0].from == 0 ? lines[0] : lines[1];
        const auto &cut = lines[0].from == 0 ? lines[1] : lines[0];
        CHECK(ready.from == 0 && ready.text == "Ready?");
        CHECK(cut.from == 2 && cut.text == std::string(kMaxChat, 'x'));
        CHECK(m.session->takeChat().empty());
    }
    NetStart s;
    s.map = "map01";
    n.host().setSettings(s);
    CHECK(n.host().start(3));
    n.run(120);
    n.machines[1].session->say("Go left.");
    n.run(60);
    for (const Machine &m : n.machines) {
        const auto lines = m.session->takeChat();
        CHECK(lines.size() == 1 && lines[0].from == 1 && lines[0].text == "Go left.");
    }
}

// What a socket of the network's holds back for a lag: as a machine far off.
struct Lagged : net::UdpSocket {
    std::unique_ptr<net::UdpSocket> inner;
    DelayedSocket delayed;
    Lagged(std::unique_ptr<net::UdpSocket> socket, uint64_t lag, const uint64_t &ms)
        : inner(std::move(socket)), delayed(*inner, lag, [&ms] { return ms; }) {}
    uint16_t port() const override { return delayed.port(); }
    bool send(const net::Address &to, const std::vector<uint8_t> &data) override { return delayed.send(to, data); }
    bool receive(net::Address &from, std::vector<uint8_t> &data) override { return delayed.receive(from, data); }
};

// Each player's round trip is measured in the lobby, shown to all, and the delay is chosen from the slowest two.
void testPingsAndDelay(const std::filesystem::path &) {
    CHECK(NetSession::delayFor({0, 10}) == 3);
    CHECK(NetSession::delayFor({0, 20, 40}) == 4);
    CHECK(NetSession::delayFor({0, -1}) == 8);
    CHECK(NetSession::delayFor({0, 5000, 5000}) == 60);

    Net n(0);
    for (int j = 1; j <= 2; ++j) {
        n.machines.push_back({});
        n.machines.back().session = NetSession::join(std::make_unique<Lagged>(n.network->open(0), 100, n.ms), kHostAt,
                                                     "Far", "Outpost", kCheck);
    }
    n.run(200);
    for (int p = 1; p <= 2; ++p) {
        CHECK(n.host().ping(p) >= 95 && n.host().ping(p) <= 140);
        CHECK(n.machines[2].session->ping(p) >= 95 && n.machines[2].session->ping(p) <= 140);
    }
    CHECK(n.host().ping(0) == 0 && n.host().ping(3) == -1);
    NetStart s;
    s.map = "map01";
    n.host().setSettings(s);
    CHECK(n.host().start(8));
    // Half of two round trips of about 116 ms: 7 ticks, and 2 more.
    CHECK(n.host().started().delay >= 8 && n.host().started().delay <= 11);
    n.run(600);
    CHECK(n.machines[1].session->started().delay == n.host().started().delay);
    CHECK(n.alike() && n.machines[0].world->time() > 450);
}

// Players who can reach each other play straight; walled off from each other, through the host, as well.
void testDirect(const std::filesystem::path &) {
    for (const bool walled : {false, true}) {
        Net n(2);
        if (walled)
            n.network->setDropFilter([](const net::Address &from, const net::Address &to, size_t) {
                return from.port != kNetPort && to.port != kNetPort;
            });
        NetStart s;
        s.map = "map01";
        n.host().setSettings(s);
        n.run(60);
        CHECK(n.host().start(12));
        n.run(600);
        CHECK(n.machines[1].session->direct(2) == !walled && n.machines[2].session->direct(1) == !walled);
        CHECK(!n.machines[1].session->direct(0) && !n.host().direct(1));
        CHECK(n.alike() && n.machines[0].world->time() > 500);
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.network",
           {
               {"info", [](const std::filesystem::path &tmp) { testInfo(tmp); }},
               {"browse", [](const std::filesystem::path &tmp) { testBrowse(tmp); }},
               {"play together", [](const std::filesystem::path &tmp) { testPlayTogether(tmp); }},
               {"next world", [](const std::filesystem::path &tmp) { testNextWorld(tmp); }},
               {"refused", [](const std::filesystem::path &tmp) { testRefused(tmp); }},
               {"leaving", [](const std::filesystem::path &tmp) { testLeaving(tmp); }},
               {"meeting", [](const std::filesystem::path &tmp) { testMeeting(tmp); }},
               {"names", [](const std::filesystem::path &tmp) { testNames(tmp); }},
               {"chat", [](const std::filesystem::path &tmp) { testChat(tmp); }},
               {"pings and delay", [](const std::filesystem::path &tmp) { testPingsAndDelay(tmp); }},
               {"direct", [](const std::filesystem::path &tmp) { testDirect(tmp); }},
           });
