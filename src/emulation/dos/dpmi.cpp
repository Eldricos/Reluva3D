// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/dpmi.h"

#include <algorithm>
#include <cstring>
#include <tuple>

namespace reluva::dos {

namespace {

using Cpu = x86::Cpu;

constexpr uint32_t kFlat = 0xffffffffu;
constexpr uint32_t kPage = 0x1000;
constexpr size_t kInterruptedKept = 256; // handlers that never return (a longjmp out) can't fill memory
// Left below a frame on the host's stack for what its handler pushes there
// before it moves to a stack of its own *(guessed)*.
constexpr uint32_t kHandlerRoom = 0x1000;
constexpr uint32_t kReturnedFlags = 0x00240fd5u; // what IRETD takes back at the same privilege
constexpr uint32_t kResultFlags = Cpu::CF | Cpu::ZF | 0x0080u | 0x0800u | 0x0004u | 0x0010u; // CF ZF SF OF PF AF

// DPMI's error codes (1.0's, which 0.9 hosts give in AX too).
constexpr uint16_t kUnsupported = 0x8001;
constexpr uint16_t kNoDescriptor = 0x8011;
constexpr uint16_t kNoLinearMemory = 0x8013;
constexpr uint16_t kBadValue = 0x8021;
constexpr uint16_t kBadSelector = 0x8022;
constexpr uint16_t kDpmiBadHandle = 0x8023;
constexpr uint16_t kNoCallback = 0x8015;
constexpr uint16_t kBadCallback = 0x8024;
constexpr uint16_t kDosNoMemory = 0x0008;
constexpr uint16_t kDosBadBlock = 0x0009;

// Real mode's side of the host, in the BIOS's segment (offsets from the
// host's code): the far return a callback's procedure is to leave in its
// structure, the callbacks' addresses, and a stack *(guessed)*.
constexpr uint16_t kRealReturn = 0x0ff0;
constexpr uint16_t kCallbackAddresses = 0x1000;
constexpr uint16_t kCallbackSpacing = 0x10;
constexpr uint16_t kRealStackBottom = 0x2000;
constexpr uint16_t kRealStackTop = 0x3000;
constexpr uint16_t kRealStackRoom = 0x100; // below a call under way, for what it pushed
constexpr size_t kThroughDepth = 16;       // callbacks inside callbacks, past which none is called
constexpr uint32_t kStructureSize = 0x32;
// The 0300h structure's fields past its registers *(published)*.
constexpr uint32_t kFlagsAt = 0x20;
constexpr uint32_t kEsAt = 0x22;
constexpr uint32_t kIpAt = 0x2a;
constexpr uint32_t kCsAt = 0x2c;
constexpr uint32_t kSpAt = 0x2e;
constexpr uint32_t kSsAt = 0x30;
// The structure's registers: EDI, ESI, EBP, a reserved doubleword, EBX,
// EDX, ECX, EAX *(published)*.
constexpr int kOrder[] = {Cpu::EDI, Cpu::ESI, Cpu::EBP, -1, Cpu::EBX, Cpu::EDX, Cpu::ECX, Cpu::EAX};

uint32_t read32(Cpu &cpu, uint32_t at) {
    uint32_t v = 0;
    if (uint64_t(at) + 4 <= cpu.memory().size())
        std::memcpy(&v, cpu.memory().data() + at, 4);
    return v;
}

uint16_t read16(Cpu &cpu, uint32_t at) {
    uint16_t v = 0;
    if (uint64_t(at) + 2 <= cpu.memory().size())
        std::memcpy(&v, cpu.memory().data() + at, 2);
    return v;
}

void write32(Cpu &cpu, uint32_t at, uint32_t v) {
    if (uint64_t(at) + 4 <= cpu.memory().size())
        std::memcpy(cpu.memory().data() + at, &v, 4);
}

void write16(Cpu &cpu, uint32_t at, uint16_t v) {
    if (uint64_t(at) + 2 <= cpu.memory().size())
        std::memcpy(cpu.memory().data() + at, &v, 2);
}

uint16_t low(Cpu &cpu, int r) {
    return uint16_t(cpu.reg[r]);
}

void setLow(Cpu &cpu, int r, uint16_t v) {
    cpu.reg[r] = (cpu.reg[r] & 0xffff0000u) | v;
}

uint32_t pair(Cpu &cpu, int high, int lowReg) {
    return uint32_t(low(cpu, high)) << 16 | low(cpu, lowReg);
}

void setPair(Cpu &cpu, int high, int lowReg, uint32_t v) {
    setLow(cpu, high, uint16_t(v >> 16));
    setLow(cpu, lowReg, uint16_t(v));
}

void fail(Cpu &cpu, uint16_t code) {
    setLow(cpu, Cpu::EAX, code);
    cpu.eflags |= Cpu::CF;
}

uint16_t selectorOf(size_t index) {
    return uint16_t(index << 3 | 7); // the LDT's, at privilege 3
}

// Whether 0009h's access bytes make a segment a program may have: a
// code or data segment at privilege 3, code readable *(published)*.
bool validAccess(uint8_t access, uint8_t extended) {
    if (!(access & 0x10) || ((access >> 5) & 3) != 3 || (extended & 0x2))
        return false;
    return !(access & 0x08) || ((access & 0x02) && !(access & 0x04));
}

} // namespace

Dpmi::Dpmi(Interrupt21 &dos, Bios &bios, const Settings &settings) : _dos(dos), _bios(bios), _settings(settings) {
    _ldt.resize(8192);
    _ldt[kCode >> 3] = {true, 0, kFlat, 0xfa, 0xc};
    _ldt[kData >> 3] = {true, 0, kFlat, 0xf2, 0xc};
    _ldt[kHostStack >> 3] = {true, 0, kFlat, 0xf2, 0xc};
    for (size_t v = 0; v < _vectors.size(); ++v)
        _vectors[v] = {kCode, stub(uint8_t(v))};
    _dos.setVector = [this](Cpu &cpu, uint8_t vector, uint16_t selector, uint32_t offset) {
        setVector(cpu, vector, {selector, offset});
    };
    _dos.selectorBase = [this](uint16_t selector, uint32_t &segmentBase) {
        const Descriptor *d = descriptor(selector);
        if (d)
            segmentBase = d->base;
        return d != nullptr;
    };
    _dos.getVector = [this](uint8_t vector, uint16_t &selector, uint32_t &segmentBase, uint32_t &offset) {
        selector = _vectors[vector].selector;
        segmentBase = base(selector);
        offset = _vectors[vector].offset;
    };
}

const Dpmi::Descriptor *Dpmi::descriptor(uint16_t selector) const {
    const size_t index = selector >> 3;
    if (!(selector & 4) || index >= _ldt.size() || !_ldt[index].used)
        return nullptr;
    return &_ldt[index];
}

uint32_t Dpmi::base(uint16_t selector) const {
    const Descriptor *d = descriptor(selector);
    return d ? d->base : 0;
}

uint16_t Dpmi::freeSelector(uint32_t count) const {
    if (count == 0)
        return 0;
    // From 16: the first 16 are 000Dh's to ask for by number *(published)*.
    for (size_t first = 16; first + count <= _ldt.size(); ++first) {
        size_t n = 0;
        while (n < count && !_ldt[first + n].used)
            ++n;
        if (n == count)
            return selectorOf(first);
        first += n;
    }
    return 0;
}

uint16_t Dpmi::allocate(uint32_t base, uint32_t limit, uint8_t access, bool bits16) {
    const uint16_t selector = freeSelector(1);
    const uint8_t pages = limit > 0xfffff ? 0x8 : 0;
    if (selector)
        _ldt[selector >> 3] = {true, base, pages ? limit | 0xfff : limit, access, uint8_t(pages | (bits16 ? 0 : 0x4))};
    return selector;
}

Cpu::Dos Dpmi::hooks(Cpu::Dos dos) {
    dos.interrupt = [this](Cpu &cpu, uint8_t vector) { return interrupt(cpu, vector); };
    dos.describe = [this](Cpu &, uint16_t selector, uint32_t &rights, uint32_t &limit) {
        const Descriptor *d = descriptor(selector);
        if (!d)
            return false;
        const uint32_t raw = (d->extended & 0x8) ? d->limit >> 12 : d->limit;
        rights = uint32_t(d->access) << 8 | uint32_t(d->extended & 0xf) << 20 | (raw & 0xf0000);
        limit = d->limit;
        return true;
    };
    dos.segmentBase = [this](Cpu &, uint16_t selector, uint32_t &base) {
        if ((selector & 0xfffc) == 0) { // the null selector loads, as it does into a data segment register
            base = 0;
            return true;
        }
        const Descriptor *d = descriptor(selector);
        if (!d || !(d->access & 0x80))
            return false;
        base = d->base;
        return true;
    };
    return dos;
}

void Dpmi::start(Cpu &cpu) {
    // Each vector's handler: INT to the host, then IRETD; IRQ 0's calls
    // the user's tick (1Ch) between, as the BIOS's does.
    for (uint32_t i = 0; i < kStubs; ++i) {
        const uint32_t at = _settings.hostCode + i * kStubSize;
        std::vector<uint8_t> code = {0xcd, _settings.hostCall};
        if (i == Bios::kMasterBase)
            code.insert(code.end(), {0xcd, 0x1c});
        if (i < 256)
            code.push_back(0xcf);
        if (uint64_t(at) + code.size() <= cpu.memory().size())
            std::copy(code.begin(), code.end(), cpu.memory().begin() + at);
    }
    cpu.noteWrite(_settings.hostCode, kStubs * kStubSize);
    // Real mode's vectors, at F000h's stubs: there for a program to read (0200h) *(guessed)*.
    for (uint32_t v = 0; v < 256; ++v) {
        write16(cpu, v * 4, uint16_t((_settings.hostCode & 0xffff) + v * kStubSize));
        write16(cpu, v * 4 + 2, uint16_t(_settings.hostCode >> 4));
    }
    for (size_t v = 0; v < _vectors.size(); ++v)
        cpu.setGate(uint8_t(v), {_vectors[v].selector, _vectors[v].offset, true, false});
    cpu.setSegment(Cpu::kCs, kCode, 0);
    for (const int s : {Cpu::kDs, Cpu::kEs, Cpu::kSs, Cpu::kFs, Cpu::kGs})
        cpu.setSegment(s, kData, 0);
    _bios.start(cpu);
    _physicalEnd = uint32_t(std::min<uint64_t>(cpu.memory().size(), kFlat));
    _memoryEnd = _settings.extendedEnd ? std::min(_settings.extendedEnd, _physicalEnd) : _physicalEnd;
}

bool Dpmi::hooked(uint8_t vector) const {
    return _vectors[vector].selector != kCode || _vectors[vector].offset != stub(vector);
}

bool Dpmi::interrupt(Cpu &cpu, uint8_t vector) {
    const uint32_t at = cpu.eip - 2;
    if (vector == _settings.hostCall && cpu.sreg[Cpu::kCs] == kCode && at >= _settings.hostCode &&
        at < _settings.hostCode + kStubs * kStubSize && (at - _settings.hostCode) % kStubSize == 0)
        return hostEntry(cpu);
    // A handler of the program's runs as code: its gate, on this stack,
    // or for the hardware's, the host's. So does the timer's while the
    // program has the user's tick, which the BIOS's handler calls.
    if (hooked(vector) || (vector == Bios::kMasterBase && hooked(0x1c))) {
        if (!cpu.takingExternal())
            return false;
        deliver(cpu, vector);
        return true;
    }
    if (reflect(cpu, vector, false))
        return true;
    return serve(cpu, vector);
}

bool Dpmi::serve(Cpu &cpu, uint8_t vector) {
    if (resident && resident(cpu, vector, false))
        return true;
    switch (vector) {
    case 0x21:
        return _dos.interrupt(cpu, vector);
    case 0x2f:
        if (low(cpu, Cpu::EAX) == 0x1686) { // in protected mode, under DPMI
            setLow(cpu, Cpu::EAX, 0);
            return true;
        }
        return _dos.interrupt(cpu, vector);
    case 0x31:
        function(cpu);
        return true;
    default:
        (void)_bios.interrupt(cpu, vector);
        return true; // the others have nothing to do: as an IRET
    }
}

// The host's code calling it back: a vector's default handler, chained
// to or reached through its gate, or a handler's return.
bool Dpmi::hostEntry(Cpu &cpu) {
    const uint32_t index = (cpu.eip - 2 - _settings.hostCode) / kStubSize;
    if (index < 256) {
        const auto vector = uint8_t(index);
        if (reflect(cpu, vector, true))
            return true;
        (void)serve(cpu, vector);
        // A service's results go back in the flags the handler will
        // IRETD, as DOS's and the BIOS's handlers leave theirs.
        if (!Bios::isIrq(vector)) {
            const uint32_t at = cpu.segmentBase(Cpu::kSs) + cpu.reg[Cpu::ESP] + 8;
            write32(cpu, at, (read32(cpu, at) & ~kResultFlags) | (cpu.eflags & kResultFlags));
        }
        return true;
    }
    if (index == kExceptionReturn) { // after the handler's RETF: the error code on top
        const uint32_t at = cpu.segmentBase(Cpu::kSs) + cpu.reg[Cpu::ESP];
        cpu.eip = read32(cpu, at + 4);
        load(cpu, Cpu::kCs, uint16_t(read32(cpu, at + 8)));
        cpu.eflags = (read32(cpu, at + 12) & kReturnedFlags) | 0x2;
        const uint32_t esp = read32(cpu, at + 16);
        load(cpu, Cpu::kSs, uint16_t(read32(cpu, at + 20)));
        cpu.reg[Cpu::ESP] = esp;
        return true;
    }
    if (index == kCallReturn) { // after call()'s procedure's RETF
        if (!_called)
            return true;
        const Called was = *_called;
        _called.reset();
        restore(cpu, was);
        return true;
    }
    if (index == kCallbackReturn)
        return callbackReturned(cpu);
    if (index == kInterruptReturn) { // after the handler's IRETD
        if (_interrupted.empty())
            return true;
        const Interrupted was = _interrupted.back();
        _interrupted.pop_back();
        load(cpu, Cpu::kCs, was.cs);
        cpu.eip = was.eip;
        load(cpu, Cpu::kSs, was.ss);
        cpu.reg[Cpu::ESP] = was.esp;
        return true;
    }
    // An exception given back to the host's default: the program ends.
    const uint32_t frame = cpu.segmentBase(Cpu::kSs) + cpu.reg[Cpu::ESP] + 8;
    const Frame f{uint8_t(read32(cpu, frame) >> 24), read32(cpu, frame + 4),  uint16_t(read32(cpu, frame + 8)),
                  read32(cpu, frame + 12),           read32(cpu, frame + 16), uint16_t(read32(cpu, frame + 20))};
    if (onTerminate && onTerminate(cpu, f))
        return true;
    _terminatedBy = f.number;
    cpu.yield();
    return true;
}

void Dpmi::push(Cpu &cpu, uint32_t v) {
    cpu.reg[Cpu::ESP] -= 4;
    write32(cpu, cpu.segmentBase(Cpu::kSs) + cpu.reg[Cpu::ESP], v);
}

void Dpmi::toHostStack(Cpu &cpu) const {
    if (cpu.sreg[Cpu::kSs] == kHostStack)
        return; // nested: on it already
    // A handler that moved to its own stack and let interrupts in: the
    // next frame goes below its, not over it.
    uint32_t top = _settings.hostStackTop;
    for (const Interrupted &i : _interrupted)
        top = std::min(top, i.frame - kHandlerRoom);
    if (_called)
        top = std::min(top, _called->frame - kHandlerRoom);
    for (const Through &t : _through)
        top = std::min(top, t.frame - kHandlerRoom);
    cpu.setSegment(Cpu::kSs, kHostStack, 0);
    cpu.reg[Cpu::ESP] = std::max(top, _settings.hostStackTop - _settings.hostStackSize + kHandlerRoom);
}

void Dpmi::load(Cpu &cpu, int segment, uint16_t selector) {
    cpu.setSegment(segment, selector, base(selector));
}

void Dpmi::refresh(Cpu &cpu, uint16_t selector) {
    for (const int s : {Cpu::kEs, Cpu::kCs, Cpu::kSs, Cpu::kDs, Cpu::kFs, Cpu::kGs})
        if (cpu.sreg[size_t(s)] == selector)
            load(cpu, s, selector);
}

// A hardware interrupt to the program's handler on the host's stack, as
// DPMI hosts take them: it IRETDs to the host, which puts the program
// back on its own stack where it was.
void Dpmi::deliver(Cpu &cpu, uint8_t vector) {
    if (_interrupted.size() >= kInterruptedKept)
        _interrupted.erase(_interrupted.begin());
    _interrupted.push_back({cpu.sreg[Cpu::kSs], cpu.reg[Cpu::ESP], cpu.sreg[Cpu::kCs], cpu.eip});
    toHostStack(cpu);
    push(cpu, cpu.eflags);
    push(cpu, kCode);
    push(cpu, _settings.hostCode + kInterruptReturn * kStubSize);
    _interrupted.back().frame = cpu.reg[Cpu::ESP];
    cpu.eflags &= ~(Cpu::IF | Cpu::TF);
    load(cpu, Cpu::kCs, _vectors[vector].selector);
    cpu.eip = _vectors[vector].offset;
}

bool Dpmi::call(Cpu &cpu, uint16_t selector, uint32_t offset) {
    if (_called || !_through.empty() || !(cpu.eflags & Cpu::IF) || cpu.halted() || cpu.sreg[Cpu::kSs] == kHostStack ||
        !descriptor(selector))
        return false;
    Called was = saved(cpu);
    toHostStack(cpu);
    push(cpu, kCode); // the far return, RETF's: the offset on top
    push(cpu, _settings.hostCode + kCallReturn * kStubSize);
    was.frame = cpu.reg[Cpu::ESP];
    _called = was;
    cpu.eflags &= ~(Cpu::IF | Cpu::TF);
    load(cpu, Cpu::kCs, selector);
    cpu.eip = offset;
    return true;
}

std::optional<uint8_t> Dpmi::exceptionNumber(const Cpu::Fault &fault) {
    switch (fault.kind) {
    case Cpu::FaultKind::kDivision:
    case Cpu::FaultKind::kDivisionOverflow:
        return 0;
    case Cpu::FaultKind::kBreakpoint:
        return 3;
    case Cpu::FaultKind::kBound:
        return 5;
    case Cpu::FaultKind::kInstruction:
        return 6;
    case Cpu::FaultKind::kSimd:
        return 19;
    case Cpu::FaultKind::kPrivileged:
        return 13;
    case Cpu::FaultKind::kMemory: // past the memory the host has: a page that isn't there *(inferred)*
        return 14;
    case Cpu::FaultKind::kInterrupt: // the DOS machine's INT n enter their handlers
    case Cpu::FaultKind::kNone:
        break;
    }
    return std::nullopt;
}

bool Dpmi::exception(Cpu &cpu, const Cpu::Fault &fault) {
    const std::optional<uint8_t> known = exceptionNumber(fault);
    if (!known)
        return false;
    const uint8_t number = *known;
    // A page fault's error code: from privilege 3, and 2 for a write.
    const uint32_t error = number == 14 ? 0x4 | (fault.write ? 0x2 : 0) : 0;
    const Vector handler = _exceptions[number];
    if (handler.selector == 0)
        return false;
    const uint16_t ss = cpu.sreg[Cpu::kSs];
    const uint32_t esp = cpu.reg[Cpu::ESP];
    toHostStack(cpu);
    // DPMI 0.9's frame for a 32-bit handler, from the top: the host's
    // return, the error code, EIP, CS, EFLAGS, ESP and SS *(published)*.
    // The exception's number rides in the error code's top byte, for the
    // host's default should the handler give it back *(guessed)*.
    push(cpu, ss);
    push(cpu, esp);
    push(cpu, cpu.eflags);
    push(cpu, cpu.sreg[Cpu::kCs]);
    push(cpu, cpu.eip);
    push(cpu, error | uint32_t(number) << 24);
    push(cpu, kCode);
    push(cpu, _settings.hostCode + kExceptionReturn * kStubSize);
    cpu.eflags &= ~(Cpu::IF | Cpu::TF);
    load(cpu, Cpu::kCs, handler.selector);
    cpu.eip = handler.offset;
    return true;
}

void Dpmi::setVector(Cpu &cpu, uint8_t vector, Vector v) {
    _vectors[vector] = v;
    cpu.setGate(vector, {v.selector, v.offset, true, false});
}

void Dpmi::function(Cpu &cpu) {
    const uint16_t ax = low(cpu, Cpu::EAX);
    cpu.eflags &= ~Cpu::CF;
    bool known = true;
    switch (ax >> 8) {
    case 0x00:
        known = descriptors(cpu, ax);
        break;
    case 0x01:
    case 0x05:
    case 0x06:
    case 0x08:
        known = memory(cpu, ax);
        break;
    case 0x02:
        known = vectors(cpu, ax);
        break;
    case 0x03:
        if (ax == 0x0300)
            realInterrupt(cpu);
        else if (ax == 0x0301 || ax == 0x0302)
            known = realProcedureCall(cpu, ax == 0x0302);
        else
            known = callbacks(cpu, ax);
        break;
    case 0x04:
        if (ax != 0x0400) {
            known = false;
            break;
        }
        setLow(cpu, Cpu::EAX, 0x005a); // 0.90
        setLow(cpu, Cpu::EBX, 0x0001); // a 32-bit host, interrupts reflected to V86 mode, no virtual memory
        cpu.reg[Cpu::ECX] = (cpu.reg[Cpu::ECX] & 0xffffff00u) | _settings.processor;
        setLow(cpu, Cpu::EDX, uint16_t(Bios::kMasterBase << 8 | Bios::kSlaveBase));
        break;
    case 0x09: { // virtual interrupts: the processor's IF, as nothing runs in V86 mode
        const bool was = cpu.eflags & Cpu::IF;
        if (ax == 0x0900)
            cpu.eflags &= ~Cpu::IF;
        else if (ax == 0x0901)
            cpu.eflags |= Cpu::IF;
        else if (ax != 0x0902) {
            known = false;
            break;
        }
        cpu.reg[Cpu::EAX] = (cpu.reg[Cpu::EAX] & 0xffffff00u) | (was ? 1 : 0);
        break;
    }
    default:
        known = false;
        break;
    }
    if (!known) {
        if (onUnsupported)
            onUnsupported(ax);
        fail(cpu, kUnsupported);
    }
}

bool Dpmi::descriptors(Cpu &cpu, uint16_t ax) {
    const uint16_t bx = low(cpu, Cpu::EBX);
    const size_t index = bx >> 3;
    Descriptor *d = (bx & 4) && index < _ldt.size() && _ldt[index].used ? &_ldt[index] : nullptr;
    const uint32_t table = cpu.segmentBase(Cpu::kEs) + cpu.reg[Cpu::EDI];
    const auto needs = [&]() {
        if (!d)
            fail(cpu, kBadSelector);
        return d != nullptr;
    };
    switch (ax) {
    case 0x0000: {
        const uint16_t count = low(cpu, Cpu::ECX);
        const uint16_t first = freeSelector(count);
        if (!first) {
            fail(cpu, kNoDescriptor);
            return true;
        }
        // Data, present, base and limit 0 *(published)*.
        for (uint32_t i = 0; i < count; ++i)
            _ldt[(first >> 3) + i] = {true, 0, 0, 0xf2, 0x4};
        setLow(cpu, Cpu::EAX, first);
        return true;
    }
    case 0x0001:
        if (!d || index <= (kHostStack >> 3)) {
            fail(cpu, kBadSelector);
            return true;
        }
        *d = Descriptor{};
        std::erase_if(_realSegments, [bx](const auto &e) { return e.second == bx; });
        return true;
    case 0x0002: {
        const auto it = _realSegments.find(bx);
        if (it != _realSegments.end()) {
            setLow(cpu, Cpu::EAX, it->second);
            return true;
        }
        const uint16_t selector = allocate(uint32_t(bx) << 4, 0xffff);
        if (!selector) {
            fail(cpu, kNoDescriptor);
            return true;
        }
        _realSegments[bx] = selector;
        setLow(cpu, Cpu::EAX, selector);
        return true;
    }
    case 0x0003:
        setLow(cpu, Cpu::EAX, 8);
        return true;
    case 0x0006:
        if (needs())
            setPair(cpu, Cpu::ECX, Cpu::EDX, d->base);
        return true;
    case 0x0007:
        if (needs()) {
            d->base = pair(cpu, Cpu::ECX, Cpu::EDX);
            refresh(cpu, bx);
        }
        return true;
    case 0x0008: {
        if (!needs())
            return true;
        const uint32_t limit = pair(cpu, Cpu::ECX, Cpu::EDX);
        if (limit > 0xfffff && (limit & 0xfff) != 0xfff) { // past 1 MB it's in pages
            fail(cpu, kBadValue);
            return true;
        }
        d->limit = limit;
        d->extended = uint8_t(limit > 0xfffff ? d->extended | 0x8 : d->extended & ~0x8);
        return true;
    }
    case 0x0009: {
        if (!needs())
            return true;
        const auto access = uint8_t(cpu.reg[Cpu::ECX]);
        const auto extended = uint8_t(low(cpu, Cpu::ECX) >> 12);
        if (!validAccess(access, extended)) {
            fail(cpu, kBadValue);
            return true;
        }
        d->access = access;
        d->extended = extended;
        return true;
    }
    case 0x000a: { // a data segment over a code segment's memory
        if (!needs())
            return true;
        const Descriptor from = *d;
        const uint16_t selector = allocate(from.base, from.limit);
        if (!selector) {
            fail(cpu, kNoDescriptor);
            return true;
        }
        _ldt[selector >> 3].extended = from.extended;
        setLow(cpu, Cpu::EAX, selector);
        return true;
    }
    case 0x000b: { // the descriptor's 8 bytes, as the processor has them
        if (!needs())
            return true;
        const bool pages = d->extended & 0x8;
        const uint32_t raw = pages ? d->limit >> 12 : d->limit;
        write16(cpu, table, uint16_t(raw));
        write16(cpu, table + 2, uint16_t(d->base));
        write32(cpu, table + 4,
                (d->base >> 16 & 0xff) | uint32_t(d->access) << 8 | (raw >> 16 & 0xf) << 16 |
                    uint32_t(d->extended) << 20 | (d->base >> 24) << 24);
        return true;
    }
    case 0x000c: {
        if (!needs())
            return true;
        const uint32_t lowWord = read32(cpu, table);
        const uint32_t highWord = read32(cpu, table + 4);
        const auto access = uint8_t(highWord >> 8);
        const auto extended = uint8_t(highWord >> 20 & 0xf);
        if (!validAccess(access, extended)) {
            fail(cpu, kBadValue);
            return true;
        }
        const uint32_t raw = (lowWord & 0xffff) | (highWord & 0xf0000);
        d->base = (lowWord >> 16) | (highWord & 0xff) << 16 | (highWord & 0xff000000u);
        d->limit = (extended & 0x8) ? raw << 12 | 0xfff : raw;
        d->access = access;
        d->extended = extended;
        refresh(cpu, bx);
        return true;
    }
    case 0x000d: // one of the first 16, asked for by number
        if (!(bx & 4) || index >= 16 || _ldt[index].used) {
            fail(cpu, index < 16 ? kNoDescriptor : kBadSelector);
            return true;
        }
        _ldt[index] = {true, 0, 0, 0xf2, 0x4};
        return true;
    default:
        return false;
    }
}

// First fit, in pages, as hosts give them *(inferred)*: 0 if there's no room.
Dpmi::Client Dpmi::client() const {
    Client c;
    for (size_t v = 0; v < _vectors.size(); ++v)
        c.vectors[v] = {_vectors[v].selector, _vectors[v].offset};
    for (size_t v = 0; v < _exceptions.size(); ++v)
        c.exceptions[v] = {_exceptions[v].selector, _exceptions[v].offset};
    for (const auto &[address, size] : _linear)
        c.linear.insert(address);
    for (const auto &[segment, paragraphs] : _conventional)
        c.conventional.insert(segment);
    for (const Descriptor &d : _ldt)
        c.descriptors.push_back(d.used);
    for (size_t i = 0; i < _callbacks.size(); ++i)
        c.callbacks[i] = _callbacks[i].used;
    return c;
}

void Dpmi::endClient(Cpu &cpu, const Client &was) {
    std::erase_if(_linear, [&](const auto &block) { return !was.linear.contains(block.first); });
    std::erase_if(_conventional, [&](const auto &block) { return !was.conventional.contains(block.first); });
    for (size_t i = 0; i < _ldt.size(); ++i)
        if (i >= was.descriptors.size() || !was.descriptors[i])
            _ldt[i] = Descriptor{};
    std::erase_if(_realSegments, [&](const auto &s) { return !descriptor(s.second); });
    for (size_t v = 0; v < _vectors.size(); ++v)
        setVector(cpu, uint8_t(v), {was.vectors[v].first, was.vectors[v].second});
    for (size_t v = 0; v < _exceptions.size(); ++v)
        _exceptions[v] = {was.exceptions[v].first, was.exceptions[v].second};
    for (size_t i = 0; i < _callbacks.size(); ++i)
        if (!was.callbacks[i])
            _callbacks[i] = Callback{};
    if (_realStackSelector && !descriptor(_realStackSelector))
        _realStackSelector = 0;
}

uint32_t Dpmi::allocateDos(uint32_t paragraphs) {
    uint32_t at = _settings.conventionalStart >> 4;
    for (const auto &[segment, length] : _conventional) {
        if (at + paragraphs <= segment)
            break;
        at = std::max(at, segment + length);
    }
    if (!paragraphs || at + paragraphs > _settings.conventionalEnd >> 4)
        return 0;
    _conventional[at] = paragraphs;
    return at << 4;
}

uint32_t Dpmi::allocateLinear(uint32_t size) {
    const uint64_t rounded = (uint64_t(size) + kPage - 1) & ~uint64_t(kPage - 1);
    uint64_t at = (uint64_t(_settings.extendedStart) + kPage - 1) & ~uint64_t(kPage - 1);
    for (const auto &[address, length] : _linear) {
        if (at + rounded <= address)
            break;
        at = std::max<uint64_t>(at, address + length);
    }
    if (at + rounded > _memoryEnd)
        return 0;
    _linear[uint32_t(at)] = uint32_t(rounded);
    return uint32_t(at);
}

bool Dpmi::memory(Cpu &cpu, uint16_t ax) {
    const uint16_t bx = low(cpu, Cpu::EBX);
    const uint32_t handle = pair(cpu, Cpu::ESI, Cpu::EDI);
    const uint32_t firstSegment = _settings.conventionalStart >> 4;
    const uint32_t endSegment = _settings.conventionalEnd >> 4;
    // The room after `segment` (the first free one's), in paragraphs, to the next block.
    const auto roomAt = [&](uint32_t segment) {
        const auto next = _conventional.upper_bound(segment);
        return (next == _conventional.end() ? endSegment : next->first) - segment;
    };
    const auto largestDos = [&]() {
        uint32_t largest = 0;
        uint32_t at = firstSegment;
        for (const auto &[segment, paragraphs] : _conventional) {
            largest = std::max(largest, segment > at ? segment - at : 0);
            at = std::max(at, segment + paragraphs);
        }
        return std::min<uint32_t>(std::max(largest, endSegment > at ? endSegment - at : 0), 0xffff);
    };
    switch (ax) {
    case 0x0100: { // DOS memory, BX paragraphs: its segment and a selector for it
        uint32_t at = firstSegment;
        for (const auto &[segment, paragraphs] : _conventional) {
            if (at + bx <= segment)
                break;
            at = std::max(at, segment + paragraphs);
        }
        const uint16_t selector = bx && at + bx <= endSegment ? allocate(at << 4, uint32_t(bx) * 16 - 1) : 0;
        if (!selector) {
            setLow(cpu, Cpu::EBX, uint16_t(largestDos()));
            fail(cpu, bx && at + bx <= endSegment ? kNoDescriptor : kDosNoMemory);
            return true;
        }
        _conventional[at] = bx;
        setLow(cpu, Cpu::EAX, uint16_t(at));
        setLow(cpu, Cpu::EDX, selector);
        return true;
    }
    case 0x0101:
    case 0x0102: {
        const uint16_t selector = low(cpu, Cpu::EDX);
        const Descriptor *d = descriptor(selector);
        const auto block = d ? _conventional.find(d->base >> 4) : _conventional.end();
        if (block == _conventional.end()) {
            fail(cpu, kDosBadBlock);
            return true;
        }
        if (ax == 0x0101) {
            _conventional.erase(block);
            _ldt[selector >> 3] = Descriptor{};
            return true;
        }
        const uint32_t room = roomAt(block->first);
        if (bx == 0 || bx > room) { // in place only, as DOS resizes
            setLow(cpu, Cpu::EBX, uint16_t(std::min<uint32_t>(room, 0xffff)));
            fail(cpu, kDosNoMemory);
            return true;
        }
        block->second = bx;
        _ldt[selector >> 3].limit = uint32_t(bx) * 16 - 1;
        return true;
    }
    case 0x0500: { // the free memory's information, 48 bytes; what isn't known all ones
        const uint32_t at = cpu.segmentBase(Cpu::kEs) + cpu.reg[Cpu::EDI];
        uint64_t used = 0;
        uint64_t largest = 0;
        uint64_t from = (uint64_t(_settings.extendedStart) + kPage - 1) & ~uint64_t(kPage - 1);
        for (const auto &[address, length] : _linear) {
            used += length;
            largest = std::max<uint64_t>(largest, address > from ? address - from : 0);
            from = std::max<uint64_t>(from, uint64_t(address) + length);
        }
        largest = std::max<uint64_t>(largest, _memoryEnd > from ? _memoryEnd - from : 0);
        const uint64_t total = _memoryEnd > _settings.extendedStart ? _memoryEnd - _settings.extendedStart : 0;
        const auto pages = [](uint64_t bytes) { return uint32_t(bytes / kPage); };
        for (uint32_t i = 0; i < 48; i += 4)
            write32(cpu, at + i, 0xffffffffu);
        write32(cpu, at + 0x00, uint32_t(largest));
        write32(cpu, at + 0x04, pages(largest));
        write32(cpu, at + 0x08, pages(largest));
        write32(cpu, at + 0x0c, pages(total));
        write32(cpu, at + 0x14, pages(total - std::min(total, used)));
        write32(cpu, at + 0x18, pages(total));
        write32(cpu, at + 0x1c, pages(total - std::min(total, used)));
        return true;
    }
    case 0x0501: { // linear memory, BX:CX bytes: its address, and the handle the same
        const uint32_t size = pair(cpu, Cpu::EBX, Cpu::ECX);
        const uint32_t address = size ? allocateLinear(size) : 0;
        if (!address) {
            fail(cpu, size ? kNoLinearMemory : kBadValue);
            return true;
        }
        setPair(cpu, Cpu::EBX, Cpu::ECX, address);
        setPair(cpu, Cpu::ESI, Cpu::EDI, address);
        return true;
    }
    case 0x0502:
        if (!_linear.erase(handle))
            fail(cpu, kDpmiBadHandle);
        return true;
    case 0x0503: { // resized where it is if there's room, else moved
        const auto block = _linear.find(handle);
        const uint32_t size = pair(cpu, Cpu::EBX, Cpu::ECX);
        if (block == _linear.end() || !size) {
            fail(cpu, block == _linear.end() ? kDpmiBadHandle : kBadValue);
            return true;
        }
        const uint32_t old = block->second;
        const uint64_t rounded = (uint64_t(size) + kPage - 1) & ~uint64_t(kPage - 1);
        const auto next = std::next(block);
        const uint64_t room = (next == _linear.end() ? uint64_t(_memoryEnd) : next->first) - handle;
        uint32_t address = handle;
        if (rounded <= room) {
            block->second = uint32_t(rounded);
        } else {
            _linear.erase(block);
            address = allocateLinear(size);
            if (!address) {
                _linear[handle] = old;
                fail(cpu, kNoLinearMemory);
                return true;
            }
            std::memmove(cpu.memory().data() + address, cpu.memory().data() + handle, std::min<uint64_t>(old, rounded));
        }
        setPair(cpu, Cpu::EBX, Cpu::ECX, address);
        setPair(cpu, Cpu::ESI, Cpu::EDI, address);
        return true;
    }
    case 0x0600: // locking: nothing is ever paged out
    case 0x0601:
    case 0x0602:
    case 0x0603:
        return true;
    case 0x0604:
        setPair(cpu, Cpu::EBX, Cpu::ECX, kPage);
        return true;
    case 0x0800: { // a physical address: memory is mapped at its own, linear the same
        const uint32_t physical = pair(cpu, Cpu::EBX, Cpu::ECX);
        const uint32_t size = pair(cpu, Cpu::ESI, Cpu::EDI);
        if (uint64_t(physical) + size > _physicalEnd) {
            fail(cpu, kBadValue);
            return true;
        }
        return true;
    }
    default:
        return false;
    }
}

bool Dpmi::vectors(Cpu &cpu, uint16_t ax) {
    const auto number = uint8_t(cpu.reg[Cpu::EBX]);
    const uint16_t cx = low(cpu, Cpu::ECX);
    const uint32_t edx = cpu.reg[Cpu::EDX];
    switch (ax) {
    case 0x0200: // real mode's: CX:DX, segment and offset
        setLow(cpu, Cpu::ECX, read16(cpu, number * 4u + 2));
        setLow(cpu, Cpu::EDX, read16(cpu, number * 4u));
        return true;
    case 0x0201:
        write16(cpu, number * 4u, uint16_t(edx));
        write16(cpu, number * 4u + 2, cx);
        return true;
    case 0x0202: // an exception's handler: CX:EDX, the host's if none is set
    case 0x0203:
        if (number >= _exceptions.size()) {
            fail(cpu, kBadValue);
            return true;
        }
        if (ax == 0x0202) {
            const Vector v = _exceptions[number];
            setLow(cpu, Cpu::ECX, v.selector ? v.selector : kCode);
            cpu.reg[Cpu::EDX] = v.selector ? v.offset : _settings.hostCode + kTerminate * kStubSize;
            return true;
        }
        if (!descriptor(cx)) {
            fail(cpu, kBadSelector);
            return true;
        }
        _exceptions[number] =
            cx == kCode && edx == _settings.hostCode + kTerminate * kStubSize ? Vector{} : Vector{cx, edx};
        return true;
    case 0x0204: // protected mode's: CX:EDX
        setLow(cpu, Cpu::ECX, _vectors[number].selector);
        cpu.reg[Cpu::EDX] = _vectors[number].offset;
        return true;
    case 0x0205:
        if (!descriptor(cx)) {
            fail(cpu, kBadSelector);
            return true;
        }
        setVector(cpu, number, {cx, edx});
        return true;
    default:
        return false;
    }
}

// 0300h: a real-mode interrupt, with the registers in the 50-byte
// structure at ES:EDI. No real-mode code runs: DOS's and the BIOS's own
// services see to it, with DS and ES as real segments (their bases 16
// times the selector), and the structure gets their results.
void Dpmi::realInterrupt(Cpu &cpu) {
    const auto vector = uint8_t(cpu.reg[Cpu::EBX]);
    const uint32_t at = cpu.segmentBase(Cpu::kEs) + cpu.reg[Cpu::EDI];
    if (realToCallback(cpu, at, read16(cpu, vector * 4u + 2), read16(cpu, vector * 4u), true, low(cpu, Cpu::ECX)))
        return;
    withRealRegisters(cpu, at, [&] { return realService(cpu, vector); });
}

bool Dpmi::realService(Cpu &cpu, uint8_t vector) {
    // Interrupt 2Fh and those neither has are as an IRET: nothing resident answers.
    if (resident && resident(cpu, vector, true))
        ;
    else if (vector == 0x21)
        (void)_dos.realInterrupt(cpu, vector);
    else if (vector != 0x2f)
        (void)_bios.realInterrupt(cpu, vector);
    return true;
}

// 0301h and 0302h: the structure's CS:IP, which must be a callback or,
// for 0301h, a resident procedure.
bool Dpmi::realProcedureCall(Cpu &cpu, bool interruptFrame) {
    const uint32_t at = cpu.segmentBase(Cpu::kEs) + cpu.reg[Cpu::EDI];
    const uint16_t ip = read16(cpu, at + kIpAt);
    const uint16_t cs = read16(cpu, at + kCsAt);
    if (realToCallback(cpu, at, cs, ip, interruptFrame, low(cpu, Cpu::ECX)))
        return true;
    if (interruptFrame || !realProcedure)
        return false;
    return withRealRegisters(cpu, at, [&] { return realProcedure(cpu, cs, ip); });
}

// The real-mode registers from the structure at `at` for `body`, and
// back to it after; the program's own registers as they were, but CF
// clear. False, and the structure as it was, if `body` saw to nothing.
bool Dpmi::withRealRegisters(Cpu &cpu, uint32_t at, const std::function<bool()> &body) {
    const auto registers = cpu.reg;
    const uint32_t eflags = cpu.eflags;
    struct Saved {
        int segment;
        uint16_t selector;
        uint32_t base;
    };
    std::vector<Saved> saved;
    for (const int s : {Cpu::kEs, Cpu::kDs, Cpu::kFs, Cpu::kGs})
        saved.push_back({s, cpu.sreg[size_t(s)], cpu.segmentBase(s)});
    for (uint32_t i = 0; i < 8; ++i)
        if (kOrder[i] >= 0)
            cpu.reg[size_t(kOrder[i])] = read32(cpu, at + i * 4);
    cpu.eflags = (eflags & 0xffff0000u) | (read16(cpu, at + 0x20) & 0x0fd5u) | 0x2;
    const int segments[] = {Cpu::kEs, Cpu::kDs, Cpu::kFs, Cpu::kGs};
    for (uint32_t i = 0; i < 4; ++i) {
        const uint16_t segment = read16(cpu, at + 0x22 + i * 2);
        cpu.setSegment(segments[i], segment, uint32_t(segment) << 4);
    }
    const bool done = body();
    for (uint32_t i = 0; done && i < 8; ++i)
        if (kOrder[i] >= 0)
            write32(cpu, at + i * 4, cpu.reg[size_t(kOrder[i])]);
    if (done) {
        write16(cpu, at + 0x20, uint16_t(cpu.eflags));
        for (uint32_t i = 0; i < 4; ++i)
            write16(cpu, at + 0x22 + i * 2, cpu.sreg[size_t(segments[i])]);
    }
    cpu.reg = registers;
    cpu.eflags = eflags & ~Cpu::CF;
    for (const Saved &s : saved)
        cpu.setSegment(s.segment, s.selector, s.base);
    return done;
}

// Real-mode callbacks. Real-mode code never runs here: a real-mode call
// to a callback's address, from 0300h-0302h, a driver or an interrupt
// reflected to real mode, goes to its protected-mode procedure at once,
// with real mode's registers in its structure and DS:ESI real mode's
// stack. The procedure IRETDs with CS:IP in the structure where real
// mode goes on, which has to be the host's: the far return the call left
// on real mode's stack, another callback, or a vector's handler of the
// host's, whose interrupt DOS or the BIOS sees to *(published)*.

std::optional<int> Dpmi::callbackAt(uint16_t segment, uint16_t offset) const {
    const uint32_t linear = uint32_t(segment) * 16 + offset;
    const uint32_t first = _settings.hostCode + kCallbackAddresses;
    if (linear < first || (linear - first) % kCallbackSpacing)
        return std::nullopt;
    const uint32_t i = (linear - first) / kCallbackSpacing;
    if (i >= _callbacks.size() || !_callbacks[i].used)
        return std::nullopt;
    return int(i);
}

uint32_t Dpmi::structureOf(int callback) const {
    const Callback &c = _callbacks[size_t(callback)];
    return base(c.structure.selector) + c.structure.offset;
}

std::pair<uint16_t, uint16_t> Dpmi::hostRealStack() const {
    const auto hostOffset = uint16_t(_settings.hostCode & 0xffff);
    auto sp = uint16_t(hostOffset + kRealStackTop);
    for (const Through &t : _through)
        if (t.stackSegment == realSegment() && t.stackBottom > hostOffset + kRealStackBottom + kRealStackRoom)
            sp = std::min(sp, uint16_t(t.stackBottom - kRealStackRoom));
    return {realSegment(), sp};
}

void Dpmi::realPush(Cpu &cpu, uint16_t segment, uint16_t &sp, uint16_t v) {
    sp = uint16_t(sp - 2);
    write16(cpu, uint32_t(segment) * 16 + sp, v);
}

Dpmi::Called Dpmi::saved(const Cpu &cpu) const {
    Called was;
    for (size_t r = 0; r < was.reg.size(); ++r)
        was.reg[r] = cpu.reg[r];
    for (size_t s = 0; s < was.sreg.size(); ++s)
        was.sreg[s] = cpu.sreg[s];
    was.eip = cpu.eip;
    was.eflags = cpu.eflags;
    return was;
}

void Dpmi::restore(Cpu &cpu, const Called &was) {
    for (size_t r = 0; r < was.reg.size(); ++r)
        cpu.reg[r] = was.reg[r];
    for (const int s : {Cpu::kEs, Cpu::kCs, Cpu::kSs, Cpu::kDs, Cpu::kFs, Cpu::kGs})
        load(cpu, s, was.sreg[size_t(s)]);
    cpu.eip = was.eip;
    cpu.eflags = was.eflags;
}

bool Dpmi::callbacks(Cpu &cpu, uint16_t ax) {
    if (ax == 0x0303) { // DS:ESI the procedure, ES:EDI its structure; CX:DX the address
        const uint16_t ds = cpu.sreg[Cpu::kDs];
        const uint16_t es = cpu.sreg[Cpu::kEs];
        if (!descriptor(ds) || !descriptor(es)) {
            fail(cpu, kBadSelector);
            return true;
        }
        for (size_t i = 0; i < _callbacks.size(); ++i) {
            if (_callbacks[i].used)
                continue;
            _callbacks[i] = {true, {ds, cpu.reg[Cpu::ESI]}, {es, cpu.reg[Cpu::EDI]}};
            setLow(cpu, Cpu::ECX, realSegment());
            setLow(cpu, Cpu::EDX, uint16_t((_settings.hostCode & 0xffff) + kCallbackAddresses + i * kCallbackSpacing));
            return true;
        }
        fail(cpu, kNoCallback);
        return true;
    }
    if (ax == 0x0304) {
        const std::optional<int> i = callbackAt(low(cpu, Cpu::ECX), low(cpu, Cpu::EDX));
        if (i)
            _callbacks[size_t(*i)] = Callback{};
        else
            fail(cpu, kBadCallback);
        return true;
    }
    return false;
}

void Dpmi::through(Cpu &cpu, int callback, const Called &was, std::function<void(Cpu &cpu, uint32_t structure)> done) {
    const Callback &c = _callbacks[size_t(callback)];
    const uint32_t structure = structureOf(callback);
    Through t{was, read16(cpu, structure + kSsAt), read16(cpu, structure + kSpAt), 0, structure, std::move(done)};
    toHostStack(cpu);
    push(cpu, cpu.eflags);
    push(cpu, kCode);
    push(cpu, _settings.hostCode + kCallbackReturn * kStubSize);
    t.frame = cpu.reg[Cpu::ESP];
    // DS a selector for real mode's stack, its base moved to each call's.
    const uint32_t stackBase = uint32_t(t.stackSegment) << 4;
    if (!descriptor(_realStackSelector))
        _realStackSelector = allocate(stackBase, 0xffff);
    else
        _ldt[_realStackSelector >> 3].base = stackBase;
    load(cpu, Cpu::kDs, _realStackSelector);
    cpu.reg[Cpu::ESI] = t.stackBottom;
    load(cpu, Cpu::kEs, c.structure.selector);
    cpu.reg[Cpu::EDI] = c.structure.offset;
    cpu.eflags &= ~(Cpu::IF | Cpu::TF);
    load(cpu, Cpu::kCs, c.procedure.selector);
    cpu.eip = c.procedure.offset;
    _through.push_back(std::move(t));
}

bool Dpmi::callbackReturned(Cpu &cpu) {
    if (_through.empty())
        return true;
    Through t = std::move(_through.back());
    _through.pop_back();
    const uint32_t structure = t.structure;
    // Real mode goes on where the procedure says, as far as the host's own
    // addresses take it; each vector's handler is an INT and an IRET.
    for (int steps = 0; steps < 64; ++steps) {
        const uint16_t ip = read16(cpu, structure + kIpAt);
        const uint16_t cs = read16(cpu, structure + kCsAt);
        const uint32_t linear = uint32_t(cs) * 16 + ip;
        if (linear == _settings.hostCode + kRealReturn)
            break;
        if (const std::optional<int> next = callbackAt(cs, ip)) {
            const uint32_t to = structureOf(*next);
            for (uint32_t i = 0; to != structure && i < kStructureSize; i += 2)
                write16(cpu, to + i, read16(cpu, structure + i));
            through(cpu, *next, t.was, std::move(t.done));
            return true;
        }
        if (linear >= _settings.hostCode && linear < _settings.hostCode + 256 * kStubSize &&
            (linear - _settings.hostCode) % kStubSize == 0) {
            const auto vector = uint8_t((linear - _settings.hostCode) / kStubSize);
            (void)withRealRegisters(cpu, structure, [&] { return realService(cpu, vector); });
            const uint16_t ss = read16(cpu, structure + kSsAt);
            const uint16_t sp = read16(cpu, structure + kSpAt);
            const uint32_t top = uint32_t(ss) * 16;
            const uint16_t flags = read16(cpu, structure + kFlagsAt);
            write16(cpu, structure + kIpAt, read16(cpu, top + sp));
            write16(cpu, structure + kCsAt, read16(cpu, top + uint16_t(sp + 2)));
            const uint16_t popped = read16(cpu, top + uint16_t(sp + 4));
            write16(cpu, structure + kFlagsAt, uint16_t((popped & ~kResultFlags) | (flags & kResultFlags)));
            write16(cpu, structure + kSpAt, uint16_t(sp + 6));
            continue;
        }
        if (onRealCode)
            onRealCode(cs, ip);
        break;
    }
    restore(cpu, t.was);
    if (t.done)
        t.done(cpu, structure);
    return true;
}

bool Dpmi::realToCallback(Cpu &cpu, uint32_t at, uint16_t segment, uint16_t offset, bool interruptFrame,
                          uint16_t words) {
    const std::optional<int> callback = callbackAt(segment, offset);
    if (!callback || _through.size() >= kThroughDepth)
        return false;
    uint16_t ss = read16(cpu, at + kSsAt);
    uint16_t sp = read16(cpu, at + kSpAt);
    if (ss == 0 && sp == 0)
        std::tie(ss, sp) = hostRealStack();
    // CX words of the program's stack, the first at real mode's SP *(published)*.
    const uint32_t from = cpu.segmentBase(Cpu::kSs) + cpu.reg[Cpu::ESP];
    sp = uint16_t(sp - words * 2);
    for (uint32_t i = 0; i < words; ++i)
        write16(cpu, uint32_t(ss) * 16 + uint16_t(sp + i * 2), read16(cpu, from + i * 2));
    uint16_t flags = read16(cpu, at + kFlagsAt);
    if (interruptFrame)
        realPush(cpu, ss, sp, flags);
    realPush(cpu, ss, sp, realSegment());
    realPush(cpu, ss, sp, uint16_t((_settings.hostCode & 0xffff) + kRealReturn));
    if (interruptFrame)
        flags &= uint16_t(~(Cpu::IF | Cpu::TF));
    const uint32_t structure = structureOf(*callback);
    std::array<uint16_t, 4> where{}; // the caller's CS:IP and SS:SP, which the call leaves
    for (uint32_t i = 0; i < where.size(); ++i)
        where[i] = read16(cpu, at + kIpAt + i * 2);
    for (uint32_t i = 0; structure != at && i < kStructureSize; i += 2)
        write16(cpu, structure + i, read16(cpu, at + i));
    write16(cpu, structure + kFlagsAt, flags);
    write16(cpu, structure + kIpAt, offset);
    write16(cpu, structure + kCsAt, segment);
    write16(cpu, structure + kSpAt, sp);
    write16(cpu, structure + kSsAt, ss);
    Called was = saved(cpu);
    was.eflags &= ~Cpu::CF;
    through(cpu, *callback, was, [at, where](Cpu &c, uint32_t s) {
        // The registers, flags and segments real mode ended with go back in
        // the caller's structure *(published)*; its CS:IP and SS:SP as they were.
        for (uint32_t i = 0; s != at && i < kIpAt; i += 2)
            write16(c, at + i, read16(c, s + i));
        for (uint32_t i = 0; i < where.size(); ++i)
            write16(c, at + kIpAt + i * 2, where[i]);
    });
    return true;
}

// An interrupt the program hasn't hooked in protected mode goes to real
// mode's vector, as a host reflects it *(published)*: here only when that's
// a callback. A software interrupt gets real mode's registers back, a
// hardware one leaves the program's as they were.
bool Dpmi::reflect(Cpu &cpu, uint8_t vector, bool fromStub) {
    const uint16_t offset = read16(cpu, vector * 4u);
    const uint16_t segment = read16(cpu, vector * 4u + 2);
    const std::optional<int> callback = callbackAt(segment, offset);
    if (!callback || _through.size() >= kThroughDepth)
        return false;
    const uint32_t structure = structureOf(*callback);
    for (uint32_t i = 0; i < 8; ++i)
        if (kOrder[i] >= 0)
            write32(cpu, structure + i * 4, cpu.reg[size_t(kOrder[i])]);
    for (uint32_t i = 0; i < 4; ++i)
        write16(cpu, structure + kEsAt + i * 2, 0);
    auto [ss, sp] = hostRealStack();
    const auto flags = uint16_t(cpu.eflags);
    realPush(cpu, ss, sp, flags);
    realPush(cpu, ss, sp, realSegment());
    realPush(cpu, ss, sp, uint16_t((_settings.hostCode & 0xffff) + kRealReturn));
    write16(cpu, structure + kFlagsAt, uint16_t(flags & ~(Cpu::IF | Cpu::TF)));
    write16(cpu, structure + kIpAt, offset);
    write16(cpu, structure + kCsAt, segment);
    write16(cpu, structure + kSpAt, sp);
    write16(cpu, structure + kSsAt, ss);
    const bool results = !Bios::isIrq(vector);
    through(cpu, *callback, saved(cpu), [fromStub, results](Cpu &c, uint32_t s) {
        if (!results)
            return;
        for (uint32_t i = 0; i < 8; ++i)
            if (kOrder[i] >= 0)
                c.reg[size_t(kOrder[i])] = read32(c, s + i * 4);
        const uint32_t got = read16(c, s + kFlagsAt) & kResultFlags;
        if (!fromStub) {
            c.eflags = (c.eflags & ~kResultFlags) | got;
            return;
        }
        const uint32_t at = c.segmentBase(Cpu::kSs) + c.reg[Cpu::ESP] + 8;
        write32(c, at, (read32(c, at) & ~kResultFlags) | got);
    });
    return true;
}

Dpmi::RealCall Dpmi::callReal(Cpu &cpu, uint16_t segment, uint16_t offset, const RealRegisters &registers) {
    const std::optional<int> callback = callbackAt(segment, offset);
    if (!callback)
        return RealCall::kNotCallback;
    if (_called || !_through.empty() || !(cpu.eflags & Cpu::IF) || cpu.halted() || cpu.sreg[Cpu::kSs] == kHostStack)
        return RealCall::kBusy;
    const uint32_t structure = structureOf(*callback);
    for (uint32_t i = 0; i < 8; ++i)
        write32(cpu, structure + i * 4, kOrder[i] >= 0 ? registers.reg[size_t(kOrder[i])] : 0);
    // A driver calls from its interrupt's handler: IF clear *(guessed)*.
    write16(cpu, structure + kFlagsAt, 0x0002);
    write16(cpu, structure + kEsAt, registers.es);
    write16(cpu, structure + kEsAt + 2, registers.ds);
    write16(cpu, structure + kEsAt + 4, 0);
    write16(cpu, structure + kEsAt + 6, 0);
    auto [ss, sp] = hostRealStack();
    realPush(cpu, ss, sp, realSegment());
    realPush(cpu, ss, sp, uint16_t((_settings.hostCode & 0xffff) + kRealReturn));
    write16(cpu, structure + kIpAt, offset);
    write16(cpu, structure + kCsAt, segment);
    write16(cpu, structure + kSpAt, sp);
    write16(cpu, structure + kSsAt, ss);
    through(cpu, *callback, saved(cpu), {});
    return RealCall::kCalled;
}

namespace {

void syncVector(SavedState &s, uint16_t &selector, uint32_t &offset) {
    s.io(selector);
    s.io(offset);
}

} // namespace

void Dpmi::sync(SavedState &s) {
    s.part("dpmi");
    bool through = !_through.empty();
    s.io(through);
    if (through) {
        s.fail("a callback's procedure running");
        return;
    }
    bool called = _called.has_value();
    s.io(called);
    if (s.isLoading())
        _called = called ? std::optional<Called>(Called{}) : std::nullopt;
    if (_called) {
        s.io(_called->reg);
        s.io(_called->sreg);
        s.io(_called->eip);
        s.io(_called->eflags);
        s.io(_called->frame);
    }
    for (Callback &c : _callbacks) {
        s.io(c.used);
        syncVector(s, c.procedure.selector, c.procedure.offset);
        syncVector(s, c.structure.selector, c.structure.offset);
    }
    s.io(_realStackSelector);
    uint64_t ldt = _ldt.size();
    s.io(ldt);
    if (ldt != _ldt.size()) {
        s.fail("a DPMI host with another LDT's size");
        return;
    }
    for (Descriptor &d : _ldt) {
        s.io(d.used);
        s.io(d.base);
        s.io(d.limit);
        s.io(d.access);
        s.io(d.extended);
    }
    s.io(_realSegments);
    s.io(_conventional);
    s.io(_linear);
    for (Vector &v : _vectors)
        syncVector(s, v.selector, v.offset);
    for (Vector &v : _exceptions)
        syncVector(s, v.selector, v.offset);
    uint64_t interrupted = _interrupted.size();
    s.io(interrupted);
    if (s.isLoading())
        _interrupted.assign(size_t(std::min<uint64_t>(interrupted, 256)), Interrupted{});
    for (Interrupted &i : _interrupted) {
        s.io(i.ss);
        s.io(i.esp);
        s.io(i.cs);
        s.io(i.eip);
        s.io(i.frame);
    }
    s.io(_terminatedBy);
    s.io(_memoryEnd);
    s.io(_physicalEnd);
}

void Dpmi::sync(SavedState &s, Client &c) {
    s.io(c.vectors);
    s.io(c.exceptions);
    s.io(c.linear);
    s.io(c.conventional);
    s.io(c.descriptors);
    s.io(c.callbacks);
}

} // namespace reluva::dos
