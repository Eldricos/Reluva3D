// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/winsock.h"

#include "emulation/x86/winsock_state.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>

namespace reluva::x86 {

namespace {

using Result = net::Sockets::Result;

constexpr const char *kWinsock1 = "WSOCK32.dll";
constexpr const char *kWinsock2 = "WS2_32.dll";
constexpr uint32_t kMaxDatagram = 65507; // what fits an IPv4 datagram
constexpr uint32_t kStatusPending = 0x103;

constexpr uint32_t kFamilyInternet = 2;
constexpr uint32_t kFamilyIpx = 6;
constexpr uint32_t kStream = 1;
constexpr uint32_t kDatagram = 2;
constexpr uint32_t kTcp = 6;
constexpr uint32_t kUdp = 17;
constexpr uint32_t kIpx = 1000; // NSPROTO_IPX, its packet type (0-255) added

// send's and recv's flags.
constexpr uint32_t kFlagOutOfBand = 1;
constexpr uint32_t kFlagPeek = 2;

// Socket options (winsock2.h): the level, and its options.
constexpr uint32_t kLevelSocket = 0xffff;
constexpr uint32_t kLevelIp = 0;
constexpr uint32_t kLevelIpx = kIpx;
constexpr uint32_t kReuseAddress = 0x4;
constexpr uint32_t kDontLinger = 0xffffff7f;
constexpr uint32_t kLinger = 0x80;
constexpr uint32_t kSendBuffer = 0x1001;
constexpr uint32_t kReceiveBuffer = 0x1002;
constexpr uint32_t kSendTimeout = 0x1005;
constexpr uint32_t kReceiveTimeout = 0x1006;
constexpr uint32_t kErrorOption = 0x1007;
constexpr uint32_t kTypeOption = 0x1008;
constexpr uint32_t kAcceptsConnections = 0x2;
constexpr uint32_t kMaxMessageSize = 0x2003;
constexpr uint32_t kBroadcast = 0x20;

constexpr uint32_t bit(uint32_t event) {
    return 1u << event;
}

uint32_t readBool(Cpu &c, uint32_t at, uint32_t length) {
    return length >= 4 ? c.read32(at) : c.read8(at);
}

} // namespace

uint32_t winsockError(Result r) {
    switch (r) {
    case Result::kOk:
        return 0;
    case Result::kWouldBlock:
    case Result::kInProgress:
        return wsa::kWouldBlock;
    case Result::kRefused:
        return wsa::kRefused;
    case Result::kReset:
        return wsa::kReset;
    case Result::kNotConnected:
        return wsa::kNotConnected;
    case Result::kAddressInUse:
        return wsa::kAddressInUse;
    case Result::kAddressNotAvailable:
        return wsa::kAddressNotAvailable;
    case Result::kUnreachable:
        return wsa::kUnreachable;
    case Result::kTimedOut:
        return wsa::kTimedOut;
    case Result::kInvalid:
        return wsa::kInvalid;
    case Result::kFailed:
        break;
    }
    return wsa::kNetworkDown;
}

uint32_t readSocketAddress(const Cpu &c, uint32_t at, uint32_t length, net::Address &out) {
    if (!at || length < kSocketAddressSize || !c.valid(at, kSocketAddressSize))
        return wsa::kFault;
    if (c.read16(at) != kFamilyInternet)
        return wsa::kFamilyNotSupported;
    out.port = uint16_t(swapped16(c.read16(at + 2)));
    out.ip = swapped32(c.read32(at + 4));
    return 0;
}

bool writeSocketAddress(Cpu &c, uint32_t at, uint32_t lengthAt, const net::Address &a) {
    if (!c.valid(at, kSocketAddressSize) || (lengthAt && c.read32(lengthAt) < kSocketAddressSize))
        return false;
    c.write32(at, kFamilyInternet | swapped16(a.port) << 16);
    c.write32(at + 4, swapped32(a.ip));
    c.write32(at + 8, 0);
    c.write32(at + 12, 0);
    if (lengthAt)
        c.write32(lengthAt, kSocketAddressSize);
    return true;
}

// A SOCKADDR_IPX's network (4 bytes) is 0, this one; its node (6) begins
// with the IPv4 address that carries it, and its socket is the UDP port.
uint32_t Winsock::State::readAddress(const Cpu &c, const Socket &s, uint32_t at, uint32_t length, net::Address &out) {
    if (!s.ipx)
        return readSocketAddress(c, at, length, out);
    if (!at || length < kIpxAddressSize || !c.valid(at, kIpxAddressSize))
        return wsa::kFault;
    if (c.read16(at) != kFamilyIpx)
        return wsa::kFamilyNotSupported;
    out.ip = swapped32(c.read32(at + 6));
    out.port = uint16_t(swapped16(c.read16(at + 12)));
    return 0;
}

bool Winsock::State::writeAddress(Cpu &c, const Socket &s, uint32_t at, uint32_t lengthAt, const net::Address &a) {
    if (!s.ipx)
        return writeSocketAddress(c, at, lengthAt, a);
    if (!c.valid(at, kIpxAddressSize) || (lengthAt && c.read32(lengthAt) < kIpxAddressSize))
        return false;
    c.write16(at, kFamilyIpx);
    c.write32(at + 2, 0);
    c.write32(at + 6, swapped32(a.ip));
    c.write16(at + 10, 0);
    c.write16(at + 12, uint16_t(swapped16(a.port)));
    if (lengthAt)
        c.write32(lengthAt, kIpxAddressSize);
    return true;
}

Winsock::Winsock(Win32Process &process, std::shared_ptr<net::Sockets> network)
    : _s(std::make_shared<State>(*this, process, std::move(network))) {
    const auto update = [weak = std::weak_ptr<State>(_s)] {
        if (const auto state = weak.lock())
            state->update();
    };
    process.addEventSource(update);
    process.addMessageSource(update);
}

Winsock::~Winsock() {
    for (const auto &entry : _s->sockets)
        _s->net->close(entry.second.number);
}

void Winsock::update() {
    _s->update();
}

bool Winsock::inUse() const {
    return !_s->sockets.empty();
}

Winsock::State::State(Winsock &w, Win32Process &p, std::shared_ptr<net::Sockets> n)
    : owner(w), process(p), cpu(p.cpu()), net(std::move(n)) {
    addStartUp();
    addSockets();
    addTransfers();
    addOptions();
    addEvents();
    addNames();
    addAddresses();
}

// --- Supplying the calls

void Winsock::State::provide(uint32_t ordinal, const std::string &name, int args, Call fn) {
    process.provideStdcall(kWinsock2, name, args, std::move(fn));
    if (!ordinal)
        return;
    const uint32_t address = process.provided(kWinsock2, name);
    // The two DLLs number these three differently.
    const uint32_t second = name == "ioctlsocket" ? 10 : name == "inet_addr" ? 11 : name == "inet_ntoa" ? 12 : ordinal;
    process.provideData(kWinsock2, "#" + std::to_string(second), address);
    process.provideData(kWinsock1, "#" + std::to_string(ordinal), address);
    process.provideData(kWinsock1, name, address);
}

void Winsock::State::provideStarted(uint32_t ordinal, const std::string &name, int args, uint32_t failure, Call fn) {
    provide(ordinal, name, args, [this, failure, fn = std::move(fn)](Cpu &c) {
        if (started)
            return fn(c);
        setError(wsa::kNotStarted);
        return failure;
    });
}

void Winsock::State::provideSocket(uint32_t ordinal, const std::string &name, int args, SocketCall fn) {
    provideStarted(ordinal, name, args, kSocketError, [this, fn = std::move(fn)](Cpu &c) {
        const uint32_t handle = c.arg(0);
        Socket *s = find(handle);
        return s ? fn(c, handle, *s) : fail(wsa::kNotSocket);
    });
}

uint32_t Winsock::State::callSystem(const char *name, const std::vector<uint32_t> &args) {
    uint32_t r = 0;
    if (const Error e = cpu.call(process.provided("KERNEL32.dll", name), args, r))
        cpu.abort(e.message);
    return r;
}

// --- The state

void Winsock::State::setError(uint32_t e) {
    lastErrors[thread()] = e;
    process.setLastError(e); // WSAGetLastError is GetLastError on Windows
}

Winsock::State::Socket *Winsock::State::find(uint32_t handle) {
    const auto it = sockets.find(handle);
    return it == sockets.end() ? nullptr : &it->second;
}

uint32_t Winsock::State::add(Socket s) {
    const uint32_t handle = nextSocket;
    nextSocket += 4; // as handles are
    sockets.emplace(handle, std::move(s));
    return handle;
}

void Winsock::State::close(uint32_t handle) {
    const auto it = sockets.find(handle);
    net->close(it->second.number);
    sockets.erase(it);
    for (auto o = operations.begin(); o != operations.end();) {
        if (o->handle == handle) {
            finish(*o, wsa::kOperationAborted);
            o = operations.erase(o);
        } else {
            ++o;
        }
    }
}

bool Winsock::State::wait(const std::function<bool()> &ready, uint32_t timeoutMs) {
    if (ready())
        return true;
    bool ok = false;
    if (process.currentThread()) {
        ok = process.wait(ready, timeoutMs);
    } else {
        using Clock = std::chrono::steady_clock;
        const Clock::time_point began = Clock::now();
        uint64_t waited = 0;
        while (!ok && !process.ending() && (timeoutMs == kForever || waited < timeoutMs)) {
            process.suspensionCheckpoint();
            if (owner.waiting) {
                owner.waiting();
                ++waited;
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                waited = uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - began).count());
            }
            process.runThreads();
            ok = ready();
        }
    }
    if (process.ending())
        cpu.abort("the process is ending");
    return ok;
}

