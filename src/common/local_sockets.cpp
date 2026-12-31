// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/local_sockets.h"

#include "common/text.h"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace reluva::net {

namespace {

constexpr uint32_t kLoopback = 0x7f000001;
// Where ports given out start, as Windows of the time gave them (1025 to 5000).
constexpr uint16_t kFirstFreePort = 1025;
constexpr uint16_t kLastFreePort = 5000;

bool own(uint32_t ip) {
    return ip >> 24 == 127;
}

} // namespace

LocalSockets::Socket *LocalSockets::find(int s) {
    const auto it = _sockets.find(s);
    return it == _sockets.end() ? nullptr : &it->second;
}

bool LocalSockets::portTaken(Type type, uint16_t port, int except) const {
    for (const auto &[n, o] : _sockets)
        if (n != except && o.type == type && o.local.port == port && !(o.reuse && _sockets.at(except).reuse))
            return true;
    return false;
}

uint16_t LocalSockets::freePort(Type type) const {
    for (uint16_t p = kFirstFreePort; p <= kLastFreePort; ++p) {
        bool taken = false;
        for (const auto &entry : _sockets)
            taken = taken || (entry.second.type == type && entry.second.local.port == p);
        if (!taken)
            return p;
    }
    return 0;
}

int LocalSockets::open(Type type) {
    std::lock_guard<std::mutex> lock(_mutex);
    const int s = _next++;
    _sockets[s].type = type;
    return s;
}

void LocalSockets::close(int s) {
    std::lock_guard<std::mutex> lock(_mutex);
    Socket *o = find(s);
    if (!o)
        return;
    if (Socket *other = find(o->other)) {
        other->peerGone = true;
        other->other = -1;
    }
    // Connections it never accepted go with it, their other ends told.
    for (const int w : o->waiting) {
        if (Socket *c = find(w); c)
            if (Socket *client = find(c->other)) {
                client->peerGone = true;
                client->other = -1;
            }
        _sockets.erase(w);
    }
    _sockets.erase(s);
    _changed.notify_all();
}

Sockets::Result LocalSockets::bind(int s, const Address &at) {
    std::lock_guard<std::mutex> lock(_mutex);
    Socket *o = find(s);
    if (!o || o->local.port)
        return kInvalid;
    if (at.ip != 0 && !own(at.ip))
        return kAddressNotAvailable;
    const uint16_t port = at.port ? at.port : freePort(o->type);
    if (!port)
        return kFailed;
    o->local = {at.ip, port};
    if (at.port && portTaken(o->type, port, s)) {
        o->local = {};
        return kAddressInUse;
    }
    return kOk;
}

Sockets::Result LocalSockets::listen(int s, int backlog) {
    std::lock_guard<std::mutex> lock(_mutex);
    Socket *o = find(s);
    if (!o || o->type != kStream || o->connected)
        return kInvalid;
    if (!o->local.port)
        o->local.port = freePort(kStream);
    o->listening = true;
    o->backlog = std::max(1, backlog);
    return kOk;
}

Sockets::Result LocalSockets::accept(int s, int &accepted, Address &from) {
    std::lock_guard<std::mutex> lock(_mutex);
    Socket *o = find(s);
    if (!o || !o->listening)
        return kInvalid;
    if (o->waiting.empty())
        return kWouldBlock;
    accepted = o->waiting.front();
    o->waiting.pop_front();
    from = _sockets[accepted].peer;
    return kOk;
}

