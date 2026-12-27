// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/net_link.h"

#include <algorithm>

namespace reluva::net {

namespace {

using Result = Sockets::Result;

} // namespace

StreamLink::~StreamLink() {
    if (_stream >= 0)
        _net.close(_stream);
    if (_listener >= 0)
        _net.close(_listener);
}

bool StreamLink::start(bool listen, const Address &at) {
    if (listen) {
        _listener = _net.open(Sockets::kStream);
        if (_listener < 0)
            return false;
        _net.setOption(_listener, Sockets::kReuseAddress, 1);
        if (_net.bind(_listener, at) != Result::kOk || _net.listen(_listener, 1) != Result::kOk)
            return false;
        say("listening on " + at.toString());
        return true;
    }
    _peer = at;
    _dials = true;
    say("connecting to " + at.toString());
    return dial();
}

// A connection under way (again, after one that failed: the other end
// may not be listening yet).
bool StreamLink::dial() {
    if (_stream >= 0)
        _net.close(_stream);
    _lastDial = std::chrono::steady_clock::now();
    _stream = _net.open(Sockets::kStream);
    if (_stream < 0)
        return false;
    if (_bindIp)
        _net.bind(_stream, {_bindIp, 0});
    const Result r = _net.connect(_stream, _peer);
    _connecting = r == Result::kInProgress || r == Result::kWouldBlock;
    _connected = r == Result::kOk;
    return true;
}

bool StreamLink::connected() {
    if (_connected)
        return true;
    if (_listener >= 0 && _stream < 0) {
        int accepted = -1;
        Address from;
        if (_net.accept(_listener, accepted, from) == Result::kOk) {
            _stream = accepted;
            _connected = true;
            _peer = from;
            _net.setOption(_stream, Sockets::kNoDelay, 1);
            say("connected from " + from.toString());
        }
    } else if (_connecting) {
        const Sockets::Ready ready = _net.ready(_stream);
        if (ready.failed) {
            _connecting = false;
        } else if (ready.write) {
            _connecting = false;
            _connected = true;
            _net.setOption(_stream, Sockets::kNoDelay, 1);
            say("connected");
        }
    }
    if (!_connected && !_connecting && _dials &&
        std::chrono::steady_clock::now() - _lastDial > std::chrono::milliseconds(500))
        dial();
    return _connected;
}

// The other end gone: a listener takes the next connection, a connecting
// link dials again.
bool StreamLink::send(const uint8_t *data, size_t size, size_t &done) {
    done = 0;
    if (!connected())
        return false;
    const Result r = _net.send(_stream, data, size, done);
    if (r == Result::kOk || r == Result::kWouldBlock)
        return true;
    done = 0;
    _connected = false;
    if (_listener >= 0) {
        _net.close(_stream);
        _stream = -1;
    }
    return false;
}

bool StreamLink::receive(uint8_t *data, size_t size, size_t &done) {
    done = 0;
    if (!connected())
        return false;
    const Result r = _net.receive(_stream, data, size, done, false);
    if (r == Result::kWouldBlock || (r == Result::kOk && done))
        return true;
    done = 0;
    _connected = false;
    if (_listener >= 0) {
        _net.close(_stream);
        _stream = -1;
    }
    return false;
}

bool StreamLink::readable() {
    return connected() && _net.ready(_stream).read;
}

bool StreamLink::writable() {
    return connected() && _net.ready(_stream).write;
}

uint32_t StreamLink::waiting() {
    uint32_t bytes = 0;
    if (connected())
        _net.pending(_stream, bytes);
    return bytes;
}

void StreamLink::purge() {
    uint8_t scrap[512];
    for (uint32_t n = waiting(); n > 0; n = waiting()) {
        size_t got = 0;
        if (_net.receive(_stream, scrap, std::min<size_t>(n, sizeof scrap), got, false) != Result::kOk || !got)
            break;
    }
}

bool parseLink(Sockets &net, const std::string &option, uint32_t bindIp, bool &listen, Address &at) {
    std::string text = option;
    listen = text.rfind("listen:", 0) == 0 || text.rfind(':', 0) == 0;
    if (listen)
        text = text.substr(text.find(':') + 1);
    auto [hostName, tcpPort] = splitHostPort(listen ? "0.0.0.0:" + text : text, 2300);
    if (!parseAddress(hostName, tcpPort, at)) {
        uint32_t ip = 0;
        if (!net.resolve(hostName, ip))
            return false;
        at = {ip, tcpPort};
    }
    if (listen && !at.ip && bindIp)
        at.ip = bindIp;
    return true;
}

bool ipxBroadcast(const IpxNode &node) {
    return std::all_of(node.begin(), node.end(), [](uint8_t b) { return b == 0xff; });
}

Address ipxToUdp(const IpxNode &node, uint16_t socket) {
    if (ipxBroadcast(node))
        return Address::broadcast(socket);
    return {uint32_t(node[0]) << 24 | uint32_t(node[1]) << 16 | uint32_t(node[2]) << 8 | node[3], socket};
}

IpxNode ipxNode(uint32_t ip) {
    return {uint8_t(ip >> 24), uint8_t(ip >> 16), uint8_t(ip >> 8), uint8_t(ip), 0, 0};
}

std::vector<Address> datagramTargets(const Address &to, const std::vector<uint32_t> &broadcastTo, uint32_t self) {
    std::vector<Address> targets;
    if (to.ip == 0xffffffffu && !broadcastTo.empty()) {
        for (const uint32_t ip : broadcastTo)
            if (!(self && ip == self))
                targets.push_back({ip, to.port});
        return targets;
    }
    if (!(self && to.ip == self))
        targets.push_back(to);
    return targets;
}

uint32_t localAddress(Sockets &net, uint32_t given) {
    uint32_t ip = given;
    if (!ip && !net.resolve(net.hostName(), ip))
        ip = 0x7f000001;
    return ip;
}

} // namespace reluva::net
