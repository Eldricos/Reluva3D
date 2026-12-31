// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows Sockets in the x86 emulator, called as a program would, on this
// machine's own sockets: a program talking to itself over the loopback.
//
//   reluva-tests common.unit.winsock

#include "backends/networking/sockets/socket_net.h"
#include "common/local_sockets.h"
#include "emulation/x86/winsock.h"
#include "tests/support/test.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kError = 0xffffffffu;
constexpr uint32_t kLoopback = 0x0100007f; // 127.0.0.1, in the network's order
constexpr uint32_t kTcp = 1;
constexpr uint32_t kUdp = 2;
constexpr uint32_t kSocketLevel = 0xffff;
constexpr uint32_t kWouldBlock = 10035;
constexpr uint32_t kRefused = 10061;
constexpr uint32_t kReset = 10054;
constexpr uint32_t kPending = 997;
constexpr uint32_t kSetNonBlocking = 0x8004667e;
constexpr uint32_t kBytesWaiting = 0x4004667f;
enum : uint32_t { kFdRead = 1, kFdWrite = 2, kFdAccept = 8, kFdConnect = 16, kFdClose = 32 };

struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    x86::Winsock winsock;
    int waits = 0;

    explicit Harness(std::shared_ptr<net::Sockets> network = net::systemSockets(), uint32_t version = 0x0202)
        : winsock(process, std::move(network)) {
        winsock.waiting = [this] {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            if (++waits > 10000) // something never came: the test fails rather than hangs
                process.requestExit();
        };
        if (version)
            CHECK(call("WSAStartup", {version, block(400)}) == 0);
    }
    uint32_t callIn(const char *dll, const std::string &name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        const uint32_t esp = cpu.reg[x86::Cpu::ESP];
        CHECK(process.provides(dll, name));
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        CHECK(cpu.reg[x86::Cpu::ESP] == esp);
        return r;
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) { return callIn("WS2_32.dll", name, args); }
    uint32_t kernel(const char *name, const std::vector<uint32_t> &args) { return callIn("KERNEL32.dll", name, args); }
    uint32_t error() { return call("WSAGetLastError", {}); }
    bool fails(const char *name, const std::vector<uint32_t> &args, uint32_t with) {
        return call(name, args) == kError && error() == with;
    }
    uint32_t block(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0);
        return a;
    }
    uint32_t words(std::initializer_list<uint32_t> v) {
        uint32_t at = block(uint32_t(4 * v.size()));
        const uint32_t start = at;
        for (const uint32_t w : v) {
            cpu.write32(at, w);
            at += 4;
        }
        return start;
    }
    uint32_t text(const std::string &t) {
        const uint32_t a = block(uint32_t(t.size()) + 1);
        cpu.writeString(a, t, uint32_t(t.size()) + 1);
        return a;
    }
    // A sockaddr_in at 127.0.0.1; the port in the network's order.
    uint32_t address(uint32_t port = 0, uint32_t ip = kLoopback) { return words({2 | port << 16, ip, 0, 0}); }
    uint32_t socket(uint32_t type) {
        const uint32_t s = call("socket", {2, type, 0});
        CHECK(s != kError);
        return s;
    }
    void nonBlocking(uint32_t s, bool on = true) { CHECK(call("ioctlsocket", {s, kSetNonBlocking, words({on})}) == 0); }
    uint32_t port(uint32_t s) {
        const uint32_t a = block(16);
        const uint32_t length = words({16});
        CHECK(call("getsockname", {s, a, length}) == 0 && cpu.read32(length) == 16);
        return cpu.read16(a + 2);
    }
    uint32_t bound(uint32_t type) {
        const uint32_t s = socket(type);
        CHECK(call("bind", {s, address(), 16}) == 0);
        return s;
    }
    // A port no socket holds, which a connection to is refused. macOS
    // seems to let one to a port bound but not listening wait out its time
    // instead, as CI's runs took 75 s more there (inferred).
    uint32_t closedPort() {
        const uint32_t s = bound(kTcp);
        const uint32_t p = port(s);
        CHECK(call("closesocket", {s}) == 0);
        return p;
    }
    uint32_t listener() {
        const uint32_t s = bound(kTcp);
        CHECK(call("listen", {s, 5}) == 0);
        return s;
    }
    // Two connected sockets: the one that connected, and the one accepted.
    std::pair<uint32_t, uint32_t> pair() {
        const uint32_t l = listener();
        const uint32_t a = socket(kTcp);
        CHECK(call("connect", {a, address(port(l)), 16}) == 0);
        const uint32_t b = call("accept", {l, 0, 0});
        CHECK(b != kError && call("closesocket", {l}) == 0);
        return {a, b};
    }
    uint32_t send(uint32_t s, const std::string &t) { return call("send", {s, text(t), uint32_t(t.size()), 0}); }
    std::string receive(uint32_t s, uint32_t size = 64, uint32_t flags = 0) {
        const uint32_t at = block(size);
        const uint32_t n = call("recv", {s, at, size, flags});
        return n == kError ? "error " + std::to_string(error()) : bytes(at, n);
    }
    std::string bytes(uint32_t at, uint32_t size) const {
        std::string out;
        for (uint32_t i = 0; i < size; ++i)
            out += char(cpu.read8(at + i));
        return out;
    }
    // select() for one socket: 1 readable, 2 writable, 4 failed.
    uint32_t ready(uint32_t s, uint32_t ms = 5000, uint32_t sets = 7) {
        uint32_t set[3]{};
        for (uint32_t i = 0; i < 3; ++i)
            if (sets & (1u << i))
                set[i] = words({1, s});
        const uint32_t n = call("select", {0, set[0], set[1], set[2], words({ms / 1000, ms % 1000 * 1000})});
        uint32_t out = 0;
        uint32_t count = 0;
        for (uint32_t i = 0; i < 3; ++i)
            if (set[i] && call("__WSAFDIsSet", {s, set[i]})) {
                out |= 1u << i;
                ++count;
            }
        CHECK(n == count);
        return out;
    }
    uint32_t option(uint32_t s, uint32_t name, uint32_t level = kSocketLevel) {
        const uint32_t at = block(4);
        CHECK(call("getsockopt", {s, level, name, at, words({4})}) == 0);
        return cpu.read32(at);
    }
    bool setOption(uint32_t s, uint32_t name, uint32_t value, uint32_t level = kSocketLevel) {
        return call("setsockopt", {s, level, name, words({value}), 4}) == 0;
    }
    uint32_t window() {
        const uint32_t name = text("Sockets");
        CHECK(process.registerWindowClass("Sockets", cpu.addNative("test!window", [](x86::Cpu &c) {
            c.reg[x86::Cpu::EAX] = 1;
            return 16u;
        })));
        return callIn("USER32.dll", "CreateWindowExA", {0, name, 0, 0, 0, 0, 32, 24, 0, 0, 0, 0});
    }
    // The messages 0x500 that come within `ms`, or till one is `last`:
    // "wParam:event/error ".
    std::string messages(uint32_t last = 0, int ms = 1000) {
        std::string out;
        const uint32_t m = block(28);
        for (int count = 0; ms > 0 && count < 20;) {
            if (!callIn("USER32.dll", "PeekMessageA", {m, 0, 0x500, 0x500, 1})) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                --ms;
                continue;
            }
            ++count;
            const uint32_t event = cpu.read32(m + 12);
            out += std::to_string(cpu.read32(m + 8)) + ":" + std::to_string(event & 0xffff) +
                   (event >> 16 ? "/" + std::to_string(event >> 16) : "") + " ";
            if ((event & 0xffff) == last)
                break;
        }
        return out;
    }
};