Sockets::Result LocalSockets::connect(int s, const Address &to) {
    std::lock_guard<std::mutex> lock(_mutex);
    Socket *o = find(s);
    if (!o)
        return kInvalid;
    if (!own(to.ip))
        return kUnreachable;
    if (o->type == kDatagram) { // the address its sends go to, as BSD sockets'
        if (!o->local.port)
            o->local.port = freePort(kDatagram);
        o->peer = to;
        o->connected = true;
        return kOk;
    }
    if (o->connected || o->listening)
        return kInvalid;
    Socket *listener = nullptr;
    for (auto &[n, l] : _sockets)
        if (l.type == kStream && l.listening && l.local.port == to.port && (l.local.ip == 0 || l.local.ip == to.ip))
            listener = &l;
    if (!listener || int(listener->waiting.size()) >= listener->backlog)
        return kRefused;
    if (!o->local.port)
        o->local = {kLoopback, freePort(kStream)};
    const int server = _next++;
    Socket &end = _sockets[server];
    end.type = kStream;
    end.local = {to.ip, to.port};
    end.peer = {o->local.ip ? o->local.ip : kLoopback, o->local.port};
    end.connected = true;
    end.other = s;
    o->peer = to;
    o->connected = true;
    o->other = server;
    listener->waiting.push_back(server);
    _changed.notify_all();
    return kOk;
}

Sockets::Result LocalSockets::send(int s, const uint8_t *data, size_t size, size_t &done) {
    std::lock_guard<std::mutex> lock(_mutex);
    done = 0;
    Socket *o = find(s);
    if (!o)
        return kInvalid;
    if (o->type == kDatagram) {
        if (!o->connected)
            return kNotConnected;
        Socket *to = nullptr;
        for (auto &[n, d] : _sockets)
            if (d.type == kDatagram && d.local.port == o->peer.port && (d.local.ip == 0 || d.local.ip == o->peer.ip))
                to = &d;
        if (to)
            to->datagrams.emplace_back(Address{o->local.ip ? o->local.ip : kLoopback, o->local.port},
                                       std::vector<uint8_t>(data, data + size));
        done = size;
        _changed.notify_all();
        return kOk;
    }
    if (!o->connected)
        return kNotConnected;
    if (o->sendShut)
        return kFailed;
    Socket *other = find(o->other);
    if (!other)
        return kReset;
    other->bytes.insert(other->bytes.end(), data, data + size);
    done = size;
    _changed.notify_all();
    return kOk;
}

Sockets::Result LocalSockets::receive(int s, uint8_t *data, size_t size, size_t &done, bool peek) {
    std::lock_guard<std::mutex> lock(_mutex);
    done = 0;
    Socket *o = find(s);
    if (!o)
        return kInvalid;
    if (o->type == kDatagram) {
        if (o->datagrams.empty())
            return kWouldBlock;
        const std::vector<uint8_t> &d = o->datagrams.front().second;
        done = std::min(size, d.size());
        std::copy_n(d.begin(), done, data);
        if (!peek)
            o->datagrams.pop_front();
        return kOk;
    }
    if (!o->connected)
        return kNotConnected;
    if (o->bytes.empty())
        return o->peerGone ? kOk : kWouldBlock;
    done = std::min(size, o->bytes.size());
    std::copy_n(o->bytes.begin(), done, data);
    if (!peek)
        o->bytes.erase(o->bytes.begin(), o->bytes.begin() + std::ptrdiff_t(done));
    return kOk;
}

Sockets::Result LocalSockets::sendTo(int s, const Address &to, const uint8_t *data, size_t size) {
    std::lock_guard<std::mutex> lock(_mutex);
    Socket *o = find(s);
    if (!o || o->type != kDatagram)
        return kInvalid;
    // No card, no network for a broadcast or any other machine to be on.
    if (!own(to.ip))
        return kUnreachable;
    if (!o->local.port) {
        o->local.port = freePort(kDatagram);
        if (!o->local.port)
            return kFailed;
    }
    for (auto &[n, d] : _sockets)
        if (d.type == kDatagram && d.local.port == to.port && (d.local.ip == 0 || d.local.ip == to.ip)) {
            d.datagrams.emplace_back(Address{o->local.ip ? o->local.ip : kLoopback, o->local.port},
                                     std::vector<uint8_t>(data, data + size));
            break;
        }
    // One sent to a port nothing is bound to is lost, as UDP's are.
    _changed.notify_all();
    return kOk;
}

