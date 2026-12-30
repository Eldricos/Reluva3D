// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/cpu.h"

#include "common/log.h"
#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/jit.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace reluva::x86 {

namespace {

uint32_t mask(int size) {
    return size == 4 ? 0xffffffffu : size == 2 ? 0xffffu : 0xffu;
}
uint32_t signBit(int size) {
    return size == 4 ? 0x80000000u : size == 2 ? 0x8000u : 0x80u;
}
int32_t signExtend(uint32_t v, int size) {
    return size == 4 ? int32_t(v) : size == 2 ? int32_t(int16_t(v)) : int32_t(int8_t(v));
}
bool parity(uint32_t v) {
    v &= 0xff;
    v ^= v >> 4;
    v ^= v >> 2;
    v ^= v >> 1;
    return !(v & 1);
}
std::string hex(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%08x", v);
    return buf;
}

// Calls end by returning here: a HLT just below the native functions.
constexpr uint32_t kReturnSlots = 1;

} // namespace

void *allocatePages(size_t bytes) {
    if (bytes == 0)
        return nullptr;
#if defined(_WIN32)
    return VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
    void *p = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? nullptr : p;
#endif
}

void freePages(void *p, size_t bytes) {
    if (!p)
        return;
#if defined(_WIN32)
    (void)bytes;
    VirtualFree(p, 0, MEM_RELEASE);
#else
    munmap(p, bytes);
#endif
}

void zeroPages(void *p, size_t bytes) {
    auto *start = static_cast<uint8_t *>(p);
#if defined(__linux__)
    // Below this a memset costs less than the pages' faults after.
    constexpr size_t kLargeRun = 256 << 10;
    // MADV_DONTNEED leaves a private anonymous mapping's pages zero-filled
    // on demand (Linux's madvise(2)); macOS's and Windows' calls of the kind
    // don't promise zeros, so there it's a memset.
    const auto page = uintptr_t(sysconf(_SC_PAGESIZE));
    const uintptr_t first = (uintptr_t(start) + page - 1) & ~(page - 1);
    const uintptr_t last = (uintptr_t(start) + bytes) & ~(page - 1);
    if (bytes >= kLargeRun && last > first &&
        madvise(reinterpret_cast<void *>(first), last - first, MADV_DONTNEED) == 0) {
        std::memset(start, 0, first - uintptr_t(start));
        std::memset(reinterpret_cast<void *>(last), 0, uintptr_t(start) + bytes - last);
        return;
    }
#endif
    std::memset(start, 0, bytes);
}

// The memory comes zeroed from the system: only the pages the program
// uses are ever really there.
Cpu::Cpu(uint32_t memorySize, uint32_t maxNatives)
    : _memory(memorySize), _maxNatives(maxNatives), _codePages((size_t(memorySize) >> 12) + 1, 0) {
    _span = memorySize > kPageSize ? memorySize - kPageSize : 0;
    _nativeBase = memorySize - _maxNatives * kNativeStride;
    std::memset(&_memory[_nativeBase - kNativeStride * kReturnSlots], 0xf4,
                size_t(_maxNatives) * kNativeStride + kNativeStride);
    if (std::getenv("RELUVA_NO_JIT")) // the interpreter's loop alone, to compare
        jitOn = false;
    if (std::getenv("RELUVA_EXACT_SIMD"))
        exactSimd = true;
    if (const char *count = std::getenv("RELUVA_COUNT"); count && *count && std::strcmp(count, "0") != 0)
        setCounting(true);
}

Cpu::~Cpu() = default;

uint16_t Cpu::read16(uint32_t a) const {
    return valid(a, 2) || liveFirstPage(a, 2) ? uint16_t(_memory[a] | _memory[a + 1] << 8) : 0;
}
uint32_t Cpu::read32(uint32_t a) const {
    if (!valid(a, 4) && !liveFirstPage(a, 4))
        return 0;
    uint32_t v;
    std::memcpy(&v, &_memory[a], 4);
    return v;
}
void Cpu::write16(uint32_t a, uint16_t v) {
    if (valid(a, 2) || liveFirstPage(a, 2)) {
        notePageWrite(a); // and the next page, if it reaches in: marked with this one (build)
        _memory[a] = uint8_t(v);
        _memory[a + 1] = uint8_t(v >> 8);
    }
}
void Cpu::write32(uint32_t a, uint32_t v) {
    if (valid(a, 4) || liveFirstPage(a, 4)) {
        notePageWrite(a);
        std::memcpy(&_memory[a], &v, 4);
    }
}

std::string Cpu::string(uint32_t address, size_t max) const {
    std::string s;
    while (s.size() < max && valid(address, 1) && _memory[address])
        s.push_back(char(_memory[address++]));
    return s;
}

bool Cpu::writeString(uint32_t address, std::string_view text, uint32_t size) {
    if (!size || !valid(address, size))
        return false;
    const size_t n = std::min<size_t>(text.size(), size - 1);
    std::memcpy(&_memory[address], text.data(), n);
    _memory[address + n] = 0;
    noteWrite(address, uint32_t(n + 1));
    return true;
}

void Cpu::setWritesTracked(const std::string &nativeName) {
    for (NativeEntry &n : _natives)
        if (n.name == nativeName)
            n.writesTracked = true;
}

void Cpu::noteWrite(uint32_t address, uint32_t size) {
    if (size == 0 || !valid(address, size))
        return;
    for (uint32_t page = address >> 12; page <= (address + size - 1) >> 12; ++page)
        if (_codePages[page]) {
            ++_codeEpoch;
            return;
        }
}

uint32_t Cpu::addNative(std::string name, Native fn) {
    if (_natives.size() >= _maxNatives) {
        log::warning("x86: no room for the native function %s: all %u are given out (Cpu's maxNatives)", name.c_str(),
                     _maxNatives);
        _nativesRefused.push_back(std::move(name));
        return noRoom();
    }
    _natives.push_back({std::move(name), std::move(fn)});
    return _nativeBase + uint32_t(_natives.size() - 1) * kNativeStride;
}

const std::string *Cpu::nativeName(uint32_t address) const {
    if (address < _nativeBase || (address - _nativeBase) % kNativeStride)
        return nullptr;
    const uint32_t i = (address - _nativeBase) / kNativeStride;
    return i < _natives.size() ? &_natives[i].name : nullptr;
}

void Cpu::protectionFault(const std::string &message) {
    uncountBlock();
    throw Fault{message + " at " + hex(_instructionStart), FaultKind::kMemory, 0xffffffffu, false};
}

void Cpu::memoryFault(uint32_t a, uint32_t size, bool write) {
    uncountBlock();
    throw Fault{"memory access at " + hex(a) + " (" + std::to_string(size) + " bytes) outside memory at " +
                    hex(_instructionStart),
                FaultKind::kMemory, a, write};
}

uint32_t Cpu::loadOutside(uint32_t a, int size) {
    if (readableFirstPage && a < kPageSize && a + uint32_t(size) <= kPageSize)
        return 0;
    outside(a, uint32_t(size), false);
    uint32_t v = 0;
    std::memcpy(&v, _memory.data() + a, size_t(size));
    return v;
}

void Cpu::setDeviceMemory(uint32_t start, uint32_t bytes, std::function<uint8_t(uint32_t)> load,
                          std::function<void(uint32_t, uint8_t)> store) {
    _deviceStart = start;
    _deviceBytes = bytes;
    _deviceLoad = std::move(load);
    _deviceStore = std::move(store);
    if (bytes) // out of the cache's blocks, whose code reads memory itself
        _stop.fetch_or(kAttention, std::memory_order_relaxed);
}

// A byte at a time, the lowest first, as the processor's bus would take a
// word to an 8-bit device; a byte outside the device's is memory's.
uint32_t Cpu::loadDevice(uint32_t a, int size) {
    uint32_t v = 0;
    for (int i = 0; i < size; ++i) {
        const uint32_t at = a + uint32_t(i);
        const uint8_t b = at - _deviceStart < _deviceBytes ? _deviceLoad(at - _deviceStart) : _memory[at];
        v |= uint32_t(b) << (i * 8);
    }
    return v;
}

void Cpu::storeDevice(uint32_t a, uint32_t v, int size) {
    for (int i = 0; i < size; ++i) {
        const uint32_t at = a + uint32_t(i);
        const auto b = uint8_t(v >> (i * 8));
        if (at - _deviceStart < _deviceBytes)
            _deviceStore(at - _deviceStart, b);
        else
            write8(at, b);
    }
}

void Cpu::outside(uint32_t a, uint32_t size, bool write) {
    if (!liveFirstPage(a, size))
        memoryFault(a, size, write);
}

// 16-bit addressing (SDM vol. 2, table 2-1): BX, BP, SI and DI's sums,
// in 64 KB; through BP it's SS's, unless a prefix says.
void Cpu::decodeModrm16() {
    const auto r16 = [&](int r) { return reg[size_t(r)] & 0xffff; };
    uint32_t a = 0;
    bool stack = false;
    if (_d.mod == 0 && _d.rm == 6) {
        a = fetch16();
    } else {
        constexpr int kNone = -1;
        static constexpr int kBase[8] = {EBX, EBX, EBP, EBP, kNone, kNone, EBP, EBX};
        static constexpr int kIndex[8] = {ESI, EDI, ESI, EDI, ESI, EDI, kNone, kNone};
        if (kBase[_d.rm] != kNone)
            a += r16(kBase[_d.rm]);
        if (kIndex[_d.rm] != kNone)
            a += r16(kIndex[_d.rm]);
        stack = kBase[_d.rm] == EBP;
        if (_d.mod == 1)
            a += uint32_t(int32_t(int8_t(fetch8())));
        else if (_d.mod == 2)
            a += fetch16();
    }
    if (stack && !_d.overridden)
        _d.segment = _segmentBase[kSs];
    _d.address = (a & 0xffff) + _d.segment;
}