std::string told(uint32_t s, uint32_t event, uint32_t error = 0) {
    return std::to_string(s) + ":" + std::to_string(event) + (error ? "/" + std::to_string(error) : "") + " ";
}

void testStartUp() {
    Harness none(nullptr, 0);
    CHECK(none.call("WSAStartup", {0x0202, none.block(400)}) == 10091); // WSASYSNOTREADY
    CHECK(none.fails("socket", {2, kTcp, 0}, 10093));                   // WSANOTINITIALISED
    CHECK(none.call("gethostbyname", {none.text("localhost")}) == 0 && none.error() == 10093);
    CHECK(none.call("htonl", {0x01020304}) == 0x04030201 && none.call("ntohs", {0x1234}) == 0x3412);

    Harness h(net::systemSockets(), 0);
    const uint32_t data = h.block(400);
    const auto version = [&](uint32_t asked) {
        CHECK(h.call("WSAStartup", {asked, data}) == 0 && h.call("WSACleanup", {}) == 0);
        return h.cpu.read32(data);
    };
    CHECK(version(0x0202) == 0x02020202 && version(0x0101) == 0x02020101 && version(0x0002) == 0x02020002);
    CHECK(version(0x0303) == 0x02020202 && version(0x0901) == 0x02020101);
    CHECK(version(0x0001) == 0x02020001 && h.call("WSAStartup", {0x0200, data}) == 10092);
    CHECK(h.cpu.string(data + 261) == "Running" && h.cpu.read16(data + 392) == 65507);
    // It's used until cleaned up as often as it was started; then its sockets go.
    for (int i = 0; i < 2; ++i)
        CHECK(h.call("WSAStartup", {0x0101, data}) == 0);
    const uint32_t s = h.socket(kTcp);
    CHECK(h.call("WSACleanup", {}) == 0 && h.option(s, 0x1008) == 1);
    CHECK(h.call("WSACleanup", {}) == 0 && h.fails("closesocket", {s}, 10093) && h.fails("WSACleanup", {}, 10093));
    CHECK(h.call("WSAStartup", {0x0202, data}) == 0 && h.fails("closesocket", {s}, 10038)); // WSAENOTSOCK

    // The same calls by number, which the two DLLs give differently.
    for (const char *dll : {"WSOCK32.dll", "WS2_32.dll"}) {
        const bool first = dll[2] == 'O';
        CHECK(h.callIn(dll, first ? "#10" : "#11", {h.text("1.2.3.4")}) == 0x04030201);
        CHECK(h.cpu.string(h.callIn(dll, first ? "#11" : "#12", {0x04030201})) == "1.2.3.4");
        const uint32_t made = h.callIn(dll, "#23", {2, kUdp, 17});
        CHECK(made != kError && h.callIn(dll, first ? "#12" : "#10", {made, kSetNonBlocking, h.words({1})}) == 0);
        CHECK(h.callIn(dll, "#3", {made}) == 0);
    }
    CHECK(!h.process.provides("WSOCK32.dll", "WSASend"));

    CHECK(h.fails("socket", {6, kUdp, 1000}, 10047) && h.fails("socket", {2, 3, 1}, 10044)); // IPX; a raw one
    CHECK(h.fails("socket", {2, kTcp, 17}, 10041) && h.fails("socket", {2, kTcp, 99}, 10043));
    CHECK(h.call("WSASocketA", {2, 0, 17, 0, 0, 1}) != kError);
    h.call("WSASetLastError", {77});
    CHECK(h.error() == 77 && h.kernel("GetLastError", {}) == 77);
}

