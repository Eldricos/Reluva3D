// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace reluva::net {

/**
 * A null-modem cable over TCP (docs/common/net-links.md): what one end
 * sends the other receives. One end listens, the other connects, and
 * keeps trying every half second until the listener is there. Nothing
 * waits: each call does what it can now.
 */
class StreamLink {
public:
    /** On `net`, which must outlive it; a connection is made from `bindIp` if it isn't 0. */
    explicit StreamLink(Sockets &net, uint32_t bindIp = 0) : _net(net), _bindIp(bindIp) {}
    ~StreamLink();
    StreamLink(const StreamLink &) = delete;
    StreamLink &operator=(const StreamLink &) = delete;

    /** Starts listening on `at`, or connecting to it; false if the socket can't be had. */
    bool start(bool listen, const Address &at);
    /** Whether the other end is there: accepts, or finishes connecting, first. */
    bool connected();
    /**
     * Sends what it can of `size` bytes: `done` of them. False if the other
     * end has gone (then not connected).
     */
    bool send(const uint8_t *data, size_t size, size_t &done);
    /** Receives up to `size` bytes: `done` of them; false if the other end has gone. */
    bool receive(uint8_t *data, size_t size, size_t &done);
    /** Whether a receive would find something. */
    bool readable();
    /** Whether a send could go now. */
    bool writable();
    /** The bytes waiting to be received. */
    uint32_t waiting();
    /** Throws away what's waiting. */
    void purge();
    /** Where a connecting link connects to; the other end, once a listener has one. */
    const Address &peer() const { return _peer; }
    /** Told what the link does: listening, connecting, connected. */
    std::function<void(const std::string &)> onSay;

private:
    bool dial();
    void say(const std::string &what) const {
        if (onSay)
            onSay(what);
    }

    Sockets &_net;
    uint32_t _bindIp;
    int _listener = -1;
    int _stream = -1;
    bool _connecting = false;
    bool _connected = false;
    bool _dials = false; // a connecting link, which tries again
    Address _peer;
    std::chrono::steady_clock::time_point _lastDial;
};

/**
 * "listen:port" (or ":port") or "host:port" to a link's end, the port
 * 2300 when not given; a listener on every interface takes `bindIp`
 * instead when it isn't 0. False if the host can't be found.
 */
bool parseLink(Sockets &net, const std::string &option, uint32_t bindIp, bool &listen, Address &at);

/**
 * IPX carried over UDP, as Reluva carries it (docs/common/net-links.md):
 * an IPX node is the IPv4 address in its first four bytes, the last two
 * 0, all FF the broadcast; an IPX socket is the UDP port.
 */
///@{
using IpxNode = std::array<uint8_t, 6>;
/** The UDP address an IPX node and socket are at; 255.255.255.255 for the broadcast node. */
Address ipxToUdp(const IpxNode &node, uint16_t socket);
/** The IPX node an IPv4 address is. */
IpxNode ipxNode(uint32_t ip);
/** Whether it's the broadcast node, all FF. */
bool ipxBroadcast(const IpxNode &node);
///@}

/**
 * Where a datagram to `to` goes: `to` itself, or for a broadcast each of
 * `broadcastTo` when there are any (copies on one machine, each on its
 * own loopback address); never `self`.
 */
std::vector<Address> datagramTargets(const Address &to, const std::vector<uint32_t> &broadcastTo, uint32_t self);

/** This machine's address, for an IPX node: `given` if it isn't 0, else its name's, else 127.0.0.1. */
uint32_t localAddress(Sockets &net, uint32_t given);

} // namespace reluva::net
