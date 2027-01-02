// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/jit.h"

#include "emulation/x86/jit_emitter.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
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

constexpr size_t kBufferSize = size_t(64) << 20;
constexpr size_t kDataSize = size_t(16) << 20;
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
#if defined(RELUVA_JIT_WINDOWS)
constexpr uint8_t kEntryTakeArgs[] = {0x48, 0x89, 0xcb}; // mov rbx, rcx
constexpr uint8_t kEntryJump[] = {0xff, 0xe2};           // jmp rdx
#else
constexpr uint8_t kEntryTakeArgs[] = {0x48, 0x89, 0xfb}; // mov rbx, rdi
constexpr uint8_t kEntryJump[] = {0xff, 0xe6};           // jmp rsi
#endif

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

Jit::Jit(const Layout &layout) : _layout(layout), _index(size_t(layout.blockMask) + 1), _data(kDataSize) {
#if defined(RELUVA_JIT_WINDOWS) || defined(RELUVA_JIT_LINUX)
    _base = allocate(kBufferSize);
    if (!_base)
        return;
    _size = kBufferSize;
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
    w.bytes(kPrologue);
    w.bytes(kEntryTakeArgs);
    w.u8(0x49), w.u8(0xbc), w.u64(reinterpret_cast<uint64_t>(_layout.memory)); // mov r12, memory
    w.u8(0x49), w.u8(0xbd), w.u64(reinterpret_cast<uint64_t>(_layout.pages));  // mov r13, pages
    w.u8(0x45), w.u8(0x31), w.u8(0xd2);                                        // xor r10d, r10d: no link
    w.bytes(kEntryJump);
    // The dispatch (see jit.h).
    w.at = _base + ((size_t(w.at - _base) + 15) & ~size_t(15));
    _dispatch = w.at;
    {
        const Layout &L = _layout;
        uint8_t *exits[16];
        int n = 0;
        auto exitIf = [&](uint8_t cc) { w.u8(0x0f), w.u8(cc), exits[n++] = w.rel32(); };
        w.rbx({0x8b}, kRax, L.eip);                     // mov eax, [eip]
        w.rbx({0x3b}, kRax, L.runReturn), exitIf(0x84); // cmp eax, [return]; je exit
        w.u8(0x3d), w.u32(L.nativeBase);                // cmp eax, natives
        w.u8(0x0f), w.u8(0x83);                         // jae native
        uint8_t *toNative = w.rel32();
        w.rbx({0x3b}, kRax, L.runNative), exitIf(0x83);  // cmp eax, [natives]; jae exit
        w.rbx({0x80}, 7, L.stop), w.u8(0), exitIf(0x85); // cmp byte [stop], 0; jne exit
        // The slot: Cpu::slotOf, the top bits of eip * 0x9e3779b1.
        int bits = 0;
        while ((uint64_t(1) << bits) <= L.blockMask)
            ++bits;
        w.u8(0x69), w.u8(0xc8), w.u32(0x9e3779b1u);                               // imul ecx, eax, 0x9e3779b1
        w.u8(0xc1), w.u8(0xe9), w.u8(uint8_t(32 - bits));                         // shr ecx, 32 - bits
        w.u8(0x83), w.u8(0xe1), w.u8(0xfe);                                       // and ecx, ~1: the pair's first
        w.u8(0x48), w.u8(0xc1), w.u8(0xe1), w.u8(4);                              // shl rcx, 4
        w.u8(0x49), w.u8(0xb8), w.u64(reinterpret_cast<uint64_t>(_index.data())); // mov r8, index
        w.u8(0x4c), w.u8(0x01), w.u8(0xc1);                                       // add rcx, r8: its entry
        // Either of the pair (one cache line).
        w.u8(0x39), w.u8(0x01);                       // cmp [start], eax
        w.u8(0x74), w.u8(12);                         // je found
        w.u8(0x48), w.u8(0x83), w.u8(0xc1), w.u8(16); // add rcx, 16: the other  (4)
        w.u8(0x39), w.u8(0x01), exitIf(0x85);         // cmp [start], eax; jne exit (2 + 6)
        // found:
        w.rbx({0x44, 0x8b}, 1, L.epoch);                                  // mov r9d, [codeEpoch]
        w.u8(0x44), w.u8(0x39), w.u8(0x49), w.u8(4), exitIf(0x85);        // cmp [epoch], r9d; jne exit
        w.u8(0x44), w.u8(0x8b), w.u8(0x49), w.u8(8);                      // mov r9d, [code]
        w.u8(0x45), w.u8(0x85), w.u8(0xc9), exitIf(0x84);                 // test r9d, r9d; jz exit
        w.u8(0x44), w.u8(0x8b), w.u8(0x59), w.u8(12);                     // mov r11d, [count]
        w.u8(0x4d), w.u8(0x89), w.u8(0xd8);                               // mov r8, r11
        w.rbx({0x4c, 0x03}, 0, L.executed);                               // add r8, [executed]
        w.rbx({0x4c, 0x3b}, 0, L.runEnd), exitIf(0x87);                   // cmp r8, [end]; ja exit
        w.rbx({0x4c, 0x89}, 0, L.executed);                               // mov [executed], r8
        w.u8(0x48), w.u8(0xb9), w.u64(reinterpret_cast<uint64_t>(_base)); // mov rcx, buffer
        w.u8(0x4c), w.u8(0x01), w.u8(0xc9);                               // add rcx, r9: the code
        w.rbx({0x48, 0x89}, kRcx, L.countingCode);                        // mov [counting code], rcx
        // A link that missed (r10): it goes here from now, in this epoch.
        w.u8(0x4d), w.u8(0x85), w.u8(0xd2);          // test r10, r10
        w.u8(0x74), w.u8(13);                        // jz past
        w.rbx({0x8b}, kRdx, L.epoch);                // mov edx, [codeEpoch]   (6)
        w.u8(0x41), w.u8(0x89), w.u8(0x12);          // mov [r10], edx         (3)
        w.u8(0x49), w.u8(0x89), w.u8(0x4a), w.u8(8); // mov [r10 + 8], rcx     (4)
        w.u8(0xff), w.u8(0xe1);                      // jmp rcx
        // A native: called (the return address is here, in the part of the
        // buffer reset() keeps), then on to the next block, or out.
        Emitter::patch(toNative, w.at);
        w.bytes(kFirstArgCpu);
        w.call(reinterpret_cast<const void *>(L.callNative));
        w.u8(0x85), w.u8(0xc0), exitIf(0x84);             // test eax, eax; jz exit
        w.u8(0x45), w.u8(0x31), w.u8(0xd2);               // xor r10d, r10d: no link
        w.u8(0xe9), Emitter::patch(w.rel32(), _dispatch); // jmp dispatch
        for (int i = 0; i < n; ++i)
            Emitter::patch(exits[i], w.at);
        w.bytes(kEpilogue); // back to runCached
    }
    _bodyStart = _used = (size_t(w.at - _base) + 15) & ~size_t(15);
    _coldStart = _coldUsed = _size / 2;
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
    _coldUsed = _coldStart;
    _dataUsed = 0;
    ++_generation;
    for (Entry &e : _index)
        e.code = 0;
}

void Jit::setEntry(uint32_t slot, uint32_t start, uint32_t epoch, const uint8_t *code, uint32_t count) {
    _index[slot] = {start, epoch, code ? uint32_t(code - _base) : 0u, count};
}

} // namespace reluva::x86
