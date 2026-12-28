// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// IPX's functions, event control block and packet header are Novell's
// IPX API as Ralf Brown's interrupt list has them (interrupt 7Ah and
// 2Fh's 7A00h) *(published)*; carrying the packets over UDP is Reluva's
// own (docs/common/dos/ipx.md).

#include "emulation/dos/ipx.h"

#include "emulation/x86/cpu.h"

#include <algorithm>
#include <array>

namespace reluva::dos {

namespace {

using x86::Cpu;
using Result = net::Sockets::Result;

// The event control block's fields.
constexpr uint32_t kEsr = 0x04;
constexpr uint32_t kInUse = 0x08;
constexpr uint32_t kCompletion = 0x09;
constexpr uint32_t kSocket = 0x0a; // big-endian
constexpr uint32_t kImmediate = 0x1c;
constexpr uint32_t kFragments = 0x22;
constexpr uint32_t kFragmentList = 0x24;
// The packet header's: 30 bytes.
constexpr uint32_t kHeaderBytes = 30;
constexpr uint32_t kLength = 0x02; // big-endian, as every field here
constexpr uint32_t kDestinationNode = 0x0a;
constexpr uint32_t kDestinationSocket = 0x10;
constexpr uint32_t kSourceNetwork = 0x12;
constexpr uint32_t kSourceNode = 0x16;
constexpr uint32_t kSourceSocket = 0x1c;
constexpr size_t kMaxPacket = 1500; // past IPX's 576, as Ethernet's frames carry
// In-use values and completion codes.
constexpr uint8_t kSending = 0xff;
constexpr uint8_t kListening = 0xfe;
constexpr uint8_t kWaiting = 0xfd; // an event 0005h scheduled
constexpr uint8_t kCancelled = 0xfc;
constexpr uint8_t kMalformed = 0xfd; // also a packet too big for its fragments
constexpr uint8_t kUndeliverable = 0xfe;
constexpr uint8_t kNoSocket = 0xff;
constexpr uint64_t kTickCycles = pc::kClockRate * 10000 / 182065; // the BIOS's 18.2 a second

uint16_t big16(const uint8_t *p) {
    return uint16_t(p[0] << 8 | p[1]);
}

uint16_t swap16(uint32_t v) {
    return uint16_t((v >> 8 & 0xff) | (v & 0xff) << 8);
}

// A real-mode far pointer's linear address.
uint32_t far(Cpu &cpu, uint32_t at) {
    return uint32_t(cpu.read16(at + 2)) * 16 + cpu.read16(at);
}

} // namespace

Ipx::Ipx(pc::Scheduler &scheduler, const Settings &settings) : _scheduler(scheduler), _settings(settings) {
}

Ipx::~Ipx() {
    if (_event)
        _scheduler.cancel(*_event);
    for (const auto &[ecb, id] : _timers)
        _scheduler.cancel(id);
    for (auto &[number, s] : _sockets)
        if (_settings.sockets && s.udp >= 0)
            _settings.sockets->close(s.udp);
}

void Ipx::start(Cpu &cpu) {
    _cpu = &cpu;
    if (_settings.sockets)
        _ip = net::localAddress(*_settings.sockets, _settings.netAddress);
    _node = net::ipxNode(_ip);
    cpu.write8(uint32_t(kEntrySegment) * 16 + kEntryOffset, 0xcb); // RETF
    schedule();
}

void Ipx::schedule() {
    _event = _scheduler.schedule(_scheduler.now() + pc::kClockRate / 1000, [this](uint64_t) {
        _event.reset();
        poll();
        schedule();
    });
}

void Ipx::tellOnce(uint16_t function) {
    if (std::find(_told.begin(), _told.end(), function) != _told.end())
        return;
    _told.push_back(function);
    if (onUnsupported)
        onUnsupported(function);
}

bool Ipx::interrupt2f(Cpu &cpu) {
    if ((cpu.reg[Cpu::EAX] & 0xffff) != 0x7a00)
        return false;
    cpu.reg[Cpu::EAX] = (cpu.reg[Cpu::EAX] & 0xffffff00u) | 0xff;
    cpu.setSegment(Cpu::kEs, kEntrySegment, uint32_t(kEntrySegment) << 4);
    cpu.reg[Cpu::EDI] = (cpu.reg[Cpu::EDI] & 0xffff0000u) | kEntryOffset;
    return true;
}

void Ipx::call(Cpu &cpu) {
    const auto setAl = [&](uint8_t v) { cpu.reg[Cpu::EAX] = (cpu.reg[Cpu::EAX] & 0xffffff00u) | v; };
    const uint32_t es = cpu.segmentBase(Cpu::kEs);
    const uint32_t esi = es + (cpu.reg[Cpu::ESI] & 0xffff);
    const uint32_t edi = es + (cpu.reg[Cpu::EDI] & 0xffff);
    switch (cpu.reg[Cpu::EBX] & 0xffff) {
    case 0x0000: { // open a socket: DX its number, high byte first (0 one given out)
        uint16_t socket = swap16(cpu.reg[Cpu::EDX]);
        const uint8_t r = open(socket);
        setAl(r);
        if (r == 0)
            cpu.reg[Cpu::EDX] = (cpu.reg[Cpu::EDX] & 0xffff0000u) | swap16(socket);
        break;
    }
    case 0x0001:
        close(swap16(cpu.reg[Cpu::EDX]));
        break;
    case 0x0002: // the immediate address for ES:SI's: the node itself, all on one network
        for (uint32_t i = 0; i < 6; ++i)
            cpu.write8(edi + i, cpu.read8(esi + 4 + i));
        setAl(0);
        cpu.reg[Cpu::ECX] = (cpu.reg[Cpu::ECX] & 0xffff0000u) | 1; // a tick there
        break;
    case 0x0003:
        send(esi);
        break;
    case 0x0004:
        setAl(listen(esi) ? 0x00 : 0xff);
        break;
    case 0x0005: { // an event after AX ticks
        const uint32_t ticks = cpu.reg[Cpu::EAX] & 0xffff;
        cpu.write8(esi + kInUse, kWaiting);
        if (const auto it = _timers.find(esi); it != _timers.end())
            _scheduler.cancel(it->second);
        _timers[esi] = _scheduler.schedule(_scheduler.now() + ticks * kTickCycles, [this, esi](uint64_t) {
            _timers.erase(esi);
            finish(esi, 0);
        });
        break;
    }
    case 0x0006: { // cancel: a listen or an event
        const uint8_t inUse = cpu.read8(esi + kInUse);
        if (!inUse) {
            setAl(0xff);
            break;
        }
        if (const auto it = _timers.find(esi); it != _timers.end()) {
            _scheduler.cancel(it->second);
            _timers.erase(it);
        }
        for (auto &[number, s] : _sockets)
            std::erase(s.listening, esi);
        finish(esi, kCancelled);
        setAl(0);
        break;
    }
    case 0x0008: // the interval marker: the BIOS's ticks
        cpu.reg[Cpu::EAX] = (cpu.reg[Cpu::EAX] & 0xffff0000u) | cpu.read16(0x46c);
        break;
    case 0x0009: // this machine's address: network 0, its node
        for (uint32_t i = 0; i < 4; ++i)
            cpu.write8(esi + i, 0);
        for (uint32_t i = 0; i < 6; ++i)
            cpu.write8(esi + 4 + i, _node[i]);
        break;
    case 0x000a: // relinquish control: the time to look for packets
        poll();
        break;
    case 0x000b: // disconnect from a target: nothing to undo
        break;
    case 0x0010: // SPX's installation check: none
        setAl(0);
        break;
    default:
        tellOnce(uint16_t(cpu.reg[Cpu::EBX]));
        break;
    }
}

uint8_t Ipx::open(uint16_t &socket) {
    if (!_settings.sockets)
        return 0xfe; // no network: no room for one
    if (socket == 0) {
        while (_sockets.contains(_nextSocket))
            ++_nextSocket;
        socket = _nextSocket++;
    }
    if (_sockets.contains(socket))
        return 0xff;
    net::Sockets &net = *_settings.sockets;
    Socket s;
    s.udp = net.open(net::Sockets::kDatagram);
    if (s.udp < 0)
        return 0xfe;
    net.setOption(s.udp, net::Sockets::kBroadcast, 1);
    if (net.bind(s.udp, {_settings.netAddress, socket}) != Result::kOk) {
        net.close(s.udp);
        return 0xfe;
    }
    _sockets[socket] = s;
    return 0;
}

void Ipx::cancelAll(Socket &s) {
    for (const uint32_t ecb : s.listening)
        finish(ecb, kCancelled);
    s.listening.clear();
}

void Ipx::close(uint16_t socket) {
    const auto it = _sockets.find(socket);
    if (it == _sockets.end())
        return;
    cancelAll(it->second);
    _settings.sockets->close(it->second.udp);
    _sockets.erase(it);
}

// Done with an ECB: its code, no longer in use, and its ESR, if it has
// one, to be called by the machine between two instructions.
void Ipx::finish(uint32_t ecb, uint8_t completion) {
    _cpu->write8(ecb + kCompletion, completion);
    _cpu->write8(ecb + kInUse, 0);
    const uint32_t esr = _cpu->read32(ecb + kEsr);
    if (esr)
        _esrs.push_back({uint16_t(esr >> 16), uint16_t(esr), ecb});
}

std::optional<Ipx::Esr> Ipx::takeEsr() {
    if (_esrs.empty())
        return std::nullopt;
    const Esr esr = _esrs.front();
    _esrs.erase(_esrs.begin());
    return esr;
}

// The packet: its fragments gathered, the header's first. The driver
// fills in the checksum, the length and the source; it goes to the
// immediate address's node (the header's destination when that's 0) at
// the destination socket's UDP port.
void Ipx::send(uint32_t ecb) {
    Cpu &cpu = *_cpu;
    cpu.write8(ecb + kInUse, kSending);
    const uint16_t fragments = cpu.read16(ecb + kFragments);
    std::vector<uint8_t> packet;
    uint32_t header = 0;
    for (uint32_t i = 0; i < fragments && packet.size() <= kMaxPacket; ++i) {
        const uint32_t at = far(cpu, ecb + kFragmentList + i * 6);
        const uint16_t size = cpu.read16(ecb + kFragmentList + i * 6 + 4);
        if (i == 0)
            header = at;
        for (uint32_t b = 0; b < size; ++b)
            packet.push_back(cpu.read8(at + b));
    }
    const uint16_t socket = uint16_t(cpu.read8(ecb + kSocket) << 8 | cpu.read8(ecb + kSocket + 1));
    if (!fragments || packet.size() < kHeaderBytes || packet.size() > kMaxPacket || !_sockets.contains(socket)) {
        finish(ecb, !_sockets.contains(socket) ? kNoSocket : kMalformed);
        return;
    }
    const auto put16 = [&](uint32_t at, uint16_t v) {
        packet[at] = uint8_t(v >> 8);
        packet[at + 1] = uint8_t(v);
        cpu.write8(header + at, packet[at]);
        cpu.write8(header + at + 1, packet[at + 1]);
    };
    put16(0, 0xffff);
    put16(kLength, uint16_t(packet.size()));
    for (uint32_t i = 0; i < 4; ++i)
        packet[kSourceNetwork + i] = 0;
    std::copy(_node.begin(), _node.end(), packet.begin() + kSourceNode);
    put16(kSourceSocket, socket);
    net::IpxNode node{};
    for (uint32_t i = 0; i < 6; ++i)
        node[i] = cpu.read8(ecb + kImmediate + i);
    if (std::all_of(node.begin(), node.end(), [](uint8_t b) { return b == 0; }))
        std::copy_n(packet.begin() + kDestinationNode, 6, node.begin());
    const net::Address to = net::ipxToUdp(node, big16(packet.data() + kDestinationSocket));
    Result r = Result::kOk;
    for (const net::Address &t : net::datagramTargets(to, _settings.broadcastTo, _settings.netAddress))
        r = _settings.sockets->sendTo(_sockets[socket].udp, t, packet.data(), packet.size());
    finish(ecb, r == Result::kOk ? 0 : kUndeliverable);
}

bool Ipx::listen(uint32_t ecb) {
    Cpu &cpu = *_cpu;
    const uint16_t socket = uint16_t(cpu.read8(ecb + kSocket) << 8 | cpu.read8(ecb + kSocket + 1));
    const auto it = _sockets.find(socket);
    if (it == _sockets.end()) {
        finish(ecb, kNoSocket);
        return false;
    }
    cpu.write8(ecb + kInUse, kListening);
    it->second.listening.push_back(ecb);
    poll();
    return true;
}

// Each packet come in goes to the socket's first listening ECB, scattered
// over its fragments, the source as the UDP sender is; without one, it
// waits in the socket.
void Ipx::poll() {
    if (!_cpu || !_settings.sockets)
        return;
    Cpu &cpu = *_cpu;
    net::Sockets &net = *_settings.sockets;
    std::array<uint8_t, kMaxPacket> packet{};
    for (auto &[number, s] : _sockets) {
        while (!s.listening.empty()) {
            size_t size = 0;
            net::Address from;
            if (net.receiveFrom(s.udp, packet.data(), packet.size(), size, from, false) != Result::kOk)
                break;
            if (size < kHeaderBytes)
                continue;
            const net::IpxNode node = net::ipxNode(from.ip);
            std::copy(node.begin(), node.end(), packet.begin() + kSourceNode);
            packet[kSourceSocket] = uint8_t(from.port >> 8);
            packet[kSourceSocket + 1] = uint8_t(from.port);
            const uint32_t ecb = s.listening.front();
            s.listening.erase(s.listening.begin());
            for (uint32_t i = 0; i < 6; ++i)
                cpu.write8(ecb + kImmediate + i, node[i]);
            size_t at = 0;
            const uint16_t fragments = cpu.read16(ecb + kFragments);
            for (uint32_t i = 0; i < fragments && at < size; ++i) {
                const uint32_t to = far(cpu, ecb + kFragmentList + i * 6);
                const uint16_t room = cpu.read16(ecb + kFragmentList + i * 6 + 4);
                for (uint32_t b = 0; b < room && at < size; ++b)
                    cpu.write8(to + b, packet[at++]);
            }
            finish(ecb, at < size ? kMalformed : 0);
        }
    }
}

} // namespace reluva::dos
