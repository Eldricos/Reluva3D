// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// IPX (src/emulation/dos/ipx.cpp) as a protected-mode DOS program reaches
// it: found by 2Fh's 7A00h through DPMI's 0300h, and called at its entry
// point through 0301h, with event control blocks in DOS memory. Two
// machines on one network in memory: sockets, a broadcast from one heard
// by the other with its source, the address, cancelling, events, the
// interval marker, and what isn't supported.
//
//   reluva-tests common.unit.ipx

#include "common/net_link.h"
#include "emulation/dos/bios.h"
#include "emulation/dos/dpmi.h"
#include "emulation/dos/files.h"
#include "emulation/dos/interrupt21.h"
#include "emulation/dos/ipx.h"
#include "emulation/pc/board.h"
#include "emulation/x86/cpu.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using x86::Cpu;
using dos::Dpmi;
using dos::Ipx;
using Result = net::Sockets::Result;

// A network of datagram sockets in memory: a datagram goes to each socket
// bound to its address and port (an address of 0 takes any), a broadcast
// to every socket on its port but the sender.
struct Network {
    struct Socket {
        net::Address bound;
        bool open = true;
        std::deque<std::pair<net::Address, std::vector<uint8_t>>> queue;
    };
    std::vector<Socket> sockets;
};

class Sockets : public net::Sockets {
public:
    explicit Sockets(std::shared_ptr<Network> network) : _network(std::move(network)) {}
    int open(Type type) override {
        if (type != kDatagram)
            return -1;
        _network->sockets.push_back({});
        return int(_network->sockets.size() - 1);
    }
    void close(int s) override { _network->sockets[size_t(s)].open = false; }
    Result bind(int s, const net::Address &at) override {
        for (const Network::Socket &o : _network->sockets)
            if (o.open && o.bound.port && o.bound == at)
                return kAddressInUse;
        _network->sockets[size_t(s)].bound = at;
        return kOk;
    }
    Result sendTo(int s, const net::Address &to, const uint8_t *data, size_t size) override {
        const net::Address from = _network->sockets[size_t(s)].bound;
        for (size_t i = 0; i < _network->sockets.size(); ++i) {
            Network::Socket &o = _network->sockets[i];
            const bool reaches = to.ip == 0xffffffffu ? i != size_t(s) : !o.bound.ip || o.bound.ip == to.ip;
            if (o.open && o.bound.port == to.port && reaches)
                o.queue.push_back({from, std::vector<uint8_t>(data, data + size)});
        }
        return kOk;
    }
    Result receiveFrom(int s, uint8_t *data, size_t size, size_t &done, net::Address &from, bool) override {
        auto &queue = _network->sockets[size_t(s)].queue;
        if (queue.empty())
            return kWouldBlock;
        done = std::min(size, queue.front().second.size());
        std::memcpy(data, queue.front().second.data(), done);
        from = queue.front().first;
        queue.pop_front();
        return kOk;
    }
    Result setOption(int, Option, int) override { return kOk; }
    Result listen(int, int) override { return kInvalid; }
    Result accept(int, int &, net::Address &) override { return kInvalid; }
    Result connect(int, const net::Address &) override { return kInvalid; }
    Result send(int, const uint8_t *, size_t, size_t &) override { return kInvalid; }
    Result receive(int, uint8_t *, size_t, size_t &, bool) override { return kInvalid; }
    Result shutdown(int, int) override { return kInvalid; }
    Result localAddress(int s, net::Address &out) override {
        out = _network->sockets[size_t(s)].bound;
        return kOk;
    }
    Result peerAddress(int, net::Address &) override { return kNotConnected; }
    Result pending(int, uint32_t &) override { return kInvalid; }
    Ready ready(int, int) override { return {}; }
    std::string hostName() override { return "test"; }
    bool resolve(const std::string &, uint32_t &) override { return false; }

private:
    std::shared_ptr<Network> _network;
};

constexpr uint32_t kRegisters = 0x60000; // DPMI's real-mode register structure
constexpr uint16_t kSegment = 0x5000;    // the ECBs' and packets' DOS memory
constexpr uint32_t kDos = uint32_t(kSegment) << 4;
constexpr uint16_t kSocket = 0x869c;

// A machine with IPX on the network, at its own address.
struct Machine {
    Cpu cpu{16u << 20};
    pc::Board board{pc::Board::Settings{10000000, {1996, 3, 4, 13, 45, 58}, 16 * 1024}};
    dos::Files files;
    dos::Interrupt21 dos{files};
    dos::Bios bios{dos::Bios::Settings{16 * 1024, {1996, 3, 4, 13, 45, 58}}};
    Dpmi dpmi{dos, bios, Dpmi::Settings{}};
    Ipx ipx;
    std::vector<uint16_t> unsupported;
    std::vector<uint16_t> dpmiUnsupported;

