// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

class Cpu;
class Win32Process;

/** WSOCK32: Windows Sockets 1.1, IPX's datagrams carried over UDP (docs/common/x86/winsock.md). */
class Winsock {
public:
    /** The network, and what's done with what goes over it. */
    struct Options {
        /** The network the program's sockets use; without one, WSAStartup fails. */
        std::shared_ptr<net::Sockets> sockets;
        /**
         * The address its sockets are given wherever it asks for any (0: as
         * asked), for copies on one machine to have one each.
         */
        uint32_t address = 0;
        /** Where its broadcasts go instead of 255.255.255.255 (empty: there). */
        std::vector<uint32_t> broadcastTo;
        /** IPX alone: no TCP or UDP of the program's own, and no names looked up. */
        bool ipxOnly = false;
        /** Told each call of note, in words. */
        std::function<void(const std::string &line)> log;
        /** Told of each message sent or received; `dropped` if `drop` lost it. */
        std::function<void(bool sent, uint32_t handle, const net::Address &peer, const uint8_t *data, size_t size,
                           bool dropped)>
            traffic;
        /** Whether to lose the message about to be sent, as a bad network would. */
        std::function<bool()> drop;
    };
    /** How a function is supplied to the program: it returns EAX, `args` 32-bit arguments popped. */
    using Provide = std::function<void(const char *dll, const char *name, int args, std::function<uint32_t(Cpu &)>)>;

    /**
     * Supplies the functions to `process`, by ordinal ("#23").
     * @param provide Supplies each instead of Win32Process::provide.
     */
    Winsock(Win32Process &process, Options options, const Provide &provide = {});
    /** Closes the sockets the program left open. */
    ~Winsock();

    /** Whether the program has any socket open. On the program's thread. */
    bool inUse() const;

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
