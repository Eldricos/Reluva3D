// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for the system's sockets as net::Sockets (socket_net.cpp), on the
// machine's loopback: a TCP connection made, used and ended, a connection
// refused, and UDP datagrams.

#include "backends/networking/sockets/socket_net.h"
#include "tests/support/test.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <thread>

namespace {

using namespace reluva;
using Result = net::Sockets::Result;

namespace {

constexpr uint32_t kLoopback = 0x7f000001;

// Whether there's something to read within two seconds. ready() alone returns
// at once for a socket that can be written to, and macOS's loopback delivers
// a little after the send.
bool readable(net::Sockets &s, int socket) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (!s.ready(socket).read) {
        if (std::chrono::steady_clock::now() >= end)
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

void testStream(net::Sockets &s) {
    const int listener = s.open(net::Sockets::kStream);
    CHECK(listener >= 0);
    CHECK(s.bind(listener, {kLoopback, 0}) == Result::kOk);
    CHECK(s.listen(listener, 5) == Result::kOk);
    net::Address at;
    CHECK(s.localAddress(listener, at) == Result::kOk && at.ip == kLoopback && at.port != 0);
    int accepted = -1;
    net::Address from;
    CHECK(s.accept(listener, accepted, from) == Result::kWouldBlock); // nobody yet

    // A connection, under way until the socket's writable.
    const int client = s.open(net::Sockets::kStream);
    const Result r = s.connect(client, at);
    CHECK(r == Result::kOk || r == Result::kInProgress);
    CHECK(s.ready(client, 2000).write);
    CHECK(s.ready(listener, 2000).read);
    CHECK(s.accept(listener, accepted, from) == Result::kOk && accepted >= 0 && from.ip == kLoopback);
    net::Address peer;
    CHECK(s.peerAddress(client, peer) == Result::kOk && peer == at);

    // Bytes one way: peeked, then read; nothing more until more come.
    const uint8_t hello[5] = {'h', 'e', 'l', 'l', 'o'};
    size_t done = 0;
    CHECK(s.send(client, hello, 5, done) == Result::kOk && done == 5);
    CHECK(readable(s, accepted));
    uint32_t pending = 0;
    CHECK(s.pending(accepted, pending) == Result::kOk && pending == 5);
    uint8_t got[16] = {};
    CHECK(s.receive(accepted, got, 2, done, true) == Result::kOk && done == 2 && got[0] == 'h');
    CHECK(s.receive(accepted, got, sizeof got, done, false) == Result::kOk && done == 5 &&
          std::memcmp(got, hello, 5) == 0);
    CHECK(s.receive(accepted, got, sizeof got, done, false) == Result::kWouldBlock);

    // The client goes: the other end reads 0 bytes, the end.
    s.close(client);
    CHECK(readable(s, accepted));
    CHECK(s.receive(accepted, got, sizeof got, done, false) == Result::kOk && done == 0);
    s.close(accepted);
    s.close(listener);
    CHECK(s.send(listener, hello, 5, done) == Result::kInvalid); // closed: no longer a socket

    // Nothing listening: refused, as ready() shows.
    const int lonely = s.open(net::Sockets::kStream);
    const Result c = s.connect(lonely, at);
    if (c == Result::kInProgress) {
        // Windows tries a refused connect again before giving up, about two
        // seconds in all, so this waits longer than that.
        bool failed = false;
        for (int i = 0; i < 10 && !failed; ++i)
            failed = s.ready(lonely, 1000).failed;
        CHECK(failed);
    } else {
        CHECK(c == Result::kRefused);
    }
    s.close(lonely);
}

void testDatagrams(net::Sockets &s) {
    const int a = s.open(net::Sockets::kDatagram);
    const int b = s.open(net::Sockets::kDatagram);
    CHECK(s.bind(a, {kLoopback, 0}) == Result::kOk && s.bind(b, {kLoopback, 0}) == Result::kOk);
    CHECK(s.setOption(a, net::Sockets::kBroadcast, 1) == Result::kOk);
    net::Address atB;
    s.localAddress(b, atB);
    const uint8_t data[3] = {1, 2, 3};
    CHECK(s.sendTo(a, atB, data, 3) == Result::kOk);
    CHECK(readable(s, b));
    uint8_t got[8] = {};
    size_t done = 0;
    net::Address from;
    net::Address atA;
    s.localAddress(a, atA);
    CHECK(s.receiveFrom(b, got, sizeof got, done, from, false) == Result::kOk && done == 3 && got[2] == 3 &&
          from == atA);
    CHECK(s.receiveFrom(b, got, sizeof got, done, from, false) == Result::kWouldBlock);
    s.close(a);
    s.close(b);
}

} // namespace

static void runAll() {
    auto sockets = net::systemSockets();
    testStream(*sockets);
    testDatagrams(*sockets);
    uint32_t ip = 0;
    CHECK(sockets->resolve("127.0.0.1", ip) && ip == kLoopback);
    CHECK(!sockets->hostName().empty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.sockets",
                                        {
                                            {"all", [](const std::filesystem::path &) { runAll(); }},
                                        });