void testStreams() {
    Harness h;
    const uint32_t l = h.bound(kTcp);
    CHECK(h.fails("accept", {l, 0, 0}, 10022) && h.fails("bind", {l, h.address(), 16}, 10022));
    CHECK(h.call("listen", {l, 0x7fffffff}) == 0 && h.option(l, 2) == 1); // SO_ACCEPTCONN
    h.nonBlocking(l);
    CHECK(h.fails("accept", {l, 0, 0}, kWouldBlock));
    const uint32_t a = h.socket(kTcp);
    CHECK(h.ready(a, 0) == 0); // not connected: nothing to do with it
    CHECK(h.fails("send", {a, h.block(1), 1, 0}, 10057) && h.receive(a) == "error 10057");
    CHECK(h.fails("getpeername", {a, h.block(16), h.words({16})}, 10057));
    CHECK(h.fails("getsockname", {a, h.block(16), h.words({16})}, 10022));
    CHECK(h.fails("connect", {a, h.address(h.port(l)), 8}, 10014));
    CHECK(h.fails("connect", {a, h.words({3, 0, 0, 0}), 16}, 10047) && h.fails("connect", {a, h.address(), 16}, 10049));
    h.nonBlocking(a);
    CHECK(h.fails("connect", {a, h.address(h.port(l)), 16}, kWouldBlock));
    CHECK(h.ready(a) == 2 && h.ready(l, 2000, 1) == 1);
    CHECK(h.fails("connect", {a, h.address(h.port(l)), 16}, 10056)); // WSAEISCONN
    const uint32_t from = h.block(16);
    CHECK(h.fails("accept", {l, from, h.words({8})}, 10014));
    const uint32_t b = h.call("accept", {l, from, h.words({16})});
    CHECK(b != kError && h.cpu.read32(from) == (2 | h.port(a) << 16) && h.cpu.read32(from + 4) == kLoopback);
    const uint32_t peer = h.block(16);
    CHECK(h.call("getpeername", {a, peer, h.words({16})}) == 0 && h.cpu.read16(peer + 2) == h.port(l));
    CHECK(h.receive(b) == "error 10035"); // as the listener, it doesn't block

    // On loopback the bytes may come after send returns (on macOS), and
    // select answers as soon as the socket can write: so read is waited for.
    CHECK(h.send(a, "hello") == 5 && h.ready(b, 5000, 1) == 1 && h.ready(b) == 3);
    const uint32_t waiting = h.block(4);
    CHECK(h.call("ioctlsocket", {b, kBytesWaiting, waiting}) == 0 && h.cpu.read32(waiting) == 5);
    CHECK(h.receive(b, 2, 2) == "he" && h.receive(b, 3) == "hel" && h.receive(b) == "lo");
    CHECK(h.fails("recv", {b, h.block(4), 4, 1}, 10045) && h.fails("recv", {b, 0xfffffff0, 4, 0}, 10014));
    h.nonBlocking(b, false);
    CHECK(h.setOption(b, 0x1006, 20)); // SO_RCVTIMEO
    CHECK(h.receive(b) == "error 10060" && h.option(b, 0x1006) == 20);

    // One end finishes: the other reads what's left, then the end.
    CHECK(h.send(a, "bye") == 3 && h.call("shutdown", {a, 1}) == 0 && h.fails("send", {a, from, 1, 0}, 10058));
    CHECK(h.receive(b) == "bye" && h.receive(b).empty() && h.ready(b) == 3);
    CHECK(h.send(b, "too") == 3 && h.ready(a, 5000, 1) == 1 && h.receive(a) == "too");
    CHECK(h.call("shutdown", {b, 0}) == 0 && h.receive(b) == "error 10058");

    // A connection cut off: what's said of it stays, until it's asked for.
    const auto [c, d] = h.pair();
    CHECK(h.setOption(c, 0x80, 1) && h.option(c, 0x80) == 1 && h.option(c, ~0x80u) == 0); // SO_LINGER on, 0 s
    CHECK(h.call("closesocket", {c}) == 0);
    CHECK(h.ready(d, 5000, 1) == 1); // the reset, when it's come
    CHECK((h.ready(d) & 5) == 1 && h.receive(d) == "error 10054" && h.option(d, 0x1007) == kReset);
    CHECK(h.option(d, 0x1007) == 0 && h.fails("send", {d, from, 1, 0}, kReset));
    CHECK(h.receive(d) == "error 10054"); // not the end of what was sent

    CHECK(h.fails("select", {0, 0, 0, 0, 0}, 10022) && h.fails("select", {0, h.words({1, 3}), 0, 0, 0}, 10038));
}

