// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WSOCK32 for a program (emulation/x86/winsock.h): each function called as
// the program would, TCP on the machine's loopback and datagrams on a
// network made here, which remembers what was sent.

#include "emulation/x86/winsock.h"
#include "backends/networking/sockets/socket_net.h"
#include "tests/support/test.h"

#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;

constexpr uint32_t kError = 0xffffffffu;
constexpr uint32_t kWouldBlock = 10035;

// Datagram sockets that keep what's sent, and receive what a test gives them.
class MadeNetwork : public net::Sockets {
public:
    struct Datagram {
        net::Address peer;
        std::vector<uint8_t> data;
    };
    std::vector<Datagram> sent;
    std::deque<Datagram> arriving;
    std::vector<net::Address> bound;
    int broadcasters = 0;
    int left = 0;
    uint32_t own = 0;       // the machine's address, if it's on a network
    net::Address connected; // where the last socket opened was connected to

    int open(Type) override { return ++left; }
    void close(int) override { --left; }
    Result bind(int, const net::Address &at) override {
        bound.push_back(at);
        return kOk;
    }
    Result listen(int, int) override { return kInvalid; }
    Result accept(int, int &, net::Address &) override { return kInvalid; }
    Result connect(int, const net::Address &to) override {
        connected = to;
        return own ? kOk : kUnreachable;
    }
    Result send(int, const uint8_t *, size_t, size_t &) override { return kInvalid; }
    Result receive(int, uint8_t *, size_t, size_t &, bool) override { return kInvalid; }
    Result sendTo(int, const net::Address &to, const uint8_t *data, size_t size) override {
        sent.push_back({to, {data, data + size}});
        return kOk;
    }
    Result receiveFrom(int, uint8_t *data, size_t size, size_t &done, net::Address &from, bool peek) override {
        if (arriving.empty())
            return kWouldBlock;
        const Datagram &next = arriving.front();
        done = std::min(size, next.data.size());
        std::copy_n(next.data.begin(), done, data);
        from = next.peer;
        if (!peek)
            arriving.pop_front();
        return kOk;
    }
    Result setOption(int, Option option, int value) override {
        broadcasters += option == kBroadcast && value;
        return kOk;
    }
    Result shutdown(int, int) override { return kOk; }
    Result localAddress(int, net::Address &out) override {
        out = connected.ip ? net::Address{own, 1024} : bound.empty() ? net::Address{} : bound.back();
        connected = {};
        return kOk;
    }
    Result peerAddress(int, net::Address &) override { return kNotConnected; }
    Result pending(int, uint32_t &bytes) override {
        bytes = arriving.empty() ? 0 : uint32_t(arriving.front().data.size());
        return kOk;
    }
    Ready ready(int, int) override { return {!arriving.empty(), true, false}; }
    std::string hostName() override { return "made"; }
    bool resolve(const std::string &name, uint32_t &ip) override {
        ip = 0x0a000001;
        return name == "made";
    }
};

// A program with the library, calling its functions by ordinal.
struct Program {
    x86::Cpu cpu{16 << 20};
    x86::Win32Process process{cpu};
    x86::Winsock winsock;

    explicit Program(x86::Winsock::Options options) : winsock(process, std::move(options)) { process.useHostThreads(); }
    uint32_t call(int ordinal, const std::vector<uint32_t> &arguments) {
        uint32_t result = 0;
        CHECK(!cpu.call(process.provided("WSOCK32.dll", "#" + std::to_string(ordinal)), arguments, result));
        return result;
    }
    uint32_t memory(const std::vector<uint8_t> &bytes) {
        const uint32_t at = process.memory().alloc(uint32_t(bytes.size()));
        for (size_t i = 0; i < bytes.size(); ++i)
            cpu.write8(at + uint32_t(i), bytes[i]);
        return at;
    }
    std::vector<uint8_t> bytes(uint32_t at, uint32_t size) const {
        std::vector<uint8_t> out;
        for (uint32_t i = 0; i < size; ++i)
            out.push_back(cpu.read8(at + i));
        return out;
    }
    uint32_t lastError() { return call(111, {}); }
};

x86::Winsock::Options on(std::shared_ptr<net::Sockets> sockets) {
    x86::Winsock::Options options;
    options.sockets = std::move(sockets);
    return options;
}

void testNoNetwork() {
    Program p({});
    CHECK(p.call(115, {0x101, 0}) == 10091 && p.lastError() == 10091);
    CHECK(p.call(23, {2, 2, 0}) == kError);
}

