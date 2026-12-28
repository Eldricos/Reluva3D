// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/dos/dpmi.h"
#include "emulation/x86/cpu.h"

#include <cstdint>
#include <functional>
#include <map>

namespace reluva::dos {

/**
 * Phar Lap's 386|DOS-Extender, as a program built for it calls it
 * (docs/common/dos/pharlap.md): interrupt 21h's AH=25h system calls,
 * AH=48h and 49h as its segments, and AH=30h's check that it's there,
 * each made of the DPMI host's own functions. Everything else of
 * interrupt 21h is DOS's, as under DOS/4GW.
 */
class PharLap {
public:
    /** The selector of the first megabyte, at base 0, as Phar Lap numbers it; its RPL the program's. */
    static constexpr uint16_t kFirstMegabyte = 0x34;
    /** The DOS buffer 2517h gives the program, for its real-mode calls. */
    static constexpr uint32_t kBufferBytes = 0x4000;

    /** The program's own selectors, for 2526h's configuration. */
    struct Program {
        uint16_t code = 0;
        uint16_t data = 0;
        uint16_t psp = 0;
        uint16_t environment = 0;
        uint16_t dosVersion = 0x0005; // as AH=30h gives it: AL the major version, AH the minor
    };

    PharLap(Dpmi &dpmi, const Program &program) : _dpmi(dpmi), _program(program) {}
    /**
     * Makes the first megabyte's selector and the DOS buffer, as the
     * program starts: an error if the DPMI host has no room for them.
     */
    Error start(x86::Cpu &cpu);
    /** Interrupt 21h from protected mode: true if it was Phar Lap's, and seen to. */
    bool interrupt21(x86::Cpu &cpu);

    /** Called with AH and AL for a Phar Lap call that isn't supported: the program gets CF. */
    std::function<void(uint8_t ah, uint8_t al)> onUnsupported;

private:
    bool system(x86::Cpu &cpu, uint8_t al);
    bool dpmi(x86::Cpu &cpu, uint16_t ax);
    bool realInterrupt(x86::Cpu &cpu, uint8_t vector, uint32_t parameters, bool interruptBlock);
    bool realProcedure(x86::Cpu &cpu, uint32_t address, uint32_t parameters);
    void configuration(x86::Cpu &cpu, uint32_t at) const;
    void statistics(x86::Cpu &cpu, uint32_t at);
    bool allocateSegment(x86::Cpu &cpu);
    bool freeSegment(x86::Cpu &cpu);
    uint32_t base(uint16_t selector) const;

    Dpmi &_dpmi;
    Program _program;
    uint16_t _firstMegabyte = 0;
    uint32_t _buffer = 0; // the DOS buffer, linear
    uint16_t _bufferSelector = 0;
    uint32_t _registers = 0; // a DPMI real-mode register structure after the buffer, for 0300h
    // 48h's segments, by their selector: the DPMI block's handle.
    std::map<uint16_t, uint32_t> _segments;
    // 25C0h's DOS blocks, by their segment: 0100h's selector.
    std::map<uint16_t, uint16_t> _dosBlocks;
};

} // namespace reluva::dos
