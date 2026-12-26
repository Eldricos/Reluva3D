// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: battles between people on different machines, over a
// network that loses, delays and reorders what's sent.

#include "common/meeting.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/net/shared_battle.h"
#include "engines/zero/swbf/network.h"

#include "tests/engines/zero/unit/field.h"

#include <algorithm>
#include <memory>
#include <random>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

constexpr float kFrame = 1.0f / 60;
constexpr uint32_t kFiles = 77;
constexpr float kNear = 0.05f; // metres

// A network of machines, each by its address.
class Wire {
public:
    int loss = 0;    // of a hundred
    int slowest = 0; // milliseconds a datagram takes, at most, and
    int fastest = 0; // at least
    uint64_t now = 1000;
    size_t bytes = 0;

    std::unique_ptr<net::UdpSocket> open(uint32_t ip) {
        _boxes.try_emplace(ip);
        return std::make_unique<Socket>(*this, ip);
    }

private:
    struct Parcel {
        net::Address from;
        uint64_t at = 0;
        std::vector<uint8_t> data;
    };
    class Socket : public net::UdpSocket {
    public:
        Socket(Wire &wire, uint32_t ip) : _wire(wire), _ip(ip) {}
        uint16_t port() const override { return kNetPort; }
        bool send(const net::Address &to, const std::vector<uint8_t> &data) override {
            _wire.bytes += data.size();
            for (auto &[ip, box] : _wire._boxes) {
                if (ip == _ip || (to.ip != ip && to.ip != net::Address::broadcast(0).ip))
                    continue;
                if (int(random::below(_wire._random, 100)) < _wire.loss)
                    continue;
                const auto takes = uint64_t(random::between(_wire._random, _wire.fastest, _wire.slowest));
                box.push_back({{_ip, kNetPort}, _wire.now + takes, data});
            }
            return true;
        }
        bool receive(net::Address &from, std::vector<uint8_t> &data) override {
            std::vector<Parcel> &box = _wire._boxes[_ip];
            const auto it =
                std::find_if(box.begin(), box.end(), [this](const Parcel &each) { return each.at <= _wire.now; });
            if (it == box.end())
                return false;
            from = it->from;
            data = std::move(it->data);
            box.erase(it);
            return true;
        }

    private:
        Wire &_wire;
        uint32_t _ip;
    };
    std::map<uint32_t, std::vector<Parcel>> _boxes;
    std::mt19937 _random{5};
};

// What everybody has of the game.
struct Files {
    explicit Files(const std::filesystem::path &dir)
        : level(dir), field(makeField({post("one", -100, 1), post("two", 100, 2)})), setup(makeSetup()) {
        for (const size_t team : {1u, 2u}) {
            setup.teams[team].units = 12;
            setup.teams[team].reinforcements = 200;
        }
    }
    Level level;
    Battlefield field;
    MissionSetup setup;
};

// Somebody at their machine: they come whenever they can, and walk about.
class Machine {
public:
    Machine(const Files &files, std::unique_ptr<Session> session) : _files(files), _session(std::move(session)) {}

    void update() {
        _session->update(_now);
        if (const auto &battle = _session->battle(); battle && (!_shared || battle->number != _number)) {
            _number = battle->number;
            _shared.reset();
            Engagement::Rules rules;
            rules.skills.fill(10);
            rules.seed = battle->seed;
            rules.mostComputers = battle->rules.computers;
            _engagement = std::make_unique<Engagement>(_files.level.catalog, _files.field, _files.setup, 0, rules);
            _shared = std::make_unique<SharedBattle>(*_session, *_engagement, _files.field.world());
        }
        if (!_shared)
            return;
        orders.team = team();
        orders.post = orders.team == 1 ? 0 : 1;
        orders.ready = true;
        _shared->update(kFrame, orders);
        orders.controls.turn = 0;
        if (_shared->checked().first > 0)
            sums.insert(_shared->checked());
    }
    void update(uint64_t now) {
        _now = now;
        update();
    }
    Session &session() { return *_session; }
    SharedBattle &shared() { return *_shared; }
    Engagement &battle() { return *_engagement; }
    bool isFighting() const { return _shared != nullptr; }
    int team() const {
        const int person = _shared->person();
        return person < 0 ? 1 : _engagement->conquest().character(_engagement->person(person).character).team;
    }
    void leave() {
        _shared.reset();
        _session.reset();
    }

