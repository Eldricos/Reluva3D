// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Games between copies of Reluva: finding and joining one, and every copy
// playing the same frames while datagrams are lost and players go.
//
//   reluva-tests gamepp.unit.net_game

#include "engines/gamepp/net/net_game.h"
#include "engines/gamepp/net/packed.h"

#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::gamepp;

namespace {

using Kind = NetGame::Event::Kind;

// One copy, whose game comes to a number that hangs on every order and its frame.
struct Copy {
    NetGame game;
    uint32_t sum = 0;
    size_t orders = 0;
    std::vector<NetGame::Event> events;
    bool running = true;
    explicit Copy(std::unique_ptr<net::UdpSocket> socket, uint32_t data = 7) : game(std::move(socket), data) {}

    void update(uint64_t now) {
        game.update(now);
        for (NetGame::Event &e : game.takeEvents())
            events.push_back(std::move(e));
    }
    void frame() {
        const std::optional<NetGame::Frame> f = game.nextFrame();
        if (!f)
            return;
        for (const NetGame::Order &o : f->orders) {
            ++orders;
            sum = sum * 31 + o.player;
            for (const uint8_t b : o.what)
                sum = sum * 31 + b;
        }
        sum = sum * 31 + f->number;
        game.check(sum);
    }
    size_t count(Kind kind) const {
        return size_t(std::count_if(events.begin(), events.end(), [&](const auto &e) { return e.kind == kind; }));
    }
};

struct Room {
    std::shared_ptr<net::LoopbackNetwork> network = net::LoopbackNetwork::create();
    std::vector<std::unique_ptr<Copy>> copies;
    uint64_t now = 1000;

