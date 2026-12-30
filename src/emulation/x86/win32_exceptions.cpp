// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Structured exceptions: raising one, asking the program's handlers, and
// unwinding the stack. The handlers are a chain of frames on the stack from
// FS:[0], each the next one's address and its function, which gets
// (record, frame, context, dispatcher's word). It's asked first whether it
// takes the exception; one that does unwinds to its own frame, and goes on
// in its function without returning here.

#include "emulation/x86/win32.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace reluva::x86 {

namespace {

constexpr uint32_t kChainEnd = 0xffffffffu;

// EXCEPTION_RECORD's flags.
constexpr uint32_t kNoncontinuable = 0x1;
constexpr uint32_t kUnwinding = 0x2;
constexpr uint32_t kExitUnwind = 0x4; // of the whole stack
constexpr uint32_t kNested = 0x10;

// What a handler returns (EXCEPTION_DISPOSITION).
constexpr uint32_t kGoOn = 0;
constexpr uint32_t kSearch = 1;
constexpr uint32_t kNestedException = 2;
constexpr uint32_t kCollided = 3;

constexpr uint32_t kCppException = 0xe06d7363; // "msc"
constexpr uint32_t kStatusUnwind = 0xc0000027;

constexpr uint32_t kRecordSize = 80;
constexpr uint32_t kMostParameters = 15;

// The x86 CONTEXT of winnt.h.
constexpr uint32_t kContextSize = 0x2cc;
constexpr uint32_t kContextFull = 0x10007; // the processor's, integer, segment registers
constexpr uint32_t kContextI386 = 0x10000;
constexpr uint32_t kContextFloat = 0x8;
constexpr uint32_t kContextExtended = 0x20; // ExtendedRegisters: FXSAVE's image, at 0xcc
constexpr uint32_t kExtendedRegisters = 0xcc;
constexpr uint32_t kFloatSave = 0x1c;
constexpr uint32_t kSegments = 0x8c;
// Its general registers, from 0x9c: Edi, Esi, Ebx, Edx, Ecx, Eax, Ebp.
constexpr uint32_t kIntegers = 0x9c;
constexpr Cpu::Reg kIntegerOrder[] = {Cpu::EDI, Cpu::ESI, Cpu::EBX, Cpu::EDX, Cpu::ECX, Cpu::EAX, Cpu::EBP};
constexpr uint32_t kEip = 0xb8;
constexpr uint32_t kSegCs = 0xbc;
constexpr uint32_t kEflags = 0xc0;
constexpr uint32_t kEsp = 0xc4;
constexpr uint32_t kSegSs = 0xc8;

void copyIn(Cpu &c, uint32_t to, const uint8_t *from, uint32_t size) {
    for (uint32_t i = 0; i < size; ++i)
        c.write8(to + i, from[i]);
}

void copyOut(const Cpu &c, uint32_t from, uint8_t *to, uint32_t size) {
    for (uint32_t i = 0; i < size; ++i)
        to[i] = c.read8(from + i);
}

void writeContext(Cpu &c, uint32_t to, const Cpu::Context &from) {
    for (uint32_t i = 0; i < kContextSize; i += 4)
        c.write32(to + i, 0);
    c.write32(to, kContextFull | kContextFloat | (c.runsFxsr() ? kContextExtended : 0));
    // FloatSave: FSAVE's 108 bytes, then Cr0NpxState, 0.
    std::array<uint8_t, 108> fsave;
    Cpu::fsaveArea(from.fpu, fsave.data());
    copyIn(c, to + kFloatSave, fsave.data(), uint32_t(fsave.size()));
    // GS, FS, ES, DS; sreg is ES, CS, SS, DS, FS, GS.
    static constexpr size_t kOrder[] = {5, 4, 0, 3};
    for (uint32_t i = 0; i < 4; ++i)
        c.write32(to + kSegments + 4 * i, c.sreg[kOrder[i]]);
    c.write32(to + kSegCs, c.sreg[1]);
    c.write32(to + kSegSs, c.sreg[2]);
    for (uint32_t i = 0; i < 7; ++i)
        c.write32(to + kIntegers + 4 * i, from.reg[kIntegerOrder[i]]);
    c.write32(to + kEip, from.eip);
    c.write32(to + kEflags, from.eflags);
    c.write32(to + kEsp, from.reg[Cpu::ESP]);
    if (c.runsFxsr()) {
        std::array<uint8_t, 512> area;
        c.fxsaveArea(from, area.data());
        copyIn(c, to + kExtendedRegisters, area.data(), uint32_t(area.size()));
    }
}

void loadContext(Cpu &c, uint32_t from) {
    for (uint32_t i = 0; i < 7; ++i)
        c.reg[kIntegerOrder[i]] = c.read32(from + kIntegers + 4 * i);
    c.reg[Cpu::ESP] = c.read32(from + kEsp);
    c.eip = c.read32(from + kEip);
    c.eflags = c.read32(from + kEflags);
    // The extended registers first, then FloatSave over their x87 part, so
    // a handler's change to either is taken *(inferred)*.
    const uint32_t flags = c.read32(from);
    if ((flags & (kContextI386 | kContextExtended)) == (kContextI386 | kContextExtended) && c.runsFxsr()) {
        std::array<uint8_t, 512> area;
        copyOut(c, from + kExtendedRegisters, area.data(), uint32_t(area.size()));
        c.loadFxsaveArea(area.data());
    }
    if ((flags & (kContextI386 | kContextFloat)) == (kContextI386 | kContextFloat)) {
        std::array<uint8_t, 108> fsave;
        copyOut(c, from + kFloatSave, fsave.data(), uint32_t(fsave.size()));
        c.loadFsaveArea(fsave.data());
    }
}

void writeRecord(Cpu &c, uint32_t to, const Win32Process::Exception &e, uint32_t address) {
    const uint32_t count = std::min(uint32_t(e.parameters.size()), kMostParameters);
    c.write32(to, e.code);
    c.write32(to + 4, e.flags);
    c.write32(to + 8, 0);
    c.write32(to + 12, address);
    c.write32(to + 16, count);
    for (uint32_t i = 0; i < kMostParameters; ++i)
        c.write32(to + 20 + 4 * i, i < count ? e.parameters[i] : 0);
}

// Calls a frame's handler, with a frame of its own before it on the chain,
// whose handler knows an exception raised meanwhile for a nested one.
uint32_t askHandler(Cpu &c, uint32_t guard, uint32_t guardHandler, uint32_t frame, const std::vector<uint32_t> &args) {
    const uint32_t before = c.read32(c.fsBase);
    c.write32(guard, before);
    c.write32(guard + 4, guardHandler);
    c.write32(guard + 8, frame);
    c.write32(c.fsBase, guard);
    c.eflags &= ~Cpu::DF;
    uint32_t answer = 0;
    if (Error e = c.call(c.read32(frame + 4), args, answer))
        c.abort(e.message);
    c.write32(c.fsBase, before);
    return answer;
}

// A frame can be read, and is further up the stack than the last.
bool soundFrame(const Cpu &c, uint32_t frame, uint32_t last) {
    return c.valid(frame, 8) && frame % 4 == 0 && frame > last;
}

} // namespace