uint32_t Cpu::moffs() {
    return (_d.address16 ? fetch16() : fetch32()) + _d.segment;
}

uint32_t Cpu::popReturn(int size) {
    if (size == 4)
        return popStack();
    const uint32_t to = load(reg[ESP] + _segmentBase[kSs], 2);
    reg[ESP] += 2;
    return to;
}

void Cpu::pushSegment(int s) {
    if (_d.opSize16) {
        reg[ESP] -= 2;
        store(reg[ESP] + _segmentBase[kSs], sreg[size_t(s)], 2);
    } else {
        pushStack(sreg[size_t(s)]);
    }
}

void Cpu::popSegment(int s) {
    const int size = _d.opSize16 ? 2 : 4;
    // Loaded before ESP moves, so that a selector refused leaves it.
    loadSegment(s, uint16_t(load(reg[ESP] + _segmentBase[kSs], size)));
    reg[ESP] += uint32_t(size);
}

void Cpu::loadSegment(int s, uint16_t selector) {
    if (!_dos) {
        sreg[size_t(s)] = selector;
        return;
    }
    uint32_t base = 0;
    if (_dos->dos.segmentBase && !_dos->dos.segmentBase(*this, selector, base))
        fault("segment selector " + hex(selector) + " names no segment", FaultKind::kPrivileged);
    setSegment(s, selector, base);
    if (s == kSs) // as STI's, so that SS and ESP can be loaded together
        _dos->heldAt = _executed;
}

// A far pointer from memory, its offset first (SDM vol. 2, LDS): the
// segment register loaded first, so a selector refused leaves the other.
void Cpu::loadFarPointer(int s, int osz) {
    decodeModrm();
    if (!_d.memoryOperand)
        undefined("far pointer load from a register");
    const uint32_t offset = load(_d.address, osz);
    loadSegment(s, uint16_t(load(_d.address + uint32_t(osz), 2)));
    writeReg(osz, _d.regField, offset);
}

void Cpu::undefinedOpcode(uint8_t op) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "%02x", op);
    undefined(std::string("instruction ") + buf + " not implemented");
}

// What's due at eventsAt(): a thread's slice (another thread may run
// meanwhile, with a limit of its own), then the instruction limit. Called
// between two instructions, before the next is counted.
bool Cpu::events() {
    bool sliced = false;
    if (_sliceLength && _executed + 1 >= _nextSlice) {
        _nextSlice = _executed + 1 + _sliceLength;
        if (!_slice(*this))
            fault(stopMessage);
        _instructionStart = eip;
        sliced = true;
    }
    // Before the instruction at eip, so a sample is the same however it's run.
    if (_sampleAt && _executed + 1 >= _sampleAt) {
        _sampleAt = _executed + 1 + kSampleEvery;
        ++_tally->samples[eip];
    }
    if (_runEnd && _executed + 1 > _runEnd) {
        _runEnd = 0;
        _runEnded = true;
        _yield = true;
        return true;
    }
    if (_limit && _executed + 1 > _limitAt) {
        ++_executed; // counted, as the instruction a limit stops at always was
        if (_tally)
            ++_tally->stopped;
        fault("instruction limit reached");
    }
    return sliced;
}

void Cpu::fault(const std::string &message, FaultKind kind) {
    uncountBlock();
    throw Fault{message + " at " + hex(_instructionStart), kind};
}

void Cpu::setLogicFlags(uint32_t r, int size) {
    r &= mask(size);
    eflags &= ~(CF | OF | AF | ZF | SF | PF);
    if (!r)
        eflags |= ZF;
    if (r & signBit(size))
        eflags |= SF;
    if (parity(r))
        eflags |= PF;
}

uint32_t Cpu::alu(int op, uint32_t a, uint32_t b, int size) {
    const uint32_t m = mask(size);
    const uint32_t sign = signBit(size);
    a &= m;
    b &= m;
    uint32_t r = 0;
    uint32_t flags = eflags & ~(CF | OF | AF | ZF | SF | PF);
    const uint32_t carryIn = (eflags & CF) ? 1 : 0;
    switch (op) {
    case 0:   // ADD
    case 2: { // ADC
        const uint64_t wide = uint64_t(a) + b + (op == 2 ? carryIn : 0);
        r = uint32_t(wide) & m;
        if (wide > m)
            flags |= CF;
        if ((a ^ r) & (b ^ r) & sign)
            flags |= OF;
        if ((a ^ b ^ r) & 0x10)
            flags |= AF;
        break;
    }
    case 3:   // SBB
    case 5:   // SUB
    case 7: { // CMP
        const uint64_t subtrahend = uint64_t(b) + (op == 3 ? carryIn : 0);
        r = uint32_t(uint64_t(a) - subtrahend) & m;
        if (uint64_t(a) < subtrahend)
            flags |= CF;
        if ((a ^ b) & (a ^ r) & sign)
            flags |= OF;
        if ((a ^ b ^ r) & 0x10)
            flags |= AF;
        break;
    }
    case 1:
        r = a | b;
        break;
    case 4:
        r = a & b;
        break;
    case 6:
        r = a ^ b;
        break;
    }
    if (!r)
        flags |= ZF;
    if (r & sign)
        flags |= SF;
    if (parity(r))
        flags |= PF;
    eflags = flags;
    return r;
}

uint32_t Cpu::shift(int op, uint32_t v, uint32_t count, int size) {
    const int bits = size * 8;
    const uint32_t m = mask(size);
    const uint32_t sign = signBit(size);
    v &= m;
    count &= 31;
    if (!count)
        return v;
    uint32_t r = v;
    bool cf = (eflags & CF) != 0;
    switch (op) {
    case 0: { // ROL
        const uint32_t n = count % uint32_t(bits);
        r = n ? ((v << n) | (v >> (uint32_t(bits) - n))) & m : v;
        cf = r & 1;
        eflags = (eflags & ~(CF | OF)) | (cf ? CF : 0);
        if (((r & sign) != 0) != cf)
            eflags |= OF;
        return r;
    }
    case 1: { // ROR
        const uint32_t n = count % uint32_t(bits);
        r = n ? ((v >> n) | (v << (uint32_t(bits) - n))) & m : v;
        cf = (r & sign) != 0;
        eflags = (eflags & ~(CF | OF)) | (cf ? CF : 0);
        if (((r & sign) != 0) != ((r & (sign >> 1)) != 0))
            eflags |= OF;
        return r;
    }
    case 2:   // RCL
    case 3: { // RCR
        const uint32_t n = count % uint32_t(bits + 1);
        for (uint32_t i = 0; i < n; ++i) {
            if (op == 2) {
                const bool out = (r & sign) != 0;
                r = ((r << 1) | (cf ? 1 : 0)) & m;
                cf = out;
            } else {
                const bool out = r & 1;
                r = (r >> 1) | (cf ? sign : 0);
                cf = out;
            }
        }
        eflags = (eflags & ~(CF | OF)) | (cf ? CF : 0);
        if (op == 2 ? (((r & sign) != 0) != cf) : (((r & sign) != 0) != ((r & (sign >> 1)) != 0)))
            eflags |= OF;
        return r;
    }
    case 4: // SHL
    case 6:
        cf = count <= uint32_t(bits) ? ((v >> (uint32_t(bits) - count)) & 1) != 0 : false;
        r = count < 32 ? (v << count) & m : 0;
        setLogicFlags(r, size);
        if (cf)
            eflags |= CF;
        if (((r & sign) != 0) != cf)
            eflags |= OF;
        return r;
    case 5: // SHR
        cf = count <= uint32_t(bits) ? ((v >> (count - 1)) & 1) != 0 : false;
        r = count < 32 ? v >> count : 0;
        setLogicFlags(r, size);
        if (cf)
            eflags |= CF;
        if (v & sign)
            eflags |= OF;
        return r;
    case 7: { // SAR
        const int32_t s = signExtend(v, size);
        const uint32_t n = count >= uint32_t(bits) ? uint32_t(bits) - 1 : count;
        cf = ((s >> (n - 1)) & 1) != 0;
        if (count >= uint32_t(bits))
            cf = s < 0;
        r = uint32_t(s >> (count >= uint32_t(bits) ? bits - 1 : int(count))) & m;
        setLogicFlags(r, size);
        if (cf)
            eflags |= CF;
        return r;
    }
    }
    return r;
}

bool Cpu::condition(int cc) const {
    const bool cf = eflags & CF;
    const bool zf = eflags & ZF;
    const bool sf = eflags & SF;
    const bool of = eflags & OF;
    const bool pf = eflags & PF;
    bool r = false;
    switch (cc >> 1) {
    case 0:
        r = of;
        break;
    case 1:
        r = cf;
        break;
    case 2:
        r = zf;
        break;
    case 3:
        r = cf || zf;
        break;
    case 4:
        r = sf;
        break;
    case 5:
        r = pf;
        break;
    case 6:
        r = sf != of;
        break;
    case 7:
        r = zf || sf != of;
        break;
    }
    return (cc & 1) ? !r : r;
}

