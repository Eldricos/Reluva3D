// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace reluva::net {

/**
 * Sockets as a PC with its network software and no network card has them:
 * they reach each other, in memory, at 127.0.0.1 and the machine's own
 * name, and no other address (kUnreachable; a name, not found). For a
 * game that won't start without its network, or talks to its own server
 * through it, where the player gave no network (docs/common/x86/winsock.md).
 * Safe from several threads.
 */
class LocalSockets : public Sockets {
public:
    /** The machine's name, as hostName() gives it. */
    static constexpr const char *kHostName = "reluva";

    int open(Type type) override;
    void close(int s) override;
    Result bind(int s, const Address &at) override;
    Result listen(int s, int backlog) override;
    Result accept(int s, int &accepted, Address &from) override;
    Result connect(int s, const Address &to) override;
    Result send(int s, const uint8_t *data, size_t size, size_t &done) override;
    Result receive(int s, uint8_t *data, size_t size, size_t &done, bool peek) override;
    Result sendTo(int s, const Address &to, const uint8_t *data, size_t size) override;
    Result receiveFrom(int s, uint8_t *data, size_t size, size_t &done, Address &from, bool peek) override;
    Result setOption(int s, Option option, int value) override;
    Result shutdown(int s, int how) override;
    Result localAddress(int s, Address &out) override;
    Result peerAddress(int s, Address &out) override;
    Result pending(int s, uint32_t &bytes) override;
    Ready ready(int s, int timeoutMs = 0) override;
    std::string hostName() override { return kHostName; }
    bool resolve(const std::string &name, uint32_t &ip) override;

private:
    struct Socket {
        Type type = kDatagram;
        Address local;  // its port 0 till it's bound
        Address peer;   // a stream's other end
        int other = -1; // a connected stream's other socket
        bool listening = false;
        bool connected = false;
        bool sendShut = false;  // it said it sends no more
        bool peerGone = false;  // its other end closed or stopped sending
        bool broadcast = false; // SO_BROADCAST
        bool reuse = false;     // SO_REUSEADDR
        int backlog = 0;
        std::deque<int> waiting; // a listener's connections not yet accepted
        std::deque<std::pair<Address, std::vector<uint8_t>>> datagrams;
        std::deque<uint8_t> bytes; // a stream's received
    };
    Socket *find(int s);
    bool portTaken(Type type, uint16_t port, int except) const;
    uint16_t freePort(Type type) const;
    Ready readyLocked(int s);

    std::mutex _mutex;
    std::condition_variable _changed;
    std::map<int, Socket> _sockets;
    int _next = 1;
};

} // namespace reluva::net