std::string Win32Process::describeException(const Exception &e) const {
    if (e.code == kCppException && e.parameters.size() >= 3) {
        // Its ThrowInfo's catchable types' first is the object's own type,
        // whose descriptor's name follows two pointers.
        const uint32_t info = e.parameters[2];
        if (!info)
            return "the program threw a C++ exception again (throw;) with none being handled";
        std::string type = "?";
        const uint32_t types = _cpu.read32(info + 12);
        const uint32_t descriptor = _cpu.read32(_cpu.read32(types + 4) + 4);
        if (_cpu.valid(descriptor, 9))
            type = _cpu.string(descriptor + 8, 200);
        return "the program threw a C++ exception (" + type + ")";
    }
    char code[16];
    std::snprintf(code, sizeof code, "0x%08x", e.code);
    return std::string("the program raised exception ") + code;
}

bool Win32Process::raiseException(const Exception &e, const Cpu::Context &at, std::string &why) {
    Cpu &c = _cpu;
    why = describeException(e);
    if (exceptionRaised)
        exceptionRaised(why);
    if (!_searchGuard)
        // It's before the frame whose handler was running: tells which.
        _searchGuard = c.addNative("exception raised in a handler", [](Cpu &cpu) {
            const bool unwinding = (cpu.read32(cpu.arg(0) + 4) & (kUnwinding | kExitUnwind)) != 0;
            if (!unwinding)
                cpu.write32(cpu.arg(3), cpu.read32(cpu.arg(1) + 8));
            cpu.reg[Cpu::EAX] = unwinding ? kSearch : kNestedException;
            return 0u;
        });
    const Cpu::Context before = c.context();
    const uint32_t context = (at.reg[Cpu::ESP] & ~3u) - kContextSize;
    const uint32_t record = context - kRecordSize;
    const uint32_t pointers = record - 8;
    const uint32_t dispatcher = pointers - 4;
    const uint32_t guard = dispatcher - 12;
    if (!c.valid(guard, at.reg[Cpu::ESP] - guard))
        return false; // no stack to do it on
    c.reg = at.reg;
    c.reg[Cpu::ESP] = guard;
    writeContext(c, context, at);
    writeRecord(c, record, e, e.address.value_or(at.eip));
    c.write32(pointers, record);
    c.write32(pointers + 4, context);

    const auto goOn = [&] {
        if (c.read32(record + 4) & kNoncontinuable) {
            why += ", and a handler said to go on, which it can't";
            return false;
        }
        // The x87 and SSE state at the exception, which the handlers' own
        // code may have changed since, then the CONTEXT's.
        c.fpu = at.fpu;
        c.sse = at.sse;
        loadContext(c, context);
        return true;
    };
    // The vectored handlers first, which say go on (-1) or search on (0);
    // a copy, as one may remove itself.
    constexpr uint32_t kFilterGoOn = 0xffffffffu; // EXCEPTION_CONTINUE_EXECUTION
    for (const VectoredHandler &v : std::vector<VectoredHandler>(_vectoredHandlers)) {
        uint32_t answer = 0;
        if (Error error = c.call(v.function, {pointers}, answer))
            c.abort(error.message);
        if (answer != kFilterGoOn)
            continue;
        if (goOn())
            return true;
        c.setContext(before);
        return false;
    }
    uint32_t nestedIn = 0; // the frame an earlier exception was being handled by
    uint32_t last = 0;
    uint32_t frame = c.read32(c.fsBase);
    bool taken = false;
    while (!taken && frame != kChainEnd) {
        if (!soundFrame(c, frame, last)) {
            why += ", and the chain of handlers is broken";
            c.setContext(before);
            return false;
        }
        c.write32(dispatcher, 0);
        const uint32_t answer = askHandler(c, guard, _searchGuard, frame, {record, frame, context, dispatcher});
        if (frame == nestedIn) {
            nestedIn = 0;
            c.write32(record + 4, c.read32(record + 4) & ~kNested);
        }
        if (answer == kGoOn) {
            if (goOn())
                return true;
            break;
        }
        if (answer == kNestedException) {
            c.write32(record + 4, c.read32(record + 4) | kNested);
            nestedIn = std::max(nestedIn, c.read32(dispatcher));
        } else if (answer != kSearch) {
            why += ", and a handler answered " + std::to_string(answer);
            break;
        }
        last = frame;
        frame = c.read32(frame);
    }
    if (frame == kChainEnd && _exceptionFilter) {
        // The filter may well end the process: said first.
        if (output)
            output(why + "\n");
        uint32_t answer = 0;
        if (Error error = c.call(_exceptionFilter, {pointers}, answer))
            c.abort(error.message);
        if (answer == kFilterGoOn && goOn())
            return true;
    }
    why += ", which it doesn't handle";
    c.setContext(before);
    return false;
}