void Cpu::group3(int size) {
    const uint32_t m = mask(size);
    const uint32_t v = readRm(size);
    switch (_d.regField) {
    case 0:
    case 1: { // TEST r/m, imm
        const uint32_t imm = size == 1 ? fetch8() : size == 2 ? fetch16() : fetch32();
        setLogicFlags(v & imm, size);
        break;
    }
    case 2:
        writeRm(size, ~v & m);
        break; // NOT
    case 3: {  // NEG
        const uint32_t r = alu(5, 0, v, size);
        if (v & m)
            eflags |= CF;
        else
            eflags &= ~CF;
        writeRm(size, r);
        break;
    }
    case 4:   // MUL
    case 5: { // IMUL
        uint64_t product;
        bool overflow;
        if (_d.regField == 4) {
            product = uint64_t(readReg(size, EAX)) * v;
            overflow = (product >> (size * 8)) != 0;
        } else {
            const int64_t p = int64_t(signExtend(readReg(size, EAX), size)) * signExtend(v, size);
            product = uint64_t(p);
            overflow = p != int64_t(signExtend(uint32_t(p), size));
        }
        if (size == 1) {
            writeReg(2, EAX, uint32_t(product) & 0xffff);
        } else if (size == 2) {
            writeReg(2, EAX, uint32_t(product) & 0xffff);
            writeReg(2, EDX, uint32_t(product >> 16) & 0xffff);
        } else {
            reg[EAX] = uint32_t(product);
            reg[EDX] = uint32_t(product >> 32);
        }
        eflags &= ~(CF | OF);
        if (overflow)
            eflags |= CF | OF;
        break;
    }
    case 6:   // DIV
    case 7: { // IDIV
        if (!(v & m))
            fault("division by zero", FaultKind::kDivision);
        if (size == 1) {
            const uint32_t ax = reg[EAX] & 0xffff;
            if (_d.regField == 6) {
                const uint32_t q = ax / v;
                const uint32_t rem = ax % v;
                if (q > 0xff)
                    fault("division overflow", FaultKind::kDivisionOverflow);
                writeReg(2, EAX, (rem << 8) | q);
            } else {
                const int32_t n = int16_t(ax);
                const int32_t dv = int8_t(v);
                const int32_t q = n / dv;
                const int32_t rem = n % dv;
                if (q < -128 || q > 127)
                    fault("division overflow", FaultKind::kDivisionOverflow);
                writeReg(2, EAX, (uint32_t(rem & 0xff) << 8) | uint32_t(q & 0xff));
            }
        } else if (size == 2) {
            const uint32_t n = (reg[EDX] & 0xffff) << 16 | (reg[EAX] & 0xffff);
            if (_d.regField == 6) {
                const uint32_t q = n / v;
                const uint32_t rem = n % v;
                if (q > 0xffff)
                    fault("division overflow", FaultKind::kDivisionOverflow);
                writeReg(2, EAX, q);
                writeReg(2, EDX, rem);
            } else {
                const int32_t sn = int32_t(n);
                const int32_t dv = int16_t(v);
                const int32_t q = sn / dv;
                const int32_t rem = sn % dv;
                if (q < -32768 || q > 32767)
                    fault("division overflow", FaultKind::kDivisionOverflow);
                writeReg(2, EAX, uint32_t(q));
                writeReg(2, EDX, uint32_t(rem));
            }
        } else {
            const uint64_t n = uint64_t(reg[EDX]) << 32 | reg[EAX];
            if (_d.regField == 6) {
                const uint64_t q = n / v;
                const uint64_t rem = n % v;
                if (q > 0xffffffffu)
                    fault("division overflow", FaultKind::kDivisionOverflow);
                reg[EAX] = uint32_t(q);
                reg[EDX] = uint32_t(rem);
            } else {
                const int64_t sn = int64_t(n);
                const int64_t dv = int32_t(v);
                if (dv == -1 && sn == INT64_MIN)
                    fault("division overflow", FaultKind::kDivisionOverflow);
                const int64_t q = sn / dv;
                const int64_t rem = sn % dv;
                if (q < INT32_MIN || q > INT32_MAX)
                    fault("division overflow", FaultKind::kDivisionOverflow);
                reg[EAX] = uint32_t(q);
                reg[EDX] = uint32_t(rem);
            }
        }
        break;
    }
    }
}

void Cpu::stringOp(uint8_t op) {
    if (_d.address16) [[unlikely]]
        undefined("string instruction with 16-bit addresses not implemented");
    const int size = (op & 1) ? (_d.opSize16 ? 2 : 4) : 1;
    const uint32_t step = (eflags & DF) ? uint32_t(-size) : uint32_t(size);
    const bool repeat = _d.rep || _d.repne;
    const bool compare = op == 0xa6 || op == 0xa7 || op == 0xae || op == 0xaf;
    const uint32_t es = _segmentBase[kEs]; // EDI's segment, which no prefix changes
    // rep movs and rep stos forward, a run at a time.
    // The runs' memmove and memset reach memory itself, not a device's.
    const bool direct = !_deviceBytes;
    if (direct && repeat && !(eflags & DF) && (op == 0xa4 || op == 0xa5) && reg[ECX]) {
        const uint64_t bytes = uint64_t(reg[ECX]) * uint32_t(size);
        const uint32_t src = reg[ESI] + _d.segment;
        const uint32_t dst = reg[EDI] + es;
        if (bytes <= 0xffffffffu && (uint64_t(dst) + bytes <= src || dst < src)) {
            uint8_t *to = atWrite(dst, uint32_t(bytes));
            const uint8_t *from = at(src, uint32_t(bytes));
            std::memmove(to, from, size_t(bytes));
            reg[ESI] += uint32_t(bytes);
            reg[EDI] += uint32_t(bytes);
            reg[ECX] = 0;
            return;
        }
    }
    if (direct && repeat && !(eflags & DF) && (op == 0xaa || op == 0xab) && reg[ECX]) {
        const uint64_t bytes = uint64_t(reg[ECX]) * uint32_t(size);
        if (bytes <= 0xffffffffu) {
            uint8_t *to = atWrite(reg[EDI] + es, uint32_t(bytes));
            const uint32_t v = readReg(size, EAX);
            if (size == 1)
                std::memset(to, int(v & 0xff), size_t(bytes));
            else
                for (uint64_t i = 0; i < bytes; i += uint32_t(size))
                    std::memcpy(to + i, &v, size_t(size));
            reg[EDI] += uint32_t(bytes);
            reg[ECX] = 0;
            return;
        }
    }
    while (!repeat || reg[ECX]) {
        switch (op) {
        case 0xa4:
        case 0xa5: // MOVS
            store(reg[EDI] + es, load(reg[ESI] + _d.segment, size), size);
            reg[ESI] += step;
            reg[EDI] += step;
            break;
        case 0xa6:
        case 0xa7: // CMPS
            alu(7, load(reg[ESI] + _d.segment, size), load(reg[EDI] + es, size), size);
            reg[ESI] += step;
            reg[EDI] += step;
            break;
        case 0xaa:
        case 0xab: // STOS
            store(reg[EDI] + es, readReg(size, EAX), size);
            reg[EDI] += step;
            break;
        case 0xac:
        case 0xad: // LODS
            writeReg(size, EAX, load(reg[ESI] + _d.segment, size));
            reg[ESI] += step;
            break;
        case 0xae:
        case 0xaf: // SCAS
            alu(7, readReg(size, EAX), load(reg[EDI] + es, size), size);
            reg[EDI] += step;
            break;
        }
        if (!repeat)
            break;
        --reg[ECX];
        if (compare && (_d.rep ? !(eflags & ZF) : (eflags & ZF) != 0))
            break;
    }
}

void Cpu::simd(uint8_t op) {
    const bool mmxRange = (op >= 0x60 && op <= 0x7f) || op >= 0xd0;
    if (op >= 0x0d && op <= 0x0f)
        amd3dNow(op);
    else if (!mmxRange || _d.opSize16 || _d.rep || _d.repne)
        sseInstruction(op); // SSE, SSE2 and SSE3 (sse.cpp)
    else
        mmx(op);
}