void testIpx(const std::filesystem::path &tmp) {
    const auto net = std::make_shared<MadeNetwork>();
    x86::Winsock::Options options = on(net);
    options.address = 0x7f000002;
    options.log = (tmp / "net.log").string();
    {
        Program p(options);
        CHECK(p.call(23, {6, 2, 1000}) == kError && p.lastError() == 10093); // not started
        CHECK(p.call(115, {0x101, p.memory(std::vector<uint8_t>(400))}) == 0);
        CHECK(p.call(23, {6, 1, 1256}) == kError && p.lastError() == 10043); // SPX
        CHECK(p.call(23, {5, 2, 0}) == kError && p.lastError() == 10047);
        const uint32_t s = p.call(23, {6, 2, 1000});
        CHECK(s != kError && net->broadcasters == 1 && p.winsock.inUse());

        // Bound to any node: the address given for this copy, the IPX socket as the port.
        const uint32_t any = p.memory({6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x12, 0x34});
        CHECK(p.call(2, {s, any, 14}) == 0 && net->bound.back() == (net::Address{0x7f000002, 0x1234}));
        CHECK(p.call(2, {s, any, 13}) == kError);
        const uint32_t name = p.memory(std::vector<uint8_t>(16));
        const uint32_t length = p.memory({16, 0, 0, 0});
        CHECK(p.call(6, {s, name, length}) == 0 && p.cpu.read32(length) == 14);
        CHECK((p.bytes(name, 14) == std::vector<uint8_t>{6, 0, 0, 0, 0, 0, 127, 0, 0, 2, 0, 0, 0x12, 0x34}));

        // To one node, and to all.
        const uint32_t data = p.memory({'h', 'i'});
        const uint32_t node = p.memory({6, 0, 0, 0, 0, 0, 10, 0, 0, 9, 0, 0, 0x12, 0x34});
        CHECK(p.call(20, {s, data, 2, 0, node, 14}) == 2);
        CHECK(net->sent.back().peer == (net::Address{0x0a000009, 0x1234}) &&
              net->sent.back().data == (std::vector<uint8_t>{'h', 'i'}));
        const uint32_t all = p.memory({6, 0, 0, 0, 0, 0, 255, 255, 255, 255, 255, 255, 0x12, 0x34});
        CHECK(p.call(20, {s, data, 2, 0, all, 14}) == 2 && net->sent.back().peer == net::Address::broadcast(0x1234));

        // Without waiting: nothing yet, then one, peeked and read.
        CHECK(p.call(12, {s, 0x8004667e, p.memory({1, 0, 0, 0})}) == 0);
        const uint32_t room = p.memory(std::vector<uint8_t>(8));
        CHECK(p.call(17, {s, room, 8, 0, name, length}) == kError && p.lastError() == kWouldBlock);
        net->arriving.push_back({{0x0a000009, 0x1234}, {1, 2, 3}});
        const uint32_t waiting = p.memory({0, 0, 0, 0});
        CHECK(p.call(12, {s, 0x4004667f, waiting}) == 0 && p.cpu.read32(waiting) == 3);
        p.cpu.write32(length, 16);
        CHECK(p.call(17, {s, room, 8, 2, name, length}) == 3);
        p.cpu.write32(length, 16);
        CHECK(p.call(17, {s, room, 8, 0, name, length}) == 3 && net->arriving.empty());
        CHECK((p.bytes(room, 3) == std::vector<uint8_t>{1, 2, 3}));
        CHECK((p.bytes(name, 14) == std::vector<uint8_t>{6, 0, 0, 0, 0, 0, 10, 0, 0, 9, 0, 0, 0x12, 0x34}));

        CHECK(p.call(3, {s}) == 0 && net->left == 0 && !p.winsock.inUse());
        CHECK(p.call(3, {s}) == kError && p.lastError() == 10038);
        p.call(23, {6, 2, 1000}); // left open: closed with the library
        CHECK(net->left == 1);
    }
    CHECK(net->left == 0);
    std::ifstream log(tmp / "net.log");
    const std::string text{std::istreambuf_iterator<char>(log), {}};
    CHECK(text.find(" > 256 10.0.0.9:4660 2 6869\n") != std::string::npos);
    CHECK(text.find(" < 256 10.0.0.9:4660 3 010203\n") != std::string::npos);
}

void testBroadcastAndLoss() {
    const auto net = std::make_shared<MadeNetwork>();
    x86::Winsock::Options options = on(net);
    options.address = 0x7f000002;
    options.broadcastTo = {0x7f000002, 0x7f000003, 0x0a000009};
    options.drop = 2;
    Program p(options);
    CHECK(p.call(115, {0x101, 0}) == 0);
    const uint32_t s = p.call(23, {6, 2, 0});
    const uint32_t data = p.memory({7});
    const uint32_t all = p.memory({6, 0, 0, 0, 0, 0, 255, 255, 255, 255, 255, 255, 0, 80});
    // To each machine named but this one; the second packet is lost, unknown to the program.
    CHECK(p.call(20, {s, data, 1, 0, all, 14}) == 1);
    CHECK(net->sent.size() == 2 && net->sent[0].peer.ip == 0x7f000003 && net->sent[1].peer.ip == 0x0a000009);
    CHECK(p.call(20, {s, data, 1, 0, all, 14}) == 1 && net->sent.size() == 2);
    CHECK(p.call(20, {s, data, 1, 0, all, 14}) == 1 && net->sent.size() == 4);
}

