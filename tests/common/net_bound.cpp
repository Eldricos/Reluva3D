// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for net::BoundSockets (net_bound.cpp), as two copies of a game on
// one machine have them: one on 127.0.0.2, the other on 127.0.0.3. macOS
// gives the machine 127.0.0.1 alone, so these don't run there.

#include "backends/networking/sockets/socket_net.h"
#include "common/net_bound.h"
#include "tests/support/test.h"

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using Result = net::Sockets::Result;

#ifndef __APPLE__
constexpr uint32_t kA = 0x7f000002;
constexpr uint32_t kB = 0x7f000003;

struct Pair {
    std::shared_ptr<net::Sockets> system = net::systemSockets();
    net::BoundSockets a{system, kA, {kB}};
    net::BoundSockets b{system, kB, {kA}};
};

// "Any" is the copy's own address; an address given is kept.
void testBind() {
    Pair p;
    const int s = p.a.open(net::Sockets::kDatagram);
    CHECK(p.a.bind(s, {0, 0}) == Result::kOk);
    net::Address at;
    CHECK(p.a.localAddress(s, at) == Result::kOk && at.ip == kA && at.port != 0);
    p.a.close(s);
    const int t = p.a.open(net::Sockets::kDatagram);
    CHECK(p.a.bind(t, {0x7f000001, 0}) == Result::kOk);
    CHECK(p.a.localAddress(t, at) == Result::kOk && at.ip == 0x7f000001);
    p.a.close(t);
}

// A datagram from a socket never bound comes from the copy's address, and
// one to everyone reaches the other copy.
void testDatagrams() {
    Pair p;
    const int to = p.b.open(net::Sockets::kDatagram);
    CHECK(p.b.bind(to, {0, 0}) == Result::kOk);
    net::Address atB;
    p.b.localAddress(to, atB);
    const int from = p.a.open(net::Sockets::kDatagram);
    CHECK(p.a.setOption(from, net::Sockets::kBroadcast, 1) == Result::kOk);
    const uint8_t data[3] = {1, 2, 3};
    CHECK(p.a.sendTo(from, atB, data, 3) == Result::kOk);
    CHECK(p.b.ready(to, 2000).read);
    uint8_t got[8] = {};
    size_t done = 0;
    net::Address sender;
    CHECK(p.b.receiveFrom(to, got, sizeof got, done, sender, false) == Result::kOk && done == 3 && sender.ip == kA);

    CHECK(p.a.sendTo(from, net::Address::broadcast(atB.port), data, 2) == Result::kOk);
    CHECK(p.b.ready(to, 2000).read);
    CHECK(p.b.receiveFrom(to, got, sizeof got, done, sender, false) == Result::kOk && done == 2 && sender.ip == kA);
    p.a.close(from);

    p.b.close(to);
}

// A listener never bound listens at its copy's address; a connection from
// a socket never bound comes from the other's.
void testStream() {
    Pair p;
    const int listener = p.a.open(net::Sockets::kStream);
    CHECK(p.a.listen(listener, 5) == Result::kOk);
    net::Address at;
    CHECK(p.a.localAddress(listener, at) == Result::kOk && at.ip == kA && at.port != 0);
    const int client = p.b.open(net::Sockets::kStream);
    const Result r = p.b.connect(client, at);
    CHECK(r == Result::kOk || r == Result::kInProgress);
    CHECK(p.a.ready(listener, 2000).read);
    int accepted = -1;
    net::Address from;
    CHECK(p.a.accept(listener, accepted, from) == Result::kOk && from.ip == kB);
    p.a.close(accepted);
    p.b.close(client);
    p.a.close(listener);
}

// What a game's own UDP (System::openUdp) is given: at the copy's address.
void testUdp() {
    Pair p;
    std::string error;
    auto shared = std::make_shared<net::BoundSockets>(p.system, kA, std::vector<uint32_t>{kB});
    auto a = net::openSocketsUdp(shared, 0, error);
    CHECK(a && error.empty() && a->port() != 0);
    auto other = std::make_shared<net::BoundSockets>(p.system, kB, std::vector<uint32_t>{kA});
    auto b = net::openSocketsUdp(other, 0, error);
    CHECK(b != nullptr);
    CHECK(b->send({kA, a->port()}, {7, 8}));
    std::vector<uint8_t> got;
    net::Address from;
    bool heard = false;
    for (int i = 0; i < 200 && !heard; ++i) {
        heard = a->receive(from, got);
        if (!heard)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(heard && got.size() == 2 && from.ip == kB && from.port == b->port());
}
#endif

} // namespace

static const reluva::test::Suite kSuite("common.unit.net_bound",
                                        {
#ifndef __APPLE__
                                            {"bind", [](const std::filesystem::path &) { testBind(); }},
                                            {"datagrams", [](const std::filesystem::path &) { testDatagrams(); }},
                                            {"stream", [](const std::filesystem::path &) { testStream(); }},
                                            {"udp", [](const std::filesystem::path &) { testUdp(); }},
#endif
                                        });