void Cpu::twoByte() {
    const uint8_t op = uint8_t(fetch8());
    const int osz = _d.opSize16 ? 2 : 4;
    if (op >= 0x80 && op <= 0x8f) { // Jcc rel32, and rel16 with 16-bit operands
        const uint32_t rel = osz == 2 ? uint32_t(int32_t(int16_t(fetch16()))) : fetch32();
        if (condition(op & 15))
            eip = osz == 2 ? (eip + rel) & 0xffff : eip + rel;
        return;
    }
    if (op >= 0x90 && op <= 0x9f) { // SETcc
        decodeModrm();
        writeRm(1, condition(op & 15) ? 1 : 0);
        return;
    }
    if (op >= 0x40 && op <= 0x4f) { // CMOVcc
        decodeModrm();
        const uint32_t v = readRm(osz);
        if (condition(op & 15))
            writeReg(osz, _d.regField, v);
        return;
    }
    if (simdOpcode(op)) [[unlikely]] {
        simd(op);
        return;
    }
    if (op >= 0xc8) { // BSWAP
        uint32_t &r = reg[op & 7];
        r = (r >> 24) | ((r >> 8) & 0xff00) | ((r << 8) & 0xff0000) | (r << 24);
        return;
    }
    switch (op) {
    case 0x01: // SMSW alone of its group: the program's in protected mode, with a coprocessor
        decodeModrm();
        if (_d.regField != 4)
            undefined("instruction 0f 1 /" + std::to_string(_d.regField) + " not implemented");
        writeRm(_d.mod == 3 ? osz : 2, 0x33);
        return;
    case 0x1f:
        decodeModrm();
        return; // NOP r/m
    case 0xa0:
        pushSegment(4);
        return; // PUSH FS
    case 0xa1:
        popSegment(4);
        return; // POP FS
    case 0xa8:
        pushSegment(5);
        return; // PUSH GS
    case 0xa9:
        popSegment(5);
        return;  // POP GS
    case 0x31: { // RDTSC
        const uint64_t t = timeStamp ? timeStamp() : _executed;
        reg[EAX] = uint32_t(t);
        reg[EDX] = uint32_t(t >> 32);
        return;
    }
    case 0xa2: { // CPUID: the profile's, or a Pentium with an FPU, a time stamp counter and CMPXCHG8B
        const uint32_t leaf = reg[EAX];
        if (cpuProfile) {
            const CpuidLeaf r = cpuProfile->cpuid(leaf);
            reg[EAX] = r.eax;
            reg[EBX] = r.ebx;
            reg[ECX] = r.ecx;
            reg[EDX] = r.edx;
        } else if (leaf == 0) {
            reg[EAX] = 1;
            reg[EBX] = 0x756e6547; // "GenuineIntel"
            reg[EDX] = 0x49656e69;
            reg[ECX] = 0x6c65746e;
        } else {
            reg[EAX] = 0x543; // family 5, model 4 (the Pentium MMX's)
            reg[EBX] = reg[ECX] = 0;
            reg[EDX] = 0x1 | 0x10 | 0x100 | (reportMmx ? 1u << 23 : 0u);
        }
        return;
    }
    case 0xa3:   // BT
    case 0xab:   // BTS
    case 0xb3:   // BTR
    case 0xbb:   // BTC
    case 0xba: { // BT/BTS/BTR/BTC r/m, imm8
        decodeModrm();
        uint32_t bit;
        int kind;
        if (op == 0xba) {
            bit = fetch8() & uint32_t(osz * 8 - 1);
            kind = _d.regField - 4;
            if (kind < 0)
                undefined("undefined instruction 0f ba /" + std::to_string(_d.regField));
        } else {
            const int32_t offset = signExtend(readReg(osz, _d.regField), osz);
            kind = op == 0xa3 ? 0 : op == 0xab ? 1 : op == 0xb3 ? 2 : 3;
            if (_d.memoryOperand) {
                _d.address += uint32_t((offset >> (osz == 4 ? 5 : 4)) * osz);
                bit = uint32_t(offset) & uint32_t(osz * 8 - 1);
            } else {
                bit = uint32_t(offset) & uint32_t(osz * 8 - 1);
            }
        }
        const uint32_t v = readRm(osz);
        eflags = (v >> bit) & 1 ? eflags | CF : eflags & ~CF;
        if (kind == 1)
            writeRm(osz, v | (1u << bit));
        else if (kind == 2)
            writeRm(osz, v & ~(1u << bit));
        else if (kind == 3)
            writeRm(osz, v ^ (1u << bit));
        return;
    }
    case 0xa4:   // SHLD r/m, r, imm8
    case 0xa5:   // SHLD r/m, r, CL
    case 0xac:   // SHRD r/m, r, imm8
    case 0xad: { // SHRD r/m, r, CL
        decodeModrm();
        const uint32_t count = ((op & 1) ? reg[ECX] : fetch8()) & 31;
        if (!count)
            return;
        const uint32_t dst = readRm(osz);
        const uint32_t src = readReg(osz, _d.regField);
        const int bits = osz * 8;
        uint64_t r;
        bool cf;
        if (op < 0xac) {
            const uint64_t joined = (uint64_t(dst) << bits) | src;
            r = (joined << count) >> bits;
            cf = (dst >> (bits - int(count))) & 1;
        } else {
            const uint64_t joined = (uint64_t(src) << bits) | dst;
            r = joined >> count;
            cf = (dst >> (count - 1)) & 1;
        }
        const uint32_t result = uint32_t(r) & mask(osz);
        setLogicFlags(result, osz);
        if (cf)
            eflags |= CF;
        if (((result ^ dst) & signBit(osz)) != 0)
            eflags |= OF;
        writeRm(osz, result);
        return;
    }
    case 0xaf: { // IMUL r, r/m
        decodeModrm();
        const int64_t p = int64_t(signExtend(readReg(osz, _d.regField), osz)) * signExtend(readRm(osz), osz);
        writeReg(osz, _d.regField, uint32_t(p));
        eflags &= ~(CF | OF);
        if (p != int64_t(signExtend(uint32_t(p), osz)))
            eflags |= CF | OF;
        return;
    }
    case 0xb0:   // CMPXCHG r/m8, r8
    case 0xb1: { // CMPXCHG r/m, r
        const int size = op == 0xb0 ? 1 : osz;
        decodeModrm();
        const uint32_t dst = readRm(size);
        const uint32_t acc = readReg(size, EAX);
        alu(7, acc, dst, size);
        if (eflags & ZF)
            writeRm(size, readReg(size, _d.regField));
        else
            writeReg(size, EAX, dst);
        return;
    }
    case 0xb6:   // MOVZX r, r/m8
    case 0xb7:   // MOVZX r, r/m16
    case 0xbe:   // MOVSX r, r/m8
    case 0xbf: { // MOVSX r, r/m16
        const int from = (op & 1) ? 2 : 1;
        decodeModrm();
        const uint32_t v = readRm(from);
        writeReg(osz, _d.regField, op < 0xbe ? v : uint32_t(signExtend(v, from)));
        return;
    }
    case 0xbc:   // BSF
    case 0xbd: { // BSR
        decodeModrm();
        const uint32_t v = readRm(osz) & mask(osz);
        if (!v) {
            eflags |= ZF;
            return;
        }
        eflags &= ~ZF;
        uint32_t i = 0;
        if (op == 0xbc)
            while (!((v >> i) & 1))
                ++i;
        else
            for (i = uint32_t(osz * 8 - 1); !((v >> i) & 1); --i)
                ;
        writeReg(osz, _d.regField, i);
        return;
    }
    case 0xc0:   // XADD r/m8, r8
    case 0xc1: { // XADD r/m, r
        const int size = op == 0xc0 ? 1 : osz;
        decodeModrm();
        const uint32_t dst = readRm(size);
        const uint32_t src = readReg(size, _d.regField);
        const uint32_t sum = alu(0, dst, src, size);
        writeReg(size, _d.regField, dst);
        writeRm(size, sum);
        return;
    }
    case 0xc7: { // CMPXCHG8B m64 (group 9 has only /1 on a Pentium)
        decodeModrm();
        if (!_d.memoryOperand || _d.regField != 1)
            undefined("undefined instruction 0f c7 /" + std::to_string(_d.regField));
        const uint64_t old = loadQword(_d.address);
        if (old == (uint64_t(reg[EDX]) << 32 | reg[EAX])) {
            storeQword(_d.address, uint64_t(reg[ECX]) << 32 | reg[EBX]);
            eflags |= ZF;
        } else {
            // The processor writes the old value back too; memory is unchanged by that.
            reg[EAX] = uint32_t(old);
            reg[EDX] = uint32_t(old >> 32);
            eflags &= ~ZF;
        }
        return;
    }
    case 0xb2: // LSS, LFS and LGS, for DOS programs
    case 0xb4:
    case 0xb5:
        if (!_dos)
            undefined("instruction 0f " + std::to_string(op) + " not implemented");
        loadFarPointer(op == 0xb2 ? kSs : op == 0xb4 ? kFs : kGs, osz);
        return;
    case 0x02: // LAR and LSL, for a DOS program's selectors (SDM vol. 2)
    case 0x03: {
        if (!_dos)
            undefined("instruction 0f " + std::to_string(op) + " not implemented");
        decodeModrm();
        const uint16_t selector = uint16_t(readRm(2));
        uint32_t rights = 0;
        uint32_t limit = 0;
        if (_dos->dos.describe && (selector & 0xfffc) && _dos->dos.describe(*this, selector, rights, limit)) {
            writeReg(osz, _d.regField, op == 0x02 ? rights : limit);
            eflags |= ZF;
        } else {
            eflags &= ~ZF;
        }
        return;
    }
    case 0x0b:
        undefined("UD2");
    default:
        undefined("instruction 0f " + std::to_string(op) + " not implemented");
    }
}

void Cpu::step() {
    _instructionStart = eip;
    if (eip >= _nativeBase - kNativeStride * kReturnSlots) {
        if (trace)
            trace(*this);
        callNative(eip);
        return;
    }
    if (trace)
        trace(*this);
    if (_executed + 1 > eventsAt()) [[unlikely]] {
        events();
        if (_runEnded) // run()'s end, before this instruction
            return;
    }
    ++_executed;
    if (const uint8_t stop = _stop.load(std::memory_order_relaxed)) [[unlikely]] {
        if (stop & kStopAsked) {
            if (_tally)
                ++_tally->stopped;
            fault("stopped");
        }
        // An interrupt may come before it: runUntil comes back for it.
        --_executed;
        attend();
        return;
    }
    if (_tally) [[unlikely]]
        ++_tally->stepped;
    if (_replaced.empty() || !runReplaced())
        execute();
    if (transferTrace)
        transferTrace(*this, _instructionStart);
}