uint32_t Win32Process::raiseFromNative(const Exception &e, uint32_t popBytes) {
    Cpu &c = _cpu;
    Cpu::Context at = c.context();
    at.eip = c.read32(c.reg[Cpu::ESP]);
    at.reg[Cpu::ESP] += 4 + popBytes;
    std::string why;
    if (!raiseException(e, at, why)) {
        c.abort(why);
        return popBytes;
    }
    // The native returns by the address on the stack.
    c.reg[Cpu::ESP] -= 4;
    c.write32(c.reg[Cpu::ESP], c.eip);
    return 0;
}

void Win32Process::unwindTo(uint32_t target, uint32_t record) {
    Cpu &c = _cpu;
    if (!_unwindGuard)
        // Reached by an unwinding that began in a handler told of another:
        // that handler's frame is still on the chain, and is told again.
        _unwindGuard = c.addNative("exception raised in unwinding", [](Cpu &cpu) {
            cpu.reg[Cpu::EAX] = kSearch;
            return 0u;
        });
    const Cpu::Context before = c.context();
    const uint32_t context = (before.reg[Cpu::ESP] & ~3u) - kContextSize;
    const uint32_t ownRecord = context - kRecordSize;
    const uint32_t dispatcher = ownRecord - 4;
    const uint32_t guard = dispatcher - 12;
    if (!c.valid(guard, before.reg[Cpu::ESP] - guard)) {
        c.abort("no stack left to unwind on");
        return;
    }
    c.reg[Cpu::ESP] = guard;
    Cpu::Context at = before;
    at.eip = c.read32(before.reg[Cpu::ESP]);
    writeContext(c, context, at);
    if (!record) {
        record = ownRecord;
        writeRecord(c, record, {kStatusUnwind, 0, {}, {}}, at.eip);
    }
    c.write32(record + 4, c.read32(record + 4) | kUnwinding | (target ? 0 : kExitUnwind));
    uint32_t last = 0;
    uint32_t frame = c.read32(c.fsBase);
    while (frame != kChainEnd && frame != target) {
        if (!soundFrame(c, frame, last) || (target && frame > target)) {
            c.abort("unwinding to a frame that isn't in the chain of handlers");
            break;
        }
        c.write32(dispatcher, 0);
        const uint32_t answer = askHandler(c, guard, _unwindGuard, frame, {record, frame, context, dispatcher});
        // One met in another unwinding says where that one had come to.
        if (answer == kCollided && soundFrame(c, c.read32(dispatcher), last))
            frame = c.read32(dispatcher);
        else if (answer != kSearch) {
            c.abort("a handler answered " + std::to_string(answer) + " to being unwound");
            break;
        }
        last = frame;
        frame = c.read32(frame);
        c.write32(c.fsBase, frame);
    }
    c.reg = before.reg;
    c.eflags = before.eflags;
}