    Copy &add(uint32_t data = 7) {
        const auto port = uint16_t(copies.empty() ? NetGame::kFirstPort : 0);
        return *copies.emplace_back(std::make_unique<Copy>(network->open(port), data));
    }
    /** So many thirty-seconds of a second. */
    void run(int steps) {
        for (int i = 0; i < steps; ++i, now += 31)
            for (const auto &c : copies)
                if (c->running) {
                    c->update(now);
                    if (i % 4 == 3)
                        c->frame();
                }
    }
    void gather(size_t players) {
        add().game.host("Ann", "A game", 4);
        for (size_t i = 1; i < players; ++i) {
            Copy &c = add();
            c.game.search("Player " + std::to_string(i), {{0x7f000001, NetGame::kFirstPort}});
            for (int k = 0; k < 20 && !c.count(Kind::kFound); ++k)
                run(8);
            CHECK(c.count(Kind::kFound) == 1);
            c.game.join(c.events[0].who);
            run(40);
        }
    }
    bool isSame() const {
        // One copy can be some frames behind another.
        return std::all_of(copies.begin(), copies.end(), [&](const auto &c) {
            return !c->running || !c->game.isStarted() || c->game.framesApart() == 0;
        });
    }
};

bool dropSome(const net::Address &, const net::Address &, size_t index) {
    return index % 7 == 1 || index % 11 == 3;
}

void testAlone(const std::filesystem::path &) {
    Copy c(nullptr);
    c.game.host("Ann", "Alone", 4);
    c.update(0);
    CHECK(c.game.isHost() && c.game.me() == 1 && c.count(Kind::kJoined) == 1 && !c.game.isStarted());
    c.frame();
    CHECK(c.game.frame() == 0);
    c.game.askNumber("Key", 5);
    c.game.setNumber("Key", 6);
    c.update(31);
    CHECK(c.count(Kind::kAskNumber) == 1 && c.count(Kind::kChanged) == 1 && c.game.agreed().numbers.at("Key") == 6);
    c.game.start(3);
    c.frame();
    CHECK(c.game.isStarted() && c.game.frame() == 1);
    c.game.order({1, 2});
    c.game.setNumber("Key", 7);
    CHECK(c.game.agreed().numbers.at("Key") == 6);
    c.frame();
    CHECK(c.orders == 1 && c.game.agreed().numbers.at("Key") == 7 && !c.game.isWaiting());
    c.game.leave();
    CHECK(!c.game.isIn() && !c.game.isStarted());
}

void testJoining(const std::filesystem::path &) {
    Room room;
    room.network->setDropFilter(dropSome);
    room.gather(3);
    Copy &host = *room.copies[0];
    Copy &second = *room.copies[1];
    Copy &third = *room.copies[2];
    for (const auto &c : room.copies) {
        CHECK(c->game.isIn() && c->game.agreed().players.size() == 3 && c->game.agreed().name == "A game");
        CHECK(c->count(Kind::kJoined) == 3 && !c->game.isSkewed());
    }
    CHECK(third.game.me() == 3 && third.game.player(3)->slot == 2 && third.game.playerIn(1)->name == "Player 1");

    // A player asks, and the host's scripts say what's to be.
    second.game.askNumber("Map", 4);
    second.game.setNumber("Map", 9);
    room.run(20);
    CHECK(host.count(Kind::kAskNumber) == 1 && host.events.back().who == 2 && host.events.back().number == 4);
    host.game.setNumber("Map", 4);
    host.game.setText("Words", std::string(5000, 'x'));
    room.run(60);
    CHECK(third.game.agreed().numbers.at("Map") == 4 && third.game.agreed().texts.at("Words").size() == 5000);
    CHECK(third.events.back().kind == Kind::kChanged);

    second.game.chat(3, "hello");
    room.run(40);
    CHECK(third.events.back().kind == Kind::kChat && third.events.back().who == 2 &&
          third.events.back().text == "hello");
    CHECK(host.count(Kind::kChat) == 0);

    // A fifth finds no room, and one with other files is let in, but told of.
    host.game.setOpen(3, false);
    Copy &late = room.add(8);
    late.game.search("Late", {{0x7f000001, NetGame::kFirstPort}});
    room.run(40);
    CHECK(late.count(Kind::kFound) == 1);
    late.game.join(late.events[0].who);
    room.run(40);
    CHECK(!late.game.isIn());
    host.game.setOpen(3, true);
    late.game.join(late.events[0].who);
    room.run(40);
    CHECK(late.game.isIn() && late.game.isSkewed() && host.game.isSkewed());

    third.game.leave();
    room.run(40);
    CHECK(host.count(Kind::kLeft) == 1 && second.count(Kind::kLeft) == 1 && !host.game.player(3));
    host.game.leave();
    room.run(40);
    CHECK(second.count(Kind::kEnded) == 1 && !second.game.isIn() && !late.game.isIn());
}

void testPlaying(const std::filesystem::path &) {
    Room room;
    room.network->setDropFilter(dropSome);
    room.gather(4);
    room.copies[0]->game.start(99);
    room.run(40);
    for (const auto &c : room.copies)
        CHECK(c->game.isStarted() && c->count(Kind::kStarted) == 1);
    size_t given = 0;
    for (int i = 0; i < 200; ++i) {
        for (size_t k = 0; k < room.copies.size(); ++k)
            if ((i + int(k)) % 3 == 0) {
                room.copies[k]->game.order({uint8_t(i), uint8_t(k)});
                ++given;
            }
        room.run(4);
    }
    // One that stops holds the others up, and then they go on.
    Copy &slow = *room.copies[2];
    slow.running = false;
    room.run(200);
    CHECK(room.copies[0]->game.isWaiting() && room.copies[1]->game.isWaiting());
    CHECK(room.copies[0]->game.frame() <= slow.game.frame() + 3 * NetGame::kMostAhead);
    CHECK(room.copies[0]->game.quietMs(3) > 5000);
    slow.running = true;
    room.run(200);
    CHECK(!room.copies[0]->game.isWaiting());
    for (const auto &c : room.copies)
        CHECK(c->orders == given);
    CHECK(room.isSame());

    // One that plays otherwise is found out.
    slow.sum += 1;
    room.run(40);
    for (const auto &c : room.copies)
        CHECK(c->game.framesApart() > 0 && c->game.apartLast() == 1);
}

void testHostGoing(const std::filesystem::path &) {
    for (const bool says : {true, false}) {
        Room room;
        room.network->setDropFilter(dropSome);
        room.gather(4);
        room.copies[0]->game.start(1);
        room.run(40);
        size_t given = 0;
        const auto play = [&](int frames) {
            for (int i = 0; i < frames; ++i) {
                for (size_t k = 1; k < room.copies.size(); ++k)
                    if (room.copies[k]->running) {
                        room.copies[k]->game.order({uint8_t(i), uint8_t(k)});
                        ++given;
                    }
                room.run(4);
            }
        };
        play(20);
        if (says)
            room.copies[0]->game.leave();
        else
            room.copies[0]->running = false;
        play(30);
        room.run(says ? 200 : 2000);
        for (size_t k = 1; k < room.copies.size(); ++k) {
            const Copy &c = *room.copies[k];
            CHECK(c.game.isStarted() && c.game.agreed().host == 2 && c.game.agreed().players.size() == 3);
            CHECK(c.count(says ? Kind::kLeft : Kind::kVanished) == 1 && !c.game.isWaiting());
            // None is lost, and none done twice.
            CHECK(c.orders == given);
        }
        CHECK(room.copies[1]->game.isHost() && room.isSame());

        // The new host puts one out, and then goes too.
        room.copies[1]->game.eject(4);
        room.run(40);
        CHECK(room.copies[3]->count(Kind::kEnded) == 1 && !room.copies[3]->game.isIn());
        CHECK(room.copies[2]->count(Kind::kEjected) == 1);
        room.copies[1]->game.leave();
        room.run(40);
        const uint32_t frame = room.copies[2]->game.frame();
        room.run(40);
        CHECK(room.copies[2]->game.isHost() && room.copies[2]->game.frame() >= frame + 9);
    }
}

void testJunk(const std::filesystem::path &) {
    Room room;
    room.gather(2);
    room.copies[0]->game.start(1);
    room.run(40);
    const auto stranger = room.network->open(0);
    uint32_t random = 1;
    for (int i = 0; i < 2000; ++i) {
        Bytes data(size_t(i % 90));
        for (uint8_t &b : data)
            b = uint8_t((random = random * 69069 + 1) >> 24);
        if (data.size() > 5 && i % 2) {
            const Bytes start = {'R', 'C', 'F', '1', uint8_t(i % 7)};
            std::copy(start.begin(), start.end(), data.begin());
        }
        stranger->send({0x7f000001, NetGame::kFirstPort}, data);
    }
    room.run(80);
    CHECK(room.copies[0]->game.agreed().players.size() == 2 && room.copies[1]->game.frame() > 10 && room.isSame());
}

const reluva::test::Suite kSuite("gamepp.unit.net_game", {{"alone", testAlone},
                                                          {"joining", testJoining},
                                                          {"playing", testPlaying},
                                                          {"host_going", testHostGoing},
                                                          {"junk", testJunk}});

} // namespace