// One instruction at eip, decoded from its bytes.
void Cpu::execute() {
    _d = Decoded{};
    if (_segmented) [[unlikely]]
        _d.segment = _segmentBase[kDs];
    _d.opSize16 = _d.address16 = _code16;
    uint8_t op;
    bool count16 = _code16; // an address-size prefix on LOOP or JCXZ: CX their count (SDM vol. 2)
    while (true) {
        op = uint8_t(fetch8());
        if (op == 0x66)
            _d.opSize16 = !_code16;
        else if (op == 0xf3)
            _d.rep = true;
        else if (op == 0xf2)
            _d.repne = true;
        else if (op == 0x64)
            _d.segment = fsBase, _d.overridden = true;
        else if (op == 0x26 || op == 0x2e || op == 0x36 || op == 0x3e || op == 0x65) {
            // Flat but for FS, and for DOS programs' segments.
            if (_dos) [[unlikely]]
                _d.segment = _segmentBase[size_t(op == 0x65 ? kGs : (op >> 3) & 3)], _d.overridden = true;
        } else if (op == 0xf0)
            continue;        // LOCK means nothing here
        else if (op == 0x67) // the other address size: 32-bit code's 16-bit addresses, as 16-bit code has them
            _d.address16 = count16 = !_code16;
        else
            break;
    }
    const int osz = _d.opSize16 ? 2 : 4;

    // The eight ALU operations, in their six forms each.
    if (op < 0x40 && (op & 7) < 6) {
        const int aluOp = op >> 3;
        int size = (op & 1) ? osz : 1;
        uint32_t a;
        uint32_t b;
        switch (op & 7) {
        case 0:
        case 1: // r/m, r
            decodeModrm();
            a = readRm(size);
            b = readReg(size, _d.regField);
            break;
        case 2:
        case 3: // r, r/m
            decodeModrm();
            a = readReg(size, _d.regField);
            b = readRm(size);
            break;
        default: // AL/eAX, imm
            a = readReg(size, EAX);
            b = size == 1 ? fetch8() : size == 2 ? fetch16() : fetch32();
            break;
        }
        const uint32_t r = alu(aluOp, a, b, size);
        if (aluOp == 7)
            return;
        if ((op & 7) < 2)
            writeRm(size, r);
        else if ((op & 7) < 4)
            writeReg(size, _d.regField, r);
        else
            writeReg(size, EAX, r);
        return;
    }
    if (op >= 0x40 && op <= 0x4f) { // INC/DEC r
        const int r = op & 7;
        const uint32_t cf = eflags & CF;
        writeReg(osz, r, alu(op < 0x48 ? 0 : 5, readReg(osz, r), 1, osz));
        eflags = (eflags & ~CF) | cf;
        return;
    }
    if (op >= 0x50 && op <= 0x57) {
        if (osz == 2) {
            reg[ESP] -= 2;
            store(reg[ESP] + _segmentBase[kSs], reg[op & 7], 2);
        } else {
            pushStack(reg[op & 7]);
        }
        return;
    }
    if (op >= 0x58 && op <= 0x5f) {
        if (osz == 2) {
            writeReg(2, op & 7, load(reg[ESP] + _segmentBase[kSs], 2));
            reg[ESP] += 2;
        } else {
            reg[op & 7] = popStack();
        }
        return;
    }
    if (op >= 0x70 && op <= 0x7f) { // Jcc rel8
        const uint32_t rel = uint32_t(int32_t(int8_t(fetch8())));
        if (condition(op & 15))
            eip += rel;
        return;
    }
    if (op >= 0x91 && op <= 0x97) { // XCHG eAX, r
        const uint32_t t = readReg(osz, EAX);
        writeReg(osz, EAX, readReg(osz, op & 7));
        writeReg(osz, op & 7, t);
        return;
    }
    if (op >= 0xb0 && op <= 0xb7) { // MOV r8, imm8
        writeReg(1, op & 7, fetch8());
        return;
    }
    if (op >= 0xb8 && op <= 0xbf) { // MOV r, imm
        writeReg(osz, op & 7, osz == 2 ? fetch16() : fetch32());
        return;
    }
    if (op >= 0xd8 && op <= 0xdf) {
        x87(op);
        return;
    }

    switch (op) {
    case 0x0f:
        twoByte();
        return;
    case 0x27: { // DAA
        const uint32_t al = reg[EAX] & 0xff;
        const uint32_t cf = eflags & CF;
        uint32_t r = al;
        bool newCf = false;
        if ((al & 0xf) > 9 || (eflags & AF)) {
            r += 6;
            eflags |= AF;
        } else {
            eflags &= ~AF;
        }
        if (al > 0x99 || cf) {
            r += 0x60;
            newCf = true;
        }
        setLogicFlags(r & 0xff, 1);
        if (newCf)
            eflags |= CF;
        writeReg(1, EAX, r);
        return;
    }
    case 0x60: { // PUSHAD, or PUSHA's words
        const uint32_t sp = reg[ESP];
        for (int r = 0; r < 8; ++r)
            pushSized(r == ESP ? sp : reg[size_t(r)], osz);
        return;
    }
    case 0x61: // POPAD, or POPA's words
        for (int r = 7; r >= 0; --r) {
            const uint32_t v = popSized(osz);
            if (r != ESP)
                writeReg(osz, r, v);
        }
        return;
    case 0x62: { // BOUND: the register within the two signed bounds at the operand, or exception 5
        decodeModrm();
        if (!_d.memoryOperand)
            undefined("BOUND with a register operand");
        const int32_t v = signExtend(readReg(osz, _d.regField), osz);
        const int32_t low = signExtend(osz == 2 ? read16(_d.address) : read32(_d.address), osz);
        const int32_t high = signExtend(osz == 2 ? read16(_d.address + 2) : read32(_d.address + 4), osz);
        if (v < low || v > high)
            fault("an index out of its bounds", FaultKind::kBound);
        return;
    }
    case 0x68:
    case 0x6a: // with an operand-size prefix, a word: a 16:16 return pushed from flat code
        pushSized(op == 0x6a ? uint32_t(int32_t(int8_t(fetch8()))) : osz == 2 ? fetch16() : fetch32(), osz);
        return;
    case 0x69: // IMUL r, r/m, imm
    case 0x6b: {
        decodeModrm();
        const int32_t imm = op == 0x6b ? int8_t(fetch8()) : signExtend(osz == 2 ? fetch16() : fetch32(), osz);
        const int64_t p = int64_t(signExtend(readRm(osz), osz)) * imm;
        writeReg(osz, _d.regField, uint32_t(p));
        eflags &= ~(CF | OF);
        if (p != int64_t(signExtend(uint32_t(p), osz)))
            eflags |= CF | OF;
        return;
    }
    case 0x80:
    case 0x81:
    case 0x82:
    case 0x83: { // ALU r/m, imm
        const int size = (op == 0x81 || op == 0x83) ? osz : 1;
        decodeModrm();
        const uint32_t imm = op == 0x81   ? (osz == 2 ? fetch16() : fetch32())
                             : op == 0x83 ? uint32_t(int32_t(int8_t(fetch8())))
                                          : fetch8();
        const uint32_t r = alu(_d.regField, readRm(size), imm, size);
        if (_d.regField != 7)
            writeRm(size, r);
        return;
    }
    case 0x84:
    case 0x85: { // TEST r/m, r
        const int size = op == 0x84 ? 1 : osz;
        decodeModrm();
        setLogicFlags(readRm(size) & readReg(size, _d.regField), size);
        return;
    }
    case 0x86:
    case 0x87: { // XCHG r/m, r
        const int size = op == 0x86 ? 1 : osz;
        decodeModrm();
        const uint32_t t = readRm(size);
        writeRm(size, readReg(size, _d.regField));
        writeReg(size, _d.regField, t);
        return;
    }
    case 0x88:
        decodeModrm();
        writeRm(1, readReg(1, _d.regField));
        return;
    case 0x89:
        decodeModrm();
        writeRm(osz, readReg(osz, _d.regField));
        return;
    case 0x8a:
        decodeModrm();
        writeReg(1, _d.regField, readRm(1));
        return;
    case 0x8b:
        decodeModrm();
        writeReg(osz, _d.regField, readRm(osz));
        return;
    case 0x8d: // LEA (the offset, without a segment's base)
        decodeModrm();
        if (!_d.memoryOperand)
            undefined("LEA with a register operand");
        writeReg(osz, _d.regField, _d.address - _d.segment);
        return;
    case 0x8f: { // POP r/m
        const uint32_t v = popSized(osz);
        decodeModrm();
        writeRm(osz, v);
        return;
    }
    case 0x90:
        return; // NOP
    // Segment registers: pushed and popped as selectors (the model is flat).
    case 0x06:
        pushSegment(0);
        return; // PUSH ES
    case 0x07:
        popSegment(0);
        return; // POP ES
    case 0x0e:
        pushSegment(1);
        return; // PUSH CS
    case 0x16:
        pushSegment(2);
        return; // PUSH SS
    case 0x17:
        popSegment(2);
        return; // POP SS
    case 0x1e:
        pushSegment(3);
        return; // PUSH DS
    case 0x1f:
        popSegment(3);
        return; // POP DS
    case 0x8c:  // MOV r/m16, Sreg
        decodeModrm();
        if (_d.regField > 5)
            undefined("MOV from segment register " + std::to_string(_d.regField));
        if (_d.memoryOperand)
            store(_d.address, sreg[_d.regField], 2);
        else
            writeReg(osz, _d.rm, sreg[_d.regField]);
        return;
    case 0x8e: // MOV Sreg, r/m16
        decodeModrm();
        if (_d.regField > 5 || _d.regField == 1)
            undefined("MOV to segment register " + std::to_string(_d.regField));
        loadSegment(_d.regField, uint16_t(readRm(2)));
        return;
    case 0x98: // CWDE / CBW
        if (osz == 2)
            writeReg(2, EAX, uint32_t(int32_t(int8_t(reg[EAX]))));
        else
            reg[EAX] = uint32_t(int32_t(int16_t(reg[EAX])));
        return;
    case 0x99: // CDQ / CWD
        if (osz == 2)
            writeReg(2, EDX, (reg[EAX] & 0x8000) ? 0xffff : 0);
        else
            reg[EDX] = (reg[EAX] & 0x80000000u) ? 0xffffffffu : 0;
        return;
    case 0x9b:
        return; // FWAIT
    case 0x9c:  // PUSHFD, or with an operand-size prefix PUSHF's word
        pushSized(eflags, osz);
        return;
    case 0x9d: // POPFD: the flags a program may change (ID and AC too, which
               // tell it the processor has CPUID); POPF's word the low half's
        if (osz == 2) {
            eflags = (eflags & 0xffff0000u) | (popSized(2) & 0x0fd5u) | 0x2;
        } else {
            eflags = (popStack() & 0x00240fd5u) | 0x2;
        }
        if (_dos) [[unlikely]]
            interruptWindow();
        return;
    case 0x9e:
        eflags = (eflags & ~0xd5u) | (((reg[EAX] >> 8) & 0xd5u));
        return; // SAHF
    case 0x9f:
        writeReg(1, 4, (eflags & 0xd5u) | 0x2);
        return; // LAHF
    case 0xa0:
        writeReg(1, EAX, load(moffs(), 1));
        return;
    case 0xa1:
        writeReg(osz, EAX, load(moffs(), osz));
        return;
    case 0xa2:
        store(moffs(), readReg(1, EAX), 1);
        return;
    case 0xa3:
        store(moffs(), readReg(osz, EAX), osz);
        return;
    case 0xa4:
    case 0xa5:
    case 0xa6:
    case 0xa7:
    case 0xaa:
    case 0xab:
    case 0xac:
    case 0xad:
    case 0xae:
    case 0xaf:
        stringOp(op);
        return;
    case 0xa8:
        setLogicFlags(readReg(1, EAX) & fetch8(), 1);
        return;
    case 0xa9:
        setLogicFlags(readReg(osz, EAX) & (osz == 2 ? fetch16() : fetch32()), osz);
        return;
    case 0xc0:
    case 0xc1:
    case 0xd0:
    case 0xd1:
    case 0xd2:
    case 0xd3: { // shifts and rotates
        const int size = (op & 1) ? osz : 1;
        decodeModrm();
        const uint32_t count = op <= 0xc1 ? fetch8() : op <= 0xd1 ? 1 : reg[ECX] & 0xff;
        writeRm(size, shift(_d.regField, readRm(size), count, size));
        return;
    }
    case 0xc2: { // RET imm16
        const uint32_t n = fetch16();
        eip = popReturn(osz);
        reg[ESP] += n;
        return;
    }
    case 0xc3:
        eip = popReturn(osz);
        return;
    case 0xc4: // LES and LDS, for DOS programs
    case 0xc5:
        if (!_dos)
            undefinedOpcode(op);
        loadFarPointer(op == 0xc4 ? kEs : kDs, osz);
        return;
    case 0xc6:
        decodeModrm();
        writeRm(1, fetch8());
        return;
    case 0xc7:
        decodeModrm();
        writeRm(osz, osz == 2 ? fetch16() : fetch32());
        return;
    case 0xc8: { // ENTER (nesting level 0)
        const uint32_t size = fetch16();
        const uint32_t level = fetch8();
        if (level)
            undefined("ENTER with a nesting level");
        pushStack(reg[EBP]);
        reg[EBP] = reg[ESP];
        reg[ESP] -= size;
        return;
    }
    case 0xc9: // LEAVE
        reg[ESP] = reg[EBP];
        reg[EBP] = popStack();
        return;
    case 0xcc:
        if (_dos) [[unlikely]] {
            enterInterrupt(3);
            return;
        }
        fault("breakpoint (INT3)", FaultKind::kBreakpoint);
    case 0xcd: {
        const uint32_t vector = fetch8();
        if (_dos) [[unlikely]] {
            enterInterrupt(uint8_t(vector));
            return;
        }
        uncountBlock();
        throw Fault{"software interrupt " + std::to_string(vector) + " at " + hex(_instructionStart),
                    FaultKind::kInterrupt, vector};
    }
    case 0xce: // INTO
        if (!_dos)
            undefinedOpcode(op);
        if (eflags & OF)
            enterInterrupt(4);
        return;
    case 0xf1: // INT1
        if (!_dos)
            undefinedOpcode(op);
        enterInterrupt(1);
        return;
    case 0xcf: // IRET
        if (!_dos)
            undefinedOpcode(op);
        iret();
        return;
    case 0xe4: // IN and OUT: by an immediate port, or DX
    case 0xe5:
    case 0xe6:
    case 0xe7:
    case 0xec:
    case 0xed:
    case 0xee:
    case 0xef: {
        if (!_dos)
            undefinedOpcode(op);
        const int size = (op & 1) ? osz : 1;
        const uint16_t port = op < 0xec ? uint16_t(fetch8()) : uint16_t(reg[EDX]);
        if (op & 2)
            portOut(port, readReg(size, EAX), size);
        else
            writeReg(size, EAX, portIn(port, size));
        return;
    }
    case 0x6c: // INS, OUTS
    case 0x6d:
    case 0x6e:
    case 0x6f:
        if (!_dos)
            undefinedOpcode(op);
        stringPort(op);
        return;
    case 0xd7:
        writeReg(1, EAX, load(reg[EBX] + (reg[EAX] & 0xff) + _d.segment, 1));
        return; // XLAT
    case 0xe0:
    case 0xe1:
    case 0xe2: { // LOOPNE, LOOPE, LOOP
        const uint32_t rel = uint32_t(int32_t(int8_t(fetch8())));
        uint32_t count;
        if (count16) {
            count = (reg[ECX] - 1) & 0xffff;
            reg[ECX] = (reg[ECX] & 0xffff0000u) | count;
        } else {
            count = --reg[ECX];
        }
        const bool zf = (eflags & ZF) != 0;
        if (count && (op == 0xe2 || (op == 0xe1 ? zf : !zf)))
            eip += rel;
        return;
    }
    case 0xe3: { // JECXZ, and JCXZ with the prefix
        const uint32_t rel = uint32_t(int32_t(int8_t(fetch8())));
        if (!(count16 ? reg[ECX] & 0xffff : reg[ECX]))
            eip += rel;
        return;
    }
    case 0xe8: { // CALL rel32, and rel16 with 16-bit operands
        const uint32_t rel = osz == 2 ? uint32_t(int32_t(int16_t(fetch16()))) : fetch32();
        if (osz == 2) {
            reg[ESP] -= 2;
            store(reg[ESP] + _segmentBase[kSs], eip, 2);
            eip = (eip + rel) & 0xffff;
        } else {
            pushStack(eip);
            eip += rel;
        }
        return;
    }
    case 0xe9: { // JMP rel32, and rel16 with 16-bit operands
        const uint32_t rel = osz == 2 ? uint32_t(int32_t(int16_t(fetch16()))) : fetch32();
        eip = osz == 2 ? (eip + rel) & 0xffff : eip + rel;
        return;
    }
    case 0xeb:
        eip += uint32_t(int32_t(int8_t(fetch8())));
        return;
    case 0xf4:
        if (_dos) [[unlikely]] {
            halt();
            return;
        }
        fault("HLT", FaultKind::kPrivileged);
    case 0xf5:
        eflags ^= CF;
        return;
    case 0xf6:
        decodeModrm();
        group3(1);
        return;
    case 0xf7:
        decodeModrm();
        group3(osz);
        return;
    case 0xf8:
        eflags &= ~CF;
        return;
    case 0xf9:
        eflags |= CF;
        return;
    case 0xfa: // CLI, STI: nothing to do for Windows programs
        if (_dos) [[unlikely]]
            eflags &= ~IF;
        return;
    case 0xfb:
        if (_dos && !(eflags & IF)) [[unlikely]] {
            eflags |= IF;
            _dos->heldAt = _executed;
            interruptWindow();
        }
        return;
    case 0xfc:
        eflags &= ~DF;
        return;
    case 0xfd:
        eflags |= DF;
        return;
    case 0xfe: { // INC/DEC r/m8
        decodeModrm();
        if (_d.regField > 1)
            undefined("undefined instruction fe /" + std::to_string(_d.regField));
        const uint32_t cf = eflags & CF;
        writeRm(1, alu(_d.regField ? 5 : 0, readRm(1), 1, 1));
        eflags = (eflags & ~CF) | cf;
        return;
    }
    case 0xff: {
        decodeModrm();
        switch (_d.regField) {
        case 0:
        case 1: { // INC/DEC r/m
            const uint32_t cf = eflags & CF;
            writeRm(osz, alu(_d.regField ? 5 : 0, readRm(osz), 1, osz));
            eflags = (eflags & ~CF) | cf;
            return;
        }
        case 2: { // CALL r/m
            const uint32_t target = readRm(4);
            pushStack(eip);
            eip = target;
            return;
        }
        case 4:
            eip = readRm(4);
            return; // JMP r/m
        case 6:
            pushSized(readRm(osz), osz);
            return; // PUSH r/m
        case 3:     // CALL m16:32 and JMP m16:32, the offset first
        case 5:
            if (_dos && _d.memoryOperand) {
                const uint32_t offset = load(_d.address, osz);
                const auto selector = uint16_t(load(_d.address + uint32_t(osz), 2));
                farTransfer(selector, offset, _d.regField == 3);
                return;
            }
            undefined("far call or jump not implemented");
        default:
            undefined("far call or jump not implemented");
        }
    }
    case 0x9a: // CALL ptr16:32 and JMP ptr16:32
    case 0xea: {
        if (!_dos)
            undefinedOpcode(op);
        const uint32_t offset = _d.opSize16 ? fetch16() : fetch32();
        const auto selector = uint16_t(fetch16());
        farTransfer(selector, offset, op == 0x9a);
        return;
    }
    case 0xca: // RETF imm16 and RETF
    case 0xcb: {
        if (!_dos)
            undefinedOpcode(op);
        const uint32_t n = op == 0xca ? fetch16() : 0;
        farReturn(n);
        return;
    }
    default:
        undefinedOpcode(op);
    }
}

