// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WSOCK32, Windows Sockets 1.1, by ordinal, as programs import it, on the
// network the process is given (Options::sockets, net::Sockets). IPX
// datagram sockets (AF_IPX) are carried over UDP: an IPX node is an IPv4
// address (its first four bytes), an IPX socket number a UDP port, and the
// broadcast node (all FF) a UDP broadcast. From
// the Windows Sockets 1.1 specification: its structures (sockaddr_in,
// fd_set, hostent, WSADATA) in the game's memory, its error numbers, and
// its blocking: a socket blocks unless the game makes it non-blocking
// (FIONBIO), and a blocked call lets the game's other threads run while it
// waits. Without a network, WSAStartup fails and the game offers no
// network play.

#include "emulation/x86/winsock.h"

#include "emulation/x86/win32.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <utility>

namespace reluva::x86 {

namespace {

using Result = net::Sockets::Result;

constexpr uint32_t kSocketError = 0xffffffffu;
constexpr uint32_t kInfinite = 0xffffffffu;
// Winsock's error numbers.
constexpr uint32_t kEINTR = 10004;
constexpr uint32_t kEFAULT = 10014;
constexpr uint32_t kEINVAL = 10022;
constexpr uint32_t kEMFILE = 10024;
constexpr uint32_t kEWOULDBLOCK = 10035;
constexpr uint32_t kENOTSOCK = 10038;
constexpr uint32_t kEPROTONOSUPPORT = 10043;
constexpr uint32_t kEAFNOSUPPORT = 10047;
constexpr uint32_t kEADDRINUSE = 10048;
constexpr uint32_t kEADDRNOTAVAIL = 10049;
constexpr uint32_t kENETUNREACH = 10051;
constexpr uint32_t kECONNRESET = 10054;
constexpr uint32_t kENOTCONN = 10057;
constexpr uint32_t kECONNREFUSED = 10061;
constexpr uint32_t kNOTINITIALISED = 10093;
constexpr uint32_t kSYSNOTREADY = 10091;
constexpr uint32_t kHostNotFound = 11001;

uint32_t wsError(Result r) {
    switch (r) {
    case Result::kOk:
        return 0;
    case Result::kWouldBlock:
        return kEWOULDBLOCK;
    case Result::kInProgress:
        return kEWOULDBLOCK; // Winsock 1.1's for a non-blocking connect
    case Result::kRefused:
        return kECONNREFUSED;
    case Result::kReset:
        return kECONNRESET;
    case Result::kNotConnected:
        return kENOTCONN;
    case Result::kAddressInUse:
        return kEADDRINUSE;
    case Result::kAddressNotAvailable:
        return kEADDRNOTAVAIL;
    case Result::kUnreachable:
        return kENETUNREACH;
    case Result::kInvalid:
        return kEINVAL;
    case Result::kFailed:
        return kEFAULT;
    }
    return kEFAULT;
}

// sockaddr_in: family (2), port and address in network order.
bool readAddress(Cpu &c, uint32_t at, uint32_t length, net::Address &out) {
    if (!at || length < 8 || c.read16(at) != 2) // AF_INET
        return false;
    out.port = uint16_t(c.read8(at + 2) << 8 | c.read8(at + 3));
    out.ip = uint32_t(c.read8(at + 4)) << 24 | uint32_t(c.read8(at + 5)) << 16 | uint32_t(c.read8(at + 6)) << 8 |
             c.read8(at + 7);
    return true;
}

// SOCKADDR_IPX: family (6), network (4 bytes), node (6), socket (in
// network order); 14 bytes. The node's first four bytes are the IPv4
// address carrying it (all FF: broadcast), the socket the UDP port.
bool readIpxAddress(Cpu &c, uint32_t at, uint32_t length, net::Address &out) {
    if (!at || length < 14 || c.read16(at) != 6) // AF_IPX
        return false;
    bool broadcast = true;
    for (uint32_t i = 0; i < 6; ++i)
        broadcast = broadcast && c.read8(at + 6 + i) == 0xff;
    out.ip = broadcast ? 0xffffffffu
                       : uint32_t(c.read8(at + 6)) << 24 | uint32_t(c.read8(at + 7)) << 16 |
                             uint32_t(c.read8(at + 8)) << 8 | c.read8(at + 9);
    out.port = uint16_t(c.read8(at + 12) << 8 | c.read8(at + 13));
    return true;
}

void writeIpxAddress(Cpu &c, uint32_t at, uint32_t lengthAt, const net::Address &a) {
    if (!at || (lengthAt && c.read32(lengthAt) < 14))
        return;
    c.write16(at, 6);
    for (uint32_t i = 2; i < 14; ++i)
        c.write8(at + i, 0);
    c.write8(at + 6, uint8_t(a.ip >> 24));
    c.write8(at + 7, uint8_t(a.ip >> 16));
    c.write8(at + 8, uint8_t(a.ip >> 8));
    c.write8(at + 9, uint8_t(a.ip));
    c.write8(at + 12, uint8_t(a.port >> 8));
    c.write8(at + 13, uint8_t(a.port));
    if (lengthAt)
        c.write32(lengthAt, 14);
}

void writeAddress(Cpu &c, uint32_t at, uint32_t lengthAt, const net::Address &a) {
    if (!at)
        return;
    if (lengthAt && c.read32(lengthAt) < 16)
        return;
    c.write16(at, 2);
    c.write8(at + 2, uint8_t(a.port >> 8));
    c.write8(at + 3, uint8_t(a.port));
    c.write8(at + 4, uint8_t(a.ip >> 24));
    c.write8(at + 5, uint8_t(a.ip >> 16));
    c.write8(at + 6, uint8_t(a.ip >> 8));
    c.write8(at + 7, uint8_t(a.ip));
    for (uint32_t i = 8; i < 16; ++i)
        c.write8(at + i, 0);
    if (lengthAt)
        c.write32(lengthAt, 16);
}

} // namespace

struct Winsock::State {
    struct Socket {
        int socket = -1; // net::Sockets' number
        bool stream = false;
        bool nonBlocking = false;
        bool bound = false;
        bool ipx = false; // an IPX datagram socket, carried over UDP
    };
    State(Win32Process &on, Options given) : process(on), options(std::move(given)) {}
    Win32Process &process;
    Options options;
    std::map<uint32_t, Socket> sockets; // by Winsock's handle
    uint32_t nextSocket = 0x100;
    std::map<uint32_t, uint32_t> lastError; // by thread
    bool started = false;
    uint32_t buffer = 0; // inet_ntoa's and gethostbyname's results
};

Winsock::Winsock(Win32Process &process, Options given, const Provide &provideTo)
    : _s(std::make_unique<State>(process, std::move(given))) {
    State *state = _s.get();
    const Options &options = state->options;
    const Provide provide =
        provideTo ? provideTo
                  : [&process](const char *dll, const char *name, int args, std::function<uint32_t(Cpu &)> fn) {
                        const uint32_t pop = uint32_t(args) * 4;
                        process.provide(dll, name, [fn = std::move(fn), pop](Cpu &c) {
                            c.reg[Cpu::EAX] = fn(c);
                            return pop;
                        });
                    };
    auto traffic = [state](bool sent, uint32_t handle, const net::Address &peer, const uint8_t *data, size_t size,
                           bool dropped = false) {
        if (state->options.traffic)
            state->options.traffic(sent, handle, peer, data, size, dropped);
    };
    auto dropOutgoing = [state] { return state->options.drop && state->options.drop(); };
    const char *w = "WSOCK32.dll";
    net::Sockets *net = options.sockets.get();
    auto self = [state] { return state->process.currentThread() ? state->process.currentThread()->id : 0u; };
    auto fail = [state, self](uint32_t error) {
        state->lastError[self()] = error;
        return kSocketError;
    };
    auto find = [state](uint32_t handle) -> State::Socket * {
        auto it = state->sockets.find(handle);
        return it == state->sockets.end() ? nullptr : &it->second;
    };
    // The address the game gives, with "any" as Options::address.
    auto ours = [state](net::Address a) {
        if (!a.ip && state->options.address)
            a.ip = state->options.address;
        return a;
    };
    // A socket not yet bound, given Options::address before it's used,
    // so what it sends comes from there.
    auto bindIfNeeded = [state, net](State::Socket &s) {
        if (s.bound || !state->options.address)
            return;
        net->bind(s.socket, {state->options.address, 0});
        s.bound = true;
    };
    // Calls again while it would block, if the socket blocks: waiting for
    // it to be readable (or writable), the game's other threads running.
    // (By the socket's number, in case another thread closes it meanwhile.)
    auto blocking = [state, net](const State::Socket &s, bool forWrite, const std::function<Result()> &call) {
        const int socket = s.socket;
        const bool nonBlocking = s.nonBlocking;
        Result r = call();
        while (!nonBlocking && (r == Result::kWouldBlock || r == Result::kInProgress)) {
            state->process.wait(
                [net, socket, forWrite] {
                    const net::Sockets::Ready ready = net->ready(socket);
                    return ready.failed || (forWrite ? ready.write : ready.read);
                },
                kInfinite);
            if (state->process.ending())
                return Result::kFailed;
            r = call();
        }
        return r;
    };
    auto log = [state](const std::string &line) {
        if (state->options.log)
            state->options.log(line);
    };

    // WSAStartup(version, WSADATA*): version 1.1, if there's a network.
    provide(w, "#115", 2, [state, net](Cpu &c) {
        if (!net)
            return kSYSNOTREADY;
        const uint32_t d = c.arg(1);
        if (d) {
            for (uint32_t i = 0; i < 400; i += 4)
                c.write32(d + i, 0);
            c.write16(d, 0x0101);
            c.write16(d + 2, 0x0101);
            c.writeString(d + 4, "Reluva Windows Sockets", 257);
            c.writeString(d + 261, "Running", 129);
            c.write16(d + 390, 256);   // iMaxSockets
            c.write16(d + 392, 65467); // iMaxUdpDg
        }
        state->started = true;
        return 0u;
    });
    provide(w, "#116", 0, [state, net](Cpu &) {  // WSACleanup: the sockets left closed
        for (const auto &entry : state->sockets) // (not a structured binding: Visual Studio wants it captured)
            net->close(entry.second.socket);
        state->sockets.clear();
        state->started = false;
        return 0u;
    });
    provide(w, "#111", 0, [state, net, self](Cpu &) { // WSAGetLastError
        return net ? state->lastError[self()] : kSYSNOTREADY;
    });
    provide(w, "#112", 1, [state, self](Cpu &c) { // WSASetLastError
        state->lastError[self()] = c.arg(0);
        return 0u;
    });

    // socket(af, type, protocol): TCP and UDP over IPv4, and IPX datagrams
    // (AF_IPX 6, SOCK_DGRAM, NSPROTO_IPX 1000-1255) over UDP; not SPX.
    provide(w, "#23", 3, [state, net, fail, log](Cpu &c) {
        if (!state->started)
            return fail(kNOTINITIALISED);
        const bool ipx = c.arg(0) == 6;
        if (!ipx && (c.arg(0) != 2 || state->options.ipxOnly))
            return fail(kEAFNOSUPPORT);
        if (ipx ? c.arg(1) != 2 || (c.arg(2) && (c.arg(2) < 1000 || c.arg(2) > 1255)) : c.arg(1) != 1 && c.arg(1) != 2)
            return fail(kEPROTONOSUPPORT);
        State::Socket s;
        s.ipx = ipx;
        s.stream = c.arg(1) == 1;
        s.socket = net->open(s.stream ? net::Sockets::kStream : net::Sockets::kDatagram);
        if (s.socket < 0)
            return fail(kEMFILE);
        if (ipx) // IPX sockets may broadcast and hear broadcasts without asking
            net->setOption(s.socket, net::Sockets::kBroadcast, 1);
        const uint32_t handle = state->nextSocket++;
        state->sockets[handle] = s;
        log("socket " + std::to_string(handle) + (s.stream ? " (TCP)" : s.ipx ? " (IPX)" : " (UDP)"));
        return handle;
    });
    provide(w, "#3", 1, [state, net, find, fail](Cpu &c) { // closesocket
        State::Socket *s = find(c.arg(0));
        if (!s)
            return fail(kENOTSOCK);
        net->close(s->socket);
        state->sockets.erase(c.arg(0));
        return 0u;
    });
    provide(w, "#2", 3, [net, find, fail, ours, log](Cpu &c) { // bind(s, name, namelen)
        State::Socket *s = find(c.arg(0));
        net::Address a;
        if (!s)
            return fail(kENOTSOCK);
        if (!(s->ipx ? readIpxAddress : readAddress)(c, c.arg(1), c.arg(2), a))
            return fail(kEFAULT);
        a = ours(a);
        const Result r = net->bind(s->socket, a);
        log("bind " + std::to_string(c.arg(0)) + " to " + a.toString() + (r == Result::kOk ? "" : ": failed"));
        if (r != Result::kOk)
            return fail(wsError(r));
        s->bound = true;
        return 0u;
    });
    provide(w, "#13", 2, [net, find, fail](Cpu &c) { // listen(s, backlog)
        State::Socket *s = find(c.arg(0));
        if (!s)
            return fail(kENOTSOCK);
        const Result r = net->listen(s->socket, int(c.arg(1)));
        return r == Result::kOk ? 0u : fail(wsError(r));
    });
    provide(w, "#1", 3, [state, net, find, fail, blocking, log](Cpu &c) { // accept(s, addr, addrlen)
        State::Socket *s = find(c.arg(0));
        if (!s)
            return fail(kENOTSOCK);
        int accepted = -1;
        net::Address from;
        const int sock = s->socket;
        const bool nonBlocking = s->nonBlocking;
        const Result r = blocking(*s, false, [&] { return net->accept(sock, accepted, from); });
        if (r != Result::kOk)
            return fail(wsError(r));
        State::Socket a;
        a.stream = true;
        a.bound = true;
        a.socket = accepted;
        a.nonBlocking = nonBlocking;
        const uint32_t handle = state->nextSocket++;
        state->sockets[handle] = a;
        writeAddress(c, c.arg(1), c.arg(2), from);
        log("accept on " + std::to_string(c.arg(0)) + ": " + std::to_string(handle) + " from " + from.toString());
        return handle;
    });
    // connect(s, name, namelen): a non-blocking one is under way
    // (WSAEWOULDBLOCK) until select says it's writable.
    provide(w, "#4", 3, [net, find, fail, bindIfNeeded, blocking, log](Cpu &c) {
        State::Socket *s = find(c.arg(0));
        net::Address to;
        if (!s)
            return fail(kENOTSOCK);
        if (!readAddress(c, c.arg(1), c.arg(2), to))
            return fail(kEFAULT);
        bindIfNeeded(*s);
        const int sock = s->socket;
        Result r = net->connect(sock, to);
        if (r == Result::kInProgress && !s->nonBlocking) {
            r = blocking(*s, true, [&] {
                const net::Sockets::Ready ready = net->ready(sock);
                return ready.failed ? Result::kRefused : ready.write ? Result::kOk : Result::kWouldBlock;
            });
        }
        log("connect " + std::to_string(c.arg(0)) + " to " + to.toString() +
            (r == Result::kOk           ? ""
             : r == Result::kInProgress ? ": under way"
                                        : ": failed"));
        return r == Result::kOk ? 0u : fail(wsError(r));
    });
    provide(w, "#22", 2, [net, find, fail](Cpu &c) { // shutdown(s, how)
        State::Socket *s = find(c.arg(0));
        if (!s)
            return fail(kENOTSOCK);
        const Result r = net->shutdown(s->socket, int(c.arg(1)));
        return r == Result::kOk || r == Result::kNotConnected ? 0u : fail(wsError(r));
    });
    // This machine's address for an IPX node: Options::address, or its
    // name's.
    auto ipxNode = [state, net] {
        uint32_t ip = state->options.address;
        if (!ip && !net->resolve(net->hostName(), ip))
            ip = 0x7f000001;
        return ip;
    };
    for (const bool peer : {true, false}) // getpeername (5), getsockname (6)
        provide(w, peer ? "#5" : "#6", 3, [net, find, fail, peer, ipxNode](Cpu &c) {
            State::Socket *s = find(c.arg(0));
            if (!s)
                return fail(kENOTSOCK);
            net::Address a;
            const Result r = peer ? net->peerAddress(s->socket, a) : net->localAddress(s->socket, a);
            if (r != Result::kOk)
                return fail(wsError(r));
            if (s->ipx) {
                if (!a.ip)
                    a.ip = ipxNode();
                writeIpxAddress(c, c.arg(1), c.arg(2), a);
                return 0u;
            }
            writeAddress(c, c.arg(1), c.arg(2), a);
            return 0u;
        });

    // send(s, buf, len, flags), recv(s, buf, len, flags): MSG_PEEK (2).
    provide(w, "#19", 4, [state, net, find, fail, blocking, traffic, dropOutgoing](Cpu &c) {
        State::Socket *s = find(c.arg(0));
        if (!s)
            return fail(kENOTSOCK);
        std::vector<uint8_t> data(c.arg(2));
        for (uint32_t i = 0; i < data.size(); ++i)
            data[i] = c.read8(c.arg(1) + i);
        size_t done = 0;
        const int sock = s->socket;
        if (!data.empty() && dropOutgoing()) { // as if the socket's buffer were full
            net::Address peer;
            net->peerAddress(sock, peer);
            traffic(true, c.arg(0), peer, data.data(), data.size(), true);
            return fail(wsError(Result::kWouldBlock));
        }
        const Result r = blocking(*s, true, [&] { return net->send(sock, data.data(), data.size(), done); });
        if (r == Result::kOk && state->options.traffic) {
            net::Address peer;
            net->peerAddress(sock, peer);
            traffic(true, c.arg(0), peer, data.data(), done);
        }
        return r == Result::kOk ? uint32_t(done) : fail(wsError(r));
    });
    provide(w, "#16", 4, [state, net, find, fail, blocking, traffic](Cpu &c) {
        State::Socket *s = find(c.arg(0));
        if (!s)
            return fail(kENOTSOCK);
        std::vector<uint8_t> data(c.arg(2));
        size_t done = 0;
        const int sock = s->socket;
        const bool peek = c.arg(3) & 2;
        const Result r = blocking(*s, false, [&] { return net->receive(sock, data.data(), data.size(), done, peek); });
        if (r != Result::kOk)
            return fail(wsError(r));
        for (size_t i = 0; i < done; ++i)
            c.write8(c.arg(1) + uint32_t(i), data[i]);
        if (!peek && state->options.traffic) {
            net::Address peer;
            net->peerAddress(sock, peer);
            traffic(false, c.arg(0), peer, data.data(), done);
        }
        return uint32_t(done);
    });
    // sendto(s, buf, len, flags, to, tolen): a broadcast to each of
    // Options::broadcastTo if given.
    provide(w, "#20", 6, [state, net, find, fail, bindIfNeeded, traffic, dropOutgoing](Cpu &c) {
        State::Socket *s = find(c.arg(0));
        net::Address to;
        if (!s)
            return fail(kENOTSOCK);
        if (!s->stream && !(s->ipx ? readIpxAddress : readAddress)(c, c.arg(4), c.arg(5), to)) // a stream's is ignored
            return fail(kEFAULT);
        std::vector<uint8_t> data(c.arg(2));
        for (uint32_t i = 0; i < data.size(); ++i)
            data[i] = c.read8(c.arg(1) + i);
        bindIfNeeded(*s);
        if (s->stream) {
            size_t done = 0;
            const Result r = net->send(s->socket, data.data(), data.size(), done);
            return r == Result::kOk ? uint32_t(done) : fail(wsError(r));
        }
        std::vector<net::Address> targets{to};
        if (to.ip == 0xffffffffu && !state->options.broadcastTo.empty()) {
            targets.clear();
            for (uint32_t ip : state->options.broadcastTo)
                targets.push_back({ip, to.port});
        }
        if (dropOutgoing()) { // lost on the way
            traffic(true, c.arg(0), to, data.data(), data.size(), true);
            return c.arg(2);
        }
        Result r = Result::kOk;
        for (const net::Address &t : targets)
            if (!(state->options.address && t.ip == state->options.address)) // not to itself
                r = net->sendTo(s->socket, t, data.data(), data.size());
        traffic(true, c.arg(0), to, data.data(), data.size());
        return r == Result::kOk ? c.arg(2) : fail(wsError(r));
    });
    // recvfrom(s, buf, len, flags, from, fromlen).
    provide(w, "#17", 6, [state, net, find, fail, blocking, traffic](Cpu &c) {
        State::Socket *s = find(c.arg(0));
        if (!s)
            return fail(kENOTSOCK);
        std::vector<uint8_t> data(c.arg(2));
        size_t done = 0;
        net::Address from;
        const int sock = s->socket;
        const bool peek = c.arg(3) & 2;
        const Result r =
            blocking(*s, false, [&] { return net->receiveFrom(sock, data.data(), data.size(), done, from, peek); });
        if (r != Result::kOk)
            return fail(wsError(r));
        for (size_t i = 0; i < done; ++i)
            c.write8(c.arg(1) + uint32_t(i), data[i]);
        (s->ipx ? writeIpxAddress : writeAddress)(c, c.arg(4), c.arg(5), from);
        if (!peek)
            traffic(false, c.arg(0), from, data.data(), done);
        return uint32_t(done);
    });

    // ioctlsocket(s, cmd, argp): FIONBIO, FIONREAD, SIOCATMARK.
    provide(w, "#12", 3, [net, find, fail](Cpu &c) {
        State::Socket *s = find(c.arg(0));
        if (!s)
            return fail(kENOTSOCK);
        switch (c.arg(1)) {
        case 0x8004667e: // FIONBIO
            s->nonBlocking = c.read32(c.arg(2)) != 0;
            return 0u;
        case 0x4004667f: { // FIONREAD
            uint32_t bytes = 0;
            net->pending(s->socket, bytes);
            c.write32(c.arg(2), bytes);
            return 0u;
        }
        case 0x40047307: // SIOCATMARK: no out-of-band data
            c.write32(c.arg(2), 1);
            return 0u;
        default:
            return fail(kEINVAL);
        }
    });
    // setsockopt(s, level, name, value, length), getsockopt(...).
    provide(w, "#21", 5, [net, find, fail, log](Cpu &c) {
        State::Socket *s = find(c.arg(0));
        if (!s)
            return fail(kENOTSOCK);
        const uint32_t level = c.arg(1);
        const uint32_t name = c.arg(2);
        const int value = c.arg(3) && c.arg(4) >= 4 ? int(c.read32(c.arg(3)))
                          : c.arg(3) && c.arg(4)    ? c.read8(c.arg(3))
                                                    : 0;
        using O = net::Sockets::Option;
        O option;
        int v = value;
        if (level == 0xffff && name == 0x20)
            option = O::kBroadcast;
        else if (level == 0xffff && name == 0x4)
            option = O::kReuseAddress;
        else if (level == 0xffff && name == 0x8)
            option = O::kKeepAlive;
        else if (level == 0xffff && name == 0x1001)
            option = O::kSendBuffer;
        else if (level == 0xffff && name == 0x1002)
            option = O::kReceiveBuffer;
        else if (level == 0xffff && (name == 0x80 || name == 0xff7f)) { // SO_LINGER, SO_DONTLINGER
            option = O::kLinger;
            v = name == 0xff7f ? -1 : c.read16(c.arg(3)) ? c.read16(c.arg(3) + 2) : -1;
        } else if (level == 6 && name == 1)
            option = O::kNoDelay;
        else {
            log("setsockopt " + std::to_string(level) + "/" + std::to_string(name) + " taken and ignored");
            return 0u;
        }
        net->setOption(s->socket, option, v);
        return 0u;
    });
    // getsockopt: zeros (SO_ERROR none, SO_TYPE from the socket); for IPX
    // (NSPROTO_IPX), one adapter (IPX_MAX_ADAPTER_NUM) and its address
    // (IPX_ADDRESS: network 0, node this machine's address).
    provide(w, "#7", 5, [find, fail, ipxNode, log](Cpu &c) {
        State::Socket *s = find(c.arg(0));
        if (!s)
            return fail(kENOTSOCK);
        if (!c.arg(3) || !c.arg(4))
            return fail(kEFAULT);
        if (c.arg(1) == 1000 && c.arg(2) == 0x400d) { // IPX_MAX_ADAPTER_NUM
            c.write32(c.arg(3), 1);
            c.write32(c.arg(4), 4);
            return 0u;
        }
        if (c.arg(1) == 1000 && c.arg(2) == 0x4007) { // IPX_ADDRESS: IPX_ADDRESS_DATA, 24 bytes
            const uint32_t at = c.arg(3);
            const uint32_t ip = ipxNode();
            if (c.read32(c.arg(4)) < 24)
                return fail(kEFAULT);
            for (uint32_t i = 4; i < 24; ++i) // adapter number (in) kept
                c.write8(at + i, 0);
            c.write8(at + 8, uint8_t(ip >> 24));
            c.write8(at + 9, uint8_t(ip >> 16));
            c.write8(at + 10, uint8_t(ip >> 8));
            c.write8(at + 11, uint8_t(ip));
            c.write8(at + 15, 1);       // status: up
            c.write32(at + 16, 1470);   // the largest packet: what a UDP datagram carries safely
            c.write32(at + 20, 100000); // link speed, in 100 bit/s units: 10 Mbit/s
            c.write32(c.arg(4), 24);
            return 0u;
        }
        if (c.arg(1) == 1000)
            log("getsockopt IPX " + std::to_string(c.arg(2)) + ": zero");
        const uint32_t value = c.arg(1) == 0xffff && c.arg(2) == 0x1008 ? (s->stream ? 1u : 2u) : 0u; // SO_TYPE
        c.write32(c.arg(3), value);
        c.write32(c.arg(4), 4);
        return 0u;
    });

    // select(nfds, readfds, writefds, exceptfds, timeout): fd_set is a count
    // and up to 64 sockets; each set is left with those ready. A null
    // timeout waits for ever.
    provide(w, "#18", 5, [state, net, find, fail](Cpu &c) {
        struct Entry {
            uint32_t handle;
            int socket;
            int set; // 0 read, 1 write, 2 except
        };
        std::vector<Entry> entries;
        for (int set = 0; set < 3; ++set) {
            const uint32_t at = c.arg(1 + set);
            if (!at)
                continue;
            const uint32_t count = std::min<uint32_t>(c.read32(at), 64);
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t handle = c.read32(at + 4 + 4 * i);
                State::Socket *s = find(handle);
                if (!s)
                    return fail(kENOTSOCK);
                entries.push_back({handle, s->socket, set});
            }
        }
        std::vector<bool> isReady(entries.size());
        auto check = [&] {
            bool any = false;
            for (size_t i = 0; i < entries.size(); ++i) {
                const net::Sockets::Ready r = net->ready(entries[i].socket);
                isReady[i] = entries[i].set == 0 ? r.read : entries[i].set == 1 ? r.write : r.failed;
                any = any || isReady[i];
            }
            return any;
        };
        uint32_t timeoutMs = kInfinite;
        if (c.arg(4))
            timeoutMs = c.read32(c.arg(4)) * 1000 + c.read32(c.arg(4) + 4) / 1000;
        if (!check() && timeoutMs != 0) {
            state->process.wait(check, timeoutMs);
            if (state->process.ending())
                return fail(kEINTR);
            check();
        }
        uint32_t total = 0;
        for (int set = 0; set < 3; ++set) {
            const uint32_t at = c.arg(1 + set);
            if (!at)
                continue;
            uint32_t n = 0;
            for (size_t i = 0; i < entries.size(); ++i)
                if (entries[i].set == set && isReady[i])
                    c.write32(at + 4 + 4 * n++, entries[i].handle);
            c.write32(at, n);
            total += n;
        }
        return total;
    });
    provide(w, "#151", 2, [](Cpu &c) { // __WSAFDIsSet(s, fd_set)
        const uint32_t at = c.arg(1);
        const uint32_t count = std::min<uint32_t>(c.read32(at), 64);
        for (uint32_t i = 0; i < count; ++i)
            if (c.read32(at + 4 + 4 * i) == c.arg(0))
                return 1u;
        return 0u;
    });

