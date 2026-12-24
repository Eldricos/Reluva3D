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

namespace reluva::x86 {

/**
 * Windows Sockets, 1.1 (WSOCK32.dll) and 2.2 (WS2_32.dll), for programs
 * that use the network themselves: TCP and UDP over IPv4, and IPX's
 * datagrams carried over UDP, on the sockets it's given
 * (docs/common/x86/winsock.md). Only what the program asks for
 * goes over the network.
 */
class Winsock {
public:
    /**
     * Stands in for both DLLs in `process`. Without a `network`, WSAStartup
     * says that there's none, as on a machine without one.
     */
    Winsock(Win32Process &process, std::shared_ptr<net::Sockets> network);
    ~Winsock();

    // This machine's address as the program is told it; 0: the one the
    // network says it's reached by. IPX's sockets are bound to it, for
    // copies on one machine to have one each.
    uint32_t address = 0;
    // Where a datagram to 255.255.255.255 goes instead: each network's
    // broadcast address, on a machine with several (empty: there).
    std::vector<uint32_t> broadcastTo;
    // IPX alone: no TCP or UDP of the program's own, and no other machine's
    // name looked up.
    bool ipxOnly = false;
    // Called while a call waits and the process has no host threads: for a
    // test to be the other end. Each call counts as a millisecond. Unset,
    // the thread sleeps a little.
    std::function<void()> waiting;
    // Told of sockets made, bound and connected, names looked up, and what
    // was asked for that isn't there, as a line; for tools.
    std::function<void(const std::string &line)> log;

    /**
     * Posts the messages, sets the events and finishes the overlapped calls
     * whose time has come. The process does it whenever the program waits or
     * looks for messages.
     */
    void update();

    /** Whether the program has any socket open. On the program's thread. */
    bool inUse() const;

    struct State;

private:
    std::shared_ptr<State> _s;
};

} // namespace reluva::x86