// More than the system keeps, both ways: a socket that blocks sends it all,
// one that doesn't says how much it took.
void testLongTransfers() {
    Harness h;
    const auto [a, b] = h.pair();
    constexpr uint32_t kSize = 6u << 20;
    const uint32_t data = h.block(kSize);
    for (uint32_t i = 0; i < kSize; i += 4)
        h.cpu.write32(data + i, i * 2654435761u);
    const uint32_t got = h.block(1u << 16);
    uint32_t received = 0;
    bool right = true;
    const auto read = [&, b = b] {
        uint32_t n = 0;
        CHECK(!h.cpu.call(h.process.provided("WS2_32.dll", "recv"), {b, got, 1u << 16, 0}, n));
        for (uint32_t i = 0; n != kError && i < n; ++i)
            right = right && h.cpu.read8(got + i) == h.cpu.read8(data + (received + i) % kSize);
        if (n != kError)
            received += n;
        return n;
    };
    h.nonBlocking(b);
    h.winsock.waiting = [&] { read(); };
    CHECK(h.call("send", {a, data, kSize, 0}) == kSize);
    h.nonBlocking(a);
    // Windows may take a whole block however large, so till it takes no more.
    uint32_t part = 0;
    bool full = false;
    for (int tries = 0; !full && tries < 16; ++tries) {
        const uint32_t from = part % kSize;
        const uint32_t n = h.call("send", {a, data + from, kSize - from, 0});
        full = n == kError;
        part += full ? 0 : n;
    }
    CHECK(part && full && h.error() == kWouldBlock && h.ready(a, 0, 2) == 0);
    for (int tries = 0; received < kSize + part && tries < 2000; ++tries)
        if (read() == kError)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    CHECK(received == kSize + part && right && h.ready(a, 0, 2) == 2);
}

void testRefused() {
    Harness h;
    const uint32_t port = h.closedPort();
    const uint32_t a = h.socket(kTcp);
    CHECK(h.fails("connect", {a, h.address(port), 16}, kRefused));
    CHECK(h.receive(a) == "error 10061");
    const uint32_t b = h.socket(kTcp);
    h.nonBlocking(b);
    CHECK(h.fails("connect", {b, h.address(port), 16}, kWouldBlock));
    CHECK(h.ready(b) == 4 && h.ready(b, 0) == 4); // and stays so
    CHECK(h.option(b, 0x1007) == kRefused && h.option(b, 0x1007) == 0);
}

void testDatagrams() {
    Harness h;
    const uint32_t a = h.socket(kUdp);
    const uint32_t b = h.bound(kUdp);
    const uint32_t buffer = h.block(64);
    const uint32_t from = h.block(16);
    const uint32_t to = h.address(h.port(b));
    CHECK(h.fails("recvfrom", {a, buffer, 64, 0, 0, 0}, 10022)); // not bound
    CHECK(h.fails("send", {a, buffer, 4, 0}, 10057) && h.fails("listen", {b, 1}, 10045));
    CHECK(h.call("sendto", {a, h.text("first"), 5, 0, to, 16}) == 5);
    CHECK(h.call("sendto", {a, h.text("second"), 6, 0, to, 16}) == 6);
    CHECK(h.call("sendto", {a, buffer, 0, 0, to, 16}) == 0);
    CHECK(h.call("recvfrom", {b, buffer, 64, 2, from, h.words({16})}) == 5); // looked at
    CHECK(h.call("recvfrom", {b, buffer, 64, 0, from, h.words({16})}) == 5 && h.bytes(buffer, 5) == "first");
    CHECK(h.cpu.read16(from + 2) == h.port(a) && h.cpu.read32(from + 4) == kLoopback);
    CHECK(h.fails("recvfrom", {b, buffer, 3, 0, from, h.words({16})}, 10040)); // the rest is lost
    CHECK(h.bytes(buffer, 5) == "secst" && h.call("recv", {b, buffer, 64, 0}) == 0);
    CHECK(h.fails("sendto", {a, buffer, 65508, 0, to, 16}, 10040));
    CHECK(h.fails("sendto", {a, buffer, 4, 0, h.address(1, 0xffffffff), 16}, 10013)); // WSAEACCES

    // Connected, it hears only the one it's connected to.
    CHECK(h.call("connect", {b, h.address(h.port(a)), 16}) == 0);
    const uint32_t c = h.bound(kUdp);
    CHECK(h.call("sendto", {c, h.text("other"), 5, 0, to, 16}) == 5 &&
          h.call("sendto", {a, h.text("own"), 3, 0, to, 16}) == 3);
    CHECK(h.receive(b) == "own" && h.send(b, "back") == 4 && h.receive(a) == "back");
}

// What a broadcast becomes on a machine with several networks.
void testBroadcast() {
    Harness h;
    const uint32_t a = h.bound(kUdp);
    const uint32_t b = h.bound(kUdp);
    const uint32_t everyone = h.address(h.port(b), 0xffffffff);
    h.winsock.broadcastTo = {0x7f000001, 0x7f000001};
    CHECK(h.setOption(a, 0x20, 1) && h.option(a, 0x20) == 1);
    CHECK(h.call("sendto", {a, h.text("all"), 3, 0, everyone, 16}) == 3);
    CHECK(h.receive(b) == "all" && h.receive(b) == "all");
}