    Machine(const std::shared_ptr<Network> &network, uint32_t ip)
        : ipx(board.scheduler, Ipx::Settings{std::make_shared<Sockets>(network), ip, {}}) {
        board.attach(cpu, dpmi.hooks({}));
        bios.attach(&board.bus);
        dpmi.start(cpu);
        dpmi.resident = [this](Cpu &c, uint8_t vector, bool real) {
            if (vector == 0x2f)
                return ipx.interrupt2f(c);
            if (vector == 0x7a && real) {
                ipx.call(c);
                return true;
            }
            return false;
        };
        dpmi.realProcedure = [this](Cpu &c, uint16_t segment, uint16_t offset) {
            if (segment != Ipx::kEntrySegment || offset != Ipx::kEntryOffset)
                return false;
            ipx.call(c);
            return true;
        };
        dpmi.onUnsupported = [this](uint16_t ax) { dpmiUnsupported.push_back(ax); };
        ipx.onUnsupported = [this](uint16_t f) { unsupported.push_back(f); };
        ipx.start(cpu);
        cpu.setSegment(Cpu::kEs, Dpmi::kData, 0);
    }
    // DPMI's 0300h (interrupt `vector`) or 0301h (the entry point), with
    // real mode's registers: false if it failed.
    struct Real {
        uint32_t eax = 0;
        uint32_t ebx = 0;
        uint32_t ecx = 0;
        uint32_t edx = 0;
        uint32_t esi = 0;
        uint32_t edi = 0;
        uint16_t es = kSegment;
    };
    bool real(uint16_t function, Real &r, uint8_t vector = 0, uint16_t cs = Ipx::kEntrySegment,
              uint16_t ip = Ipx::kEntryOffset) {
        for (uint32_t i = 0; i < 0x32; ++i)
            cpu.write8(kRegisters + i, 0);
        cpu.write32(kRegisters + 0x00, r.edi);
        cpu.write32(kRegisters + 0x04, r.esi);
        cpu.write32(kRegisters + 0x10, r.ebx);
        cpu.write32(kRegisters + 0x14, r.edx);
        cpu.write32(kRegisters + 0x18, r.ecx);
        cpu.write32(kRegisters + 0x1c, r.eax);
        cpu.write16(kRegisters + 0x22, r.es);
        cpu.write16(kRegisters + 0x2a, ip);
        cpu.write16(kRegisters + 0x2c, cs);
        cpu.reg[Cpu::EAX] = function;
        cpu.reg[Cpu::EBX] = vector;
        cpu.reg[Cpu::EDI] = kRegisters;
        CHECK(dpmi.interrupt(cpu, 0x31));
        if (cpu.eflags & Cpu::CF)
            return false;
        r.edi = cpu.read32(kRegisters + 0x00);
        r.esi = cpu.read32(kRegisters + 0x04);
        r.ebx = cpu.read32(kRegisters + 0x10);
        r.edx = cpu.read32(kRegisters + 0x14);
        r.ecx = cpu.read32(kRegisters + 0x18);
        r.eax = cpu.read32(kRegisters + 0x1c);
        r.es = cpu.read16(kRegisters + 0x22);
        return true;
    }
    // An IPX function at its entry point: AL.
    uint8_t call(uint16_t bx, uint16_t si = 0, uint16_t dx = 0, uint16_t ax = 0, uint16_t di = 0) {
        Real r;
        r.ebx = bx;
        r.esi = si;
        r.edx = dx;
        r.eax = ax;
        r.edi = di;
        CHECK(real(0x0301, r));
        last = r;
        return uint8_t(r.eax);
    }
    Real last;
    // An ECB at `ecb` on `socket` with one fragment: `size` bytes at `buffer`.
    void ecb(uint16_t ecb, uint16_t socket, uint16_t buffer, uint16_t size, const uint8_t (&immediate)[6]) {
        for (uint32_t i = 0; i < 0x30; ++i)
            cpu.write8(kDos + ecb + i, 0);
        cpu.write8(kDos + ecb + 0x0a, uint8_t(socket >> 8));
        cpu.write8(kDos + ecb + 0x0b, uint8_t(socket));
        for (uint32_t i = 0; i < 6; ++i)
            cpu.write8(kDos + ecb + 0x1c + i, immediate[i]);
        cpu.write16(kDos + ecb + 0x22, 1);
        cpu.write16(kDos + ecb + 0x24, buffer);
        cpu.write16(kDos + ecb + 0x26, kSegment);
        cpu.write16(kDos + ecb + 0x28, size);
    }
    uint8_t byte(uint32_t at) const { return cpu.read8(kDos + at); }
    uint16_t big(uint32_t at) const { return uint16_t(byte(at) << 8 | byte(at + 1)); }
    void ms(int n) { board.scheduler.advanceTo(board.scheduler.now() + uint64_t(n) * pc::kClockRate / 1000 + 1); }
};

