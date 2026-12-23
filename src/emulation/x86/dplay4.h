// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/dplay_session.h"
#include "emulation/x86/win32.h"

#include <memory>

namespace reluva::x86 {

/**
 * DirectPlay of DirectX 6 (DPLAYX.dll: DirectPlayCreate, DirectPlayEnumerate,
 * DirectPlayLobbyCreate, and the two classes through CoCreateInstance) for
 * programs run in the emulator (docs/common/x86/dplay4.md), written from the
 * SDK's documentation. The lobby says the program wasn't started by one;
 * DirectPlay addresses are built and read as documented. Without a
 * network, no connection or session is found and none can be made; on
 * one, the TCP/IP and IPX service providers find each other's sessions,
 * players, groups and messages, over UDP (dplay_session.h), as the
 * original's do, so a copy of Reluva can play with the original
 * program. For DirectX 6's programs (LEGO Loco's); DirectPlay (dplay.h) is
 * DirectX 5's, over Reluva's own protocol. A process has one or the other.
 */
class DirectPlay4 {
public:
    /**
     * The network the DirectPlay objects play on: the UDP sockets they're
     * given, where a search goes, and where hosts listen
     * (dplay::Transport). Shared by the programs that play together.
     */
    struct Network : dplay::Transport {
        /**
         * One in memory, for programs in one Reluva process: its sockets
         * reach only each other (net::LoopbackNetwork).
         */
        static std::shared_ptr<Network> inMemory();
    };

    /**
     * Stands in for DPLAYX.dll in `process`, and for its classes in
     * CoCreateInstance, wrapping its createComObject.
     */
    explicit DirectPlay4(Win32Process &process);
    ~DirectPlay4();

    // The network the program plays on, set before it looks for one;
    // none, and it finds no service provider that can connect.
    std::shared_ptr<Network> network;

    /** What the program's DirectPlay has done, for a report. */
    struct Summary {
        bool hosted = false;          ///< it hosted a session
        bool joined = false;          ///< it joined one
        uint32_t players = 0;         ///< the most players its session has had at once
        uint64_t sent = 0;            ///< the program's messages sent
        uint64_t received = 0;        ///< and received (not DirectPlay's own)
        uint32_t largestSent = 0;     ///< the longest of them sent, in bytes
        uint32_t largestReceived = 0; ///< and received
    };
    /** What it's done so far. */
    Summary summary() const;
    /**
     * Whether it's in a session now, hosted or joined: one that the other
     * players' copies go on with. Any thread.
     */
    bool inSession() const;

    struct State;

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