    Orders orders;
    std::map<uint32_t, uint32_t> sums;

private:
    const Files &_files;
    std::unique_ptr<Session> _session;
    std::unique_ptr<Engagement> _engagement;
    std::unique_ptr<SharedBattle> _shared;
    uint8_t _number = 0;
    uint64_t _now = 0;
};

struct Party {
    Party(const std::filesystem::path &dir, const SessionRules &rules, const std::string &password = {},
          const std::string &player = "Host")
        : files(dir) {
        HostSession::Setup setup;
        setup.info.name = "Session";
        setup.info.rules = rules;
        setup.password = password;
        setup.player = player;
        setup.fingerprint = kFiles;
        auto session = std::make_unique<HostSession>(wire.open(1), setup, wire.now);
        host = session.get();
        machines.push_back(std::make_unique<Machine>(files, std::move(session)));
    }
    Machine &join(const std::string &name, const std::string &password = {}, uint32_t fingerprint = kFiles) {
        const auto ip = uint32_t(10 + machines.size());
        machines.push_back(std::make_unique<Machine>(
            files, std::make_unique<GuestSession>(
                       wire.open(ip), GuestSession::Setup{{1, kNetPort}, name, password, fingerprint}, wire.now)));
        return *machines.back();
    }
    void run(float seconds) {
        for (float t = 0; t < seconds; t += kFrame) {
            _time += double(kFrame) * 1000;
            wire.now = 1000 + uint64_t(_time);
            for (const auto &machine : machines)
                machine->update(wire.now);
        }
    }
    // Whether everybody had the same battle, as far as they've come.
    bool isSame() const {
        size_t compared = 0;
        for (const auto &machine : machines)
            for (const auto &[beats, sum] : machine->sums)
                if (const auto it = machines[0]->sums.find(beats); it != machines[0]->sums.end()) {
                    ++compared;
                    if (it->second != sum)
                        return false;
                }
        return compared > machines[0]->sums.size();
    }

    Wire wire;
    Files files;
    HostSession *host = nullptr;
    std::vector<std::unique_ptr<Machine>> machines;

private:
    double _time = 0;
};

SessionRules plainRules() {
    SessionRules rules;
    rules.computers = 4;
    return rules;
}

void testMoves(const std::filesystem::path &) {
    Orders orders;
    orders.controls.forward = 1;
    orders.controls.strafe = -1;
    orders.controls.turn = 0.5f;
    orders.controls.look = -0.25f;
    orders.controls.fire = true;
    orders.controls.change = -1;
    orders.team = 2;
    orders.unit = 3;
    orders.post = 4;
    orders.ready = true;
    const Moves moves = Moves::of(orders);
    MemoryWriteStream out;
    moves.write(out, {});
    MemoryReadStream in(out.data());
    Moves back;
    CHECK(back.read(in, {}) && back == moves);
    const Orders first = back.ordersFor(0);
    const Orders second = back.ordersFor(1);
    CHECK(first.controls.forward == 1 && first.controls.strafe == -1 && first.controls.fire && first.ready);
    CHECK(first.controls.turn + second.controls.turn == 0.5f && first.controls.look + second.controls.look == -0.25f);
    CHECK(first.controls.change == -1 && second.controls.change == 0);
    CHECK(first.team == 2 && first.unit == 3 && first.post == 4);
    // What's held costs a byte, and turns don't go on.
    MemoryWriteStream again;
    moves.held().write(again, moves);
    CHECK(again.size() == 1 && moves.held().turn == 0 && moves.held().change == 0);
    const Moves both = moves.with(moves.held());
    CHECK(both.turn == moves.turn && both.change == -1);

    Beat beat;
    beat.changes = {{7, true, 2, "Seven"}, {3, false, 0, {}}};
    beat.moves[7] = moves;
    BeatCoder writer;
    BeatCoder reader;
    Beat read;
    CHECK(reader.read(writer.write(beat), read) && read.moves == beat.moves && !read.isStill);
    CHECK(read.changes.size() == 2 && read.changes[0].comes && read.changes[0].name == "Seven" &&
          read.changes[0].team == 2 && !read.changes[1].comes && read.changes[1].seat == 3);
    beat.changes.clear();
    beat.isStill = true;
    beat.moves[7] = moves.held();
    const std::vector<uint8_t> still = writer.write(beat);
    CHECK(still.size() == 1 && reader.read(still, read) && read.moves == beat.moves && read.isStill);
    // Cut short anywhere, it's no beat.
    BeatCoder fresh;
    beat.moves[7] = moves;
    std::vector<uint8_t> whole = BeatCoder().write(beat);
    whole.pop_back();
    CHECK(!fresh.read(whole, read));
}