constexpr uint8_t kBroadcast[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};

void testFound() {
    auto network = std::make_shared<Network>();
    Machine a(network, 0x0a000001);
    Machine::Real r;
    r.eax = 0x7a00;
    CHECK(a.real(0x0300, r, 0x2f));
    CHECK((r.eax & 0xff) == 0xff && r.es == Ipx::kEntrySegment && (r.edi & 0xffff) == Ipx::kEntryOffset);
    CHECK(a.cpu.read8(uint32_t(Ipx::kEntrySegment) * 16 + Ipx::kEntryOffset) == 0xcb);
    // Interrupt 7Ah, through 0300h, as the entry point: the address (BX 9).
    r = {};
    r.ebx = 9;
    r.esi = 0x200;
    CHECK(a.real(0x0300, r, 0x7a));
    CHECK(a.byte(0x200) == 0 && a.byte(0x204) == 10 && a.byte(0x207) == 1 && a.byte(0x209) == 0);
    // 0301h anywhere but the entry point: no real-mode code runs.
    r = {};
    CHECK(!a.real(0x0301, r, 0, 0x1234, 0x0010));
    CHECK(a.dpmiUnsupported == std::vector<uint16_t>({0x0301}));
}

void testExchange() {
    auto network = std::make_shared<Network>();
    Machine a(network, 0x0a000001);
    Machine b(network, 0x0a000002);
    // Sockets: DX high byte first; again is FFh; 0 gives one out.
    CHECK(a.call(0x0000, 0, 0x9c86) == 0 && (a.last.edx & 0xffff) == 0x9c86);
    CHECK(a.call(0x0000, 0, 0x9c86) == 0xff);
    CHECK(b.call(0x0000, 0, 0x9c86) == 0);
    CHECK(b.call(0x0000, 0, 0) == 0 && (b.last.edx & 0xffff) == 0x0040);
    // B listens; A broadcasts "hello".
    b.ecb(0x000, kSocket, 0x100, 576, kBroadcast);
    CHECK(b.call(0x0004, 0x000) == 0 && b.byte(0x008) == 0xfe);
    a.ecb(0x000, kSocket, 0x100, 35, kBroadcast);
    for (uint32_t i = 0; i < 6; ++i)
        a.cpu.write8(kDos + 0x100 + 0x0a + i, 0xff);
    a.cpu.write8(kDos + 0x100 + 0x10, uint8_t(kSocket >> 8));
    a.cpu.write8(kDos + 0x100 + 0x11, uint8_t(kSocket));
    a.cpu.write8(kDos + 0x100 + 0x05, 4); // the packet type: IPX
    std::memcpy(a.cpu.memory().data() + kDos + 0x100 + 30, "hello", 5);
    a.call(0x0003, 0x000);
    CHECK(a.byte(0x008) == 0 && a.byte(0x009) == 0 && a.big(0x100) == 0xffff && a.big(0x102) == 35);
    CHECK(b.byte(0x008) == 0xfe); // not seen till B looks
    b.ms(2);
    CHECK(b.byte(0x008) == 0 && b.byte(0x009) == 0);
    CHECK(b.big(0x102) == 35 && b.byte(0x105) == 4);
    CHECK(b.byte(0x116) == 10 && b.byte(0x119) == 1 && b.big(0x11c) == kSocket); // the source: A
    CHECK(b.byte(0x01c) == 10 && b.byte(0x01f) == 1);                            // the immediate address: A's node
    CHECK(std::string(reinterpret_cast<const char *>(b.cpu.memory().data()) + kDos + 0x100 + 30, 5) == "hello");
    // A doesn't hear its own broadcast.
    a.ecb(0x040, kSocket, 0x300, 576, kBroadcast);
    CHECK(a.call(0x0004, 0x040) == 0);
    a.call(0x000a);
    CHECK(a.byte(0x048) == 0xfe);
    // To a node: B answers A, by the immediate address from A's packet; a
    // packet bigger than the fragments is FDh.
    b.ecb(0x080, kSocket, 0x400, 35, kBroadcast);
    for (uint32_t i = 0; i < 6; ++i) {
        b.cpu.write8(kDos + 0x080 + 0x1c + i, b.byte(0x01c + i));
        b.cpu.write8(kDos + 0x400 + 0x0a + i, b.byte(0x01c + i));
    }
    b.cpu.write8(kDos + 0x400 + 0x10, uint8_t(kSocket >> 8));
    b.cpu.write8(kDos + 0x400 + 0x11, uint8_t(kSocket));
    a.cpu.write16(kDos + 0x040 + 0x28, 32);
    b.call(0x0003, 0x080);
    a.call(0x000a);
    CHECK(a.byte(0x048) == 0 && a.byte(0x049) == 0xfd && a.byte(0x316) == 10 && a.byte(0x319) == 2);
    // A listen cancelled; a socket closed cancels its listens, and listening on it then fails.
    a.ecb(0x040, kSocket, 0x300, 576, kBroadcast);
    a.call(0x0004, 0x040);
    CHECK(a.call(0x0006, 0x040) == 0 && a.byte(0x048) == 0 && a.byte(0x049) == 0xfc);
    CHECK(a.call(0x0006, 0x040) == 0xff);
    a.call(0x0004, 0x040);
    a.call(0x0001, 0, 0x9c86);
    CHECK(a.byte(0x048) == 0 && a.byte(0x049) == 0xfc);
    CHECK(a.call(0x0004, 0x040) == 0xff && a.byte(0x049) == 0xff);
    // The immediate address for a target is its node.
    for (uint32_t i = 0; i < 12; ++i)
        a.cpu.write8(kDos + 0x500 + i, uint8_t(i));
    CHECK(a.call(0x0002, 0x500, 0, 0, 0x510) == 0 && a.byte(0x510) == 4 && a.byte(0x515) == 9);
}

