// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace reluva::nightfire {

/**
 * Sockets on a machine with no network, for the engine's Winsock start-up
 * in single player (WSAStartup succeeds, sockets are made and bound) with
 * nothing reaching a real one: datagrams sent are lost, nothing arrives,
 * connections are refused, and only this machine's own name and
 * "localhost" are found, at 127.0.0.1.
 */
class OfflineNetwork : public net::Sockets {
public:
    int open(Type type) override;
    void close(int s) override;
    Result bind(int s, const net::Address &at) override;
    Result listen(int s, int backlog) override;
    Result accept(int s, int &accepted, net::Address &from) override;
    Result connect(int s, const net::Address &to) override;
    Result send(int s, const uint8_t *data, size_t size, size_t &done) override;
    Result receive(int s, uint8_t *data, size_t size, size_t &done, bool peek) override;
    Result sendTo(int s, const net::Address &to, const uint8_t *data, size_t size) override;
    Result receiveFrom(int s, uint8_t *data, size_t size, size_t &done, net::Address &from, bool peek) override;
    Result setOption(int s, Option option, int value) override;
    Result shutdown(int s, int how) override;
    Result localAddress(int s, net::Address &out) override;
    Result peerAddress(int s, net::Address &out) override;
    Result pending(int s, uint32_t &bytes) override;
    Ready ready(int s, int timeoutMs) override;
    std::string hostName() override;
    bool resolve(const std::string &name, uint32_t &ip) override;

    /** The datagrams and bytes the program tried to send, all lost. */
    ///@{
    size_t datagramsLost() const { return _datagrams; }
    size_t bytesLost() const { return _bytes; }
    ///@}

private:
    struct Socket {
        Type type = kDatagram;
        net::Address local;
    };
    std::map<int, Socket> _sockets;
    int _next = 1;
    uint16_t _nextPort = 49152; // the first of the ports given out for port 0
    size_t _datagrams = 0;
    size_t _bytes = 0;
    Socket *find(int s);
};

} // namespace reluva::nightfire