net::Sockets::Ready Winsock::State::poll(Socket &s) const {
    net::Sockets::Ready r = net->ready(s.number);
    if (!s.stream)
        return r;
    if (s.state == Socket::kConnecting) {
        if (r.failed) {
            s.state = Socket::kFailed;
            s.failure = s.error = winsockError(r.why);
        } else if (r.write) {
            s.state = Socket::kConnected;
        }
    } else if (s.state == Socket::kConnected) {
        // Without a reason it's urgent data, not a failure.
        if (r.failed && r.why != Result::kFailed)
            s.failure = s.error = winsockError(r.why);
        r.failed = false;
    }
    // The systems disagree on what a socket that isn't connected is ready for.
    if (s.state == Socket::kIdle || s.state == Socket::kFailed) {
        r.read = r.write = false;
        r.failed = s.state == Socket::kFailed;
    }
    return r;
}

// Windows tells of a lost connection only by the call that finds it lost,
// Linux by SO_ERROR, once: kept from either, so later calls answer alike.
uint32_t Winsock::State::streamError(Socket &s, Result r) {
    const uint32_t error = winsockError(r);
    if (!s.failure && (r == Result::kReset || r == Result::kTimedOut))
        s.failure = s.error = error;
    return error;
}

void Winsock::State::report(uint32_t handle, Socket &s, Event e, uint32_t error) {
    if (!(s.wanted & s.armed & bit(e)))
        return;
    s.armed &= ~bit(e);
    if (s.window) {
        if (process.window(s.window))
            process.postMessage(s.window, s.message, handle, bit(e) | error << 16);
        return;
    }
    s.recorded |= bit(e);
    s.errors[e] = error;
    process.setEvent(s.event);
}

void Winsock::State::notify(uint32_t handle, Socket &s) {
    if (!(s.wanted & s.armed))
        return;
    const net::Sockets::Ready ready = poll(s);
    if (!s.stream) {
        if (ready.read)
            report(handle, s, kRead);
        if (ready.write)
            report(handle, s, kWrite);
        return;
    }
    if (s.state == Socket::kListening) {
        if (ready.read)
            report(handle, s, kAccept);
        return;
    }
    if (s.connected && (s.state == Socket::kConnected || s.state == Socket::kFailed))
        report(handle, s, kConnect, s.state == Socket::kFailed ? s.failure : 0);
    if (s.state != Socket::kConnected)
        return;
    if (ready.write)
        report(handle, s, kWrite);
    if (!ready.read || !(s.wanted & s.armed & (bit(kRead) | bit(kClose))))
        return;
    uint8_t first = 0;
    size_t done = 0;
    const Result r = net->receive(s.number, &first, 1, done, true);
    if (r == Result::kOk && done)
        report(handle, s, kRead);
    else if (r != Result::kWouldBlock)
        report(handle, s, kClose, r == Result::kOk ? s.failure : streamError(s, r));
}

void Winsock::State::select(Socket &s, uint32_t wanted) {
    s.wanted = s.armed = wanted;
    s.recorded = 0;
    s.errors.fill(0);
    s.nonBlocking = true;
}

void Winsock::State::update() {
    for (auto &[handle, s] : sockets)
        notify(handle, s);
    // In the order they were made, each kind of a socket's on its own.
    std::vector<std::pair<uint32_t, bool>> held;
    for (auto o = operations.begin(); o != operations.end();) {
        const std::pair<uint32_t, bool> queue{o->handle, o->transfer.receive};
        Socket *s = find(o->handle);
        const uint32_t error =
            std::find(held.begin(), held.end(), queue) != held.end() ? wsa::kWouldBlock : attempt(*s, o->transfer);
        if (error == wsa::kWouldBlock) {
            held.push_back(queue);
            ++o;
            continue;
        }
        finish(*o, error);
        o = operations.erase(o);
    }
}