void testMessages() {
    Harness h;
    const uint32_t w = h.window();
    const uint32_t l = h.listener();
    const uint32_t a = h.socket(kTcp);
    const uint32_t all = kFdRead | kFdWrite | kFdAccept | kFdConnect | kFdClose;
    CHECK(h.fails("WSAAsyncSelect", {l, 0x9999, 0x500, all}, 10022));
    CHECK(h.call("WSAAsyncSelect", {l, w, 0x500, all}) == 0 && h.call("WSAAsyncSelect", {a, w, 0x500, all}) == 0);
    CHECK(h.fails("ioctlsocket", {a, kSetNonBlocking, h.words({0})}, 10022)); // it can't block now
    CHECK(h.messages(0, 5).empty());
    CHECK(h.fails("connect", {a, h.address(h.port(l)), 16}, kWouldBlock));
    std::string m = h.messages(kFdWrite);
    if (m.find(told(l, kFdAccept)) == std::string::npos)
        m += h.messages(kFdAccept);
    CHECK(m.find(told(l, kFdAccept)) != std::string::npos);
    CHECK(m.find(told(a, kFdConnect)) != std::string::npos && m.find(told(a, kFdConnect)) < m.find(told(a, kFdWrite)));
    CHECK(h.messages(0, 5).empty()); // each told once
    // What's accepted tells the same window, but has no connection to tell of.
    const uint32_t b = h.call("accept", {l, 0, 0});
    CHECK(h.messages(kFdWrite) == told(b, kFdWrite) && h.messages(0, 5).empty());

    // Another that comes later is told of too.
    CHECK(h.call("connect", {h.socket(kTcp), h.address(h.port(l)), 16}) == 0 &&
          h.messages(kFdAccept) == told(l, kFdAccept));

    // Told again after a read, if there's more.
    CHECK(h.send(a, "hello") == 5 && h.messages(kFdRead) == told(b, kFdRead));
    CHECK(h.send(a, " you") == 4 && h.messages(0, 5).empty());
    CHECK(h.receive(b, 3) == "hel" && h.messages(kFdRead) == told(b, kFdRead));
    CHECK(h.receive(b) == "lo you" && h.messages(0, 5).empty());
    // The end comes after what was sent before it.
    CHECK(h.send(a, "bye") == 3 && h.call("closesocket", {a}) == 0 && h.messages(0, 5) == told(b, kFdRead));
    CHECK(h.receive(b) == "bye" && h.messages(kFdClose) == told(b, kFdClose) && h.messages(0, 5).empty());

    // Refused; and cut off.
    const uint32_t c = h.socket(kTcp);
    CHECK(h.call("WSAAsyncSelect", {c, w, 0x500, all}) == 0);
    CHECK(h.fails("connect", {c, h.address(h.closedPort()), 16}, kWouldBlock));
    CHECK(h.messages(kFdConnect) == told(c, kFdConnect, kRefused) && h.messages(0, 5).empty());
    const auto [d, e] = h.pair();
    CHECK(h.call("WSAAsyncSelect", {e, w, 0x500, kFdClose}) == 0 && h.setOption(d, 0x80, 1));
    CHECK(h.call("closesocket", {d}) == 0 && h.messages(kFdClose) == told(e, kFdClose, kReset));

    // Nothing more once it's called off; a send that's refused room is told when there is some.
    const auto [f, g] = h.pair();
    CHECK(h.call("WSAAsyncSelect", {g, w, 0x500, kFdRead}) == 0 && h.call("WSAAsyncSelect", {g, w, 0, 0}) == 0);
    CHECK(h.send(f, "x") == 1 && h.messages(0, 5).empty());
    CHECK(h.call("WSAAsyncSelect", {f, w, 0x500, kFdWrite}) == 0 && h.messages(kFdWrite) == told(f, kFdWrite));
    const uint32_t data = h.block(1u << 20);
    while (h.call("send", {f, data, 1u << 20, 0}) != kError)
        ;
    CHECK(h.error() == kWouldBlock && h.messages(0, 5).empty());
    for (uint32_t n = 1; n && n != kError;)
        n = h.call("recv", {g, data, 1u << 20, 0});
    CHECK(h.messages(kFdWrite) == told(f, kFdWrite));
}

void testEvents(bool hostThreads) {
    Harness h;
    if (hostThreads)
        h.process.useHostThreads();
    const auto body = [&h, hostThreads] {
        const uint32_t event = h.call("WSACreateEvent", {});
        const uint32_t other = h.call("WSACreateEvent", {});
        const uint32_t events = h.words({other, event});
        const auto wait = [&](uint32_t ms, uint32_t all = 0) {
            return h.call("WSAWaitForMultipleEvents", {2, events, all, ms, 0});
        };
        CHECK(event && wait(0) == 0x102 && wait(10) == 0x102);
        const auto [a, b] = h.pair();
        CHECK(h.call("WSAEventSelect", {b, event, kFdRead | kFdClose}) == 0 && wait(0) == 0x102);
        const uint32_t out = h.block(44);
        h.cpu.write32(out + 4 + 4 * 5, 99);
        CHECK(h.send(a, "hi") == 2 && wait(2000) == 1 && wait(0) == 1);
        CHECK(h.call("WSAEnumNetworkEvents", {b, event, out}) == 0 && h.cpu.read32(out) == kFdRead);
        CHECK(h.cpu.read32(out + 4) == 0 && h.cpu.read32(out + 4 + 4 * 5) == 99); // only what happened is set
        CHECK(wait(0) == 0x102 && h.call("WSAEnumNetworkEvents", {b, 0, out}) == 0 && h.cpu.read32(out) == 0);
        CHECK(h.receive(b) == "hi" && h.call("closesocket", {a}) == 0 && wait(2000) == 1);
        CHECK(h.kernel("WaitForSingleObject", {event, 1000}) == 0);
        CHECK(h.call("WSAEnumNetworkEvents", {b, event, out}) == 0 && h.cpu.read32(out) == kFdClose);
        CHECK(h.call("WSASetEvent", {event}) == 1 && wait(5, 1) == 0x102);
        CHECK(h.call("WSASetEvent", {other}) == 1 && wait(5, 1) == 0 && h.call("WSAResetEvent", {other}) == 1);
        CHECK(wait(0) == 1);
        if (hostThreads)
            CHECK(h.call("WSACloseEvent", {event}) == 1);
        return 0u;
    };
    if (!hostThreads) {
        body();
        return;
    }
    x86::Win32Process::Module program;
    program.entry = h.cpu.addNative("test!main", [&](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = body();
        return 0u;
    });
    uint32_t exitCode = 1;
    CHECK(!h.process.run(program, exitCode) && exitCode == 0);
}