Sockets::Result LocalSockets::receiveFrom(int s, uint8_t *data, size_t size, size_t &done, Address &from, bool peek) {
    std::lock_guard<std::mutex> lock(_mutex);
    done = 0;
    Socket *o = find(s);
    if (!o)
        return kInvalid;
    if (o->type == kStream) {
        from = o->peer;
        if (o->bytes.empty())
            return o->peerGone ? kOk : o->connected ? kWouldBlock : kNotConnected;
        done = std::min(size, o->bytes.size());
        std::copy_n(o->bytes.begin(), done, data);
        if (!peek)
            o->bytes.erase(o->bytes.begin(), o->bytes.begin() + std::ptrdiff_t(done));
        return kOk;
    }
    if (o->datagrams.empty())
        return kWouldBlock;
    const auto &[sender, d] = o->datagrams.front();
    from = sender;
    done = std::min(size, d.size());
    std::copy_n(d.begin(), done, data);
    if (!peek)
        o->datagrams.pop_front();
    return kOk;
}

Sockets::Result LocalSockets::setOption(int s, Option option, int value) {
    std::lock_guard<std::mutex> lock(_mutex);
    Socket *o = find(s);
    if (!o)
        return kInvalid;
    if (option == kBroadcast)
        o->broadcast = value != 0;
    else if (option == kReuseAddress)
        o->reuse = value != 0;
    return kOk;
}

Sockets::Result LocalSockets::shutdown(int s, int how) {
    std::lock_guard<std::mutex> lock(_mutex);
    Socket *o = find(s);
    if (!o)
        return kInvalid;
    if (o->type == kStream && !o->connected)
        return kNotConnected;
    if (how >= 1) {
        o->sendShut = true;
        if (Socket *other = find(o->other))
            other->peerGone = true;
    }
    _changed.notify_all();
    return kOk;
}

Sockets::Result LocalSockets::localAddress(int s, Address &out) {
    std::lock_guard<std::mutex> lock(_mutex);
    const Socket *o = find(s);
    if (!o)
        return kInvalid;
    out = o->local;
    return kOk;
}

Sockets::Result LocalSockets::peerAddress(int s, Address &out) {
    std::lock_guard<std::mutex> lock(_mutex);
    const Socket *o = find(s);
    if (!o)
        return kInvalid;
    if (!o->connected)
        return kNotConnected;
    out = o->peer;
    return kOk;
}

Sockets::Result LocalSockets::pending(int s, uint32_t &bytes) {
    std::lock_guard<std::mutex> lock(_mutex);
    const Socket *o = find(s);
    if (!o)
        return kInvalid;
    bytes = o->type == kDatagram ? (o->datagrams.empty() ? 0 : uint32_t(o->datagrams.front().second.size()))
                                 : uint32_t(o->bytes.size());
    return kOk;
}

Sockets::Ready LocalSockets::readyLocked(int s) {
    Ready r;
    const Socket *o = find(s);
    if (!o) {
        r.failed = true;
        r.why = kInvalid;
        return r;
    }
    r.read = !o->datagrams.empty() || !o->bytes.empty() || !o->waiting.empty() || (o->connected && o->peerGone);
    r.write = o->type == kDatagram || (o->connected && !o->sendShut);
    return r;
}

Sockets::Ready LocalSockets::ready(int s, int timeoutMs) {
    std::unique_lock<std::mutex> lock(_mutex);
    Ready r = readyLocked(s);
    if (timeoutMs <= 0 || r.read || r.failed)
        return r;
    // Only another thread of the program can change it while this waits.
    _changed.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] {
        r = readyLocked(s);
        return r.read || r.failed;
    });
    return r;
}

bool LocalSockets::resolve(const std::string &name, uint32_t &ip) {
    Address numeric;
    if (parseAddress(name, 0, numeric)) {
        ip = numeric.ip;
        return true;
    }
    const std::string n = text::toLower(name);
    if (n != "localhost" && n != kHostName)
        return false;
    ip = kLoopback;
    return true;
}

} // namespace reluva::net