void Cpu::callNative(uint32_t address) {
    if (address == noRoom() && !_nativesRefused.empty())
        fault("call to a native function there was no room for, one of " + std::to_string(_nativesRefused.size()) +
              " (the first " + _nativesRefused.front() + "): there's room for " + std::to_string(_maxNatives));
    if (address < _nativeBase || (address - _nativeBase) % kNativeStride)
        fault("jump into the middle of native code");
    const uint32_t i = (address - _nativeBase) / kNativeStride;
    if (i >= _natives.size())
        fault("call to an unused native slot");
    ++_natives[i].calls;
    if (nativeTrace)
        nativeTrace(*this, _natives[i].name);
    const uint32_t popBytes = _natives[i].fn(*this);
    if (!_natives[i].writesTracked)
        ++_codeEpoch; // it may have written code: blocks check theirs again
    if (!_abort.empty()) {
        std::string message = std::move(_abort);
        _abort.clear();
        _leaveDepth = 0;
        throw Fault{message + " (in " + _natives[i].name + ")"};
    }
    eip = pop();
    reg[ESP] += popBytes;
    if (transferTrace)
        transferTrace(*this, address);
    if (_leaveDepth) [[unlikely]] {
        const int depth = _leaveDepth;
        _leaveDepth = 0;
        throw Leave{depth, reg, eip};
    }
}

