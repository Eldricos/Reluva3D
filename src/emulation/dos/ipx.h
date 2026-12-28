// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/net_link.h"
#include "emulation/pc/clock.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace reluva::x86 {
class Cpu;
}

namespace reluva::dos {

/**
 * Novell's IPX for a DOS game (docs/common/dos/ipx.md), carried over UDP
 * as net::ipxToUdp has it: interrupt 2Fh's 7A00h gives its entry point,
 * which a program calls with BX the function, in real mode through
 * DPMI's 0301h (or interrupt 7Ah through 0300h). Its event control
 * blocks are in DOS memory; packets come to them as the scheduler's
 * millisecond polls find them. On the processor's thread only.
 */
class Ipx {
public:
    struct Settings {
        std::shared_ptr<net::Sockets> sockets;
        uint32_t netAddress = 0;           // this machine's, for its node; 0 its name's
        std::vector<uint32_t> broadcastTo; // where a broadcast goes instead of 255.255.255.255
    };
    /** Its entry point, in the BIOS's ROM: a far return, as no real-mode code runs. */
    static constexpr uint16_t kEntrySegment = 0xf000;
    static constexpr uint16_t kEntryOffset = 0xf000;

    Ipx(pc::Scheduler &scheduler, const Settings &settings);
    ~Ipx();
    Ipx(const Ipx &) = delete;
    Ipx &operator=(const Ipx &) = delete;

    /** Starts its polls, on `cpu`'s memory, and puts its entry point there. */
    void start(x86::Cpu &cpu);
    /** 2Fh's 7A00h, the installation check: AL FFh and ES:DI its entry. */
    bool interrupt2f(x86::Cpu &cpu);
    /** A call to the entry point: BX's function, real mode's registers (ES:SI an ECB). */
    void call(x86::Cpu &cpu);
    /** This machine's node. */
    const net::IpxNode &node() const { return _node; }
    /** Called with the function in BX when it isn't supported. */
    std::function<void(uint16_t function)> onUnsupported;
    /** Sees to the packets come in, at once. */
    void poll();
    /** An ECB done whose ESR is to be called: its far pointer, and the ECB's linear address. */
    struct Esr {
        uint16_t segment = 0;
        uint16_t offset = 0;
        uint32_t ecb = 0;
    };
    /** The next ESR to call, in the order their ECBs were done. */
    std::optional<Esr> takeEsr();
    /** An ESR taken that couldn't be called yet: first again. */
    void keepEsr(const Esr &esr) { _esrs.insert(_esrs.begin(), esr); }

private:
    struct Socket {
        int udp = -1;
        std::vector<uint32_t> listening; // ECBs' linear addresses, in the order given
    };
    uint8_t open(uint16_t &socket);
    void close(uint16_t socket);
    void send(uint32_t ecb);
    bool listen(uint32_t ecb);
    void finish(uint32_t ecb, uint8_t completion);
    void schedule();
    void cancelAll(Socket &s);
    void tellOnce(uint16_t function);

    pc::Scheduler &_scheduler;
    Settings _settings;
    x86::Cpu *_cpu = nullptr;
    std::optional<pc::Scheduler::Id> _event;
    net::IpxNode _node{};
    uint32_t _ip = 0;
    uint16_t _nextSocket = 0x4000; // the first one given out (DX 0)
    std::map<uint16_t, Socket> _sockets;
    std::vector<Esr> _esrs;
    std::map<uint32_t, pc::Scheduler::Id> _timers; // 0005h's events, by ECB
    std::vector<uint32_t> _told;                   // what's been called unsupported
};

} // namespace reluva::dos