// --- Starting up

void Winsock::State::addStartUp() {
    // WSAStartup(version, WSADATA*): the version asked for, or the newest
    // before it.
    provide(115, "WSAStartup", 2, [this](Cpu &c) {
        constexpr uint32_t kDescription = 4;
        constexpr uint32_t kStatus = 261;
        constexpr uint32_t kMaxSockets = 390;
        constexpr uint32_t kSize = 400;
        if (!net)
            return wsa::kSystemNotReady;
        const uint32_t major = c.arg(0) & 0xff;
        const uint32_t minor = (c.arg(0) >> 8) & 0xff;
        if (!major)
            return wsa::kVersionNotSupported;
        const uint32_t at = c.arg(1);
        if (!c.valid(at, kSize))
            return wsa::kFault;
        const uint32_t version = major == 1   ? 1u | std::min(minor, 1u) << 8
                                 : major == 2 ? 2u | std::min(minor, 2u) << 8
                                              : 0x0202u;
        c.write32(at, version | 0x0202u << 16);
        c.writeString(at + kDescription, "Reluva Windows Sockets", 257);
        c.writeString(at + kStatus, "Running", 129);
        c.write16(at + kMaxSockets, 32767);
        c.write16(at + kMaxSockets + 2, uint16_t(kMaxDatagram));
        ++started;
        return 0u;
    });
    provideStarted(116, "WSACleanup", 0, kSocketError, [this](Cpu &) {
        if (--started == 0)
            while (!sockets.empty())
                close(sockets.begin()->first);
        return 0u;
    });
    provide(111, "WSAGetLastError", 0, [this](Cpu &) { return lastErrors[thread()]; });
    provide(112, "WSASetLastError", 1, [this](Cpu &c) {
        setError(c.arg(0));
        return 0u;
    });
    // Winsock 1.1's hook for blocking calls: kept, but not called, as
    // other threads run meanwhile.
    provideStarted(109, "WSASetBlockingHook", 1, 0, [this](Cpu &c) { return std::exchange(blockingHook, c.arg(0)); });
    provideStarted(110, "WSAUnhookBlockingHook", 0, kSocketError, [this](Cpu &) {
        blockingHook = 0;
        return 0u;
    });
    provide(114, "WSAIsBlocking", 0, [](Cpu &) { return 0u; });
    provideStarted(113, "WSACancelBlockingCall", 0, kSocketError, [this](Cpu &) { return fail(wsa::kInvalid); });
}

// --- Sockets and connections

uint32_t Winsock::State::openSocket(uint32_t family, uint32_t type, uint32_t protocol, bool overlapped) {
    const bool ipx = family == kFamilyIpx;
    if (!ipx && (owner.ipxOnly || (family && family != kFamilyInternet))) {
        say("socket: address family " + std::to_string(family) + " not supported");
        return fail(wsa::kFamilyNotSupported);
    }
    if (!type)
        type = protocol == kTcp ? kStream : protocol == kUdp ? kDatagram : 0;
    if (type != kStream && type != kDatagram) {
        say("socket: type " + std::to_string(type) + " not supported");
        return fail(wsa::kSocketTypeNotSupported);
    }
    if (ipx) {
        if (type != kDatagram || (protocol && (protocol < kIpx || protocol > kIpx + 255))) {
            say("socket: SPX not supported");
            return fail(wsa::kProtocolNotSupported);
        }
    } else if (protocol && protocol != (type == kStream ? kTcp : kUdp))
        return fail(protocol == kTcp || protocol == kUdp ? wsa::kPrototype : wsa::kProtocolNotSupported);
    Socket s;
    s.stream = type == kStream;
    s.ipx = ipx;
    s.overlapped = overlapped;
    s.number = net->open(s.stream ? net::Sockets::kStream : net::Sockets::kDatagram);
    if (s.number < 0)
        return fail(wsa::kTooManySockets);
    if (ipx) { // it may broadcast without asking
        net->setOption(s.number, net::Sockets::kBroadcast, 1);
        s.options[{kLevelSocket, kBroadcast}] = 1;
    }
    const uint32_t handle = add(std::move(s));
    say("socket " + std::to_string(handle) + (ipx ? ": IPX" : type == kStream ? ": TCP" : ": UDP"));
    return handle;
}

uint32_t Winsock::State::accept(Cpu &c, uint32_t handle) {
    const uint32_t at = c.arg(1);
    const uint32_t lengthAt = c.arg(2);
    if (at && (!c.valid(lengthAt, 4) || c.read32(lengthAt) < kSocketAddressSize || !c.valid(at, kSocketAddressSize)))
        return fail(wsa::kFault);
    while (true) {
        Socket *s = find(handle);
        if (!s)
            return fail(wsa::kInterrupted); // closed by another thread
        if (!s->stream)
            return fail(wsa::kOperationNotSupported);
        if (s->state != Socket::kListening)
            return fail(wsa::kInvalid);
        s->armed |= bit(kAccept);
        int number = -1;
        net::Address from;
        const Result r = net->accept(s->number, number, from);
        if (r == Result::kOk) {
            Socket made;
            made.number = number;
            made.stream = true;
            made.bound = true;
            made.state = Socket::kConnected;
            made.nonBlocking = s->nonBlocking;
            made.overlapped = s->overlapped;
            made.window = s->window;
            made.message = s->message;
            made.event = s->event;
            made.wanted = made.armed = s->wanted;
            const uint32_t h = add(std::move(made));
            if (at)
                writeSocketAddress(c, at, lengthAt, from);
            say("socket " + std::to_string(h) + ": accepted by " + std::to_string(handle) + " from " + from.toString());
            return h;
        }
        if (r != Result::kWouldBlock || s->nonBlocking)
            return fail(winsockError(r));
        const int listener = s->number;
        if (!wait([this, listener] { return net->ready(listener).read || net->ready(listener).failed; }, kForever))
            return fail(wsa::kInterrupted);
    }
}

uint32_t Winsock::State::connect(uint32_t handle, const net::Address &to) {
    Socket *s = find(handle);
    if (s->stream) {
        if (s->state == Socket::kConnecting)
            poll(*s);
        if (s->state == Socket::kConnecting)
            return fail(wsa::kAlready);
        if (s->state == Socket::kConnected)
            return fail(wsa::kIsConnected);
        if (s->state == Socket::kListening)
            return fail(wsa::kInvalid);
    }
    if (!to.ip || !to.port)
        return fail(wsa::kAddressNotAvailable);
    const Result r = net->connect(s->number, to);
    say("socket " + std::to_string(handle) + ": connect to " + to.toString());
    if (r != Result::kOk && r != Result::kInProgress)
        return fail(winsockError(r));
    s->bound = true;
    if (!s->stream) {
        s->state = Socket::kConnected;
        return 0;
    }
    s->state = r == Result::kOk ? Socket::kConnected : Socket::kConnecting;
    s->connected = true;
    s->failure = 0;
    s->armed = s->wanted;
    if (s->nonBlocking) // it goes on, even where the network was quicker
        return fail(wsa::kWouldBlock);
    wait(
        [this, handle] {
            Socket *now = find(handle);
            if (now)
                poll(*now);
            return !now || now->state != Socket::kConnecting;
        },
        kForever);
    s = find(handle);
    if (!s || s->state == Socket::kConnecting)
        return fail(wsa::kInterrupted);
    return s->state == Socket::kConnected ? 0u : fail(s->failure);
}