bool Cpu::replaceFunction(uint32_t address, uint32_t length, std::string name, ReplacedFn fn, uint32_t popBytes) {
    if (!fn || length == 0 || !valid(address, length))
        return false;
    Replaced &r = _replaced[address];
    r.name = std::move(name);
    r.fn = fn;
    r.popBytes = popBytes;
    r.bytes.assign(_memory.data() + address, _memory.data() + address + length);
    r.checkedEpoch = _codeEpoch;
    r.same = true;
    // A block made already at that address runs its own code: it's made
    // again, and the epoch moves on so that no made code goes to it (its
    // code may be running: a DLL loaded from it).
    if (!_blocks.empty())
        for (uint32_t way = 0; way < 2; ++way)
            if (Block &b = _blocks[slotOf(address) + way]; b.start == address)
                b.start = 0xffffffffu, b.jit = nullptr;
    _spare.erase(address);
    ++_codeEpoch;
    return true;
}

bool Cpu::runReplaced() {
    const auto it = _replaced.find(eip);
    if (it == _replaced.end())
        return false;
    Replaced &r = it->second;
    // Compared again only once something may have written code.
    if (r.checkedEpoch != _codeEpoch) {
        r.checkedEpoch = _codeEpoch;
        r.same = valid(eip, uint32_t(r.bytes.size())) &&
                 std::memcmp(_memory.data() + eip, r.bytes.data(), r.bytes.size()) == 0;
    }
    if (!r.same || !r.fn(*this))
        return false;
    ++r.calls;
    eip = pop();
    reg[ESP] += r.popBytes;
    return true;
}

void Cpu::leaveTo(uint32_t stackAddress) {
    const Run *run = _runs;
    while (run && stackAddress >= run->base)
        run = run->outer;
    _leaveDepth = run && run != _runs ? run->depth : 0;
}

// Runs instructions, and native functions, until eip reaches
// `returnAddress` or the thread yields: through the decoded-instruction
// cache (cpu_cache.cpp), but one at a time while it's off, or something
// traces or watches them.
void Cpu::runUntil(uint32_t returnAddress) {
    const uint32_t nativeStart = _nativeBase - kNativeStride * kReturnSlots;
    ++_codeEpoch; // the host may have written memory since the last run
    // A thread that yields (a native asked, by Cpu::yield) stops here, with
    // eip where it goes on from: resume() runs it again later.
    while (eip != returnAddress && !_yield) {
        if (eip >= nativeStart || !cacheOn || trace || watchEnd > watchStart || _segmented || _code16 || _deviceBytes)
            step();
        else
            runCached(returnAddress, nativeStart);
    }
}

void Cpu::runOn(uint32_t returnAddress) {
    std::optional<Fault> pending;
    uint32_t faultedAt = 0;
    while (true) {
        try {
            if (pending) {
                Fault f = std::move(*pending);
                pending.reset();
                if (!onFault(*this, f)) {
                    _instructionStart = faultedAt;
                    f.kind = FaultKind::kNone; // not to be asked about again further out
                    throw f;
                }
            }
            runUntil(returnAddress);
            return;
        } catch (const Leave &leave) {
            if (leave.depth != _depth)
                throw;
            // What unwound the host's calls may have changed them.
            reg = leave.reg;
            eip = leave.eip;
        } catch (Fault &f) {
            if (f.kind == FaultKind::kNone || !onFault)
                throw;
            eip = faultedAt = _instructionStart;
            pending = std::move(f);
        }
    }
}

Error Cpu::call(uint32_t address, const std::vector<uint32_t> &args, uint32_t &result) {
    const uint32_t returnAddress = _nativeBase - kNativeStride; // a HLT that's never run
    const uint32_t savedEsp = reg[ESP];
    const uint32_t savedEip = eip;
    if (_depth == 0) {
        _limitAt = _executed + _limit;
        faultEip = 0;
    }
    const Entered run(*this, savedEsp);
    try {
        for (auto it = args.rbegin(); it != args.rend(); ++it)
            push(*it);
        push(returnAddress);
        eip = address;
        if (transferTrace)
            transferTrace(*this, 0);
        runOn(returnAddress);
        if (_yield) { // a call can't stop part way: out to the thread's resume()
            _yield = false;
            throw Yield{};
        }
    } catch (Fault &f) {
        if (faultEip == 0 || _depth == 1) {
            faultReg = reg;
            faultEip = _instructionStart;
        }
        reg[ESP] = savedEsp;
        eip = savedEip;
        if (_depth > 1)
            throw;
        return Error::fail(f.message);
    }
    result = reg[EAX];
    reg[ESP] = savedEsp;
    eip = savedEip;
    return Error::success();
}

Cpu::Context Cpu::context() const {
    Context c;
    c.reg = reg;
    c.eip = eip;
    c.eflags = eflags;
    c.fsBase = fsBase;
    c.fpu = fpu;
    c.sse = sse;
    return c;
}

std::vector<std::pair<std::string, uint64_t>> Cpu::nativeCallCounts() const {
    std::vector<std::pair<std::string, uint64_t>> out;
    for (const NativeEntry &n : _natives)
        if (n.calls)
            out.push_back({n.name, n.calls});
    return out;
}

Cpu::Context Cpu::saveContext() const {
    Context c = context();
    c.sreg = sreg;
    c.depth = _depth;
    c.jitDepth = _jitDepth;
    c.runs = _runs;
    c.limitAt = _limitAt;
    c.instructionStart = _instructionStart;
    c.abort = _abort;
    c.yield = _yield;
    c.run.returnAddress = _run.returnAddress;
    c.run.nativeStart = _run.nativeStart;
    c.run.end = _run.end;
    c.counting.ops = _counting.ops;
    c.counting.count = _counting.count;
    c.counting.start = _counting.start;
    return c;
}

void Cpu::loadContext(const Context &c) {
    setContext(c);
    sreg = c.sreg;
    _depth = c.depth;
    _jitDepth = c.jitDepth;
    _runs = static_cast<const Run *>(c.runs);
    _limitAt = c.limitAt;
    _instructionStart = c.instructionStart;
    _abort = c.abort;
    _yield = c.yield;
    _run.returnAddress = c.run.returnAddress;
    _run.nativeStart = c.run.nativeStart;
    _run.end = c.run.end;
    _counting.ops = static_cast<const Cached *>(c.counting.ops);
    _counting.count = c.counting.count;
    _counting.start = c.counting.start;
}

void Cpu::setContext(const Context &c) {
    reg = c.reg;
    eip = c.eip;
    eflags = c.eflags;
    fsBase = c.fsBase;
    fpu = c.fpu;
    sse = c.sse;
}

Error Cpu::resume() {
    const uint32_t never = _nativeBase - kNativeStride; // call()'s return address, which a thread never reaches
    if (_depth == 0) {
        _limitAt = _executed + _limit;
        faultEip = 0;
    }
    const Entered run(*this, 0xffffffffu); // a stack of its own
    try {
        runOn(never);
        if (_yield) { // stopped for another thread: not an exception, as it's routine
            _yield = false;
            return Error::success();
        }
    } catch (Yield &) {
        return Error::success();
    } catch (Fault &f) {
        if (faultEip == 0 || _depth == 1) {
            faultReg = reg;
            faultEip = _instructionStart;
        }
        return Error::fail(f.message);
    }
    return Error::fail("a thread returned to where nothing called it from");
}