void testOverlapped() {
    Harness h;
    const auto [a, b] = h.pair();
    const uint32_t event = h.call("WSACreateEvent", {});
    const uint32_t flags = h.words({0});
    const uint32_t count = h.words({77});
    const uint32_t first = h.words({0, 0, 0, 0, event});
    const uint32_t second = h.words({0, 0, 0, 0, 0});
    const uint32_t text = h.block(16);
    const auto result = [&, b = b](uint32_t overlapped, uint32_t wait) {
        return h.call("WSAGetOverlappedResult", {b, overlapped, count, wait, flags});
    };
    h.call("WSASetEvent", {event});
    CHECK(h.fails("WSARecv", {b, h.words({3, text, 4, text + 8}), 2, 0, flags, first, 0}, kPending));
    CHECK(h.fails("WSARecv", {b, h.words({4, text + 4}), 1, count, flags, second, 0}, kPending));
    CHECK(h.kernel("WaitForSingleObject", {event, 0}) == 0x102 && h.cpu.read32(first) == 0x103);
    CHECK(result(first, 0) == 0 && h.error() == 996); // WSA_IO_INCOMPLETE
    // One end's pieces fill the buffers in turn, in the order asked.
    CHECK(h.call("WSASend", {a, h.words({3, h.text("abc"), 2, h.text("de")}), 2, count, 0, 0, 0}) == 0);
    CHECK(h.cpu.read32(count) == 5 && result(first, 1) == 1 && h.cpu.read32(count) == 5);
    CHECK(h.kernel("WaitForSingleObject", {event, 0}) == 0 && h.bytes(text, 3) == "abc" &&
          h.bytes(text + 8, 2) == "de");
    CHECK(result(second, 0) == 0 && h.send(a, "fg") == 2 && result(second, 1) == 1 && h.bytes(text + 4, 2) == "fg");
    // What's there already is taken at once.
    CHECK(h.send(a, "now") == 3 && h.ready(b, 5000, 1) == 1);
    CHECK(h.call("WSARecv", {b, h.words({4, text}), 1, count, flags, second, 0}) == 0 && h.cpu.read32(count) == 3);
    CHECK(h.fails("WSARecv", {b, h.words({4, text}), 1, count, flags, second, 1}, 10045)); // with a routine
    // Closed under it.
    CHECK(h.fails("WSARecv", {b, h.words({4, text}), 1, 0, flags, first, 0}, kPending));
    CHECK(h.call("closesocket", {b}) == 0 && h.kernel("WaitForSingleObject", {event, 0}) == 0);
    CHECK(h.cpu.read32(first) == 995);

    // Datagrams, with who sent them.
    const uint32_t c = h.bound(kUdp);
    const uint32_t d = h.bound(kUdp);
    const uint32_t from = h.block(16);
    CHECK(h.fails("WSARecvFrom", {d, h.words({4, text}), 1, 0, flags, from, h.words({16}), second, 0}, kPending));
    CHECK(h.call("WSASendTo", {c, h.words({2, h.text("up")}), 1, count, 0, h.address(h.port(d)), 16, first, 0}) == 0);
    CHECK(h.call("WSAGetOverlappedResult", {d, second, count, 1, flags}) == 1 && h.cpu.read32(count) == 2);
    CHECK(h.cpu.read16(from + 2) == h.port(c) && h.bytes(text, 2) == "up");
}