void testLink(const std::filesystem::path &) {
    const crypto::Key a = crypto::randomKey();
    const crypto::Key b = crypto::randomKey();
    const crypto::Key pa = crypto::x25519Public(a);
    const crypto::Key pb = crypto::x25519Public(b);
    CHECK(linkKey(a, pb, pa, pb, "secret") == linkKey(b, pa, pa, pb, "secret"));
    CHECK(linkKey(a, pb, pa, pb, "secret") != linkKey(b, pa, pa, pb, "other"));
    const crypto::Key key = linkKey(a, pb, pa, pb, {});
    Link host(9, key, true, 0);
    Link guest(9, key, false, 0);
    guest.post({1, 2, 3});
    guest.post({4});
    std::vector<uint8_t> rest;
    const std::vector<uint8_t> lost = guest.seal(guest.begin(100));
    MemoryWriteStream more = guest.begin(110);
    more.writeByte(42);
    const std::vector<uint8_t> sent = guest.seal(more);
    CHECK(host.open(sent, 150, rest) && rest == std::vector<uint8_t>{42});
    CHECK(host.takeMessages() == (std::vector<std::vector<uint8_t>>{{1, 2, 3}, {4}}));
    CHECK(!host.open(sent, 151, rest));                               // again
    CHECK(host.open(lost, 152, rest) && host.takeMessages().empty()); // late
    std::vector<uint8_t> changed = guest.seal(guest.begin(160));
    changed.back() ^= 1;
    CHECK(!host.open(changed, 170, rest));
    // Its own come back to it aren't taken.
    CHECK(!guest.open(sent, 170, rest));
    // The host kept it 40 of the 90 milliseconds.
    CHECK(guest.open(host.seal(host.begin(190)), 200, rest) && guest.ping() == 50 && guest.isIdle());
}

void testFinding(const std::filesystem::path &dir) {
    Party party(dir, plainRules(), "secret");
    party.wire.fastest = party.wire.slowest = 20;
    SessionFinder finder(party.wire.open(5));
    for (int i = 0; i < 10; ++i) {
        party.run(0.1f);
        finder.update(party.wire.now);
    }
    CHECK(finder.found().size() == 1);
    const SessionFinder::Found &found = finder.found()[0];
    CHECK(found.info.name == "Session" && found.info.locked && !found.info.dedicated && found.info.people == 1 &&
          found.info.rules.computers == 4 && found.address.ip == 1 && found.ping >= 40);

    Machine &wrong = party.join("Wrong", "sesame");
    Machine &other = party.join("Other", "secret", kFiles + 1);
    Machine &right = party.join("Right", "secret");
    party.run(1);
    CHECK(wrong.session().problem() == SessionProblem::kPassword);
    CHECK(other.session().problem() == SessionProblem::kVersion);
    CHECK(right.session().problem() == SessionProblem::kNone && right.session().seat() == 1);
    CHECK(right.session().members().size() == 2 && right.session().members()[1].name == "Right" &&
          right.session().info().name == "Session");
    // Two of a name are told apart, and a full session takes nobody.
    CHECK(party.host->members().size() == 2);
    Machine &twin = party.join("Right", "secret");
    party.run(1);
    CHECK(twin.session().members().size() == 3 && twin.session().members()[2].name == "Right 2");
    // Nobody at the address.
    GuestSession lost(party.wire.open(99), {{98, kNetPort}, "Lost", {}, kFiles}, party.wire.now);
    lost.update(party.wire.now);
    CHECK(lost.problem() == SessionProblem::kNone);
    lost.update(party.wire.now + 16000);
    CHECK(lost.problem() == SessionProblem::kNotFound);
}