// INT n (CD n), eip at it, as Windows NT and XP answer it in user mode,
// after Ferrie's "The 'Ultimate' Anti-Debugging Reference" (2011) and
// Intel's SDM; docs/common/x86/exceptions.md says how sure each is.
bool Win32Process::softwareInterrupt(Cpu &c, uint32_t vector) {
    constexpr uint32_t kLength = 2;
    const uint32_t after = c.eip + kLength;
    Cpu::Context at = c.context();
    Exception e;
    switch (vector) {
    case 0x2a: // the tick count, in EAX
        c.reg[Cpu::EAX] = milliseconds();
        c.eip = after;
        return true;
    case 0x03: // a breakpoint said to be at the byte before eip, as CC's is
        e.code = 0x80000003;
        e.address = after - 1;
        at.eip = after;
        break;
    case 0x2d: { // the debug service: a breakpoint, eip a byte further on
        const uint32_t service = c.reg[Cpu::EAX];
        e.code = 0x80000003;
        e.address = after + (service == 1 || service == 3 || service == 4 ? 1 : 0);
        at.eip = after + 1;
        break;
    }
    default: // a gate user mode can't reach: #GP, an access violation
        e.code = 0xc0000005;
        e.parameters = {0, 0xffffffffu};
        break;
    }
    std::string why;
    return raiseException(e, at, why);
}

void Win32Process::raiseFaults() {
    _cpu.onFault = [this](Cpu &c, const Cpu::Fault &fault) {
        Exception e;
        switch (fault.kind) {
        case Cpu::FaultKind::kMemory:
            e.code = 0xc0000005;
            e.parameters = {fault.write ? 1u : 0u, fault.address};
            break;
        case Cpu::FaultKind::kDivision:
            e.code = 0xc0000094;
            break;
        case Cpu::FaultKind::kDivisionOverflow:
            e.code = 0xc0000095;
            break;
        case Cpu::FaultKind::kInstruction:
            e.code = 0xc000001d;
            break;
        case Cpu::FaultKind::kBreakpoint:
            e.code = 0x80000003;
            break;
        case Cpu::FaultKind::kPrivileged:
            e.code = 0xc0000096;
            break;
        case Cpu::FaultKind::kBound:
            e.code = 0xc000008c; // EXCEPTION_ARRAY_BOUNDS_EXCEEDED
            break;
        case Cpu::FaultKind::kSimd:
            e.code = 0xc00002b5; // STATUS_FLOAT_MULTIPLE_TRAPS
            break;
        case Cpu::FaultKind::kInterrupt:
            return softwareInterrupt(c, fault.address);
        case Cpu::FaultKind::kNone:
            return false;
        }
        std::string why; // the fault's own message says more
        return raiseException(e, c.context(), why);
    };
}

} // namespace reluva::x86