void Winsock::State::addSockets() {
    provideStarted(23, "socket", 3, kSocketError,
                   [this](Cpu &c) { return openSocket(c.arg(0), c.arg(1), c.arg(2), true); });
    // WSASocket(family, type, protocol, WSAPROTOCOL_INFO*, group, flags)
    for (const char *name : {"WSASocketA", "WSASocketW"})
        provideStarted(0, name, 6, kSocketError, [this](Cpu &c) {
            constexpr uint32_t kFromInfo = 0xffffffff; // FROM_PROTOCOL_INFO
            constexpr uint32_t kOverlapped = 1;
            const uint32_t info = c.arg(3);
            if (info && !c.valid(info, 100))
                return fail(wsa::kFault);
            const auto field = [&](int argument, uint32_t offset) {
                return info && c.arg(argument) == kFromInfo ? c.read32(info + offset) : c.arg(argument);
            };
            return openSocket(field(0, 76), field(1, 88), field(2, 92), c.arg(5) & kOverlapped);
        });
    provideSocket(3, "closesocket", 1, [this](Cpu &, uint32_t handle, Socket &) {
        close(handle);
        say("socket " + std::to_string(handle) + ": closed");
        return 0u;
    });
    provideSocket(2, "bind", 3, [this](Cpu &c, uint32_t handle, Socket &s) {
        net::Address at;
        if (const uint32_t e = readAddress(c, s, c.arg(1), c.arg(2), at))
            return fail(e);
        if (s.bound)
            return fail(wsa::kInvalid);
        if (s.ipx)
            at.ip = owner.address;
        const Result r = net->bind(s.number, at);
        say("socket " + std::to_string(handle) + ": bind to " + at.toString() + (r == Result::kOk ? "" : " failed"));
        if (r != Result::kOk)
            return fail(winsockError(r));
        s.bound = true;
        return 0u;
    });
    provideSocket(13, "listen", 2, [this](Cpu &c, uint32_t, Socket &s) {
        if (!s.stream)
            return fail(wsa::kOperationNotSupported);
        if (s.state == Socket::kConnected)
            return fail(wsa::kIsConnected);
        if (!s.bound)
            return fail(wsa::kInvalid);
        const Result r = net->listen(s.number, int(std::min(c.arg(1), 200u))); // SOMAXCONN is the largest int
        if (r != Result::kOk)
            return fail(winsockError(r));
        s.state = Socket::kListening;
        return 0u;
    });
    provideSocket(1, "accept", 3, [this](Cpu &c, uint32_t handle, Socket &) { return accept(c, handle); });
    // WSAAccept(socket, address, length, condition, its data)
    provideSocket(0, "WSAAccept", 5, [this](Cpu &c, uint32_t handle, Socket &) {
        if (c.arg(3)) {
            say("WSAAccept: a condition isn't supported");
            return fail(wsa::kOperationNotSupported);
        }
        return accept(c, handle);
    });
    for (const auto &[ordinal, name, args] : {std::tuple{4, "connect", 3}, std::tuple{0, "WSAConnect", 7}})
        provideSocket(uint32_t(ordinal), name, args, [this](Cpu &c, uint32_t handle, Socket &s) {
            net::Address to;
            const uint32_t e = readAddress(c, s, c.arg(1), c.arg(2), to);
            return e ? fail(e) : connect(handle, to);
        });
    const auto shut = [this](Socket &s, uint32_t how) {
        if (how > 2)
            return fail(wsa::kInvalid);
        if (s.stream && s.state != Socket::kConnected)
            return fail(wsa::kNotConnected);
        if (s.stream) // for datagrams there's nothing to tell the other end
            net->shutdown(s.number, int(how));
        s.noReceive = s.noReceive || how != 1;
        s.noSend = s.noSend || how != 0;
        return 0u;
    };
    provideSocket(22, "shutdown", 2, [shut](Cpu &c, uint32_t, Socket &s) { return shut(s, c.arg(1)); });
    provideSocket(0, "WSARecvDisconnect", 2, [shut](Cpu &, uint32_t, Socket &s) { return shut(s, 0); });
    provideSocket(0, "WSASendDisconnect", 2, [shut](Cpu &, uint32_t, Socket &s) { return shut(s, 1); });
    provideSocket(5, "getpeername", 3, [this](Cpu &c, uint32_t, Socket &s) {
        net::Address a;
        if (s.state == Socket::kConnecting)
            poll(s);
        if (s.state != Socket::kConnected || net->peerAddress(s.number, a) != Result::kOk)
            return fail(wsa::kNotConnected);
        return writeAddress(c, s, c.arg(1), c.arg(2), a) ? 0u : fail(wsa::kFault);
    });
    provideSocket(6, "getsockname", 3, [this](Cpu &c, uint32_t, Socket &s) {
        net::Address a;
        if (!s.bound || net->localAddress(s.number, a) != Result::kOk)
            return fail(wsa::kInvalid);
        if (s.ipx && !a.ip) // IPX has no "any" node
            a.ip = ownAddress();
        return writeAddress(c, s, c.arg(1), c.arg(2), a) ? 0u : fail(wsa::kFault);
    });
}

// --- Sending and receiving

uint32_t Winsock::State::receive(Socket &s, Transfer &t) {
    if (s.noReceive)
        return wsa::kShutdown;
    uint32_t room = 0;
    for (const Buffer &b : t.buffers)
        room += b.size;
    size_t done = 0;
    uint32_t error = 0;
    if (s.stream) {
        if (s.state != Socket::kConnected)
            return s.failure && s.state == Socket::kFailed ? s.failure : wsa::kNotConnected;
        if (!room)
            return 0;
        datagram.resize(std::min(room, 1u << 20));
        const Result r = net->receive(s.number, datagram.data(), datagram.size(), done, t.peek);
        if (r != Result::kOk)
            return streamError(s, r);
        if (!done && s.failure)
            return s.failure;
    } else {
        if (!s.bound)
            return wsa::kInvalid;
        // Whole, to know whether it was too large.
        datagram.resize(65536);
        net::Address from;
        Result r = net->receiveFrom(s.number, datagram.data(), datagram.size(), done, from, t.peek);
        // What an earlier one sent came to nothing, which IPX doesn't tell.
        while (s.ipx && (r == Result::kRefused || r == Result::kReset))
            r = net->receiveFrom(s.number, datagram.data(), datagram.size(), done, from, t.peek);
        if (r != Result::kOk)
            return r == Result::kRefused ? wsa::kReset : winsockError(r);
        if (t.from)
            writeAddress(cpu, s, t.from, t.fromLength, from);
        if (done > room) {
            done = room;
            error = wsa::kMessageSize;
        }
    }
    size_t at = 0;
    for (const Buffer &b : t.buffers)
        for (uint32_t i = 0; i < b.size && at < done; ++i)
            cpu.write8(b.address + i, datagram[at++]);
    t.bytes = uint32_t(done);
    return error;
}