void testTogether(const std::filesystem::path &dir) {
    Party party(dir, plainRules());
    party.wire.fastest = 30;
    party.wire.slowest = 80;
    party.wire.loss = 10;
    Machine &one = party.join("One");
    Machine &two = party.join("Two");
    party.host->begin("nab1c", 3);
    for (int i = 0; i < 40; ++i) {
        party.run(0.5f);
        for (size_t each = 0; each < party.machines.size(); ++each) {
            Controls &controls = party.machines[each]->orders.controls;
            controls.forward = i % 4 == 3 ? 0.0f : 1.0f;
            controls.turn = 0.3f * float(int(each) - 1);
            controls.jump = i % 5 == int(each);
        }
    }
    CHECK(party.isSame());
    for (const auto &machine : party.machines)
        CHECK(machine->session().problem() == SessionProblem::kNone && !machine->shared().isBehind());
    CHECK(party.host->newest() - one.shared().beats() < 15);
    // Everybody is somebody, on the sides that have the fewest.
    const Conquest &conquest = two.battle().conquest();
    int people = 0;
    for (int i = 0; i < int(conquest.characters().size()); ++i)
        if (conquest.character(i).player) {
            ++people;
            CHECK(!two.shared().nameOf(i).empty());
        }
    CHECK(people == 3 && party.machines[0]->team() == 1 && one.team() == 2 && two.team() == 1);
    // The computer has as many of each side as it may.
    for (const int team : {1, 2})
        CHECK(std::count_if(conquest.characters().begin(), conquest.characters().end(), [team](const Character &each) {
                  return each.team == team && !each.player && each.fighter >= 0;
              }) <= 4);

    // What a player sees of themselves is ahead of the battle, and right.
    CHECK(two.shared().ahead().has_value());
    two.orders.controls = {};
    two.orders.controls.forward = 1;
    party.run(1);
    const gfx::Vec3 ahead = two.shared().ahead()->fighter.body.place();
    const uint32_t then = two.shared().beats();
    const gfx::Vec3 behind = two.battle().fighterOf(two.shared().person())->body.place();
    CHECK(length(minus(ahead, behind)) > 0.2f);
    two.orders.controls = {};
    party.run(1);
    const gfx::Vec3 after = two.battle().fighterOf(two.shared().person())->body.place();
    CHECK(two.shared().beats() > then && length(minus(two.shared().ahead()->fighter.body.place(), after)) < kNear);

    // Somebody comes late, and has all of it.
    Machine &late = party.join("Late");
    party.run(3);
    CHECK(late.isFighting() && !late.shared().isBehind() && late.team() == 2);
    CHECK(late.sums.size() > 1 && party.isSame());

    // One goes, another's sent away.
    one.leave();
    party.machines.erase(party.machines.begin() + 1);
    party.run(1);
    CHECK(party.host->members().size() == 3 && late.session().members().size() == 3);
    party.host->boot(2);
    party.run(1);
    CHECK(two.session().problem() == SessionProblem::kBooted && party.host->members().size() == 2);
    party.run(1);
    CHECK(party.isSame());
    const auto &left = late.battle().conquest().characters();
    CHECK(std::count_if(left.begin(), left.end(), [](const Character &each) { return each.gone; }) == 2);

    // The next battle, for everybody.
    for (const auto &machine : party.machines)
        machine->sums.clear();
    party.host->begin("nab2c", 4);
    party.run(3);
    CHECK(late.session().battle()->number == 2 && late.session().battle()->map == "nab2c" && late.sums.size() > 1 &&
          party.isSame());
    // And the host goes.
    party.machines[0]->leave();
    party.machines.erase(party.machines.begin());
    party.run(1);
    CHECK(late.session().problem() == SessionProblem::kLost);
}

