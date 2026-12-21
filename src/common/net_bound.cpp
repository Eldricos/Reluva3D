// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/net_bound.h"

#include <utility>

namespace reluva::net {

BoundSockets::BoundSockets(std::shared_ptr<Sockets> inner, uint32_t address, std::vector<uint32_t> broadcasts)
    : _inner(std::move(inner)), _address(address), _broadcasts(std::move(broadcasts)) {
}

int BoundSockets::open(Type type) {
    return _inner->open(type);
}

void BoundSockets::close(int s) {
    {
        const std::lock_guard lock(_mutex);
        _bound.erase(s);
    }
    _inner->close(s);
}

Sockets::Result BoundSockets::bind(int s, const Address &at) {
    const Result result = _inner->bind(s, {at.ip ? at.ip : _address, at.port});
    if (result == kOk) {
        const std::lock_guard lock(_mutex);
        _bound.insert(s);
    }
    return result;
}

void BoundSockets::bindFirst(int s) {
    {
        const std::lock_guard lock(_mutex);
        if (_bound.contains(s))
            return;
    }
    bind(s, {_address, 0});
}

Sockets::Result BoundSockets::listen(int s, int backlog) {
    bindFirst(s);
    return _inner->listen(s, backlog);
}

Sockets::Result BoundSockets::accept(int s, int &accepted, Address &from) {
    return _inner->accept(s, accepted, from);
}

Sockets::Result BoundSockets::connect(int s, const Address &to) {
    bindFirst(s);
    return _inner->connect(s, to);
}

Sockets::Result BoundSockets::send(int s, const uint8_t *data, size_t size, size_t &done) {
    return _inner->send(s, data, size, done);
}

Sockets::Result BoundSockets::receive(int s, uint8_t *data, size_t size, size_t &done, bool peek) {
    return _inner->receive(s, data, size, done, peek);
}

Sockets::Result BoundSockets::sendTo(int s, const Address &to, const uint8_t *data, size_t size) {
    bindFirst(s);
    if (to.ip != Address::broadcast(0).ip)
        return _inner->sendTo(s, to, data, size);
    // Sent if it reached any of them, as a broadcast is.
    Result result = kUnreachable;
    for (const uint32_t ip : _broadcasts)
        if (_inner->sendTo(s, {ip, to.port}, data, size) == kOk)
            result = kOk;
    return result;
}

Sockets::Result BoundSockets::receiveFrom(int s, uint8_t *data, size_t size, size_t &done, Address &from, bool peek) {
    return _inner->receiveFrom(s, data, size, done, from, peek);
}

Sockets::Result BoundSockets::setOption(int s, Option option, int value) {
    return _inner->setOption(s, option, value);
}

Sockets::Result BoundSockets::shutdown(int s, int how) {
    return _inner->shutdown(s, how);
}

Sockets::Result BoundSockets::localAddress(int s, Address &out) {
    return _inner->localAddress(s, out);
}

Sockets::Result BoundSockets::peerAddress(int s, Address &out) {
    return _inner->peerAddress(s, out);
}

Sockets::Result BoundSockets::pending(int s, uint32_t &bytes) {
    return _inner->pending(s, bytes);
}

Sockets::Ready BoundSockets::ready(int s, int timeoutMs) {
    return _inner->ready(s, timeoutMs);
}

std::string BoundSockets::hostName() {
    return _inner->hostName();
}

bool BoundSockets::resolve(const std::string &name, uint32_t &ip) {
    return _inner->resolve(name, ip);
}

namespace {

class SocketsUdp : public UdpSocket {
public:
    SocketsUdp(std::shared_ptr<Sockets> sockets, int s, uint16_t port)
        : _sockets(std::move(sockets)), _s(s), _port(port) {}
    ~SocketsUdp() override { _sockets->close(_s); }
    SocketsUdp(const SocketsUdp &) = delete;
    SocketsUdp &operator=(const SocketsUdp &) = delete;

    uint16_t port() const override { return _port; }
    bool send(const Address &to, const std::vector<uint8_t> &data) override {
        return _sockets->sendTo(_s, to, data.data(), data.size()) == Sockets::kOk;
    }
    bool receive(Address &from, std::vector<uint8_t> &data) override {
        // The largest datagram IPv4 carries.
        data.resize(65536);
        size_t done = 0;
        if (_sockets->receiveFrom(_s, data.data(), data.size(), done, from, false) != Sockets::kOk)
            return false;
        data.resize(done);
        return true;
    }

private:
    std::shared_ptr<Sockets> _sockets;
    int _s;
    uint16_t _port;
};

} // namespace

std::unique_ptr<UdpSocket> openSocketsUdp(std::shared_ptr<Sockets> sockets, uint16_t port, std::string &error) {
    const int s = sockets->open(Sockets::kDatagram);
    if (s < 0) {
        error = "No UDP socket";
        return nullptr;
    }
    Address at;
    if (sockets->setOption(s, Sockets::kBroadcast, 1) != Sockets::kOk || sockets->bind(s, {0, port}) != Sockets::kOk ||
        sockets->localAddress(s, at) != Sockets::kOk) {
        error = "UDP port " + std::to_string(port) + " can't be had";
        sockets->close(s);
        return nullptr;
    }
    return std::make_unique<SocketsUdp>(std::move(sockets), s, at.port);
}

} // namespace reluva::net