void testNames() {
    Harness h;
    h.winsock.address = 0x0a000007;
    x86::Cpu &cpu = h.cpu;
    const auto host = [&](uint32_t at) { // "name address"
        return !at ? std::string()
                   : cpu.string(cpu.read32(at)) + " " +
                         cpu.string(h.call("inet_ntoa", {cpu.read32(cpu.read32(cpu.read32(at + 12)))}));
    };
    const uint32_t name = h.block(256);
    CHECK(h.call("gethostname", {name, 256}) == 0 && h.fails("gethostname", {name, 1}, 10014));
    const std::string own = cpu.string(name);
    CHECK(host(h.call("gethostbyname", {name})) == own + " 10.0.0.7" &&
          host(h.call("gethostbyname", {0})) == own + " 10.0.0.7");
    uint32_t at = h.call("gethostbyname", {h.text("localhost")});
    CHECK(host(at) == "localhost 127.0.0.1" && cpu.read32(at + 8) == 0x00040002);
    CHECK(cpu.read32(cpu.read32(at + 4)) == 0 && cpu.read32(cpu.read32(at + 12) + 4) == 0);
    CHECK(host(h.call("gethostbyname", {h.text("1.2.3.4")})) == "1.2.3.4 1.2.3.4");
    CHECK(host(h.call("gethostbyaddr", {h.words({0x0700000a}), 4, 2})) == own + " 10.0.0.7");
    CHECK(h.call("gethostbyaddr", {h.words({0x01020304}), 4, 2}) == 0 && h.error() == 11004);
    at = h.call("getservbyname", {h.text("HTTP"), h.text("tcp")});
    CHECK(at && cpu.read16(at + 8) == 0x5000 && cpu.string(cpu.read32(at + 12)) == "tcp");
    CHECK(h.call("getservbyname", {h.text("http"), h.text("udp")}) == 0);
    at = h.call("getservbyport", {0x3500, 0});
    CHECK(at && cpu.string(cpu.read32(at)) == "domain");
    at = h.call("getprotobyname", {h.text("udp")});
    CHECK(at && cpu.read16(at + 8) == 17 && h.call("getprotobynumber", {99}) == 0);

    // As a message, into the program's own memory.
    const uint32_t w = h.window();
    const uint32_t buffer = h.block(1024);
    uint32_t request = h.call("WSAAsyncGetHostByName", {w, 0x500, h.text("localhost"), buffer, 1024});
    std::string m = h.messages(0, 3);
    CHECK(request && m.rfind(std::to_string(request) + ":", 0) == 0 && m.find('/') == std::string::npos);
    CHECK(host(buffer) == "localhost 127.0.0.1" && h.fails("WSACancelAsyncRequest", {request}, 10037));
    request = h.call("WSAAsyncGetHostByName", {w, 0x500, h.text("localhost"), buffer, 8});
    CHECK(h.messages(0, 3) == told(request, 16 + 16 + 10, 10055)); // the size it takes
    request = h.call("WSAAsyncGetServByPort", {w, 0x500, 0x0100, 0, buffer, 1024});
    CHECK(h.messages(0, 3) == told(request, 0, 11004));

    // Addresses as text.
    const auto parsed = [&](const char *t) { return h.call("inet_addr", {h.text(t)}); };
    CHECK(parsed("127.1") == kLoopback && parsed("0x7f.0.0.01") == kLoopback && parsed("0x7f000001") == kLoopback);
    CHECK(parsed("1.2.3.256") == kError && parsed("1.2.3.4.5") == kError && parsed("") == kError &&
          parsed("1.2.x") == kError);
    const uint32_t text = h.block(64);
    CHECK(h.call("WSAAddressToStringA", {h.address(0x5000), 16, 0, text, h.words({64})}) == 0);
    CHECK(cpu.string(text) == "127.0.0.1:80");
    CHECK(h.fails("WSAAddressToStringW", {h.address(0x5000), 16, 0, text, h.words({5})}, 10014));
    const uint32_t address = h.block(16);
    CHECK(h.call("WSAStringToAddressA", {text, 2, 0, address, h.words({16})}) == 0);
    CHECK(cpu.read32(address) == 0x50000002 && cpu.read32(address + 4) == kLoopback);

    const uint32_t size = h.words({0});
    CHECK(h.fails("WSAEnumProtocolsA", {0, 0, size}, 10055) && cpu.read32(size) == 2 * 372);
    const uint32_t protocols = h.block(2 * 628);
    CHECK(h.call("WSAEnumProtocolsA", {0, protocols, size}) == 2 && cpu.string(protocols + 372 + 116) == "UDP/IP");
    CHECK(h.call("WSAEnumProtocolsW", {h.words({6, 0}), protocols, h.words({1256})}) == 1 &&
          cpu.read32(protocols + 92) == 6);
    CHECK(h.call("WSASocketA", {kError, kError, kError, protocols, 0, 1}) != kError);

    const uint32_t list = h.block(4);
    CHECK(h.call("getaddrinfo", {h.text("10.1.2.3"), h.text("http"), h.words({2, 2, 1, 6, 0, 0, 0, 0}), list}) == 0);
    at = cpu.read32(list);
    CHECK(cpu.read32(at + 4) == 2 && cpu.read32(at + 8) == 1 && cpu.read32(at + 12) == 6 && cpu.read32(at + 16) == 16);
    CHECK(cpu.string(cpu.read32(at + 20)) == "10.1.2.3" && cpu.read32(at + 28) == 0);
    CHECK(cpu.read32(cpu.read32(at + 24)) == 0x50000002 && cpu.read32(cpu.read32(at + 24) + 4) == 0x0302010a);
    CHECK(h.call("getnameinfo", {cpu.read32(at + 24), 16, name, 64, text, 64, 0}) == 0);
    CHECK(cpu.string(name) == "10.1.2.3" && cpu.string(text) == "http");
    const uint32_t before = h.process.memory().freeBytes();
    h.call("freeaddrinfo", {at});
    CHECK(h.process.memory().freeBytes() > before);
    CHECK(h.call("getaddrinfo", {0, h.text("27960"), h.words({1, 0, 2, 0, 0, 0, 0, 0}), list}) == 0);
    CHECK(cpu.read32(cpu.read32(cpu.read32(list) + 24) + 4) == 0); // to bind to: any address
    CHECK(h.call("getaddrinfo", {h.text("localhost"), 0, h.words({4, 0, 0, 0, 0, 0, 0, 0}), list}) == 11001);
}