void testTalking(const std::filesystem::path &dir) {
    SessionRules rules = plainRules();
    rules.startCount = 4;
    Party party(dir, rules, {}, {}); // a host who doesn't play
    party.wire.loss = 20;
    party.wire.slowest = 40;
    CHECK(party.host->info().dedicated && party.host->members().empty() && party.host->seat() == -1);
    Machine &a = party.join("A");
    party.run(1);
    Machine &b = party.join("B");
    party.run(1);
    Machine &c = party.join("C");
    party.run(1);
    party.host->begin("nab1c", 1);
    party.run(2);
    // It waits for a fourth.
    CHECK(c.shared().isStill() && c.battle().battle().fighters().empty() && c.shared().beats() > 30);
    party.host->setTeam(0, 1);
    party.host->setTeam(1, 1);
    party.host->setTeam(2, 2);
    for (Machine *each : {&a, &b, &c})
        each->session().takeSaid();
    a.session().say("hello", false);
    a.session().say("us", true);
    party.run(1);
    const auto heard = b.session().takeSaid();
    CHECK(heard.size() == 2 && heard[0].text == "hello" && heard[0].name == "A" &&
          heard[1].kind == Session::Said::Kind::kTeamChat && heard[1].text == "us");
    CHECK(c.session().takeSaid().size() == 1);

    Machine &d = party.join("D");
    party.run(4);
    party.host->setTeam(3, 1);
    CHECK(!d.shared().isStill() && !d.battle().battle().fighters().empty() && party.isSame());
    CHECK(b.session().takeSaid().back().kind == Session::Said::Kind::kJoined);
    // Half of the side it's about, or more, sends one away.
    c.session().boot(0);
    party.run(1);
    CHECK(b.session().vote().seat == 0 && b.session().vote().yes == 0 && b.session().vote().seconds <= 60);
    b.session().boot(0);
    party.run(1);
    CHECK(b.session().vote().yes == 1);
    d.session().boot(0);
    party.run(1);
    CHECK(b.session().vote().seat == -1 && a.session().problem() == SessionProblem::kBooted);
    b.session().boot(3);
    party.run(1);
    CHECK(d.session().problem() == SessionProblem::kBooted); // one of two
}

void testMany(const std::filesystem::path &dir) {
    SessionRules rules = plainRules();
    rules.computers = 0;
    Party party(dir, rules);
    party.wire.fastest = 20;
    party.wire.slowest = 60;
    party.wire.loss = 3;
    party.host->begin("nab1c", 3);
    for (int i = 1; i < 32; ++i)
        party.join("P" + std::to_string(i));
    party.run(4);
    Machine &more = party.join("More");
    party.run(1);
    CHECK(more.session().problem() == SessionProblem::kFull && party.host->members().size() == 32);
    party.machines.pop_back();
    for (int i = 0; i < 10; ++i) {
        for (size_t each = 0; each < party.machines.size(); ++each) {
            party.machines[each]->orders.controls.forward = 1;
            party.machines[each]->orders.controls.turn = 0.02f * float(each);
        }
        party.run(0.2f);
    }
    CHECK(party.isSame());
    for (const auto &machine : party.machines)
        CHECK(machine->session().problem() == SessionProblem::kNone && !machine->shared().isBehind());
}

void testApart(const std::filesystem::path &dir) {
    Party party(dir, plainRules());
    Machine &one = party.join("One");
    party.host->begin("nab1c", 3);
    party.run(8);
    CHECK(!one.battle().battle().fighters().empty());
    one.battle().battle().fighters()[0]->body.hurt(1);
    party.run(3);
    CHECK(one.session().problem() == SessionProblem::kApart);
}

