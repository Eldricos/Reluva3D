// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nightfire/host/offline_network.h"

#include "common/fs.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace reluva::nightfire {

namespace {

constexpr uint32_t kLoopback = 0x7f000001; // 127.0.0.1
constexpr const char *kHostName = "reluva";

} // namespace

OfflineNetwork::Socket *OfflineNetwork::find(int s) {
    auto it = _sockets.find(s);
    return it == _sockets.end() ? nullptr : &it->second;
}

int OfflineNetwork::open(Type type) {
    const int s = _next++;
    _sockets[s].type = type;
    return s;
}

void OfflineNetwork::close(int s) {
    _sockets.erase(s);
}

net::Sockets::Result OfflineNetwork::bind(int s, const net::Address &at) {
    Socket *socket = find(s);
    if (!socket)
        return kInvalid;
    if (at.ip && at.ip != kLoopback)
        return kAddressNotAvailable; // no interface has it
    for (const auto &[other, bound] : _sockets)
        if (other != s && at.port && bound.local.port == at.port && bound.type == socket->type)
            return kAddressInUse;
    socket->local = {at.ip, at.port ? at.port : _nextPort++};
    return kOk;
}

net::Sockets::Result OfflineNetwork::listen(int s, int) {
    return find(s) ? kOk : kInvalid;
}

net::Sockets::Result OfflineNetwork::accept(int s, int &, net::Address &) {
    return find(s) ? kWouldBlock : kInvalid;
}

net::Sockets::Result OfflineNetwork::connect(int s, const net::Address &) {
    return find(s) ? kRefused : kInvalid;
}

net::Sockets::Result OfflineNetwork::send(int s, const uint8_t *, size_t, size_t &done) {
    done = 0;
    return find(s) ? kNotConnected : kInvalid;
}

net::Sockets::Result OfflineNetwork::receive(int s, uint8_t *, size_t, size_t &done, bool) {
    done = 0;
    return find(s) ? kNotConnected : kInvalid;
}

net::Sockets::Result OfflineNetwork::sendTo(int s, const net::Address &, const uint8_t *, size_t size) {
    Socket *socket = find(s);
    if (!socket)
        return kInvalid;
    if (!socket->local.port)
        socket->local.port = _nextPort++; // bound on its first send, as BSD sockets are
    ++_datagrams;
    _bytes += size;
    return kOk;
}

net::Sockets::Result OfflineNetwork::receiveFrom(int s, uint8_t *, size_t, size_t &done, net::Address &, bool) {
    done = 0;
    return find(s) ? kWouldBlock : kInvalid;
}

net::Sockets::Result OfflineNetwork::setOption(int s, Option, int) {
    return find(s) ? kOk : kInvalid;
}

net::Sockets::Result OfflineNetwork::shutdown(int s, int) {
    return find(s) ? kNotConnected : kInvalid;
}

net::Sockets::Result OfflineNetwork::localAddress(int s, net::Address &out) {
    const Socket *socket = find(s);
    if (!socket)
        return kInvalid;
    out = socket->local;
    return kOk;
}

net::Sockets::Result OfflineNetwork::peerAddress(int s, net::Address &) {
    return find(s) ? kNotConnected : kInvalid;
}

net::Sockets::Result OfflineNetwork::pending(int s, uint32_t &bytes) {
    bytes = 0;
    return find(s) ? kOk : kInvalid;
}

net::Sockets::Ready OfflineNetwork::ready(int s, int) {
    Ready r;
    if (const Socket *socket = find(s))
        r.write = socket->type == kDatagram; // a datagram can always be sent, and lost
    else
        r.failed = true, r.why = kInvalid;
    return r;
}

std::string OfflineNetwork::hostName() {
    return kHostName;
}

bool OfflineNetwork::resolve(const std::string &name, uint32_t &ip) {
    if (fs::toLower(name) != kHostName && fs::toLower(name) != "localhost")
        return false;
    ip = kLoopback;
    return true;
}

} // namespace reluva::nightfire