// A thread that blocks in accept and recv while the other goes on, and
// one waiting for a message that a socket brings.
void testThreads() {
    Harness h;
    h.process.useHostThreads();
    h.winsock.waiting = nullptr;
    std::string trace;
    x86::Win32Process::Module program;
    program.entry = h.cpu.addNative("test!main", [&](x86::Cpu &c) {
        const uint32_t l = h.listener();
        const auto server = h.process.createThread(
            [&] {
                const uint32_t s = h.call("accept", {l, 0, 0});
                trace += h.receive(s);
                h.call("WSASetLastError", {5});
                CHECK(h.send(s, "pong") == 4);
                trace += h.receive(l);                // not connected
                CHECK(h.receive(s) == "error 10004"); // closed meanwhile
                CHECK(h.error() == 10004);
                return s;
            },
            false, "server");
        const uint32_t a = h.socket(kTcp);
        CHECK(h.kernel("Sleep", {20}) == 0);
        trace += "connect ";
        CHECK(h.call("connect", {a, h.address(h.port(l)), 16}) == 0 && h.send(a, "ping ") == 5);
        const uint32_t w = h.window();
        CHECK(h.call("WSAAsyncSelect", {a, w, 0x500, kFdRead}) == 0);
        const uint32_t m = h.block(28);
        CHECK(h.callIn("USER32.dll", "GetMessageA", {m, 0, 0x500, 0x500}) == 1 && h.cpu.read32(m + 8) == a);
        CHECK(h.receive(a) == "pong" && !server->finished);
        CHECK(h.kernel("Sleep", {20}) == 0 && !server->finished);
        const uint32_t s = l + 8; // accepted after this end's was made
        CHECK(h.call("closesocket", {s}) == 0 && h.process.wait([&] { return server->finished; }, 5000));
        CHECK(server->exitCode == s && h.error() != 10004);
        c.reg[x86::Cpu::EAX] = 0;
        return 0u;
    });
    uint32_t exitCode = 1;
    CHECK(!h.process.run(program, exitCode) && exitCode == 0);
    CHECK(trace == "connect ping error 10057");
}

// A network that reaches only the machine: Quake II's test's own player and
// server talk over it, by datagrams at 127.0.0.1, and nothing leaves.
void testOwnNetwork() {
    Harness h(std::make_shared<net::LocalSockets>());
    const uint32_t server = h.socket(kUdp);
    CHECK(h.call("bind", {server, h.address(0, 0), 16}) == 0); // every address, as a server binds
    const uint32_t player = h.bound(kUdp);
    const uint32_t from = h.block(16);
    const uint32_t buffer = h.block(64);
    h.nonBlocking(server);
    CHECK(h.fails("recvfrom", {server, buffer, 64, 0, from, h.words({16})}, kWouldBlock));
    CHECK(h.call("sendto", {player, h.text("connect"), 7, 0, h.address(h.port(server)), 16}) == 7);
    CHECK(h.ready(server, 0, 1) == 1);
    CHECK(h.call("recvfrom", {server, buffer, 64, 0, from, h.words({16})}) == 7 && h.bytes(buffer, 7) == "connect");
    CHECK(h.cpu.read16(from + 2) == h.port(player) && h.cpu.read32(from + 4) == kLoopback);
    CHECK(h.call("sendto", {server, h.text("ok"), 2, 0, from, 16}) == 2 && h.receive(player) == "ok");

    // Nothing else is there: no other machine, nor a network to broadcast on.
    CHECK(h.fails("sendto", {player, buffer, 4, 0, h.address(h.port(server), 0x0100000a), 16}, 10051));
    CHECK(h.setOption(player, 0x20, 1));
    CHECK(h.fails("sendto", {player, buffer, 4, 0, h.address(h.port(server), 0xffffffff), 16}, 10051));
    CHECK(h.fails("bind", {h.socket(kUdp), h.address(0, 0x0100000a), 16}, 10049));

    // Streams to the machine itself, and none where nothing listens.
    const auto [a, b] = h.pair();
    CHECK(h.send(a, "hello") == 5 && h.receive(b) == "hello" && h.send(b, "back") == 4 && h.receive(a) == "back");
    CHECK(h.call("closesocket", {a}) == 0 && h.receive(b).empty());
    const uint32_t nobody = h.bound(kTcp);
    CHECK(h.fails("connect", {h.socket(kTcp), h.address(h.port(nobody)), 16}, kRefused));

    // Its name is its own, at 127.0.0.1; others aren't found.
    const uint32_t name = h.block(64);
    CHECK(h.call("gethostname", {name, 64}) == 0 && h.cpu.string(name) == net::LocalSockets::kHostName);
    const uint32_t at = h.call("gethostbyname", {name});
    CHECK(at && h.cpu.read32(h.cpu.read32(h.cpu.read32(at + 12))) == 0x0100007f);
    CHECK(h.call("gethostbyname", {h.text("example.com")}) == 0 && h.error() == 11001);
}

const test::Suite kSuite("common.unit.winsock",
                         {
                             {"start-up", [](const std::filesystem::path &) { testStartUp(); }},
                             {"streams", [](const std::filesystem::path &) { testStreams(); }},
                             {"long transfers", [](const std::filesystem::path &) { testLongTransfers(); }},
                             {"refused", [](const std::filesystem::path &) { testRefused(); }},
                             {"datagrams", [](const std::filesystem::path &) { testDatagrams(); }},
                             {"broadcast", [](const std::filesystem::path &) { testBroadcast(); }},
                             {"messages", [](const std::filesystem::path &) { testMessages(); }},
                             {"events", [](const std::filesystem::path &) { testEvents(false); }},
                             {"events, host threads", [](const std::filesystem::path &) { testEvents(true); }},
                             {"overlapped", [](const std::filesystem::path &) { testOverlapped(); }},
                             {"names", [](const std::filesystem::path &) { testNames(); }},
                             {"threads", [](const std::filesystem::path &) { testThreads(); }},
                             {"own network", [](const std::filesystem::path &) { testOwnNetwork(); }},
                         });

} // namespace