// Finding and joining as the menus do it, nearby, on the Internet and by an address.
void testWays(const std::filesystem::path &) {
    const auto wire = net::LoopbackNetwork::create();
    uint64_t now = 1000;
    net::MeetingServer server(wire->open(net::kMeetingPort));
    const auto machine = [&] {
        swbf::Network::Machine out;
        out.open = [&](uint16_t port) { return wire->open(port); };
        out.resolve = [](const std::string &name, uint32_t &ip) {
            ip = 0x7f000001u;
            return name == "meeting.example";
        };
        out.now = [&] { return now; };
        out.addresses = {0xc0a80105u};
        return out;
    };
    swbf::Network host(machine(), "meeting.example", kFiles);
    swbf::Network guest(machine(), "meeting.example", kFiles);
    swbf::Network other(machine(), "", kFiles + 1);
    const auto run = [&](int milliseconds) {
        for (int i = 0; i < milliseconds; i += 20) {
            now += 20;
            server.update(now);
            for (swbf::Network *each : {&host, &guest, &other})
                each->update();
        }
    };
    HostSession::Setup setup;
    setup.info.name = "Theirs";
    setup.info.map = "nab1c";
    setup.player = "Host";
    setup.password = "secret";

    CHECK(host.address() == "192.168.1.5" && host.hasMeetingServer() && !other.hasMeetingServer());
    CHECK(host.host(setup, false) && host.hosted() && host.session()->isHost());
    guest.look(true);
    run(3000);
    CHECK(guest.found().empty()); // it's only for those nearby
    guest.look(false);
    run(1000);
    CHECK(guest.found().size() == 1);
    CHECK(guest.join(guest.found().at(0), "Guest", "wrong"));
    run(1000);
    CHECK(guest.session()->problem() == SessionProblem::kPassword);
    CHECK(guest.join("127.0.0.1", "Guest", "secret"));
    run(1000);
    CHECK(guest.session()->seat() == 1 && host.session()->members().size() == 2 && !guest.hosted());
    guest.leave();
    CHECK(!guest.session());
    run(1000);
    CHECK(host.session()->members().size() == 1);
    // Other files are another game.
    CHECK(other.join("127.0.0.1", "Other", "secret"));
    run(1000);
    CHECK(other.session()->problem() == SessionProblem::kVersion);
    CHECK(!other.join("nowhere.example", "Other", ""));

    CHECK(host.host(setup, true));
    guest.look(true);
    run(5000);
    CHECK(guest.found().size() == 1);
    const swbf::Network::Found found = guest.found().at(0);
    CHECK(found.meeting != 0 && found.info.name == "Theirs" && found.info.locked);
    CHECK(guest.join(found, "Guest", "secret"));
    run(3000);
    CHECK(guest.session()->seat() == 1);
    host.leave();
    run(3000);
    CHECK(guest.session()->problem() == SessionProblem::kLost && guest.found().empty());
}

// Bytes by chance: whatever a stranger may send.
std::vector<uint8_t> anything(std::mt19937 &random, int most) {
    std::vector<uint8_t> out(size_t(random::below(random, most + 1)));
    for (uint8_t &each : out)
        each = uint8_t(random::below(random, 256));
    return out;
}

// One end of a link that keeps to its key and says anything over it.
void sayAnything(std::mt19937 &random, Link &link, net::UdpSocket &socket, const net::Address &to, uint64_t now) {
    std::vector<uint8_t> message = anything(random, 60);
    message.insert(message.begin(), uint8_t(random::between(random, 1, 6)));
    link.post(message);
    MemoryWriteStream out = link.begin(now);
    // The battle's number is right, or nothing after it would be read.
    out.writeByte(1);
    const std::vector<uint8_t> rest = anything(random, 300);
    out.write(rest.data(), uint32_t(rest.size()));
    socket.send(to, link.seal(out));
}

