// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"
#include "emulation/x86/win32.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

/**
 * WSOCK32, Windows Sockets 1.1, by ordinal, on the network it's given. TCP
 * and UDP over IPv4, and IPX datagrams carried over UDP: an IPX node is an
 * IPv4 address (its first four bytes), an IPX socket number a UDP port, and
 * the broadcast node (all FF) a UDP broadcast. A blocked call lets the
 * program's other threads run while it waits. See docs/common/x86/winsock.md.
 */
class Winsock {
public:
    struct Options {
        /** The network the program's sockets use; none if null, and then WSAStartup fails. */
        std::shared_ptr<net::Sockets> sockets;
        /**
         * The address the sockets are given wherever the program asks for
         * any (0: as asked), for copies on one machine to have one each
         * (127.0.0.2, 127.0.0.3...).
         */
        uint32_t address = 0;
        /** Where broadcasts go instead of 255.255.255.255 (empty: there). */
        std::vector<uint32_t> broadcastTo;
        /**
         * A file to write each message sent or received to, as a line: the
         * program's milliseconds, > or < (x: lost by `drop`), the socket,
         * the peer, the length and the bytes in hex (empty: none).
         */
        std::string log;
        /**
         * Every drop-th packet sent from the program's millisecond dropFrom
         * until dropTo (0: to the end) is lost, to see its resends (0:
         * none): a datagram goes nowhere, a TCP send fails with
         * WSAEWOULDBLOCK, as when the socket's buffer is full.
         */
        uint32_t drop = 0;
        uint32_t dropFrom = 0;
        uint32_t dropTo = 0;
        /** Told of each socket opened, bound and connected, if set. */
        std::function<void(const std::string &)> say;
    };
    /** Gives the program one of the library's functions: its ordinal ("#23"), arguments and code. */
    using Provide = std::function<void(const char *name, int arguments, std::function<uint32_t(Cpu &)> function)>;

    /**
     * Provides the library to `process`, by `provide` if given; it has to
     * outlive its use.
     */
    Winsock(Win32Process &process, Options options, const Provide &provide = {});
    ~Winsock();
    Winsock(const Winsock &) = delete;
    Winsock &operator=(const Winsock &) = delete;

    /** Whether the program has a socket open. From any thread. */
    bool inUse() const { return _open != 0; }

    /** For another link to share the log and the loss of packets with. */
    ///@{
    void logTraffic(bool sent, uint32_t handle, const net::Address &peer, const uint8_t *data, size_t size,
                    bool dropped = false);
    /** Counts a packet sent: whether it's one to lose. */
    bool dropOutgoing();
    ///@}

private:
    /** One of the program's sockets, by its handle in _handles. */
    struct Socket {
        int socket = -1;
        bool stream = false;
        bool nonBlocking = false;
        bool bound = false;
        bool ipx = false;
    };

    void provideAll(const Provide &provide);

    Win32Process &_process;
    Options _options;
    std::map<uint32_t, Socket> _handles;
    std::atomic<size_t> _open{0}; // how many are in _handles
    uint32_t _nextHandle = 0x100;
    std::map<uint32_t, uint32_t> _lastError; // by thread
    bool _started = false;
    std::FILE *_log = nullptr;
    uint64_t _sent = 0;   // packets since dropFrom
    uint32_t _buffer = 0; // inet_ntoa's and gethostbyname's results
};

/**
 * The addresses in a list of machines, by address or name, with commas
 * between: for Options::broadcastTo. One that can't be found is left out.
 */
std::vector<uint32_t> machineAddresses(net::Sockets &sockets, const std::string &list);

} // namespace reluva::x86