uint32_t Winsock::State::send(Socket &s, Transfer &t) {
    if (s.noSend)
        return wsa::kShutdown;
    if (s.stream) {
        if (s.state != Socket::kConnected)
            return wsa::kNotConnected;
        if (s.failure)
            return s.failure;
        while (t.sent < t.data.size()) {
            size_t done = 0;
            const Result r = net->send(s.number, t.data.data() + t.sent, t.data.size() - t.sent, done);
            if (r != Result::kOk)
                return streamError(s, r);
            t.sent += done;
            t.bytes = uint32_t(t.sent);
        }
        return 0;
    }
    if (t.data.size() > kMaxDatagram)
        return wsa::kMessageSize;
    Result r = Result::kOk;
    if (t.to) {
        const bool everyone = t.to->ip == net::Address::broadcast(0).ip;
        if (everyone && !s.options[{kLevelSocket, kBroadcast}])
            return wsa::kAccess;
        if (everyone && !owner.broadcastTo.empty()) {
            for (const uint32_t ip : owner.broadcastTo)
                r = net->sendTo(s.number, {ip, t.to->port}, t.data.data(), t.data.size());
        } else {
            r = net->sendTo(s.number, *t.to, t.data.data(), t.data.size());
        }
    } else {
        if (s.state != Socket::kConnected)
            return wsa::kNotConnected;
        size_t done = 0;
        r = net->send(s.number, t.data.data(), t.data.size(), done);
        if (r == Result::kRefused) // an earlier one's fate: this one's lost as quietly
            r = Result::kOk;
    }
    if (r != Result::kOk)
        return winsockError(r);
    s.bound = true;
    t.bytes = uint32_t(t.data.size());
    return 0;
}

uint32_t Winsock::State::attempt(Socket &s, Transfer &t) {
    if (s.stream && (s.state == Socket::kConnecting || s.state == Socket::kConnected))
        poll(s);
    const uint32_t error = t.receive ? receive(s, t) : send(s, t);
    if (t.receive)
        s.armed |= bit(kRead);
    else if (error == wsa::kWouldBlock)
        s.armed |= bit(kWrite);
    return error;
}

uint32_t Winsock::State::transfer(uint32_t handle, Transfer &t) {
    while (true) {
        Socket *s = find(handle);
        if (!s)
            return wsa::kInterrupted; // closed by another thread
        const uint32_t error = pending(handle, t.receive) ? wsa::kWouldBlock : attempt(*s, t);
        if (error != wsa::kWouldBlock)
            return error;
        if (s->nonBlocking)
            return t.bytes ? 0 : error; // a stream may take a part
        const uint32_t timeout = t.receive ? s->receiveTimeout : s->sendTimeout;
        const bool ok = wait(
            [this, handle, &t] {
                update();
                Socket *now = find(handle);
                if (!now)
                    return true;
                const net::Sockets::Ready r = poll(*now);
                return !pending(handle, t.receive) && (r.failed || (t.receive ? r.read : r.write));
            },
            timeout ? timeout : kForever);
        if (!ok)
            return process.ending() ? wsa::kInterrupted : wsa::kTimedOut;
    }
}

bool Winsock::State::pending(uint32_t handle, bool receive) const {
    return std::any_of(operations.begin(), operations.end(),
                       [&](const Operation &o) { return o.handle == handle && o.transfer.receive == receive; });
}

// An OVERLAPPED under way has its first word STATUS_PENDING, which programs
// look at (HasOverlappedIoCompleted). What it holds after is the system's
// own business: here, the error, the bytes, and a receive's flags.
void Winsock::State::finish(const Operation &o, uint32_t error) const {
    cpu.write32(o.overlapped + 4, o.transfer.bytes);
    cpu.write32(o.overlapped + 8, 0);
    cpu.write32(o.overlapped, error);
    if (const uint32_t event = cpu.read32(o.overlapped + 16))
        process.setEvent(event);
}

uint32_t Winsock::State::start(uint32_t handle, Transfer t, uint32_t bytesAt, uint32_t flagsAt, uint32_t overlapped,
                               uint32_t routine) {
    if (!overlapped || !find(handle)->overlapped) {
        if (!cpu.valid(bytesAt, 4))
            return fail(wsa::kFault);
        const uint32_t error = transfer(handle, t);
        if (error && error != wsa::kMessageSize)
            return fail(error);
        cpu.write32(bytesAt, t.bytes);
        if (flagsAt)
            cpu.write32(flagsAt, 0);
        return error ? fail(error) : 0;
    }
    if (routine) {
        say("an overlapped call's completion routine isn't supported");
        return fail(wsa::kOperationNotSupported);
    }
    if (!cpu.valid(overlapped, 20))
        return fail(wsa::kFault);
    if (const uint32_t event = cpu.read32(overlapped + 16)) {
        process.trackEvent(event);
        callSystem("ResetEvent", {event});
    }
    Operation o{handle, overlapped, std::move(t)};
    cpu.write32(overlapped, kStatusPending);
    const uint32_t error = pending(handle, o.transfer.receive) ? wsa::kWouldBlock : attempt(*find(handle), o.transfer);
    if (error == wsa::kWouldBlock) {
        operations.push_back(std::move(o));
        return fail(wsa::kIoPending);
    }
    if (error && error != wsa::kMessageSize) {
        cpu.write32(overlapped, error);
        return fail(error);
    }
    finish(o, error);
    if (bytesAt)
        cpu.write32(bytesAt, o.transfer.bytes);
    if (flagsAt)
        cpu.write32(flagsAt, 0);
    return error ? fail(error) : 0;
}

