// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace reluva::net {

/**
 * Sockets kept to one of the machine's addresses, so two copies of a game
 * can play each other on one machine (127.0.0.2 and 127.0.0.3), as two
 * machines would: what would be bound to every interface is bound to
 * `address`, a socket used before it's bound is bound there first, and a
 * broadcast (255.255.255.255) goes to each of `broadcasts`.
 */
class BoundSockets : public Sockets {
public:
    BoundSockets(std::shared_ptr<Sockets> inner, uint32_t address, std::vector<uint32_t> broadcasts);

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
    Ready ready(int s, int timeoutMs) override;
    std::string hostName() override;
    bool resolve(const std::string &name, uint32_t &ip) override;

    /** The address it binds to, and where its broadcasts go. */
    ///@{
    uint32_t address() const { return _address; }
    const std::vector<uint32_t> &broadcasts() const { return _broadcasts; }
    ///@}

private:
    // Binds `s` to the address, any port, unless it's bound.
    void bindFirst(int s);

    std::shared_ptr<Sockets> _inner;
    uint32_t _address;
    std::vector<uint32_t> _broadcasts;
    // Games call from threads of their own.
    std::mutex _mutex;
    std::set<int> _bound;
};

/**
 * A UDP socket on `sockets` at `port` (0: any), able to broadcast; null,
 * with the reason in `error`, if it can't be had.
 */
std::unique_ptr<UdpSocket> openSocketsUdp(std::shared_ptr<Sockets> sockets, uint16_t port, std::string &error);

} // namespace reluva::net