// Neither strangers, nor a guest or host who says anything at all, may do harm.
void testHostile(const std::filesystem::path &dir) {
    std::mt19937 random(11);
    BeatCoder coder;
    for (int i = 0; i < 20000; ++i) {
        Beat beat;
        coder.read(anything(random, 80), beat);
        SessionInfo info;
        info.read(anything(random, 80));
    }

    Party party(dir, plainRules());
    Machine &honest = party.join("Honest");
    party.host->begin("nab1c", 3);
    party.run(1);
    const auto socket = party.wire.open(50);
    const net::Address host{1, kNetPort};
    const auto hello = [&](const crypto::Key &key) {
        MemoryWriteStream out;
        out.write(kMagic, sizeof(kMagic));
        out.writeByte(3);
        out.writeUint16LE(1);
        out.writeUint32LE(kFiles);
        out.write(key.data(), uint32_t(key.size()));
        return out.data();
    };
    net::Address from;
    std::vector<uint8_t> data;
    // Several guests, as the first thing wrong may have one sent away.
    int entered = 0;
    for (int guest = 0; guest < 12; ++guest) {
        const crypto::Key secret = crypto::randomKey();
        const crypto::Key open = crypto::x25519Public(secret);
        socket->send(host, hello(open));
        party.run(0.1f);
        std::unique_ptr<Link> link;
        while (socket->receive(from, data))
            if (data.size() == 3 + 32 + 4 + 32 && data[2] == 4 && std::equal(open.begin(), open.end(), &data[3])) {
                crypto::Key theirs{};
                std::copy(data.begin() + 39, data.end(), theirs.begin());
                link = std::make_unique<Link>(readLE32(&data[35]), linkKey(secret, theirs, open, theirs, {}), false,
                                              party.wire.now);
            }
        if (!link)
            continue;
        ++entered;
        link->post({1, 1, uint8_t('A' + guest)});
        for (int i = 0; i < 60; ++i) {
            sayAnything(random, *link, *socket, host, party.wire.now);
            std::vector<uint8_t> loose = anything(random, 90);
            loose.insert(loose.begin(), {'R', 'Z', uint8_t(random::below(random, 9))});
            socket->send(host, loose);
            party.run(kFrame);
            while (socket->receive(from, data)) {
                std::vector<uint8_t> rest;
                link->open(data, party.wire.now, rest);
                link->takeMessages();
            }
        }
    }
    CHECK(entered > 6);
    // Moves in the right form that ask for what isn't there.
    Machine &wild = party.join("Wild");
    party.run(1);
    for (int i = 0; i < 200; ++i) {
        Moves moves;
        moves.team = uint8_t(random::below(random, 256));
        moves.unit = uint8_t(random::below(random, 256));
        moves.post = uint8_t(random::below(random, 256));
        moves.buttons = uint16_t(random::below(random, 0x10000));
        moves.turn = int16_t(random::between(random, -32768, 32767));
        moves.look = int16_t(random::between(random, -32768, 32767));
        wild.session().act(moves);
        party.run(kFrame * 2);
    }
    party.run(1);
    CHECK(honest.session().problem() == SessionProblem::kNone && !honest.shared().isBehind() && party.isSame());

    // A host who does.
    for (int round = 0; round < 20; ++round) {
        Wire wire;
        const auto bad = wire.open(1);
        GuestSession guest(wire.open(2), GuestSession::Setup{host, "Guest", {}, kFiles}, wire.now);
        guest.update(wire.now);
        CHECK(bad->receive(from, data) && data.size() == 3 + 2 + 4 + 32);
        crypto::Key theirs{};
        std::copy(data.begin() + 9, data.end(), theirs.begin());
        const crypto::Key secret = crypto::randomKey();
        const crypto::Key open = crypto::x25519Public(secret);
        MemoryWriteStream answer;
        answer.write(kMagic, sizeof(kMagic));
        answer.writeByte(4);
        answer.write(theirs.data(), uint32_t(theirs.size()));
        answer.writeUint32LE(9);
        answer.write(open.data(), uint32_t(open.size()));
        bad->send(from, answer.data());
        Link link(9, linkKey(secret, theirs, theirs, open, {}), true, wire.now);
        for (int i = 0; i < 100 && guest.problem() == SessionProblem::kNone; ++i) {
            wire.now += 20;
            guest.update(wire.now);
            sayAnything(random, link, *bad, from, wire.now);
            guest.act({});
            guest.takeBeats();
        }
        CHECK(guest.seat() < int(kMostPeople) && guest.members().size() <= kMostPeople);
    }
}

const test::Suite kSuite("zero.unit.network", {
                                                  {"moves", testMoves},
                                                  {"link", testLink},
                                                  {"finding", testFinding},
                                                  {"together", testTogether},
                                                  {"talking", testTalking},
                                                  {"many", testMany},
                                                  {"apart", testApart},
                                                  {"ways", testWays},
                                                  {"hostile", testHostile},
                                              });

} // namespace