void Winsock::State::addTransfers() {
    // A buffer to send, from the program's memory; false if it isn't there.
    const auto take = [](Cpu &c, uint32_t at, uint32_t size, std::vector<uint8_t> &data) {
        if (size && !c.valid(at, size))
            return false;
        for (uint32_t i = 0; i < size; ++i)
            data.push_back(c.read8(at + i));
        return true;
    };
    // The WSABUFs (size, address) at `at`.
    const auto takeBuffers = [take](Cpu &c, uint32_t at, uint32_t count, Transfer &t) {
        if (count > 0x10000 || !c.valid(at, 8 * count))
            return false;
        for (uint32_t i = 0; i < count; ++i) {
            const Buffer b{c.read32(at + 8 * i + 4), c.read32(at + 8 * i)};
            if (t.receive ? b.size && !c.valid(b.address, b.size) : !take(c, b.address, b.size, t.data))
                return false;
            t.buffers.push_back(b);
        }
        return true;
    };
    const auto takeTo = [](Cpu &c, const Socket &s, uint32_t at, uint32_t length, Transfer &t) {
        if (!at || s.stream) // a stream's goes to its other end
            return 0u;
        net::Address to;
        const uint32_t e = readAddress(c, s, at, length, to);
        t.to = to;
        return e ? e : to.ip && to.port ? 0u : wsa::kAddressNotAvailable;
    };
    const auto refused = [this](uint32_t flags) {
        if (flags & kFlagOutOfBand)
            say("urgent (out-of-band) data isn't supported");
        return flags & kFlagOutOfBand;
    };
    const auto run = [this](uint32_t handle, Transfer &t) {
        const uint32_t error = transfer(handle, t);
        return error ? fail(error) : t.bytes;
    };

    // send(socket, data, size, flags), sendto(..., to, length)
    for (const auto &[ordinal, name, args] : {std::tuple{19u, "send", 4}, std::tuple{20u, "sendto", 6}})
        provideSocket(ordinal, name, args,
                      [this, take, takeTo, refused, run, addressed = args == 6](Cpu &c, uint32_t handle, Socket &s) {
                          Transfer t;
                          if (refused(c.arg(3)))
                              return fail(wsa::kOperationNotSupported);
                          if (!take(c, c.arg(1), c.arg(2), t.data))
                              return fail(wsa::kFault);
                          if (addressed)
                              if (const uint32_t e = takeTo(c, s, c.arg(4), c.arg(5), t))
                                  return fail(e);
                          return run(handle, t);
                      });
    // recv(socket, buffer, size, flags), recvfrom(..., from, length)
    for (const auto &[ordinal, name, args] : {std::tuple{16u, "recv", 4}, std::tuple{17u, "recvfrom", 6}})
        provideSocket(ordinal, name, args,
                      [this, refused, run, addressed = args == 6](Cpu &c, uint32_t handle, Socket &s) {
                          Transfer t;
                          t.receive = true;
                          t.peek = c.arg(3) & kFlagPeek;
                          t.buffers = {{c.arg(1), c.arg(2)}};
                          if (refused(c.arg(3)))
                              return fail(wsa::kOperationNotSupported);
                          if (c.arg(2) && !c.valid(c.arg(1), c.arg(2)))
                              return fail(wsa::kFault);
                          if (addressed && c.arg(4)) {
                              if (!c.valid(c.arg(5), 4) || c.read32(c.arg(5)) < addressSize(s))
                                  return fail(wsa::kFault);
                              t.from = c.arg(4);
                              t.fromLength = c.arg(5);
                          }
                          return run(handle, t);
                      });
    // WSASend(socket, WSABUF*, count, sent*, flags, [to, length,]
    // overlapped, routine), WSASendTo
    for (const auto &[name, extra] : {std::pair{"WSASend", 0}, std::pair{"WSASendTo", 2}})
        provideSocket(0, name, 7 + extra,
                      [this, takeBuffers, takeTo, refused, extra = extra](Cpu &c, uint32_t handle, Socket &s) {
                          Transfer t;
                          if (refused(c.arg(4)))
                              return fail(wsa::kOperationNotSupported);
                          if (!takeBuffers(c, c.arg(1), c.arg(2), t))
                              return fail(wsa::kFault);
                          if (extra)
                              if (const uint32_t e = takeTo(c, s, c.arg(5), c.arg(6), t))
                                  return fail(e);
                          return start(handle, std::move(t), c.arg(3), 0, c.arg(5 + extra), c.arg(6 + extra));
                      });
    // WSARecv(socket, WSABUF*, count, received*, flags*, [from, length*,]
    // overlapped, routine), WSARecvFrom
    for (const auto &[name, extra] : {std::pair{"WSARecv", 0}, std::pair{"WSARecvFrom", 2}})
        provideSocket(0, name, 7 + extra,
                      [this, takeBuffers, refused, extra = extra](Cpu &c, uint32_t handle, Socket &s) {
                          Transfer t;
                          t.receive = true;
                          if (!c.valid(c.arg(4), 4))
                              return fail(wsa::kFault);
                          const uint32_t flags = c.read32(c.arg(4));
                          if (refused(flags))
                              return fail(wsa::kOperationNotSupported);
                          t.peek = flags & kFlagPeek;
                          if (!takeBuffers(c, c.arg(1), c.arg(2), t))
                              return fail(wsa::kFault);
                          if (extra && c.arg(5)) {
                              if (!c.valid(c.arg(6), 4) || c.read32(c.arg(6)) < addressSize(s))
                                  return fail(wsa::kFault);
                              t.from = c.arg(5);
                              t.fromLength = c.arg(6);
                          }
                          return start(handle, std::move(t), c.arg(3), c.arg(4), c.arg(5 + extra), c.arg(6 + extra));
                      });
    // WSAGetOverlappedResult(socket, overlapped, bytes*, wait, flags*): a BOOL
    provideStarted(0, "WSAGetOverlappedResult", 5, 0, [this](Cpu &c) {
        const uint32_t overlapped = c.arg(1);
        const auto refuse = [this](uint32_t e) {
            setError(e);
            return 0u;
        };
        if (!find(c.arg(0)))
            return refuse(wsa::kNotSocket);
        if (!c.valid(overlapped, 20) || !c.valid(c.arg(2), 4) || !c.valid(c.arg(4), 4))
            return refuse(wsa::kInvalidParameter);
        const auto done = [this, &c, overlapped] {
            update();
            return c.read32(overlapped) != kStatusPending;
        };
        if (!done() && (!c.arg(3) || !wait(done, kForever)))
            return refuse(wsa::kIoIncomplete);
        const uint32_t error = c.read32(overlapped);
        if (error)
            return refuse(error);
        c.write32(c.arg(2), c.read32(overlapped + 4));
        c.write32(c.arg(4), c.read32(overlapped + 8));
        return 1u;
    });
}

// --- Options

