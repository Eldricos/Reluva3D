// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phar Lap's system calls, by Ralf Brown's Interrupt List's registers
// and blocks, each as the DPMI host's own functions (docs/common/dos/pharlap.md).

#include "emulation/dos/pharlap.h"

#include "common/p3.h"

#include <algorithm>

namespace reluva::dos {

using x86::Cpu;

namespace {

// DPMI's real-mode register structure *(published)*: where 0300h reads
// and writes each register.
constexpr uint32_t kEdi = 0x00;
constexpr uint32_t kEsi = 0x04;
constexpr uint32_t kEbp = 0x08;
constexpr uint32_t kEbx = 0x10;
constexpr uint32_t kEdx = 0x14;
constexpr uint32_t kEcx = 0x18;
constexpr uint32_t kEax = 0x1c;
constexpr uint32_t kFlags = 0x20;
constexpr uint32_t kEs = 0x22;
constexpr uint32_t kDs = 0x24;
constexpr uint32_t kFs = 0x26;
constexpr uint32_t kGs = 0x28;
constexpr uint32_t kRegistersBytes = 0x32;

constexpr uint32_t kStatisticsBytes = 100;
constexpr uint32_t kConfigurationBytes = 0x200;
constexpr uint32_t kPhar = 0x50484152;  // "PHAR", AH=30h's EBX
constexpr uint32_t kExtender = 0x4458;  // "DX", AH=30h's answer in EAX's high word
constexpr uint32_t kMajorVersion = 6;   // TNT's, as the demo's copyright years have it *(guessed)*
constexpr uint32_t kFlagsKept = 0x0fd5; // a real-mode handler's flags the program gets back
constexpr uint16_t kNoMemory = 8;
constexpr uint16_t kBadBlock = 9;

} // namespace

Error PharLap::start(Cpu &cpu) {
    const auto saved = cpu.reg;
    // 000Dh, the descriptor asked for by number, as the program numbers it.
    cpu.reg[Cpu::EBX] = kFirstMegabyte | 3;
    if (!dpmi(cpu, 0x000d))
        return Error::fail("there's no descriptor for Phar Lap's first megabyte");
    _firstMegabyte = kFirstMegabyte | 3;
    cpu.reg[Cpu::EBX] = _firstMegabyte;
    cpu.reg[Cpu::ECX] = 0x000f; // a limit of 1 MB less one, in CX:DX
    cpu.reg[Cpu::EDX] = 0xffff;
    dpmi(cpu, 0x0008);
    // The DOS buffer, then the register structure after it, each with a selector.
    cpu.reg[Cpu::EBX] = (kBufferBytes + kRegistersBytes + 15) / 16;
    if (!dpmi(cpu, 0x0100)) {
        cpu.reg = saved;
        return Error::fail("there's no DOS memory for Phar Lap's buffer");
    }
    _buffer = (cpu.reg[Cpu::EAX] & 0xffff) << 4;
    _bufferSelector = uint16_t(cpu.reg[Cpu::EDX]);
    _registers = _buffer + kBufferBytes;
    cpu.reg = saved;
    return {};
}

uint32_t PharLap::base(uint16_t selector) const {
    const Dpmi::Descriptor *d = _dpmi.descriptor(selector);
    return d ? d->base : 0;
}

bool PharLap::dpmi(Cpu &cpu, uint16_t ax) {
    cpu.reg[Cpu::EAX] = (cpu.reg[Cpu::EAX] & 0xffff0000u) | ax;
    cpu.eflags &= ~Cpu::CF;
    _dpmi.interrupt(cpu, 0x31);
    return !(cpu.eflags & Cpu::CF);
}

bool PharLap::interrupt21(Cpu &cpu) {
    const uint8_t ah = uint8_t(cpu.reg[Cpu::EAX] >> 8);
    const uint8_t al = uint8_t(cpu.reg[Cpu::EAX]);
    switch (ah) {
    case 0x25:
        if (!system(cpu, al)) {
            if (onUnsupported)
                onUnsupported(ah, al);
            cpu.reg[Cpu::EAX] = 1;
            cpu.eflags |= Cpu::CF;
        }
        return true;
    case 0x30:
        if (cpu.reg[Cpu::EBX] != kPhar)
            return false;
        cpu.reg[Cpu::EAX] = kExtender << 16 | _program.dosVersion;
        cpu.reg[Cpu::EBX] = (cpu.reg[Cpu::EBX] & 0xffffff00u) | ('0' + kMajorVersion);
        cpu.reg[Cpu::EDX] = 0;
        return true;
    case 0x48:
        return allocateSegment(cpu);
    case 0x49:
        return freeSegment(cpu);
    default:
        return false;
    }
}

// AH=25h's calls; false for one that isn't supported.
bool PharLap::system(Cpu &cpu, uint8_t al) {
    const auto saved = cpu.reg;
    const uint8_t cl = uint8_t(cpu.reg[Cpu::ECX]);
    const uint32_t ds = cpu.segmentBase(Cpu::kDs);
    const uint16_t dsSelector = cpu.sreg[Cpu::kDs];
    const uint32_t edx = cpu.reg[Cpu::EDX];
    const uint32_t ebx = cpu.reg[Cpu::EBX];
    const auto done = [&] {
        cpu.eflags &= ~Cpu::CF;
        return true;
    };
    const auto vector = [&](uint16_t ax, uint8_t number) {
        cpu.reg[Cpu::EBX] = (cpu.reg[Cpu::EBX] & 0xffffff00u) | number;
        return dpmi(cpu, ax);
    };
    const auto setProtected = [&] {
        cpu.reg[Cpu::ECX] = dsSelector;
        cpu.reg[Cpu::EDX] = edx;
        return vector(0x0205, cl);
    };
    const auto setReal = [&] {
        cpu.reg[Cpu::ECX] = ebx >> 16;
        cpu.reg[Cpu::EDX] = ebx & 0xffff;
        return vector(0x0201, cl);
    };
    switch (al) {
    case 0x01: // the extender's own state reset: there's none to
        return done();
    case 0x02:   // a vector's protected-mode handler, in ES:EBX
    case 0x32: { // an exception's handler, 0 to 0Fh
        if (al == 0x32 && cl > 0x0f) {
            cpu.eflags |= Cpu::CF;
            return true;
        }
        vector(al == 0x02 ? 0x0204 : 0x0202, cl);
        const auto selector = uint16_t(cpu.reg[Cpu::ECX]);
        const uint32_t offset = cpu.reg[Cpu::EDX];
        cpu.reg = saved;
        cpu.setSegment(Cpu::kEs, selector, base(selector));
        cpu.reg[Cpu::EBX] = offset;
        return done();
    }
    case 0x03: // its real-mode handler, in EBX as CS:IP
        vector(0x0200, cl);
        cpu.reg[Cpu::EBX] = (cpu.reg[Cpu::ECX] & 0xffff) << 16 | (cpu.reg[Cpu::EDX] & 0xffff);
        cpu.reg[Cpu::EAX] = saved[Cpu::EAX];
        cpu.reg[Cpu::ECX] = saved[Cpu::ECX];
        cpu.reg[Cpu::EDX] = saved[Cpu::EDX];
        return done();
    case 0x04: // a protected-mode handler, DS:EDX
    case 0x06: // and, as Phar Lap has it, real mode's interrupt taken to it: the host's way for any vector
        setProtected();
        cpu.reg = saved;
        return done();
    case 0x05: // a real-mode handler, EBX
        setReal();
        cpu.reg = saved;
        return done();
    case 0x07: // both
        setProtected();
        setReal();
        cpu.reg = saved;
        return done();
    case 0x33: { // an exception's handler set, DS:EDX
        if (cl > 0x0f) {
            cpu.eflags |= Cpu::CF;
            return true;
        }
        cpu.reg[Cpu::ECX] = dsSelector;
        cpu.reg[Cpu::EDX] = edx;
        vector(0x0203, cl);
        cpu.reg = saved;
        return done();
    }
    case 0x0c: // the hardware interrupts' vectors: AL IRQ 0's, AH IRQ 8's, BL print screen's
        dpmi(cpu, 0x0400);
        {
            const uint32_t dx = cpu.reg[Cpu::EDX];
            cpu.reg = saved;
            cpu.reg[Cpu::EAX] = (saved[Cpu::EAX] & 0xffff0000u) | (dx & 0xff) << 8 | (dx >> 8 & 0xff);
            cpu.reg[Cpu::EBX] = (saved[Cpu::EBX] & 0xffffff00u) | 0x05;
        }
        return done();
    case 0x0e: // a real-mode procedure, EBX, with the general registers
        return realProcedure(cpu, ebx, 0);
    case 0x10: // and with DS:EDX's block for the rest
        return realProcedure(cpu, ebx, ds + edx);
    case 0x11: // a real-mode interrupt, DS:EDX's block
        return realInterrupt(cpu, uint8_t(cpu.read16(ds + edx)), ds + edx, true);
    case 0x17: // the DOS buffer: ES:EBX, ECX its real-mode address, EDX its size
        cpu.setSegment(Cpu::kEs, _bufferSelector, _buffer);
        cpu.reg[Cpu::EBX] = 0;
        cpu.reg[Cpu::ECX] = (_buffer >> 4) << 16;
        cpu.reg[Cpu::EDX] = kBufferBytes;
        return done();
    case 0x20: // memory's statistics, at DS:EDX
        statistics(cpu, ds + edx);
        cpu.reg = saved;
        return done();
    case 0x26: // the configuration, at DS:EBX
        configuration(cpu, ds + ebx);
        cpu.reg = saved;
        return done();
    case 0x2b: { // virtual memory: pages locked and unlocked, which they always are
        const uint8_t bh = uint8_t(ebx >> 8);
        return (bh == 0x05 || bh == 0x06) && done();
    }
    case 0xc0: // DOS memory, BX paragraphs: AX its segment
        if (!dpmi(cpu, 0x0100)) {
            const uint32_t largest = cpu.reg[Cpu::EBX];
            cpu.reg = saved;
            cpu.reg[Cpu::EAX] = kNoMemory;
            cpu.reg[Cpu::EBX] = (saved[Cpu::EBX] & 0xffff0000u) | (largest & 0xffff);
            cpu.eflags |= Cpu::CF;
            return true;
        }
        {
            const auto segment = uint16_t(cpu.reg[Cpu::EAX]);
            _dosBlocks[segment] = uint16_t(cpu.reg[Cpu::EDX]);
            cpu.reg = saved;
            cpu.reg[Cpu::EAX] = segment;
        }
        return done();
    case 0xc1:   // freed, CX its segment
    case 0xc2: { // resized to BX paragraphs
        const auto block = _dosBlocks.find(uint16_t(saved[Cpu::ECX]));
        const uint16_t selector = block == _dosBlocks.end() ? 0 : block->second;
        cpu.reg[Cpu::EDX] = selector;
        if (!selector || !dpmi(cpu, al == 0xc1 ? 0x0101 : 0x0102)) {
            const uint32_t bx = cpu.reg[Cpu::EBX];
            cpu.reg = saved;
            cpu.reg[Cpu::EAX] = selector ? kNoMemory : kBadBlock;
            if (al == 0xc2)
                cpu.reg[Cpu::EBX] = (saved[Cpu::EBX] & 0xffff0000u) | (bx & 0xffff);
            cpu.eflags |= Cpu::CF;
            return true;
        }
        if (al == 0xc1)
            _dosBlocks.erase(block);
        cpu.reg = saved;
        return done();
    }
    default:
        return false;
    }
}

// 2511h's block: the interrupt, DS, ES, FS, GS, EAX and EDX; or 2510h's
// (interruptBlock false): DS, ES, FS, GS, EAX, EBX, ECX and EDX. The rest
// from the program's registers, and the handler's back to them and the
// block, but EDX and the segment registers.
bool PharLap::realInterrupt(Cpu &cpu, uint8_t vector, uint32_t parameters, bool interruptBlock) {
    const auto saved = cpu.reg;
    const uint32_t r = _registers;
    for (uint32_t i = 0; i < kRegistersBytes; i += 2)
        cpu.write16(r + i, 0);
    cpu.write32(r + kEdi, saved[Cpu::EDI]);
    cpu.write32(r + kEsi, saved[Cpu::ESI]);
    cpu.write32(r + kEbp, saved[Cpu::EBP]);
    cpu.write32(r + kEbx, saved[Cpu::EBX]);
    cpu.write32(r + kEcx, saved[Cpu::ECX]);
    cpu.write32(r + kEdx, saved[Cpu::EDX]);
    cpu.write32(r + kEax, saved[Cpu::EAX]);
    cpu.write16(r + kFlags, uint16_t(cpu.eflags));
    const uint32_t segments = interruptBlock ? 2 : 0;
    if (parameters) {
        cpu.write16(r + kDs, cpu.read16(parameters + segments));
        cpu.write16(r + kEs, cpu.read16(parameters + segments + 2));
        cpu.write16(r + kFs, cpu.read16(parameters + segments + 4));
        cpu.write16(r + kGs, cpu.read16(parameters + segments + 6));
        if (interruptBlock) {
            cpu.write32(r + kEax, cpu.read32(parameters + 0x0a));
            cpu.write32(r + kEdx, cpu.read32(parameters + 0x0e));
        } else {
            cpu.write32(r + kEax, cpu.read32(parameters + 0x08));
            cpu.write32(r + kEbx, cpu.read32(parameters + 0x0c));
            cpu.write32(r + kEcx, cpu.read32(parameters + 0x10));
            cpu.write32(r + kEdx, cpu.read32(parameters + 0x14));
        }
    }
    const uint16_t es = cpu.sreg[Cpu::kEs];
    const uint32_t esBase = cpu.segmentBase(Cpu::kEs);
    cpu.reg[Cpu::EBX] = vector;
    cpu.reg[Cpu::ECX] = 0;
    cpu.reg[Cpu::EDI] = kBufferBytes;
    cpu.setSegment(Cpu::kEs, _bufferSelector, _buffer);
    const bool ran = dpmi(cpu, 0x0300);
    cpu.setSegment(Cpu::kEs, es, esBase);
    cpu.reg = saved;
    if (!ran)
        return false;
    cpu.reg[Cpu::EAX] = cpu.read32(r + kEax);
    cpu.reg[Cpu::EBX] = cpu.read32(r + kEbx);
    cpu.reg[Cpu::ECX] = cpu.read32(r + kEcx);
    cpu.reg[Cpu::ESI] = cpu.read32(r + kEsi);
    cpu.reg[Cpu::EDI] = cpu.read32(r + kEdi);
    cpu.reg[Cpu::EBP] = cpu.read32(r + kEbp);
    if (!parameters)
        cpu.reg[Cpu::EDX] = cpu.read32(r + kEdx);
    cpu.eflags = (cpu.eflags & ~kFlagsKept) | (cpu.read16(r + kFlags) & kFlagsKept);
    if (parameters) {
        cpu.write16(parameters + segments, cpu.read16(r + kDs));
        cpu.write16(parameters + segments + 2, cpu.read16(r + kEs));
        cpu.write16(parameters + segments + 4, cpu.read16(r + kFs));
        cpu.write16(parameters + segments + 6, cpu.read16(r + kGs));
        const uint32_t eax = interruptBlock ? 0x0a : 0x08;
        cpu.write32(parameters + eax, cpu.read32(r + kEax));
        cpu.write32(parameters + (interruptBlock ? 0x0e : 0x14), cpu.read32(r + kEdx));
        if (!interruptBlock) {
            cpu.write32(parameters + 0x0c, cpu.read32(r + kEbx));
            cpu.write32(parameters + 0x10, cpu.read32(r + kEcx));
        }
    }
    return true;
}

// A real-mode procedure: only an interrupt's own handler, the vector's
// in the real-mode table, as no other real-mode code runs here. A program
// calls one as it chains to a vector it took over, its flags pushed as
// an interrupt's: that's the interrupt again, its words on the stack
// not needed. 0:0 is no handler, though vectors nothing has set hold it.
bool PharLap::realProcedure(Cpu &cpu, uint32_t address, uint32_t parameters) {
    if (!address)
        return false;
    for (uint32_t v = 0; v < 256; ++v)
        if (cpu.read32(v * 4) == address) {
            if (!realInterrupt(cpu, uint8_t(v), parameters, false))
                return false;
            cpu.eflags &= ~Cpu::CF;
            return true;
        }
    return false;
}

// 2520h's statistics: free pages from DPMI's 0500h, DOS's from 0100h's
// largest block; no virtual memory *(inferred)*.
void PharLap::statistics(Cpu &cpu, uint32_t at) {
    for (uint32_t i = 0; i < kStatisticsBytes; i += 4)
        cpu.write32(at + i, 0);
    const uint16_t es = cpu.sreg[Cpu::kEs];
    const uint32_t esBase = cpu.segmentBase(Cpu::kEs);
    cpu.setSegment(Cpu::kEs, _bufferSelector, _buffer);
    cpu.reg[Cpu::EDI] = 0;
    dpmi(cpu, 0x0500);
    cpu.setSegment(Cpu::kEs, es, esBase);
    const uint32_t totalPages = cpu.read32(_buffer + 0x18);
    const uint32_t freePages = cpu.read32(_buffer + 0x14);
    cpu.reg[Cpu::EBX] = 0xffff;
    dpmi(cpu, 0x0100); // fails, giving DOS's largest block in BX
    const uint32_t conventionalPages = (cpu.reg[Cpu::EBX] & 0xffff) * 16 / P3Image::kPage;
    cpu.write32(at + 0x04, conventionalPages);
    cpu.write32(at + 0x0c, totalPages);
    cpu.write32(at + 0x10, totalPages);
    cpu.write32(at + 0x14, totalPages - std::min(totalPages, freePages));
    cpu.write32(at + 0x20, freePages);
}

// 2526h's configuration: TNT's version, the machine as the DPMI host
// has it, and the program's selectors; the switches all as they are by
// default, 0 *(inferred)*.
void PharLap::configuration(Cpu &cpu, uint32_t at) const {
    for (uint32_t i = 0; i < kConfigurationBytes; i += 4)
        cpu.write32(at + i, 0);
    cpu.write32(at + 0x0c, kMajorVersion);
    cpu.write32(at + 0x1c, 4); // an 80486, as DPMI's 0400h has it
    cpu.write32(at + 0x20, 7); // its coprocessor
    cpu.write32(at + 0x48, kBufferBytes);
    cpu.write32(at + 0xb4, 3); // the program's privilege
    cpu.write16(at + 0x100, _program.code);
    cpu.write16(at + 0x102, _program.data);
    cpu.write16(at + 0x104, _program.psp);
    cpu.write16(at + 0x106, _program.environment);
    cpu.write16(at + 0x108, _firstMegabyte);
}

// 48h: EBX pages of 4 KB, AX the new segment's selector *(from the code)*:
// a DPMI block, and a data descriptor over it.
bool PharLap::allocateSegment(Cpu &cpu) {
    const auto saved = cpu.reg;
    const uint32_t size = std::max<uint32_t>(saved[Cpu::EBX], 1) * P3Image::kPage;
    const auto fail = [&] {
        cpu.reg = saved;
        cpu.reg[Cpu::EAX] = (saved[Cpu::EAX] & 0xffff0000u) | kNoMemory;
        cpu.reg[Cpu::EBX] = 0;
        cpu.eflags |= Cpu::CF;
        return true;
    };
    cpu.reg[Cpu::EBX] = size >> 16;
    cpu.reg[Cpu::ECX] = size & 0xffff;
    if (!dpmi(cpu, 0x0501))
        return fail();
    const uint32_t address = (cpu.reg[Cpu::EBX] & 0xffff) << 16 | (cpu.reg[Cpu::ECX] & 0xffff);
    const uint32_t handle = (cpu.reg[Cpu::ESI] & 0xffff) << 16 | (cpu.reg[Cpu::EDI] & 0xffff);
    const uint16_t selector = _dpmi.allocate(address, size - 1);
    if (!selector) {
        cpu.reg[Cpu::ESI] = handle >> 16;
        cpu.reg[Cpu::EDI] = handle & 0xffff;
        dpmi(cpu, 0x0502);
        return fail();
    }
    _segments[selector] = handle;
    cpu.reg = saved;
    cpu.reg[Cpu::EAX] = (saved[Cpu::EAX] & 0xffff0000u) | selector;
    cpu.eflags &= ~Cpu::CF;
    return true;
}

// 49h: ES's segment freed, and ES left null.
bool PharLap::freeSegment(Cpu &cpu) {
    const uint16_t selector = cpu.sreg[Cpu::kEs];
    const auto it = _segments.find(selector);
    if (it == _segments.end())
        return false; // DOS's, for a block of its own
    const auto saved = cpu.reg;
    cpu.reg[Cpu::ESI] = it->second >> 16;
    cpu.reg[Cpu::EDI] = it->second & 0xffff;
    dpmi(cpu, 0x0502);
    cpu.setSegment(Cpu::kEs, 0, 0);
    cpu.reg[Cpu::EBX] = selector;
    dpmi(cpu, 0x0001);
    _segments.erase(it);
    cpu.reg = saved;
    cpu.eflags &= ~Cpu::CF;
    return true;
}

} // namespace reluva::dos