// The node of a socket bound to any address is what its packets come from,
// not what the machine's name says.
void testNode() {
    const auto net = std::make_shared<MadeNetwork>();
    Program p(on(net));
    CHECK(p.call(115, {0x101, 0}) == 0);
    const uint32_t s = p.call(23, {6, 2, 0});
    CHECK(p.call(2, {s, p.memory({6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x12, 0x34}), 14}) == 0);
    const uint32_t name = p.memory(std::vector<uint8_t>(16));
    const uint32_t length = p.memory({16, 0, 0, 0});
    net->own = 0xc0a80105;
    CHECK(p.call(6, {s, name, length}) == 0);
    CHECK((p.bytes(name + 6, 4) == std::vector<uint8_t>{192, 168, 1, 5}) && net->left == 1);
    net->own = 0;
    p.cpu.write32(length, 16);
    CHECK(p.call(6, {s, name, length}) == 0);
    CHECK((p.bytes(name + 6, 4) == std::vector<uint8_t>{10, 0, 0, 1}));
}

void testMachineAddresses() {
    MadeNetwork net;
    const std::vector<uint32_t> both{0x0a000009, 0x0a000001};
    CHECK(x86::machineAddresses(net, "10.0.0.9,made") == both);
    CHECK(x86::machineAddresses(net, " 10.0.0.9 , unknown,, made ") == both);
    CHECK(x86::machineAddresses(net, "").empty() && x86::machineAddresses(net, " , ").empty());
}

void testStream() {
    x86::Winsock::Options options = on(net::systemSockets());
    options.address = 0x7f000001;
    Program p(options);
    CHECK(p.call(115, {0x101, 0}) == 0);
    const uint32_t listener = p.call(23, {2, 1, 0});
    const uint32_t name = p.memory(std::vector<uint8_t>(16));
    p.cpu.write16(name, 2);
    CHECK(p.call(2, {listener, name, 16}) == 0 && p.call(13, {listener, 5}) == 0);
    const uint32_t length = p.memory({16, 0, 0, 0});
    CHECK(p.call(6, {listener, name, length}) == 0);
    CHECK((p.bytes(name + 4, 4) == std::vector<uint8_t>{127, 0, 0, 1}));

    const uint32_t client = p.call(23, {2, 1, 0});
    CHECK(p.call(4, {client, name, 16}) == 0);
    const uint32_t served = p.call(1, {listener, 0, 0});
    CHECK(served != kError);
    CHECK(p.call(19, {client, p.memory({'a', 'b', 'c'}), 3, 0}) == 3);
    // select leaves the sockets that are ready in their sets.
    const uint32_t set = p.memory(std::vector<uint8_t>(4 + 64 * 4));
    p.cpu.write32(set, 2);
    p.cpu.write32(set + 4, listener);
    p.cpu.write32(set + 8, served);
    const uint32_t twoSeconds = p.memory({2, 0, 0, 0, 0, 0, 0, 0});
    CHECK(p.call(18, {0, set, 0, 0, twoSeconds}) == 1 && p.cpu.read32(set) == 1 && p.cpu.read32(set + 4) == served);
    CHECK(p.call(151, {served, set}) == 1 && p.call(151, {listener, set}) == 0);
    const uint32_t room = p.memory(std::vector<uint8_t>(8));
    CHECK(p.call(16, {served, room, 8, 0}) == 3 && p.cpu.read8(room + 2) == 'c');
    CHECK(p.call(3, {client}) == 0 && p.call(16, {served, room, 8, 0}) == 0); // the other end finished
}

void testNames() {
    x86::Winsock::Options options = on(std::make_shared<MadeNetwork>());
    Program p(options);
    CHECK(p.call(115, {0x101, 0}) == 0);
    CHECK(p.call(9, {0x1234}) == 0x3412 && p.call(8, {0x12345678}) == 0x78563412);
    CHECK(p.call(10, {p.memory({'1', '0', '.', '0', '.', '0', '.', '9', 0})}) == 0x0900000a);
    CHECK(p.call(10, {p.memory({'1', '0', '.', 'x', 0})}) == kError);
    CHECK(p.cpu.string(p.call(11, {0x0900000a}), 16) == "10.0.0.9");
    const uint32_t name = p.memory(std::vector<uint8_t>(16));
    CHECK(p.call(57, {name, 16}) == 0 && p.cpu.string(name, 16) == "made");
    const uint32_t host = p.call(52, {name});
    CHECK(host && (p.bytes(p.cpu.read32(p.cpu.read32(host + 12)), 4) == std::vector<uint8_t>{10, 0, 0, 1}));
    CHECK(p.call(52, {p.memory({'n', 'o', 0})}) == 0 && p.lastError() == 11001);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.winsock",
           {{"no network", [](const std::filesystem::path &) { testNoNetwork(); }},
            {"ipx over udp", testIpx},
            {"node", [](const std::filesystem::path &) { testNode(); }},
            {"broadcast and loss", [](const std::filesystem::path &) { testBroadcastAndLoss(); }},
            {"machine addresses", [](const std::filesystem::path &) { testMachineAddresses(); }},
            {"stream", [](const std::filesystem::path &) { testStream(); }},
            {"names", [](const std::filesystem::path &) { testNames(); }}});