uint32_t Winsock::State::setOption(Cpu &c, Socket &s) {
    using Option = net::Sockets::Option;
    const uint32_t level = c.arg(1);
    const uint32_t name = c.arg(2);
    const uint32_t at = c.arg(3);
    const uint32_t length = c.arg(4);
    if (!length || !c.valid(at, std::min(length, 4u)))
        return fail(wsa::kFault);
    const uint32_t value = readBool(c, at, length);
    if (level == kLevelIp) {
        constexpr uint32_t kJoin1 = 5; // IP_ADD_MEMBERSHIP, Winsock 1.1's and 2's
        constexpr uint32_t kJoin2 = 12;
        if (name == kJoin1 || name == kJoin2) {
            say("setsockopt: multicast isn't supported");
            return fail(wsa::kNoProtocolOption);
        }
        s.options[{level, name}] = value;
        return 0;
    }
    std::optional<Option> option;
    if (level == kTcp && name == 1) {
        option = Option::kNoDelay;
    } else if (level == kLevelSocket) {
        switch (name) {
        case kBroadcast:
            option = Option::kBroadcast;
            break;
        case kReuseAddress:
            option = Option::kReuseAddress;
            break;
        case 0x8:
            option = Option::kKeepAlive;
            break;
        case kSendBuffer:
            option = Option::kSendBuffer;
            break;
        case kReceiveBuffer:
            option = Option::kReceiveBuffer;
            break;
        case kSendTimeout:
            s.sendTimeout = value;
            break;
        case kReceiveTimeout:
            s.receiveTimeout = value;
            break;
        case kLinger: // a LINGER: on, seconds
            net->setOption(s.number, Option::kLinger, (value & 0xffff) ? int(value >> 16) : -1);
            break;
        case kDontLinger:
            net->setOption(s.number, Option::kLinger, -1);
            s.options.erase({kLevelSocket, kLinger});
            return 0;
        default:
            say("setsockopt: option " + std::to_string(name) + " has no effect");
            break;
        }
    } else {
        return fail(wsa::kNoProtocolOption);
    }
    if (option)
        net->setOption(s.number, *option, int(value));
    s.options[{level, name}] = value;
    return 0;
}

uint32_t Winsock::State::getOption(Cpu &c, Socket &s) {
    const uint32_t level = c.arg(1);
    const uint32_t name = c.arg(2);
    const uint32_t at = c.arg(3);
    const uint32_t lengthAt = c.arg(4);
    if (!c.valid(lengthAt, 4))
        return fail(wsa::kFault);
    const uint32_t length = std::min(c.read32(lengthAt), 4u);
    if (!length || !c.valid(at, length))
        return fail(wsa::kFault);
    if (level != kLevelSocket && level != kTcp && level != kLevelIp && !(s.ipx && level == kLevelIpx))
        return fail(wsa::kNoProtocolOption);
    if (level == kLevelIpx)
        return getIpxOption(c, name, at, lengthAt);
    uint32_t value = 0;
    if (const auto set = s.options.find({level, name}); set != s.options.end())
        value = set->second;
    else if (level == kLevelSocket && (name == kSendBuffer || name == kReceiveBuffer))
        value = 8192; // Windows XP's
    if (level == kLevelSocket) {
        if (name == kErrorOption) {
            poll(s);
            value = std::exchange(s.error, 0);
        } else if (name == kTypeOption) {
            value = s.stream ? kStream : kDatagram;
        } else if (name == kAcceptsConnections) {
            value = s.state == Socket::kListening;
        } else if (name == kMaxMessageSize) {
            value = s.stream ? 0 : kMaxDatagram;
        } else if (name == kDontLinger) {
            const auto linger = s.options.find({kLevelSocket, kLinger});
            value = linger == s.options.end() || !(linger->second & 0xffff);
        }
    }
    for (uint32_t i = 0; i < length; ++i)
        c.write8(at + i, uint8_t(value >> (8 * i)));
    c.write32(lengthAt, length);
    return 0;
}

uint32_t Winsock::State::getIpxOption(Cpu &c, uint32_t name, uint32_t at, uint32_t lengthAt) {
    constexpr uint32_t kAdapter = 0x4007;      // IPX_ADDRESS
    constexpr uint32_t kAdapterCount = 0x400d; // IPX_MAX_ADAPTER_NUM
    if (name == kAdapterCount) {
        if (c.read32(lengthAt) < 4)
            return fail(wsa::kFault);
        c.write32(at, 1);
        c.write32(lengthAt, 4);
        return 0;
    }
    if (name == kAdapter) {
        constexpr uint32_t kSize = 24; // IPX_ADDRESS_DATA: its first word, the adapter asked about, stays
        if (c.read32(lengthAt) < kSize || !c.valid(at, kSize))
            return fail(wsa::kFault);
        for (uint32_t i = 4; i < kSize; i += 4)
            c.write32(at + i, 0);
        c.write32(at + 8, swapped32(ownAddress()));
        c.write8(at + 15, 1);       // it's up
        c.write32(at + 16, 1470);   // the largest packet: what a UDP datagram carries safely
        c.write32(at + 20, 100000); // its speed, in 100 bits a second
        c.write32(lengthAt, kSize);
        return 0;
    }
    say("getsockopt: IPX's option " + std::to_string(name) + " isn't supported");
    return fail(wsa::kNoProtocolOption);
}

uint32_t Winsock::State::control(Cpu &c, Socket &s, uint32_t code, uint32_t in, uint32_t out) {
    constexpr uint32_t kSetNonBlocking = 0x8004667e; // FIONBIO
    constexpr uint32_t kBytesWaiting = 0x4004667f;   // FIONREAD
    constexpr uint32_t kAtMark = 0x40047307;         // SIOCATMARK
    constexpr uint32_t kReportResets = 0x9800000c;   // SIO_UDP_CONNRESET
    constexpr uint32_t kKeepAliveTimes = 0x98000004; // SIO_KEEPALIVE_VALS
    if (code == kSetNonBlocking) {
        if (!c.valid(in, 4))
            return fail(wsa::kFault);
        const bool on = c.read32(in) != 0;
        if (!on && s.wanted) // a socket that tells of events doesn't block
            return fail(wsa::kInvalid);
        s.nonBlocking = on;
        return 0;
    }
    if (code == kBytesWaiting || code == kAtMark) {
        if (!c.valid(out, 4))
            return fail(wsa::kFault);
        uint32_t value = 1;
        if (code == kBytesWaiting)
            net->pending(s.number, value);
        c.write32(out, value);
        return 0;
    }
    if (code == kReportResets || code == kKeepAliveTimes)
        return 0;
    say("ioctl " + std::to_string(code) + " isn't supported");
    return fail(wsa::kOperationNotSupported);
}