    // Byte order and dotted addresses.
    auto swap16 = [](uint32_t v) { return ((v & 0xff) << 8) | ((v >> 8) & 0xff); };
    auto swap32 = [](uint32_t v) { return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24); };
    provide(w, "#9", 1, [swap16](Cpu &c) { return swap16(c.arg(0)); });  // htons
    provide(w, "#15", 1, [swap16](Cpu &c) { return swap16(c.arg(0)); }); // ntohs
    provide(w, "#8", 1, [swap32](Cpu &c) { return swap32(c.arg(0)); });  // htonl
    provide(w, "#14", 1, [swap32](Cpu &c) { return swap32(c.arg(0)); }); // ntohl
    provide(w, "#10", 1, [](Cpu &c) {                                    // inet_addr
        unsigned a = 0;
        unsigned b = 0;
        unsigned d = 0;
        unsigned e = 0;
        char extra = 0;
        if (std::sscanf(c.string(c.arg(0), 32).c_str(), "%u.%u.%u.%u%c", &a, &b, &d, &e, &extra) != 4 || a > 255 ||
            b > 255 || d > 255 || e > 255)
            return 0xffffffffu; // INADDR_NONE
        return a | b << 8 | d << 16 | e << 24;
    });
    // Results in a buffer of Winsock's own, as the specification allows:
    // inet_ntoa's text at +0, gethostbyname's hostent at +32 (name at +64,
    // its address list at +48, the address at +56).
    auto buffer = [state] {
        if (!state->buffer)
            state->buffer = state->process.memory().alloc(384);
        return state->buffer;
    };
    provide(w, "#11", 1, [buffer](Cpu &c) { // inet_ntoa
        const uint32_t v = c.arg(0);
        const uint32_t at = buffer();
        char text[16];
        std::snprintf(text, sizeof text, "%u.%u.%u.%u", v & 0xff, (v >> 8) & 0xff, (v >> 16) & 0xff, v >> 24);
        c.writeString(at, text, 16);
        return at;
    });
    // gethostname(name, length): the machine's (or, with Options::address,
    // that address, so each copy's is its own).
    auto ourName = [state, net] {
        if (state->options.address) {
            const uint32_t ip = state->options.address;
            return std::to_string(ip >> 24) + "." + std::to_string((ip >> 16) & 0xff) + "." +
                   std::to_string((ip >> 8) & 0xff) + "." + std::to_string(ip & 0xff);
        }
        return net ? net->hostName() : std::string("localhost");
    };
    provide(w, "#57", 2, [state, ourName, fail](Cpu &c) {
        if (!state->started)
            return fail(kNOTINITIALISED);
        const std::string name = ourName();
        if (name.size() + 1 > c.arg(1))
            return fail(kEFAULT);
        c.writeString(c.arg(0), name, c.arg(1));
        return 0u;
    });
    // gethostbyname(name): one IPv4 address; this machine's own name as
    // Options::address if set.
    provide(w, "#52", 1, [state, net, buffer, ourName, self, log](Cpu &c) -> uint32_t {
        if (!state->started) {
            state->lastError[self()] = kNOTINITIALISED;
            return 0;
        }
        const std::string name = c.string(c.arg(0), 256);
        uint32_t ip = 0;
        if (state->options.address && name == ourName())
            ip = state->options.address;
        else if (state->options.ipxOnly || !net->resolve(name, ip)) {
            state->lastError[self()] = kHostNotFound;
            log("gethostbyname " + name + ": not found");
            return 0;
        }
        const uint32_t at = buffer();
        const uint32_t h = at + 32;
        c.writeString(at + 64, name, 256);
        c.write32(h, at + 64);     // h_name
        c.write32(h + 4, at + 60); // h_aliases: none
        c.write16(h + 8, 2);       // AF_INET
        c.write16(h + 10, 4);
        c.write32(h + 12, at + 48); // h_addr_list
        c.write32(at + 48, at + 56);
        c.write32(at + 52, 0);
        c.write8(at + 56, uint8_t(ip >> 24));
        c.write8(at + 57, uint8_t(ip >> 16));
        c.write8(at + 58, uint8_t(ip >> 8));
        c.write8(at + 59, uint8_t(ip));
        c.write32(at + 60, 0);
        log("gethostbyname " + name + ": " + net::Address{ip, 0}.toString());
        return h;
    });
}

Winsock::~Winsock() {
    for (const auto &entry : _s->sockets)
        _s->options.sockets->close(entry.second.socket);
}

bool Winsock::inUse() const {
    return !_s->sockets.empty();
}

} // namespace reluva::x86