void Cpu::setDos(Dos dos) {
    if (!_dos)
        _dos = std::make_unique<DosState>();
    _dos->dos = std::move(dos);
    // The Jit's code is made for where memory starts (Jit::Layout::low):
    // made again from the blocks, made again in their turn.
    _jit.reset();
    _blocks.clear();
    _spare.clear();
}

void Cpu::setGate(uint8_t vector, const Gate &gate) {
    _dos->gates[vector] = gate;
}

void Cpu::setInterruptLine(bool raised) {
    _dos->line = raised;
    interruptWindow();
}

void Cpu::setSegment(int s, uint16_t selector, uint32_t base) {
    sreg[size_t(s)] = selector;
    if (s == kCs && _dos) {
        uint32_t rights = 0;
        uint32_t limit = 0;
        // LAR's form: bit 22 the segment's D bit.
        _code16 = (selector & 0xfffc) && _dos->dos.describe && _dos->dos.describe(*this, selector, rights, limit) &&
                  !(rights & (1u << 22));
    }
    _segmentBase[size_t(s)] = base;
    if (s == kFs)
        fsBase = base;
    const bool based = (_segmentBase[kEs] | _segmentBase[kCs] | _segmentBase[kSs] | _segmentBase[kDs]) != 0;
    if (based && !_segmented) // out of the cache's blocks, which keep a flat model
        _stop.fetch_or(kAttention, std::memory_order_relaxed);
    _segmented = based;
}

// Between two instructions (in step, or between blocks): what kAttention
// asked to be seen to.
void Cpu::attend() {
    _instructionStart = eip; // for a fault taking the interrupt
    _stop.fetch_and(uint8_t(~kAttention), std::memory_order_relaxed);
    if (_dos)
        takeInterrupt();
}

void Cpu::takeInterrupt() {
    DosState &d = *_dos;
    if (!d.line || !(eflags & IF))
        return;
    if (_executed == d.heldAt) {
        // The instruction after STI first: one step, then the interrupt.
        const uint64_t held = d.heldAt;
        d.heldAt = ~uint64_t(0);
        step();
        if (_runEnded) { // run()'s end came first: still held when it's run
            d.heldAt = held;
            return;
        }
        if (!d.line || !(eflags & IF) || _yield)
            return;
    }
    if (!d.dos.acknowledge)
        fault("an external interrupt, with no Dos::acknowledge for its vector");
    const uint8_t vector = d.dos.acknowledge(*this);
    d.halted = false;
    d.external = true;
    enterInterrupt(vector);
    d.external = false;
}

void Cpu::enterInterrupt(uint8_t vector) {
    DosState &d = *_dos;
    if (d.dos.interrupt && d.dos.interrupt(*this, vector)) {
        ++_codeEpoch; // it may have written code: blocks check theirs again
        return;
    }
    const Gate &g = d.gates[vector];
    if (!g.present)
        fault("interrupt " + std::to_string(vector) + " has no gate", FaultKind::kPrivileged);
    uint32_t base = 0;
    if (d.dos.segmentBase && !d.dos.segmentBase(*this, g.selector, base))
        fault("interrupt " + std::to_string(vector) + "'s gate names no segment", FaultKind::kPrivileged);
    // At the same privilege, as a DOS extender's programs take theirs
    // (Intel SDM vol. 3, 6.12.1): EFLAGS, CS and EIP on the stack, and TF,
    // NT and RF cleared; IF too, through an interrupt gate.
    pushStack(eflags);
    pushStack(sreg[kCs]);
    pushStack(eip);
    eflags &= ~(TF | 0x4000u | 0x10000u);
    if (!g.trap)
        eflags &= ~IF;
    setSegment(kCs, g.selector, base);
    eip = g.offset;
}

// At the same privilege (Intel SDM vol. 2, CALL, JMP and RET): CS loaded
// before anything moves, so that a selector refused leaves the stack.
void Cpu::farTransfer(uint16_t selector, uint32_t offset, bool call) {
    const uint16_t from = sreg[kCs];
    loadSegment(kCs, selector);
    if (call && _d.opSize16) {
        reg[ESP] -= 4;
        store(reg[ESP] + _segmentBase[kSs] + 2, from, 2);
        store(reg[ESP] + _segmentBase[kSs], eip, 2);
    } else if (call) {
        pushStack(from); // its upper half zero, as for an interrupt's
        pushStack(eip);
    }
    eip = _d.opSize16 ? offset & 0xffff : offset;
}

void Cpu::farReturn(uint32_t release) {
    const uint32_t top = reg[ESP] + _segmentBase[kSs];
    const uint32_t size = _d.opSize16 ? 2 : 4;
    const uint32_t to = load(top, int(size));
    loadSegment(kCs, uint16_t(load(top + size, int(size))));
    reg[ESP] += 2 * size + release;
    eip = to;
}

void Cpu::iret() {
    // As its return to the same privilege (Intel SDM vol. 2, IRET): read
    // before ESP moves, so that a CS refused leaves the stack.
    const uint32_t top = reg[ESP] + _segmentBase[kSs];
    if (_d.opSize16) {
        const uint32_t to = load(top, 2);
        const uint16_t cs = uint16_t(load(top + 2, 2));
        const uint32_t flags = load(top + 4, 2);
        loadSegment(kCs, cs);
        reg[ESP] += 6;
        eip = to;
        eflags = (eflags & 0xffff0000u) | (flags & 0x0fd5u) | 0x2;
    } else {
        const uint32_t to = load(top, 4);
        const uint16_t cs = uint16_t(load(top + 4, 4));
        const uint32_t flags = load(top + 8, 4);
        loadSegment(kCs, cs);
        reg[ESP] += 12;
        eip = to;
        eflags = (flags & 0x00240fd5u) | 0x2; // POPFD's
    }
    interruptWindow();
}

void Cpu::halt() {
    _dos->halted = true;
    if (_dos->line && (eflags & IF)) { // taken at once, at the next boundary
        _stop.fetch_or(kAttention, std::memory_order_relaxed);
        return;
    }
    // The run ends, out of the Jit's code too (its dispatch sees the bit).
    _yield = true;
    _stop.fetch_or(kAttention, std::memory_order_relaxed);
}

uint32_t Cpu::portIn(uint16_t port, int size) {
    const uint32_t m = mask(size);
    // Nothing there: the bus floats high (inferred).
    return _dos->dos.ports ? _dos->dos.ports->in(port, size) & m : m;
}

void Cpu::portOut(uint16_t port, uint32_t value, int size) {
    if (_dos->dos.ports)
        _dos->dos.ports->out(port, value & mask(size), size);
}

void Cpu::stringPort(uint8_t op) {
    const int size = (op & 1) ? (_d.opSize16 ? 2 : 4) : 1;
    const uint32_t step = (eflags & DF) ? uint32_t(-size) : uint32_t(size);
    const bool repeat = _d.rep || _d.repne;
    const uint16_t port = uint16_t(reg[EDX]);
    while (!repeat || reg[ECX]) {
        if (op < 0x6e) { // INS: to ES:EDI
            const uint32_t to = reg[EDI] + _segmentBase[kEs];
            at(to, uint32_t(size), true); // checked before the port's read, which may change it
            store(to, portIn(port, size), size);
            reg[EDI] += step;
        } else { // OUTS: from DS:ESI, or a prefix's segment
            portOut(port, load(reg[ESI] + _d.segment, size), size);
            reg[ESI] += step;
        }
        if (!repeat)
            break;
        --reg[ECX];
    }
}

Error Cpu::run(uint64_t instructions, RunEnd &end) {
    end = RunEnd::kSlice;
    if (instructions == 0)
        return Error::success();
    if (_dos) {
        // An interrupt that came between runs, or one a halt waits for.
        _stop.fetch_or(kAttention, std::memory_order_relaxed);
        if (_dos->halted && !(_dos->line && (eflags & IF))) {
            end = RunEnd::kHalted;
            return Error::success();
        }
    }
    const uint32_t never = _nativeBase - kNativeStride; // call()'s return address, which this never reaches
    if (_depth == 0) {
        _limitAt = _executed + _limit;
        faultEip = 0;
    }
    struct Slice {
        Cpu &cpu;
        Slice(Cpu &c, uint64_t length) : cpu(c) {
            c._runEnd = c._executed + length;
            c._runEnded = false;
        }
        ~Slice() {
            cpu._runEnd = 0;
            cpu._runEnded = false;
        }
        Slice(const Slice &) = delete;
        Slice &operator=(const Slice &) = delete;
    } slice(*this, instructions);
    const Entered run(*this, 0xffffffffu); // a stack of its own
    try {
        runOn(never);
        if (_yield) {
            _yield = false;
            end = halted() ? RunEnd::kHalted : _runEnded ? RunEnd::kSlice : RunEnd::kYield;
            return Error::success();
        }
    } catch (Yield &) {
        end = RunEnd::kYield;
        return Error::success();
    } catch (Fault &f) {
        if (faultEip == 0 || _depth == 1) {
            faultReg = reg;
            faultEip = _instructionStart;
        }
        return Error::fail(f.message);
    }
    return Error::fail("a run returned to where nothing called it from");
}

} // namespace reluva::x86