void testEvents() {
    auto network = std::make_shared<Network>();
    Machine a(network, 0x0a000001);
    a.call(0x0000, 0, 0x9c86);
    // An event 2 ticks on, its ECB in use till then.
    a.ecb(0x000, kSocket, 0x100, 30, kBroadcast);
    a.call(0x0005, 0x000, 0, 2);
    CHECK(a.byte(0x008) == 0xfd);
    a.ms(60);
    CHECK(a.byte(0x008) == 0xfd);
    a.ms(60);
    CHECK(a.byte(0x008) == 0 && a.byte(0x009) == 0);
    // The interval marker: the BIOS's ticks.
    a.cpu.write16(0x46c, 0x1234);
    a.call(0x0008);
    CHECK((a.last.eax & 0xffff) == 0x1234);
    // An ECB's ESR, for the machine to call: its far pointer, once.
    a.ecb(0x040, kSocket, 0x300, 576, kBroadcast);
    a.cpu.write32(kDos + 0x040 + 4, 0x50000400);
    a.call(0x0004, 0x040);
    a.call(0x0006, 0x040);
    const std::optional<Ipx::Esr> esr = a.ipx.takeEsr();
    CHECK(esr && esr->segment == 0x5000 && esr->offset == 0x0400 && esr->ecb == kDos + 0x040);
    CHECK(!a.ipx.takeEsr() && a.unsupported.empty());
    // A function it hasn't, and SPX's check: none.
    a.call(0x001a);
    CHECK(a.unsupported == std::vector<uint16_t>({0x001a}));
    CHECK(a.call(0x0010) == 0);
}

// The shared addressing: a node is its IPv4 address; all FF the
// broadcast, which goes to each of a list in its place, never to itself.
void testAddressing() {
    CHECK(net::ipxNode(0x0a000102) == (net::IpxNode{10, 0, 1, 2, 0, 0}));
    CHECK(net::ipxToUdp({10, 0, 1, 2, 0, 0}, kSocket) == (net::Address{0x0a000102, kSocket}));
    CHECK(net::ipxToUdp({0xff, 0xff, 0xff, 0xff, 0xff, 0xff}, 5) == net::Address::broadcast(5));
    const std::vector<uint32_t> list = {0x7f000002, 0x7f000003};
    CHECK(net::datagramTargets(net::Address::broadcast(9), list, 0x7f000002) ==
          std::vector<net::Address>({{0x7f000003, 9}}));
    CHECK(net::datagramTargets(net::Address::broadcast(9), {}, 0) == std::vector<net::Address>({{0xffffffffu, 9}}));
    CHECK(net::datagramTargets({0x7f000002, 9}, list, 0x7f000002).empty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.ipx",
                                        {
                                            {"found", [](const std::filesystem::path &) { testFound(); }},
                                            {"exchange", [](const std::filesystem::path &) { testExchange(); }},
                                            {"events", [](const std::filesystem::path &) { testEvents(); }},
                                            {"addressing", [](const std::filesystem::path &) { testAddressing(); }},
                                        });
