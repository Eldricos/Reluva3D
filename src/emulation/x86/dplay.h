// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva {
class System;
}

namespace reluva::x86 {

/** The UDP port a session's host listens on: DirectPlay's own TCP/IP port. */
constexpr uint16_t kDirectPlayPort = 47624;

/**
 * DirectPlay 4 and the interfaces before it (the DirectPlay COM class,
 * through CoCreateInstance or DPLAYX.dll's DirectPlayCreate), written from
 * the DirectX 5 and 6 documentation and SDK headers. It offers one
 * connection, TCP/IP, when it has a network: sessions are found on the
 * local network or at a given host, and played over Reluva's own protocol
 * on UDP (docs/common/x86/dplay.md), between copies of Reluva. Without a
 * network it offers none, as on a machine without one. It provides the
 * lobby too (its class, and DPLAYX.dll's DirectPlayLobbyCreateA and W): one
 * that tells the program no lobby started it, and makes and reads
 * DirectPlay addresses.
 */
class DirectPlay {
public:
    /**
     * Stands in for the class in `process`, wrapping its createComObject:
     * other classes still go to the one set before.
     */
    explicit DirectPlay(Win32Process &process);
    ~DirectPlay();

    /** Where the TCP/IP connection's sessions are played. */
    struct Network {
        /** A UDP socket on `port` (0: any), able to broadcast; null if it can't be had. */
        std::function<std::unique_ptr<net::UdpSocket>(uint16_t port)> open;
        /**
         * Where EnumSessions asks for sessions: a host's address, and the
         * local networks' broadcast addresses (their port kDirectPlayPort).
         * A connection whose address names a host asks there alone.
         */
        std::vector<net::Address> search;
        /** The address of a host named in a connection's address, not a.b.c.d; unset, none is found. */
        std::function<bool(const std::string &host, uint32_t &ip)> resolve;
        /** This machine's own addresses, as a program shows them for others to join. */
        std::vector<uint32_t> own;
    };
    /**
     * The machine's network: sessions looked for on the local networks and
     * on this machine. `sys` is called from the program's threads, and must
     * outlive what's returned.
     */
    static Network networkOf(System &sys);
    // Set before the program lists its connections; without `open` there's
    // no connection to offer.
    Network network;
    // Called while a call waits on the network (Open joining a session):
    // for a test to answer for the host. Unset, the thread sleeps a little.
    std::function<void()> waiting;
    // Told of each session made, joined, left or lost, and each player come
    // or gone, as a line; for tools.
    std::function<void(const std::string &line)> log;
    /** Datagrams sent and received. */
    struct Traffic {
        uint64_t sent = 0;
        uint64_t received = 0;
    };
    /** The datagrams every object made has sent and received so far. */
    Traffic traffic() const;

    /**
     * Answers what has arrived and resends what hasn't been acknowledged,
     * for each object the program has made. Calls to the objects do this
     * too; this is for when the program makes none for a while. It sets a
     * player's Win32 event when a message comes for it, so it's called
     * where the process's events may be set: on the program's turn (as
     * Win32Process::onSlice is), or from a process's one thread.
     */
    void update();
    /** Whether the program is in a session, by the last update(); from any thread. */
    bool inSession() const;

    struct State;

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