void Winsock::State::addOptions() {
    provideSocket(21, "setsockopt", 5, [this](Cpu &c, uint32_t, Socket &s) { return setOption(c, s); });
    provideSocket(7, "getsockopt", 5, [this](Cpu &c, uint32_t, Socket &s) { return getOption(c, s); });
    provideSocket(12, "ioctlsocket", 3,
                  [this](Cpu &c, uint32_t, Socket &s) { return control(c, s, c.arg(1), c.arg(2), c.arg(2)); });
    // WSAIoctl(socket, code, in, size, out, size, bytes*, overlapped, routine)
    provideSocket(0, "WSAIoctl", 9, [this](Cpu &c, uint32_t, Socket &s) {
        const uint32_t result = control(c, s, c.arg(1), c.arg(2), c.arg(4));
        if (!result && c.arg(6))
            c.write32(c.arg(6), c.arg(4) ? std::min(c.arg(5), 4u) : 0);
        return result;
    });
}

// --- Knowing when

uint32_t Winsock::State::selectSets(Cpu &c) {
    struct Entry {
        uint32_t handle;
        int set; // 0 read, 1 write, 2 failed
        bool ready;
    };
    std::vector<Entry> entries;
    for (int set = 0; set < 3; ++set) {
        const uint32_t at = c.arg(1 + set);
        if (!at)
            continue;
        const uint32_t count = c.valid(at, 4) ? c.read32(at) : kSocketError;
        if (count > 0x10000 || !c.valid(at + 4, 4 * count))
            return fail(wsa::kFault);
        for (uint32_t i = 0; i < count; ++i) {
            entries.push_back({c.read32(at + 4 + 4 * i), set, false});
            if (!find(entries.back().handle))
                return fail(wsa::kNotSocket);
        }
    }
    if (entries.empty())
        return fail(wsa::kInvalid);
    uint32_t timeout = kForever;
    if (const uint32_t at = c.arg(4)) { // a timeval: seconds, microseconds
        if (!c.valid(at, 8))
            return fail(wsa::kFault);
        const uint64_t ms = uint64_t(c.read32(at)) * 1000 + (uint64_t(c.read32(at + 4)) + 999) / 1000;
        timeout = uint32_t(std::min<uint64_t>(ms, kForever - 1));
    }
    const auto look = [&] {
        bool any = false;
        for (Entry &e : entries) {
            Socket *s = find(e.handle);
            const net::Sockets::Ready r = s ? poll(*s) : net::Sockets::Ready{};
            e.ready = e.set == 0 ? r.read : e.set == 1 ? r.write : r.failed && s->stream;
            any = any || e.ready || !s;
        }
        return any;
    };
    wait(look, timeout);
    uint32_t total = 0;
    for (int set = 0; set < 3; ++set) {
        const uint32_t at = c.arg(1 + set);
        if (!at)
            continue;
        uint32_t count = 0;
        for (const Entry &e : entries)
            if (e.set == set && e.ready)
                c.write32(at + 4 + 4 * count++, e.handle);
        c.write32(at, count);
        total += count;
    }
    return total;
}

// WSAWaitForMultipleEvents(count, events, all, time, alertable), as
// KERNEL32's; without host threads there's only its wait for one.
uint32_t Winsock::State::waitForEvents(Cpu &c) {
    constexpr uint32_t kTimeout = 0x102;
    const uint32_t count = c.arg(0);
    const uint32_t events = c.arg(1);
    if (!count || count > 64 || !c.valid(events, 4 * count))
        return fail(wsa::kInvalidParameter);
    if (process.hostThreads())
        return callSystem("WaitForMultipleObjects", {count, events, c.arg(2), c.arg(3)});
    std::vector<bool> set(count);
    uint32_t which = 0;
    const bool all = c.arg(2) != 0;
    const auto look = [&] {
        for (uint32_t i = 0; i < count; ++i) {
            if (set[i])
                continue;
            set[i] = callSystem("WaitForSingleObject", {c.read32(events + 4 * i), 0}) == 0;
            if (set[i] && !all) {
                which = i;
                return true;
            }
        }
        return std::all_of(set.begin(), set.end(), [](bool b) { return b; });
    };
    return wait(look, c.arg(3)) ? which : kTimeout;
}

void Winsock::State::addEvents() {
    // select(ignored, read, write, failed, time): each set a count and its
    // sockets, left with those that are ready.
    provideStarted(18, "select", 5, kSocketError, [this](Cpu &c) { return selectSets(c); });
    provide(151, "__WSAFDIsSet", 2, [](Cpu &c) {
        const uint32_t at = c.arg(1);
        const uint32_t count = c.read32(at);
        for (uint32_t i = 0; i < count && c.valid(at + 4 + 4 * i, 4); ++i)
            if (c.read32(at + 4 + 4 * i) == c.arg(0))
                return 1u;
        return 0u;
    });
    // WSAAsyncSelect(socket, window, message, events)
    provideSocket(101, "WSAAsyncSelect", 4, [this](Cpu &c, uint32_t handle, Socket &s) {
        if (!process.window(c.arg(1)))
            return fail(wsa::kInvalid);
        s.window = c.arg(1);
        s.message = c.arg(2);
        s.event = 0;
        select(s, c.arg(3));
        notify(handle, s);
        return 0u;
    });
    // WSAEventSelect(socket, event, events)
    provideSocket(0, "WSAEventSelect", 3, [this](Cpu &c, uint32_t handle, Socket &s) {
        if (!c.arg(1) && c.arg(2))
            return fail(wsa::kInvalid);
        s.window = 0;
        s.event = c.arg(1);
        process.trackEvent(s.event);
        select(s, c.arg(2));
        notify(handle, s);
        return 0u;
    });
    // WSAEnumNetworkEvents(socket, event, WSANETWORKEVENTS*)
    provideSocket(0, "WSAEnumNetworkEvents", 3, [this](Cpu &c, uint32_t handle, Socket &s) {
        const uint32_t out = c.arg(2);
        if (!c.valid(out, 4 + 4 * kEvents))
            return fail(wsa::kFault);
        notify(handle, s);
        if (c.arg(1))
            callSystem("ResetEvent", {c.arg(1)});
        c.write32(out, s.recorded);
        for (uint32_t i = 0; i < kEvents; ++i)
            if (s.recorded & bit(i))
                c.write32(out + 4 + 4 * i, s.errors[i]);
        s.recorded = 0;
        return 0u;
    });
    provide(0, "WSACreateEvent", 0, [this](Cpu &) {
        const uint32_t event = callSystem("CreateEventA", {0, 1, 0, 0});
        process.trackEvent(event);
        return event;
    });
    for (const auto &[name, system] : {std::pair{"WSACloseEvent", "CloseHandle"}, std::pair{"WSASetEvent", "SetEvent"},
                                       std::pair{"WSAResetEvent", "ResetEvent"}})
        provide(0, name, 1, [this, system = system](Cpu &c) { return callSystem(system, {c.arg(0)}); });
    provideStarted(0, "WSAWaitForMultipleEvents", 5, kSocketError, [this](Cpu &c) { return waitForEvents(c); });
}

} // namespace reluva::x86
