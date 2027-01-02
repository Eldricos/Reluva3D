// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/jit.h"

#include "emulation/x86/jit_emitter.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <utility>
#include <vector>

#if defined(RELUVA_JIT_WINDOWS)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <intrin.h>
#elif defined(RELUVA_JIT_LINUX)
#include <cpuid.h>
#include <sys/mman.h>
extern "C" void __register_frame(void *);
extern "C" void __deregister_frame(void *);
#endif

namespace reluva::x86 {

namespace {

// The frame: push rbx, rbp, rsi, rdi, r12, r13, r14, r15 (all that Windows
// has a function keep); sub rsp 88: 32 bytes of argument space, xmm6 to
// xmm8 (which Windows has a function keep too), 8 to spare (rsp is
// 16-aligned at the calls).
constexpr uint8_t kPrologue[] = {0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55,
                                 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x58,
#if defined(RELUVA_JIT_WINDOWS)
                                 0x0f, 0x29, 0x74, 0x24, 0x20,        // movaps [rsp + 32], xmm6
                                 0x0f, 0x29, 0x7c, 0x24, 0x30,        // movaps [rsp + 48], xmm7
                                 0x44, 0x0f, 0x29, 0x44, 0x24, 0x40}; // movaps [rsp + 64], xmm8
#else
};
#endif
constexpr uint8_t kEpilogue[] = {
#if defined(RELUVA_JIT_WINDOWS)
    0x0f, 0x28, 0x74, 0x24, 0x20,       // movaps xmm6, [rsp + 32]
    0x0f, 0x28, 0x7c, 0x24, 0x30,       // movaps xmm7, [rsp + 48]
    0x44, 0x0f, 0x28, 0x44, 0x24, 0x40, // movaps xmm8, [rsp + 64]
#endif
    0x48, 0x83, 0xc4, 0x58, 0x41, 0x5f, 0x41, 0x5e, 0x41, 0x5d, 0x41, 0x5c, 0x5f, 0x5e, 0x5d, 0x5b, 0xc3};
#if defined(RELUVA_JIT_WINDOWS) || defined(RELUVA_JIT_LINUX)
// Executable memory, near this program's code if it can be (calls to the
// handlers then take 32-bit offsets).
uint8_t *allocate(size_t size) {
    const uintptr_t here = reinterpret_cast<uintptr_t>(&allocate);
    const uintptr_t step = 64 << 20;
#if defined(RELUVA_JIT_WINDOWS)
    for (uintptr_t d = step; d < (uintptr_t(1) << 30); d += step)
        for (const uintptr_t at : {here - d, here + d})
            if (void *p = VirtualAlloc(reinterpret_cast<void *>(at & ~uintptr_t(0xffff)), size,
                                       MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE))
                return static_cast<uint8_t *>(p);
    return static_cast<uint8_t *>(VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
#else
    for (uintptr_t d = step; d < (uintptr_t(1) << 30); d += step) {
        void *p = mmap(reinterpret_cast<void *>((here - d) & ~uintptr_t(0xfff)), size,
                       PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (p == MAP_FAILED)
            return nullptr;
        const intptr_t off = intptr_t(reinterpret_cast<uintptr_t>(p) - here);
        if (off > -(intptr_t(1) << 31) + intptr_t(size) && off < (intptr_t(1) << 31) - intptr_t(size))
            return static_cast<uint8_t *>(p);
        munmap(p, size); // the hint not taken: further off, try again
    }
    void *p = mmap(nullptr, size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? nullptr : static_cast<uint8_t *>(p);
#endif
}

void release(uint8_t *p, size_t size) {
#if defined(RELUVA_JIT_WINDOWS)
    (void)size;
    VirtualFree(p, 0, MEM_RELEASE);
#else
    munmap(p, size);
#endif
}
#endif

} // namespace

bool Jit::flagsOps() {
#if defined(RELUVA_JIT_WINDOWS)
    int r[4];
    __cpuid(r, int(0x80000000));
    if (unsigned(r[0]) < 0x80000001u)
        return false;
    __cpuid(r, int(0x80000001));
    return r[2] & 1;
#elif defined(RELUVA_JIT_LINUX)
    unsigned a;
    unsigned b;
    unsigned c;
    unsigned d;
    if (!__get_cpuid(0x80000001u, &a, &b, &c, &d))
        return false;
    return c & 1;
#else
    return false;
#endif
}

bool Jit::supported() {
#if defined(RELUVA_JIT_WINDOWS) || defined(RELUVA_JIT_LINUX)
    return true;
#else
    return false;
#endif
}

Jit::Jit(const Layout &layout) : _layout(layout), _index(size_t(layout.blockMask) + 1) {
#if defined(RELUVA_JIT_WINDOWS) || defined(RELUVA_JIT_LINUX)
    _base = allocate(kBufferSize + kDataSize);
    if (!_base)
        return;
    _size = kBufferSize + kDataSize;
    _data = _base + kBufferSize;
    Emitter w{_base};
    [[maybe_unused]] size_t entryAt = 0;
#if defined(RELUVA_JIT_WINDOWS)
    // UNWIND_INFO: version 1; a 32-byte prologue; fifteen codes, last
    // first: UWOP_SAVE_XMM128 of xmm8, xmm7 and xmm6 (where, in 16s, in the
    // code after), at 16 UWOP_ALLOC_SMALL 88, then UWOP_PUSH_NONVOL of each
    // register where its push ends; one of padding.
    const uint8_t info[] = {0x01, 0x20, 0x0f, 0x00, 0x20, 0x88, 0x04, 0x00, 0x1a, 0x78, 0x03, 0x00,
                            0x15, 0x68, 0x02, 0x00, 0x10, 0xa2, 0x0c, 0xf0, 0x0a, 0xe0, 0x08, 0xd0,
                            0x06, 0xc0, 0x04, 0x70, 0x03, 0x60, 0x02, 0x50, 0x01, 0x30, 0x00, 0x00};
    w.bytes(info);
    entryAt = 48;
    w.at = _base + entryAt;
#else
    // .eh_frame: a CIE (return address at the CFA - 8, the CFA rsp + 8 on
    // entry) and an FDE for the whole buffer: the pushes, each 8 below the
    // last, and sub rsp 88 leave the CFA at rsp + 160.
    std::vector<uint8_t> eh;
    auto u32 = [&](uint32_t v) {
        eh.insert(eh.end(), reinterpret_cast<uint8_t *>(&v), reinterpret_cast<uint8_t *>(&v) + 4);
    };
    auto u64 = [&](uint64_t v) {
        eh.insert(eh.end(), reinterpret_cast<uint8_t *>(&v), reinterpret_cast<uint8_t *>(&v) + 8);
    };
    const uint8_t cie[] = {0x01, 0x00, 0x01, 0x78, 0x10, 0x0c, 0x07, 0x08, 0x90, 0x01, 0x00, 0x00};
    u32(4 + sizeof cie);
    u32(0); // a CIE
    eh.insert(eh.end(), cie, cie + sizeof cie);
    const size_t fdeAt = eh.size();
    const uint8_t fde[] = {0x41, 0x0e, 0x10, 0x83, 0x02,       // push rbx
                           0x41, 0x0e, 0x18, 0x86, 0x03,       // push rbp
                           0x41, 0x0e, 0x20, 0x41, 0x0e, 0x28, // push rsi, push rdi (the caller's to keep here)
                           0x42, 0x0e, 0x30, 0x8c, 0x06,       // push r12
                           0x42, 0x0e, 0x38, 0x8d, 0x07,       // push r13
                           0x42, 0x0e, 0x40, 0x8e, 0x08,       // push r14
                           0x42, 0x0e, 0x48, 0x8f, 0x09,       // push r15
                           0x44, 0x0e, 0xa0, 0x01, 0x00, 0x00, 0x00, 0x00}; // sub rsp 88
    u32(4 + 16 + sizeof fde);
    u32(uint32_t(fdeAt + 4)); // back to the CIE, from this field
    u64(reinterpret_cast<uint64_t>(_base));
    u64(kBufferSize);
    eh.insert(eh.end(), fde, fde + sizeof fde);
    u32(0); // the end
    uint8_t *frame = new uint8_t[eh.size()];
    std::memcpy(frame, eh.data(), eh.size());
    __register_frame(frame);
    _unwind = frame;
#endif
    _entry = reinterpret_cast<void (*)(void *, const uint8_t *)>(w.at);
    const Layout &l = _layout;
    const int32_t bias = l.base();
    const auto field = [&](size_t offset) { return Emitter::Mem{kRbx, int32_t(offset) - bias}; };
    const auto cpuArgument = [&] { w.ins(0, {0x8d}, kFirstArg, Emitter::Mem{kRbx, -bias}, true); };
    constexpr int32_t kSpare = 80; // the frame's 8 bytes to spare
    w.bytes(kPrologue);
    w.ins(0, {0x8d}, kRbx, Emitter::Mem{kFirstArg, bias}, true); // lea rbx, [cpu + bias]
    w.movAddress(kR12, l.memory);
    w.movAddress(kR13, l.pages);
    w.u8(0xff), w.u8(uint8_t(0xe0 | kSecondArg)); // jmp to the code
    // The dispatch (see jit.h): r10 is the link to make, 0 for none.
    w.at = _base + ((size_t(w.at - _base) + 15) & ~size_t(15));
    _dispatch = w.at;
    {
        uint8_t *exits[8];
        int n = 0;
        const auto exitIf = [&](uint8_t cc) { exits[n++] = w.jump(cc); };
        w.ins(0, {0x8b}, kRax, field(l.eip));
        w.ins(0, {0x3b}, kRax, field(l.runReturn)), exitIf(0x4); // the run's end
        w.u8(0x3d), w.u32(l.nativeBase);                         // cmp eax, natives
        uint8_t *const toNative = w.jump(0x3);
        w.ins(0, {0x3b}, kRax, field(l.runNative)), exitIf(0x3); // at or above
        // The slot: Cpu::slotOf, the top bits of eip * 0x9e3779b1.
        int bits = 0;
        while ((uint64_t(1) << bits) <= l.blockMask)
            ++bits;
        w.ins(0, {0x69}, kRcx, kRax), w.u32(0x9e3779b1u);    // imul ecx, eax, ...
        w.ins(0, {0xc1}, 5, kRcx), w.u8(uint8_t(32 - bits)); // shr
        w.ins(0, {0x83}, 4, kRcx), w.u8(0xfe);               // and: the pair's first
        w.movAddress(kR8, _index.data());
        w.ins(0, {0x8d}, kRcx, Emitter::Mem{kR8, 0, kRcx, 3}, true); // lea rcx, [r8 + rcx * 8]
        w.ins(0, {0x39}, kRax, Emitter::Mem{kRcx, 0});
        w.u8(0x74), w.u8(12);                                       // je found
        w.ins(0, {0x83}, 0, kRcx, true), w.u8(8);                   // the other (4)
        w.ins(0, {0x39}, kRax, Emitter::Mem{kRcx, 0}), exitIf(0x5); // (2 + 6)
        // found:
        w.ins(0, {0x8b}, kRax, Emitter::Mem{kRcx, 4});
        w.ins(0, {0x85}, kRax, kRax), exitIf(0x4);
        w.relative({0x8d}, kRcx, _base, true); // lea rcx, [buffer]
        w.ins(0, {0x03}, kRax, kRcx, true);
        w.ins(0, {0x85}, kR10, kR10, true); // test r10, r10
        uint8_t *const toLink = w.jump(0x5);
        w.u8(0xff), w.u8(0xe0); // jmp rax
        Emitter::patch(toLink, w.at);
        w.ins(0, {0x89}, kRax, Emitter::Mem{4, kSpare}, true);
        w.ins(0, {0x8b}, kThirdArg, kRax, true);
        w.ins(0, {0x8b}, kSecondArg, kR10, true);
        w.movAddress(kFirstArg, this);
        w.call(reinterpret_cast<const void *>(&Jit::linkTo));
        w.ins(0, {0x8b}, kRax, Emitter::Mem{4, kSpare}, true);
        w.u8(0xff), w.u8(0xe0); // jmp rax
        // A native: called (the return address is here, in the part of the
        // buffer reset() keeps), then on to the next block, or out.
        Emitter::patch(toNative, w.at);
        w.ins(0, {0x3b}, kRax, field(l.truncation));
        uint8_t *const truncation = w.jump(0x4);
        uint8_t *const native = w.at;
        cpuArgument();
        w.call(reinterpret_cast<const void *>(l.callNative));
        w.ins(0, {0x85}, kRax, kRax), exitIf(0x4); // (the thread is to yield)
        w.ins(0, {0x33}, kR10, kR10);
        w.jumpTo(_dispatch);
        // _ftol: EDX:EAX <- st(0) cut short (0x8000000000000000 if it
        // doesn't fit, as CVTTSD2SI has it), popped; then RET. With the
        // return address out of memory the native sees to it.
        Emitter::patch(truncation, w.at);
        w.ins(0, {0x8b}, kRdx, field(l.reg + 16)); // ESP
        w.ins(0, {0x8d}, kRcx, Emitter::Mem{kRdx, -4096});
        w.ins(0, {0x81}, 7, kRcx), w.u32(l.span - 4);
        Emitter::patch(w.jump(0x7), native);
        w.ins(0, {0x8b}, kRax, Emitter::Mem{kR12, 0, kRdx});
        w.ins(0, {0x89}, kRax, field(l.eip));
        w.ins(0, {0x83}, 0, field(l.reg + 16)), w.u8(4);
        w.ins(0, {0x0f, 0xb6}, kRcx, field(l.fpuTop));
        w.ins(0xf2, {0x0f, 0x2c}, kRax, Emitter::Mem{kRbx, int32_t(l.fpuRegs) - bias, kRcx, 3}, true); // cvttsd2si
        w.ins(0, {0x89}, kRax, field(l.reg));
        w.ins(0, {0xc1}, 5, kRax, true), w.u8(32); // shr rax, 32
        w.ins(0, {0x89}, kRax, field(l.reg + 8));
        w.movImm(kRax, 1);
        w.ins(0, {0xd3}, 4, kRax); // shl eax, cl
        w.ins(0, {0x08}, kRax, field(l.fpuTags));
        w.ins(0, {0x83}, 0, kRcx), w.u8(1);
        w.ins(0, {0x83}, 4, kRcx), w.u8(7);
        w.ins(0, {0x88}, kRcx, field(l.fpuTop));
        w.ins(0, {0xff}, 0, field(l.truncations), true);
        w.ins(0, {0x33}, kR10, kR10);
        w.jumpTo(_dispatch);
        _back = w.at;
        for (int i = 0; i < n; ++i)
            Emitter::patch(exits[i], w.at);
        w.bytes(kEpilogue); // back to runCached
        // An instruction to be run from its bytes: rax has its block's
        // Header. It throws: what follows the call is never reached, and
        // keeps the return address from being taken for an epilogue's.
        _bytes = w.at;
        w.ins(0, {0x89}, kRax, field(l.counting), true);
        cpuArgument();
        w.call(reinterpret_cast<const void *>(l.runFromBytes));
        w.u8(0xcc);
    }
    _bodyStart = _used = size_t(w.at - _base);
    _otherStart = _otherUsed = kUsualSize;
    _coldStart = _coldUsed = kUsualSize + kOtherSize;
    _dataUsed = kFirstData;
#if defined(RELUVA_JIT_WINDOWS)
    auto *fn = new RUNTIME_FUNCTION{};
    fn->BeginAddress = DWORD(entryAt);
    fn->EndAddress = DWORD(kBufferSize);
    fn->UnwindData = 0;
    if (!RtlAddFunctionTable(fn, 1, reinterpret_cast<DWORD64>(_base))) {
        delete fn;
        release(_base, _size);
        _base = nullptr;
        return;
    }
    _unwind = fn;
#endif
#endif
}

Jit::~Jit() {
#if defined(RELUVA_JIT_WINDOWS)
    if (_unwind) {
        RtlDeleteFunctionTable(static_cast<RUNTIME_FUNCTION *>(_unwind));
        delete static_cast<RUNTIME_FUNCTION *>(_unwind);
    }
#elif defined(RELUVA_JIT_LINUX)
    if (_unwind) {
        __deregister_frame(_unwind);
        delete[] static_cast<uint8_t *>(_unwind);
    }
#endif
#if defined(RELUVA_JIT_WINDOWS) || defined(RELUVA_JIT_LINUX)
    if (_base)
        release(_base, _size);
#endif
}

void Jit::reset() {
    _used = _bodyStart;
    _otherUsed = _otherStart;
    _coldUsed = _coldStart;
    _dataUsed = kFirstData;
    ++_generation;
    for (Entry &e : _index)
        e.code = 0;
}

void Jit::setEntry(uint32_t slot, uint32_t start, uint32_t epoch, const uint8_t *code) {
    _index[slot] = {start, code ? uint32_t(code - _base) : 0u};
    if (code)
        header(code).epoch = epoch;
}

Jit::Header &Jit::header(const uint8_t *code) const {
    uint32_t at;
    std::memcpy(&at, code - 4, 4);
    return *reinterpret_cast<Header *>(_data + at);
}

void Jit::linkTo(Jit *jit, Link *link, const uint8_t *code) {
    Emitter::patch(link->jump, code);
    Header &h = jit->header(code);
    link->next = h.link;
    h.link = uint32_t(reinterpret_cast<uint8_t *>(link) - jit->_data);
}

void Jit::forget(const uint8_t *code) {
    Header &h = header(code);
    for (uint32_t at = std::exchange(h.link, 0); at;) {
        Link &link = *reinterpret_cast<Link *>(_data + at);
        Emitter::patch(link.jump, link.asks);
        at = link.next;
    }
}

} // namespace reluva::x86
