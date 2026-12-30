// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/jit.h"

// The x86-64 back end; AArch64's is jit_arm64.cpp. reset() and setEntry()
// are both's.

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

#if defined(_WIN64) && (defined(_M_X64) || defined(__x86_64__))
#define RELUVA_JIT_WINDOWS 1
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <intrin.h>
#elif (defined(__linux__) || defined(__APPLE__)) && defined(__x86_64__)
// The System V calling convention, mmap and DWARF's unwinding, on Linux
// and on macOS (Intel, or Rosetta 2 on Apple's processors).
#define RELUVA_JIT_SYSV 1
#if defined(__APPLE__)
#define RELUVA_JIT_MACOS 1
#include <sys/sysctl.h>
#endif
#include <cpuid.h>
#include <sys/mman.h>
extern "C" void __register_frame(void *);
extern "C" void __deregister_frame(void *);
#endif

namespace reluva::x86 {

#if !defined(RELUVA_JIT_ARM64)

namespace {

constexpr size_t kBufferSize = size_t(32) << 20;
constexpr size_t kDataSize = size_t(16) << 20;
// The frame: push rbx, push r12, push r13, sub rsp 32 (rsp 16-aligned at
// the calls, and their argument space).
constexpr uint8_t kPrologue[] = {0x53, 0x41, 0x54, 0x41, 0x55, 0x48, 0x83, 0xec, 0x20};
// add rsp 32, pop r13, pop r12, pop rbx, ret.
constexpr uint8_t kEpilogue[] = {0x48, 0x83, 0xc4, 0x20, 0x41, 0x5d, 0x41, 0x5c, 0x5b, 0xc3};
#if defined(RELUVA_JIT_WINDOWS)
constexpr uint8_t kFirstArgCpu[] = {0x48, 0x89, 0xd9};   // mov rcx, rbx
constexpr uint8_t kSecondArgImm64[] = {0x48, 0xba};      // mov rdx, imm64
constexpr uint8_t kSecondArgEax[] = {0x89, 0xc2};        // mov edx, eax
constexpr uint8_t kThirdArgImm32[] = {0x41, 0xb8};       // mov r8d, imm32
constexpr uint8_t kEntryTakeArgs[] = {0x48, 0x89, 0xcb}; // mov rbx, rcx
constexpr uint8_t kEntryJump[] = {0xff, 0xe2};           // jmp rdx
#else
constexpr uint8_t kFirstArgCpu[] = {0x48, 0x89, 0xdf};   // mov rdi, rbx
constexpr uint8_t kSecondArgImm64[] = {0x48, 0xbe};      // mov rsi, imm64
constexpr uint8_t kSecondArgEax[] = {0x89, 0xc6};        // mov esi, eax
constexpr uint8_t kThirdArgImm32[] = {0xba};             // mov edx, imm32
constexpr uint8_t kEntryTakeArgs[] = {0x48, 0x89, 0xfb}; // mov rbx, rdi
constexpr uint8_t kEntryJump[] = {0xff, 0xe6};           // jmp rsi
#endif

#if defined(RELUVA_JIT_WINDOWS) || defined(RELUVA_JIT_SYSV)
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
    const auto map = [size](void *hint) {
#if defined(RELUVA_JIT_MACOS)
        // A program signed with the hardened runtime may map code it writes
        // only with MAP_JIT (and its allow-jit entitlement); one without
        // takes either.
        void *p = mmap(hint, size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
        if (p != MAP_FAILED)
            return p;
#endif
        return mmap(hint, size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0);
    };
    for (uintptr_t d = step; d < (uintptr_t(1) << 30); d += step) {
        void *p = map(reinterpret_cast<void *>((here - d) & ~uintptr_t(0xfff)));
        if (p == MAP_FAILED)
            return nullptr;
        const intptr_t off = intptr_t(reinterpret_cast<uintptr_t>(p) - here);
        if (off > -(intptr_t(1) << 31) + intptr_t(size) && off < (intptr_t(1) << 31) - intptr_t(size))
            return static_cast<uint8_t *>(p);
        munmap(p, size); // the hint not taken: further off, try again
    }
    void *p = map(nullptr);
    return p == MAP_FAILED ? nullptr : static_cast<uint8_t *>(p);
#endif
}

#if defined(RELUVA_JIT_SYSV)
// The .eh_frame's CIE, its length and ID with it: the FDE follows.
constexpr size_t kCieBytes = 20;

// What __register_frame takes: libgcc's (Linux) a whole .eh_frame, from its
// first CIE; macOS's libunwind one FDE.
void *unwindEntry(uint8_t *frame) {
#if defined(RELUVA_JIT_MACOS)
    return frame + kCieBytes;
#else
    return frame;
#endif
}
#endif

void release(uint8_t *p, size_t size) {
#if defined(RELUVA_JIT_WINDOWS)
    (void)size;
    VirtualFree(p, 0, MEM_RELEASE);
#else
    munmap(p, size);
#endif
}
#endif

// Writes x86-64 code. The registers it uses: eax, ecx, edx (scratch), rbx
// (the Cpu), r12 (memory), r13 (the pages' marks), r11 (far calls).
struct Emitter {
    uint8_t *at;
    void bytes(const uint8_t *b, size_t n) {
        std::memcpy(at, b, n);
        at += n;
    }
    template<size_t N>
    void bytes(const uint8_t (&b)[N]) {
        bytes(b, N);
    }
    void u8(uint8_t v) { *at++ = v; }
    void u32(uint32_t v) {
        std::memcpy(at, &v, 4);
        at += 4;
    }
    void u64(uint64_t v) {
        std::memcpy(at, &v, 8);
        at += 8;
    }
    // op [rbx + disp32] with ModRM's reg field `r`.
    void rbx(std::initializer_list<uint8_t> op, int r, size_t disp) {
        for (uint8_t b : op)
            u8(b);
        u8(uint8_t(0x83 | r << 3));
        u32(uint32_t(disp));
    }
    // A rel32 jump or call's offset, written later.
    uint8_t *rel32() {
        uint8_t *p = at;
        u32(0);
        return p;
    }
    static void patch(uint8_t *field, const uint8_t *target) {
        const int32_t rel = int32_t(target - (field + 4));
        std::memcpy(field, &rel, 4);
    }
    void call(const void *fn) {
        const intptr_t rel = intptr_t(reinterpret_cast<uintptr_t>(fn)) - intptr_t(reinterpret_cast<uintptr_t>(at + 5));
        if (rel >= INT32_MIN && rel <= INT32_MAX) {
            u8(0xe8), u32(uint32_t(int32_t(rel)));
        } else {
            u8(0x49), u8(0xbb), u64(reinterpret_cast<uint64_t>(fn)); // mov r11, fn
            u8(0x41), u8(0xff), u8(0xd3);                            // call r11
        }
    }
};

enum : int { kEax = 0, kEcx = 1, kEdx = 2 };

} // namespace

bool Jit::flagsOps() {
#if defined(RELUVA_JIT_WINDOWS)
    int r[4];
    __cpuid(r, int(0x80000000));
    if (unsigned(r[0]) < 0x80000001u)
        return false;
    __cpuid(r, int(0x80000001));
    return r[2] & 1;
#elif defined(RELUVA_JIT_SYSV)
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

bool Jit::translated() {
#if defined(RELUVA_JIT_MACOS)
    // Apple's "About the Rosetta translation environment": 1 translated, 0
    // native; without the name (an older macOS), native.
    int value = 0;
    size_t size = sizeof(value);
    return sysctlbyname("sysctl.proc_translated", &value, &size, nullptr, 0) == 0 && value == 1;
#else
    return false;
#endif
}

bool Jit::simdArithmetic() {
    // Under Rosetta 2 the SIMD loop's made code, its MXCSR switched to the
    // guest's modes and back around each run of arithmetic, took 18 times
    // the loop's time (x86-bench on CI's Apple M1).
    if (translated())
        return false;
    // MXCSR_MASK, at 28 in FXSAVE's area; 0 there means the default,
    // without DAZ (SDM vol. 1, 11.6.6).
    alignas(16) uint8_t area[512] = {};
#if defined(RELUVA_JIT_WINDOWS)
    _fxsave(area);
#elif defined(RELUVA_JIT_SYSV)
    asm volatile("fxsave %0" : "=m"(area));
#else
    return false;
#endif
    uint32_t mask;
    std::memcpy(&mask, area + 28, 4);
    return (mask & 0x40) != 0;
}

bool Jit::supported() {
#if defined(RELUVA_JIT_WINDOWS) || defined(RELUVA_JIT_SYSV)
    return true;
#else
    return false;
#endif
}

Jit::Jit(const Layout &layout) : _layout(layout), _index(size_t(layout.blockMask) + 1), _data(kDataSize) {
#if defined(RELUVA_JIT_WINDOWS) || defined(RELUVA_JIT_SYSV)
    _base = allocate(kBufferSize);
    if (!_base)
        return;
    _size = kBufferSize;
    Emitter w{_base};
    [[maybe_unused]] size_t entryAt = 0;
#if defined(RELUVA_JIT_WINDOWS)
    // UNWIND_INFO: version 1; a 9-byte prologue; four codes, last first: at
    // 9 UWOP_ALLOC_SMALL 32, at 5 UWOP_PUSH_NONVOL r13, at 3 r12, at 1 rbx.
    const uint8_t info[] = {0x01, 0x09, 0x04, 0x00, 0x09, 0x32, 0x05, 0xd0, 0x03, 0xc0, 0x01, 0x30};
    w.bytes(info);
    entryAt = 16;
    w.at = _base + entryAt;
#else
    // .eh_frame: a CIE (return address at the CFA - 8, the CFA rsp + 8 on
    // entry) and an FDE for the whole buffer: the pushes (rbx, r12, r13
    // each below the last) and sub rsp 32 leave the CFA at rsp + 64.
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
    static_assert(4 + 4 + sizeof cie == kCieBytes, "unwindEntry's FDE");
    const size_t fdeAt = eh.size();
    const uint8_t fde[] = {0x41, 0x0e, 0x10, 0x83, 0x02,  // push rbx
                           0x42, 0x0e, 0x18, 0x8c, 0x03,  // push r12
                           0x42, 0x0e, 0x20, 0x8d, 0x04,  // push r13
                           0x44, 0x0e, 0x40, 0x00, 0x00}; // sub rsp 32
    u32(4 + 16 + sizeof fde);
    u32(uint32_t(fdeAt + 4)); // back to the CIE, from this field
    u64(reinterpret_cast<uint64_t>(_base));
    u64(kBufferSize);
    eh.insert(eh.end(), fde, fde + sizeof fde);
    u32(0); // the end
    uint8_t *frame = new uint8_t[eh.size()];
    std::memcpy(frame, eh.data(), eh.size());
    __register_frame(unwindEntry(frame));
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
        w.rbx({0x8b}, kEax, L.eip);                     // mov eax, [eip]
        w.rbx({0x3b}, kEax, L.runReturn), exitIf(0x84); // cmp eax, [return]; je exit
        w.u8(0x3d), w.u32(L.nativeBase);                // cmp eax, natives
        w.u8(0x0f), w.u8(0x83);                         // jae native
        uint8_t *toNative = w.rel32();
        w.rbx({0x3b}, kEax, L.runNative), exitIf(0x83);  // cmp eax, [natives]; jae exit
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
        // The block counted: its entries (the code's header), count, start.
        w.u8(0x4c), w.u8(0x8b), w.u8(0x41), w.u8(0xf0); // mov r8, [rcx - 16]
        w.rbx({0x4c, 0x89}, 0, L.countingOps);          // mov [counting ops], r8
        w.rbx({0x44, 0x89}, 3, L.countingCount);        // mov [counting count], r11d
        w.rbx({0x89}, kEax, L.countingStart);           // mov [counting start], eax
        // A link that missed (r10): it goes here from now, in this epoch.
        w.u8(0x4d), w.u8(0x85), w.u8(0xd2);          // test r10, r10
        w.u8(0x74), w.u8(17);                        // jz past
        w.rbx({0x8b}, kEdx, L.epoch);                // mov edx, [codeEpoch]   (6)
        w.u8(0x41), w.u8(0x89), w.u8(0x12);          // mov [r10], edx         (3)
        w.u8(0x41), w.u8(0x89), w.u8(0x42), w.u8(4); // mov [r10 + 4], eax     (4)
        w.u8(0x49), w.u8(0x89), w.u8(0x4a), w.u8(8); // mov [r10 + 8], rcx     (4)
        w.u8(0xff), w.u8(0xe1);                      // jmp rcx
        // A native: called (the return address is here, in the part of the
        // buffer reset() keeps), then on to the next block, or out.
        Emitter::patch(toNative, w.at);
        w.bytes(kFirstArgCpu);
        w.call(reinterpret_cast<const void *>(L.callNative));
        w.u8(0x85), w.u8(0xc0), exitIf(0x84); // test eax, eax; jz exit
        // A native returns as no RET does: the call to it (or to a stub
        // that jumps to it) is taken off the returns if it's on top.
        w.u8(0x48), w.u8(0xb8), w.u64(reinterpret_cast<uint64_t>(&_returns)); // mov rax, returns
        w.u8(0x8b), w.u8(0x08);                                               // mov ecx, [rax]: top
        w.u8(0x89), w.u8(0xca);                                               // mov edx, ecx
        w.u8(0xc1), w.u8(0xe2), w.u8(4);                                      // shl edx, 4
        w.rbx({0x44, 0x8b}, 0, L.eip);                                        // mov r8d, [eip]
        w.u8(0x44), w.u8(0x39), w.u8(0x44), w.u8(0x10), w.u8(16);             // cmp [rax + rdx + 16], r8d
        w.u8(0x75), w.u8(7);                                                  // jne past
        w.u8(0xff), w.u8(0xc9);                                               // dec ecx (2)
        w.u8(0x83), w.u8(0xe1), w.u8(kReturns - 1);                           // and ecx, mask (3)
        w.u8(0x89), w.u8(0x08);                                               // mov [rax], ecx (2)
        w.u8(0x45), w.u8(0x31), w.u8(0xd2);                                   // xor r10d, r10d: no link
        w.u8(0xe9), Emitter::patch(w.rel32(), _dispatch);                     // jmp dispatch
        for (int i = 0; i < n; ++i)
            Emitter::patch(exits[i], w.at);
        w.bytes(kEpilogue); // back to runCached
    }
    _bodyStart = _used = (size_t(w.at - _base) + 15) & ~size_t(15);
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
#elif defined(RELUVA_JIT_SYSV)
    if (_unwind) {
        __deregister_frame(unwindEntry(static_cast<uint8_t *>(_unwind)));
        delete[] static_cast<uint8_t *>(_unwind);
    }
#endif
#if defined(RELUVA_JIT_WINDOWS) || defined(RELUVA_JIT_SYSV)
    if (_base)
        release(_base, _size);
#endif
}

const uint8_t *Jit::compile(const Op *ops, int count, uint32_t end, const void *entries, size_t entrySize) {
    if (!_base)
        return nullptr;
    const size_t most = size_t(count) * 480 + 512;
    const size_t data = (size_t(count) * entrySize + 15) / 16 * 16 + 2 * sizeof(Link);
    if (_used + most > _size || _dataUsed + data > _data.size())
        return nullptr;
    const Layout &L = _layout;
    // The entries' copy, then the exits' links.
    uint8_t *copies = _data.data() + _dataUsed;
    std::memcpy(copies, entries, size_t(count) * entrySize);
    Link *links = reinterpret_cast<Link *>(copies + (size_t(count) * entrySize + 15) / 16 * 16);
    links[0] = links[1] = Link{};
    _dataUsed += data;
    // The header, then the code.
    uint8_t *header = _base + _used;
    const uint64_t copiesAt = reinterpret_cast<uint64_t>(copies);
    const uint64_t counted = uint64_t(uint32_t(count));
    std::memcpy(header, &copiesAt, 8);
    std::memcpy(header + 8, &counted, 8);
    uint8_t *code = header + 16;
    Emitter w{code};
    auto regAt = [&](int r) { return L.reg + 4 * size_t(r); };
    // A register of `size` bytes' place: AL..BL the low bytes, AH..BH the next.
    auto reg8At = [&](int r) { return L.reg + 4 * size_t(r & 3) + size_t(r >> 2); };
    auto loadReg = [&](int dst, int r, int size) { // dst <- the register (zero-extended)
        if (size == 4)
            w.rbx({0x8b}, dst, regAt(r));
        else if (size == 2)
            w.rbx({0x0f, 0xb7}, dst, regAt(r));
        else
            w.rbx({0x0f, 0xb6}, dst, reg8At(r));
    };
    auto storeReg = [&](int r, int src, int size) { // the register <- src
        if (size == 4)
            w.rbx({0x89}, src, regAt(r));
        else if (size == 2)
            w.rbx({0x66, 0x89}, src, regAt(r));
        else
            w.rbx({0x88}, src, reg8At(r)); // src's low byte: al, cl or dl
    };
    // eax <- the memory operand's address, as CachedOps::address (LEA's
    // leaves FS's base out, as CachedOps::lea does).
    auto address = [&](const Op &o, bool withFs = true) {
        w.u8(0xb8), w.u32(o.disp); // mov eax, disp
        if (o.base >= 0)
            w.rbx({0x03}, kEax, regAt(o.base)); // add eax, [base]
        if (o.index >= 0) {
            w.rbx({0x8b}, kEcx, regAt(o.index)); // mov ecx, [index]
            if (o.scale)
                w.u8(0xc1), w.u8(0xe1), w.u8(o.scale); // shl ecx, scale
            w.u8(0x01), w.u8(0xc8);                    // add eax, ecx
        }
        if (o.fs && withFs)
            w.rbx({0x03}, kEax, L.fsBase); // add eax, [fsBase]
    };
    // Faults to make after the block: where to jump from, the instruction,
    // and the access's size, with kWriting for a store.
    struct Fault {
        uint8_t *from;
        const Op *op;
        uint32_t access;
    };
    struct Mark {
        uint8_t *from;
        uint8_t *back;
    };
    Fault faults[64];
    Mark marks[64];
    int nFaults = 0;
    int nMarks = 0;
    // Cpu::valid(eax, size), else the fault: lea ecx, [rax - low];
    // cmp ecx, span - size; ja fault.
    auto check = [&](const Op &o, int size, uint32_t writing) {
        w.u8(0x8d), w.u8(0x88), w.u32(0u - L.low);
        w.u8(0x81), w.u8(0xf9), w.u32(L.span - uint32_t(size));
        w.u8(0x0f), w.u8(0x87);
        faults[nFaults++] = {w.rel32(), &o, uint32_t(size) | writing};
    };
    auto load = [&](const Op &o, int dst, int size) { // dst <- memory at eax
        check(o, size, 0);
        if (size == 4)
            w.u8(0x41), w.u8(0x8b), w.u8(uint8_t(0x04 | dst << 3)), w.u8(0x04); // mov dst, [r12 + rax]
        else
            w.u8(0x41), w.u8(0x0f), w.u8(size == 2 ? 0xb7 : 0xb6), w.u8(uint8_t(0x04 | dst << 3)), w.u8(0x04); // movzx
    };
    auto store = [&](const Op &o, int src, int size) { // memory at eax <- src (ecx is taken)
        check(o, size, kWriting);
        // Cpu::notePageWrite: mov ecx, eax; shr ecx, 12; cmp byte [r13 + rcx], 0; jne mark.
        w.u8(0x89), w.u8(0xc1);
        w.u8(0xc1), w.u8(0xe9), w.u8(12);
        w.u8(0x41), w.u8(0x80), w.u8(0x7c), w.u8(0x0d), w.u8(0x00), w.u8(0x00);
        w.u8(0x0f), w.u8(0x85);
        uint8_t *from = w.rel32();
        marks[nMarks++] = {from, w.at};
        if (size == 2)
            w.u8(0x66);
        if (size == 1)
            w.u8(0x41), w.u8(0x88), w.u8(uint8_t(0x04 | src << 3)), w.u8(0x04);
        else
            w.u8(0x41), w.u8(0x89), w.u8(uint8_t(0x04 | src << 3)), w.u8(0x04); // mov [r12 + rax], src
    };
    auto storeImm32 = [&](size_t disp, uint32_t v) { // mov dword [rbx + disp], v
        w.u8(0xc7), w.u8(0x83), w.u32(uint32_t(disp)), w.u32(v);
    };
    // Whether the flags an instruction sets are read: by a later one in the
    // block before one sets them all (moves and the like leave them), or
    // after the block. INC and DEC keep CF, so they read it; ADC and SBB
    // read it; a shift by CL keeps them all for a count of 0; a handler
    // may read any.
    auto flagsRead = [&](int i) {
        for (int j = i + 1; j < count; ++j) {
            const Op &n = ops[j];
            switch (n.kind) {
            case Kind::kMovRegRm:
            case Kind::kMovRmReg:
            case Kind::kMovRmImm:
            case Kind::kMovRegImm:
            case Kind::kLea:
            case Kind::kPushReg:
            case Kind::kPushImm:
            case Kind::kPopReg:
            case Kind::kFLoad:
            case Kind::kFLoadInt:
            case Kind::kFLoadSt:
            case Kind::kFStore:
            case Kind::kFStoreSt:
            case Kind::kFArith:
            case Kind::kFArithSt0:
            case Kind::kFArithSti:
            case Kind::kFxch:
            case Kind::kFCom:
            case Kind::kFnstswAx:
            case Kind::kMovExtend:
            case Kind::kLeave:
            case Kind::kCdq:
            case Kind::kFchs:
            case Kind::kFabs:
                continue;
            case Kind::kAlu: // all but ADC and SBB (CF in), INC and DEC (CF kept) and by CL set them all
                return n.alu == 2 || n.alu == 3 || n.alu == 9 || n.alu == 10 || n.form == 4;
            default:
                return true;
            }
        }
        return true;
    };
    // r8d <- the register (zero-extended).
    auto loadR8 = [&](int r, int size) {
        if (size == 4)
            w.rbx({0x44, 0x8b}, 0, regAt(r));
        else if (size == 2)
            w.rbx({0x44, 0x0f, 0xb7}, 0, regAt(r));
        else
            w.rbx({0x44, 0x0f, 0xb6}, 0, reg8At(r));
    };
    // The flags the host's last operation set, into eflags: those in
    // `take` of LAHF's (SF ZF AF PF CF), OF if `of`, the rest of `clear`
    // cleared. eax and ecx go.
    auto mergeFlags = [&](uint32_t take, uint32_t clear) {
        w.u8(0x41), w.u8(0x0f), w.u8(0x90), w.u8(0xc1); // seto r9b
        w.u8(0x9f);                                     // lahf
        w.u8(0x0f), w.u8(0xb6), w.u8(0xcc);             // movzx ecx, ah
        w.u8(0x81), w.u8(0xe1), w.u32(take);            // and ecx, take
        w.u8(0x45), w.u8(0x0f), w.u8(0xb6), w.u8(0xc9); // movzx r9d, r9b
        w.u8(0x41), w.u8(0xc1), w.u8(0xe1), w.u8(11);   // shl r9d, 11
        w.u8(0x44), w.u8(0x09), w.u8(0xc9);             // or ecx, r9d
        w.rbx({0x8b}, kEax, L.eflags);                  // mov eax, [eflags]
        w.u8(0x25), w.u32(~clear);                      // and eax, ~clear
        w.u8(0x09), w.u8(0xc8);                         // or eax, ecx
        w.rbx({0x89}, kEax, L.eflags);                  // mov [eflags], eax
    };
    auto pushValue = [&](const Op &o) { // Cpu::push of edx: ESP down, then the store
        w.rbx({0x8b}, kEax, regAt(4));
        w.u8(0x83), w.u8(0xe8), w.u8(4);
        w.rbx({0x89}, kEax, regAt(4));
        store(o, kEdx, 4);
    };
    // The x87 unit. st(i) is regs[(top + i) & 7]: its index into ecx (st(0))
    // or edx (st(i)), and xmm0 or xmm1 to or from [rbx + index*8 + regs].
    auto st0Index = [&] { w.rbx({0x0f, 0xb6}, kEcx, L.fpuTop); }; // movzx ecx, byte [top]
    auto stIndex = [&](int i) {                                   // edx <- (ecx + i) & 7
        w.u8(0x8d), w.u8(0x51), w.u8(uint8_t(i));                 // lea edx, [rcx + i]
        w.u8(0x83), w.u8(0xe2), w.u8(7);                          // and edx, 7
    };
    // movsd: `op` 0x10 load, 0x11 store; xmm `x`; index register `idx` (ecx 1, edx 2).
    auto fpuReg = [&](uint8_t op, int x, int idx) {
        w.u8(0xf2), w.u8(0x0f), w.u8(op), w.u8(uint8_t(0x84 | x << 3)), w.u8(uint8_t(0xc3 | idx << 3));
        w.u32(uint32_t(L.fpuRegs));
    };
    auto round = [&] { // Cpu::fpuRound on xmm0: through float when precision control is 0
        w.u8(0x66), w.u8(0xf7), w.u8(0x83), w.u32(uint32_t(L.fpuControl)), w.u8(0x00),
            w.u8(0x03);                                 // test word [control], 0x300
        w.u8(0x75), w.u8(8);                            // jnz past
        w.u8(0xf2), w.u8(0x0f), w.u8(0x5a), w.u8(0xc0); // cvtsd2ss xmm0, xmm0
        w.u8(0xf3), w.u8(0x0f), w.u8(0x5a), w.u8(0xc0); // cvtss2sd xmm0, xmm0
    };
    // xmm0 <- xmm0 op xmm1, for arith's R (0 ADD, 1 MUL, 4 SUB, 5 SUBR, 6 DIV, 7 DIVR).
    auto fpuOp = [&](int r) {
        static constexpr uint8_t kOp[8] = {0x58, 0x59, 0, 0, 0x5c, 0x5c, 0x5e, 0x5e};
        if (r == 5 || r == 7) {                               // y op x
            w.u8(0xf2), w.u8(0x0f), w.u8(kOp[r]), w.u8(0xc8); // op xmm1, xmm0
            w.u8(0x66), w.u8(0x0f), w.u8(0x28), w.u8(0xc1);   // movapd xmm0, xmm1
        } else
            w.u8(0xf2), w.u8(0x0f), w.u8(kOp[r]), w.u8(0xc1); // op xmm0, xmm1
        round();
    };
    // xmm `x` <- the memory operand as a double (Cpu's loadReal: a double
    // as two 32-bit loads, or a float widened).
    auto loadRealTo = [&](const Op &o, int x) {
        address(o);
        load(o, kEdx, 4);
        w.u8(0x66), w.u8(0x0f), w.u8(0x6e), w.u8(uint8_t(0xc2 | x << 3)); // movd xmm(x), edx
        if (o.size == 8) {
            w.u8(0x83), w.u8(0xc0), w.u8(4); // add eax, 4
            load(o, kEdx, 4);
            w.u8(0x66), w.u8(0x0f), w.u8(0x6e), w.u8(0xd2);                   // movd xmm2, edx
            w.u8(0x66), w.u8(0x0f), w.u8(0x62), w.u8(uint8_t(0xc2 | x << 3)); // punpckldq xmm(x), xmm2
        } else
            w.u8(0xf3), w.u8(0x0f), w.u8(0x5a), w.u8(uint8_t(0xc0 | x << 3 | x)); // cvtss2sd
    };
    auto push = [&] { // Cpu::fpuPush of xmm0: top down, the register, its tag cleared
        st0Index();
        w.u8(0xff), w.u8(0xc9);          // dec ecx
        w.u8(0x83), w.u8(0xe1), w.u8(7); // and ecx, 7
        w.rbx({0x88}, kEcx, L.fpuTop);   // mov [top], cl
        fpuReg(0x11, 0, kEcx);
        w.rbx({0x0f, 0xb6}, kEax, L.fpuTags); // movzx eax, byte [tags]
        w.u8(0x0f), w.u8(0xb3), w.u8(0xc8);   // btr eax, ecx
        w.rbx({0x88}, kEax, L.fpuTags);
    };
    auto pop = [&] { // Cpu::fpuPop (ecx st(0)'s index): its tag set, top up
        w.rbx({0x0f, 0xb6}, kEax, L.fpuTags);
        w.u8(0x0f), w.u8(0xab), w.u8(0xc8); // bts eax, ecx
        w.rbx({0x88}, kEax, L.fpuTags);
        w.u8(0xff), w.u8(0xc1); // inc ecx
        w.u8(0x83), w.u8(0xe1), w.u8(7);
        w.rbx({0x88}, kEcx, L.fpuTop);
    };
    // condition<cc>'s test of eflags: the host's ZF clear where it holds,
    // set where it doesn't, for an even cc (the odd ones the other way).
    auto conditionTest = [&](uint8_t cc) {
        w.rbx({0x8b}, kEax, L.eflags); // mov eax, [eflags]
        static constexpr uint32_t kMask[6] = {0x800, 0x1, 0x40, 0x41, 0x80, 0x4};
        const int c = cc >> 1;
        if (c < 6) {
            w.u8(0xa9), w.u32(kMask[c]); // test eax, mask
        } else {
            w.u8(0x89), w.u8(0xc1);          // mov ecx, eax
            w.u8(0xc1), w.u8(0xe9), w.u8(4); // shr ecx, 4: OF to SF's place
            w.u8(0x31), w.u8(0xc1);          // xor ecx, eax: SF != OF
            if (c == 7) {
                w.u8(0xd1), w.u8(0xe0); // shl eax, 1: ZF to SF's place
                w.u8(0x09), w.u8(0xc1); // or ecx, eax
            }
            w.u8(0xf7), w.u8(0xc1), w.u32(0x80); // test ecx, 0x80
        }
    };
    // SIMD (Kind::kSimd). While the host's MXCSR has the guest's modes in
    // it (rounding, FZ, DAZ; every exception masked), `guest`: from the
    // first arithmetic to before what isn't SIMD, or a handler is called.
    // The host's own is kept meanwhile, and the flags raised go into the
    // guest's when it's put back, so neither sees the other's.
    bool guest = false;
    // Both in edx: eax may hold a memory operand's address.
    auto enterGuest = [&] {
        w.rbx({0x0f, 0xae}, 3, L.hostMxcsr);    // stmxcsr [hostMxcsr]
        w.rbx({0x8b}, kEdx, L.mxcsr);           // mov edx, [mxcsr]
        w.u8(0x81), w.u8(0xe2), w.u32(0xffc0);  // and edx, 0xffc0: the modes and masks
        w.u8(0x81), w.u8(0xca), w.u32(0x1f80);  // or edx, 0x1f80: every exception masked
        w.rbx({0x89}, kEdx, L.mxcsrScratch);    // mov [scratch], edx
        w.rbx({0x0f, 0xae}, 2, L.mxcsrScratch); // ldmxcsr [scratch]
    };
    auto leaveGuest = [&] {
        w.rbx({0x0f, 0xae}, 3, L.mxcsrScratch); // stmxcsr [scratch]
        w.rbx({0x8b}, kEdx, L.mxcsrScratch);    // mov edx, [scratch]
        w.u8(0x83), w.u8(0xe2), w.u8(0x3f);     // and edx, 0x3f: the flags
        w.rbx({0x09}, kEdx, L.mxcsr);           // or [mxcsr], edx
        w.rbx({0x0f, 0xae}, 2, L.hostMxcsr);    // ldmxcsr [hostMxcsr]
    };
    // A host SSE instruction: its prefix (0 none), 0f, `op`, on xmm `x` and
    // [rbx + disp] or [r12 + rax].
    auto sseRbx = [&](uint8_t prefix, uint8_t op, int x, size_t disp) {
        if (prefix)
            w.u8(prefix);
        w.rbx({0x0f, op}, x, disp);
    };
    auto sseMemory = [&](uint8_t prefix, uint8_t op, int x) {
        if (prefix)
            w.u8(prefix);
        w.u8(0x41), w.u8(0x0f), w.u8(op), w.u8(uint8_t(0x04 | x << 3)), w.u8(0x04);
    };
    auto xmmAt = [&](int r) { return L.xmm + 16 * size_t(r); };
    auto mmAt = [&](int r) { return L.fpuMm + 8 * size_t(r); };
    bool eipSet = false; // by the last: a handler sets it
    for (int i = 0; i < count; ++i) {
        const Op &o = ops[i];
        eipSet = false;
        if (guest && o.kind != Kind::kSimd) {
            leaveGuest();
            guest = false;
        }
        switch (o.kind) {
        case Kind::kAlu: {
            const int size = o.size;
            const bool test = o.alu == 8;
            const bool incDec = o.alu >= 9;
            const bool writes = o.alu != 7 && !test;
            const bool memA = o.mem && (o.form == 0 || o.form >= 3);
            // The first operand into edx (its address kept in r10d), the
            // second into r8d or the immediate.
            if (memA) {
                address(o);
                load(o, kEdx, size);
                w.u8(0x41), w.u8(0x89), w.u8(0xc2); // mov r10d, eax
            } else if (o.form == 2)
                loadReg(kEdx, 0, size);
            else
                loadReg(kEdx, o.form == 1 ? o.reg : o.rm, size);
            if (o.form == 0)
                loadR8(o.reg, size);
            else if (o.form == 1) {
                if (o.mem) {
                    address(o);
                    check(o, size, 0);
                    if (size == 4)
                        w.u8(0x45), w.u8(0x8b), w.u8(0x04), w.u8(0x04); // mov r8d, [r12 + rax]
                    else                                                // movzx r8d, byte or word [r12 + rax]
                        w.u8(0x45), w.u8(0x0f), w.u8(size == 2 ? 0xb7 : 0xb6), w.u8(0x04), w.u8(0x04);
                } else
                    loadR8(o.rm, size);
            }
            if (o.alu == 2 || o.alu == 3)
                w.rbx({0x0f, 0xba}, 4, L.eflags), w.u8(0); // bt dword [eflags], 0: CF in
            if (o.alu >= 11) {
                // Cpu::shift's SHL, SHR and SAR by 1 to 31: CF, ZF, SF and PF
                // the host's; AF cleared; OF as shift has it, SF ^ CF (SHL),
                // the value's top bit before (SHR), clear (SAR).
                // By CL: its count & 31, and with none, as Cpu::shift has
                // it, the value stored back unchanged and the flags kept.
                uint8_t *none = nullptr;
                if (o.form == 4) {
                    w.rbx({0x8b}, kEcx, regAt(1));    // mov ecx, [ecx]
                    w.u8(0x83), w.u8(0xe1), w.u8(31); // and ecx, 31
                    w.u8(0x0f), w.u8(0x84);
                    none = w.rel32(); // jz none
                }
                w.u8(0x41), w.u8(0x89), w.u8(0xd3); // mov r11d, edx: the value before
                static constexpr uint8_t kShift[3] = {0xe2, 0xea, 0xfa};
                if (o.form == 4)
                    w.u8(0xd3), w.u8(kShift[o.alu - 11]); // shl/shr/sar edx, cl
                else
                    w.u8(0xc1), w.u8(kShift[o.alu - 11]), w.u8(uint8_t(o.imm)); // shl/shr/sar edx, imm
                if (flagsRead(i)) {
                    w.u8(0x9f);                          // lahf
                    w.u8(0x0f), w.u8(0xb6), w.u8(0xcc);  // movzx ecx, ah
                    w.u8(0x81), w.u8(0xe1), w.u32(0xc5); // and ecx, SF ZF PF CF
                    if (o.alu == 11) {
                        w.u8(0x89), w.u8(0xc8);           // mov eax, ecx
                        w.u8(0xc1), w.u8(0xe8), w.u8(7);  // shr eax, 7: SF to bit 0
                        w.u8(0x31), w.u8(0xc8);           // xor eax, ecx
                        w.u8(0x83), w.u8(0xe0), w.u8(1);  // and eax, 1
                        w.u8(0xc1), w.u8(0xe0), w.u8(11); // shl eax, 11
                        w.u8(0x09), w.u8(0xc1);           // or ecx, eax
                    } else if (o.alu == 12) {
                        w.u8(0x44), w.u8(0x89), w.u8(0xd8); // mov eax, r11d
                        w.u8(0xc1), w.u8(0xe8), w.u8(31);   // shr eax, 31
                        w.u8(0xc1), w.u8(0xe0), w.u8(11);   // shl eax, 11
                        w.u8(0x09), w.u8(0xc1);             // or ecx, eax
                    }
                    w.rbx({0x8b}, kEax, L.eflags);
                    w.u8(0x25), w.u32(~0x8d5u);
                    w.u8(0x09), w.u8(0xc8);
                    w.rbx({0x89}, kEax, L.eflags);
                }
                if (none)
                    Emitter::patch(none, w.at);
                if (memA) {
                    w.u8(0x44), w.u8(0x89), w.u8(0xd0); // mov eax, r10d
                    store(o, kEdx, 4);
                } else
                    storeReg(o.rm, kEdx, 4);
                break;
            }
            if (size == 2)
                w.u8(0x66); // the operation on dx (and r8w, or an imm16)
            if (incDec) {
                w.u8(size == 1 ? 0xfe : 0xff), w.u8(o.alu == 9 ? 0xc2 : 0xca); // inc/dec edx, dx or dl
            } else if (o.form >= 2) {
                if (test)
                    w.u8(size == 1 ? 0xf6 : 0xf7), w.u8(0xc2); // test edx, imm
                else
                    w.u8(size == 1 ? 0x80 : 0x81), w.u8(uint8_t(0xc2 | o.alu << 3)); // op edx, imm
                if (size == 4)
                    w.u32(o.imm);
                else if (size == 2)
                    w.u8(uint8_t(o.imm)), w.u8(uint8_t(o.imm >> 8));
                else
                    w.u8(uint8_t(o.imm));
            } else {
                const uint8_t op = test ? 0x84 : uint8_t(o.alu << 3);
                w.u8(0x44), w.u8(uint8_t(op | (size == 1 ? 0 : 1))), w.u8(0xc2); // op edx, r8d (dx, r8w; dl, r8b)
            }
            if (flagsRead(i)) {
                if (incDec)
                    mergeFlags(0xd4, 0x8d4); // CF kept
                else if (o.alu == 1 || o.alu == 4 || o.alu == 6 || test)
                    mergeFlags(0xc5, 0x8d5); // AF cleared, as the interpreter has it
                else
                    mergeFlags(0xd5, 0x8d5);
            }
            if (writes) {
                if (memA) {
                    w.u8(0x44), w.u8(0x89), w.u8(0xd0); // mov eax, r10d
                    store(o, kEdx, size);
                } else
                    storeReg(o.form == 1 ? o.reg : o.form == 2 ? 0 : o.rm, kEdx, size);
            }
            break;
        }
        case Kind::kImul:
            // CachedOps::imul<4>: the product's low half, CF and OF where it
            // doesn't fit (the host's), the other flags kept.
            if (o.mem) {
                address(o);
                load(o, kEdx, 4);
            } else
                loadReg(kEdx, o.rm, 4);
            if (o.form) {
                w.u8(0x69), w.u8(0xd2), w.u32(o.imm); // imul edx, edx, imm
            } else {
                loadR8(o.reg, 4);
                w.u8(0x41), w.u8(0x0f), w.u8(0xaf), w.u8(0xd0); // imul edx, r8d
            }
            if (flagsRead(i)) {
                w.u8(0x0f), w.u8(0x90), w.u8(0xc1);   // seto cl
                w.u8(0x0f), w.u8(0xb6), w.u8(0xc9);   // movzx ecx, cl
                w.u8(0x69), w.u8(0xc9), w.u32(0x801); // imul ecx, ecx, CF | OF
                w.rbx({0x8b}, kEax, L.eflags);        // mov eax, [eflags]
                w.u8(0x25), w.u32(~0x801u);           // and eax, ~(CF | OF)
                w.u8(0x09), w.u8(0xc8);               // or eax, ecx
                w.rbx({0x89}, kEax, L.eflags);        // mov [eflags], eax
            }
            storeReg(o.reg, kEdx, 4);
            break;
        case Kind::kSetcc: // the condition into dl, as Jcc tests it, then the store
            conditionTest(o.cc);
            w.u8(0x0f), w.u8((o.cc & 1) ? 0x94 : 0x95), w.u8(0xc2); // setz/setnz dl
            if (o.mem) {
                address(o);
                store(o, kEdx, 1);
            } else
                storeReg(o.rm, kEdx, 1);
            break;
        case Kind::kMovExtend: {
            // movzx or movsx edx, byte or word: 0f b6, b7, be, bf.
            const uint8_t op = uint8_t((o.cc ? 0xbe : 0xb6) | (o.size == 2 ? 1 : 0));
            if (o.mem) {
                address(o);
                check(o, o.size, 0);
                w.u8(0x41), w.u8(0x0f), w.u8(op), w.u8(0x14), w.u8(0x04); // edx, [r12 + rax]
            } else
                w.rbx({0x0f, op}, kEdx, o.size == 2 ? regAt(o.rm) : reg8At(o.rm));
            storeReg(o.reg, kEdx, o.form);
            break;
        }
        case Kind::kLeave:
            // ESP <- EBP, then Cpu::pop into EBP: a fault leaves ESP so.
            w.rbx({0x8b}, kEax, regAt(5));
            w.rbx({0x89}, kEax, regAt(4));
            load(o, kEdx, 4);
            w.rbx({0x83}, 0, regAt(4)), w.u8(4); // add dword [esp], 4
            storeReg(5, kEdx, 4);
            break;
        case Kind::kCdq:
            w.rbx({0x8b}, kEax, regAt(0)); // mov eax, [eax]
            w.u8(0x99);                    // cdq
            storeReg(2, kEdx, 4);
            break;
        case Kind::kFchs:
        case Kind::kFabs:
            // st(0)'s sign flipped (xorpd) or cleared (andnpd), as negation
            // and std::fabs do, NaNs too.
            st0Index(), fpuReg(0x10, 0, kEcx);
            w.u8(0x48), w.u8(0xb8), w.u64(0x8000000000000000ull);       // mov rax, the sign
            w.u8(0x66), w.u8(0x48), w.u8(0x0f), w.u8(0x6e), w.u8(0xc8); // movq xmm1, rax
            if (o.kind == Kind::kFchs) {
                w.u8(0x66), w.u8(0x0f), w.u8(0x57), w.u8(0xc1); // xorpd xmm0, xmm1
                fpuReg(0x11, 0, kEcx);
            } else {
                w.u8(0x66), w.u8(0x0f), w.u8(0x55), w.u8(0xc8); // andnpd xmm1, xmm0
                fpuReg(0x11, 1, kEcx);
            }
            break;
        case Kind::kFLoad:
            loadRealTo(o, 0);
            push();
            break;
        case Kind::kFLoadInt:
            address(o);
            load(o, kEdx, 4);
            w.u8(0xf2), w.u8(0x0f), w.u8(0x2a), w.u8(0xc2); // cvtsi2sd xmm0, edx
            push();
            break;
        case Kind::kFLoadSt:
            st0Index(), stIndex(o.rm), fpuReg(0x10, 0, kEdx); // st(i), before the push
            push();
            break;
        case Kind::kFStore:
            // storeReal of st(0), popped first if it's to be (the address
            // doesn't depend on it, and neither faults).
            st0Index(), fpuReg(0x10, 0, kEcx);
            if (o.cc)
                pop();
            if (o.size == 8)
                w.u8(0x66), w.u8(0x48), w.u8(0x0f), w.u8(0x7e), w.u8(0xc2); // movq rdx, xmm0
            else {
                w.u8(0xf2), w.u8(0x0f), w.u8(0x5a), w.u8(0xc0); // cvtsd2ss xmm0, xmm0
                w.u8(0x66), w.u8(0x0f), w.u8(0x7e), w.u8(0xc2); // movd edx, xmm0
            }
            address(o);
            store(o, kEdx, 4);
            if (o.size == 8) {
                w.u8(0x48), w.u8(0xc1), w.u8(0xea), w.u8(32); // shr rdx, 32
                w.u8(0x83), w.u8(0xc0), w.u8(4);              // add eax, 4
                store(o, kEdx, 4);
            }
            break;
        case Kind::kFStoreSt:
            st0Index(), fpuReg(0x10, 0, kEcx);
            stIndex(o.rm), fpuReg(0x11, 0, kEdx);
            if (o.cc)
                pop();
            break;
        case Kind::kFxch:
            st0Index(), stIndex(o.rm);
            fpuReg(0x10, 0, kEcx), fpuReg(0x10, 1, kEdx);
            fpuReg(0x11, 1, kEcx), fpuReg(0x11, 0, kEdx);
            break;
        case Kind::kFArith:
            loadRealTo(o, 1);
            st0Index(), fpuReg(0x10, 0, kEcx);
            fpuOp(o.alu);
            fpuReg(0x11, 0, kEcx);
            break;
        case Kind::kFArithSt0:
            st0Index(), stIndex(o.rm);
            fpuReg(0x10, 0, kEcx), fpuReg(0x10, 1, kEdx);
            fpuOp(o.alu);
            fpuReg(0x11, 0, kEcx);
            break;
        case Kind::kFCom:
            // Cpu::fpuCompare into the status word: C0, C2, C3 where UCOMISD
            // sets CF, PF and ZF (all three unordered), C1 cleared; then pop
            // for FCOMP.
            if (o.mem)
                loadRealTo(o, 1);
            st0Index(), fpuReg(0x10, 0, kEcx);
            if (!o.mem)
                stIndex(o.rm), fpuReg(0x10, 1, kEdx);
            w.u8(0x66), w.u8(0x0f), w.u8(0x2e), w.u8(0xc1); // ucomisd xmm0, xmm1
            w.u8(0x9f);                                     // lahf
            w.u8(0x0f), w.u8(0xb6), w.u8(0xc4);             // movzx eax, ah
            w.u8(0x25), w.u32(0x45);                        // and eax, ZF PF CF
            w.u8(0xc1), w.u8(0xe0), w.u8(8);                // shl eax, 8: C3 C2 C0
            w.rbx({0x0f, 0xb7}, kEdx, L.fpuStatus);         // movzx edx, word [status]
            w.u8(0x81), w.u8(0xe2), w.u32(~0x4700u);        // and edx, ~(C3 C2 C1 C0)
            w.u8(0x09), w.u8(0xc2);                         // or edx, eax
            w.rbx({0x66, 0x89}, kEdx, L.fpuStatus);         // mov [status], dx
            if (o.cc)
                st0Index(), pop();
            break;
        case Kind::kFnstswAx:
            // AX <- (status & ~(7 << 11)) | top << 11.
            w.rbx({0x0f, 0xb7}, kEdx, L.fpuStatus);  // movzx edx, word [status]
            w.u8(0x81), w.u8(0xe2), w.u32(~0x3800u); // and edx, ~(7 << 11)
            w.rbx({0x0f, 0xb6}, kEcx, L.fpuTop);     // movzx ecx, byte [top]
            w.u8(0xc1), w.u8(0xe1), w.u8(11);        // shl ecx, 11
            w.u8(0x09), w.u8(0xca);                  // or edx, ecx
            w.rbx({0x66, 0x89}, kEdx, regAt(0));     // mov [eax], dx
            break;
        case Kind::kFArithSti: {
            static constexpr int kSwap[8] = {0, 1, 2, 3, 5, 4, 7, 6};
            st0Index(), stIndex(o.rm);
            fpuReg(0x10, 0, kEdx), fpuReg(0x10, 1, kEcx); // st(i) op st(0)
            fpuOp(kSwap[o.alu]);
            fpuReg(0x11, 0, kEdx);
            if (o.cc)
                pop();
            break;
        }
        case Kind::kJcc: {
            // condition<cc> on eflags: test it, then eip one way or the other.
            conditionTest(o.cc);
            const uint32_t after = o.start + o.length;
            w.u8(0xba), w.u32(after);                                           // mov edx, after
            w.u8(0x41), w.u8(0xb8), w.u32(after + o.imm);                       // mov r8d, target
            w.u8(0x41), w.u8(0x0f), w.u8((o.cc & 1) ? 0x44 : 0x45), w.u8(0xd0); // cmovz/cmovnz edx, r8d
            w.rbx({0x89}, kEdx, L.eip);
            storeImm32(L.start, o.start);
            eipSet = true;
            break;
        }
        case Kind::kJmp:
            storeImm32(L.eip, o.start + o.length + o.imm);
            storeImm32(L.start, o.start);
            eipSet = true;
            break;
        case Kind::kCallRel:
            w.u8(0xba), w.u32(o.start + o.length); // the return address
            pushValue(o);
            storeImm32(L.eip, o.start + o.length + o.imm);
            storeImm32(L.start, o.start);
            eipSet = true;
            break;
        case Kind::kJmpRm:
        case Kind::kCallRm:
            if (o.mem) {
                address(o);
                load(o, kEdx, 4);
            } else
                loadReg(kEdx, o.rm, 4);
            if (o.kind == Kind::kCallRm) {
                w.u8(0x41), w.u8(0x89), w.u8(0xd1);    // mov r9d, edx: the target
                w.u8(0xba), w.u32(o.start + o.length); // the return address
                pushValue(o);
                w.rbx({0x44, 0x89}, 1, L.eip); // mov [eip], r9d
            } else
                w.rbx({0x89}, kEdx, L.eip);
            storeImm32(L.start, o.start);
            eipSet = true;
            break;
        case Kind::kRet:
            // Cpu::pop, then ESP past the immediate.
            w.rbx({0x8b}, kEax, regAt(4));
            load(o, kEdx, 4);
            w.rbx({0x81}, 0, regAt(4)), w.u32(4 + o.imm); // add dword [esp], 4 + imm
            w.rbx({0x89}, kEdx, L.eip);
            storeImm32(L.start, o.start);
            eipSet = true;
            break;
        case Kind::kMovRegRm:
            if (o.mem) {
                address(o);
                load(o, kEdx, o.size);
            } else
                loadReg(kEdx, o.rm, o.size);
            storeReg(o.reg, kEdx, o.size);
            break;
        case Kind::kMovRmReg:
            loadReg(kEdx, o.reg, o.size);
            if (o.mem) {
                address(o);
                store(o, kEdx, o.size);
            } else
                storeReg(o.rm, kEdx, o.size);
            break;
        case Kind::kMovRmImm:
            w.u8(0xba), w.u32(o.imm); // mov edx, imm
            if (o.mem) {
                address(o);
                store(o, kEdx, o.size);
            } else
                storeReg(o.rm, kEdx, o.size);
            break;
        case Kind::kMovRegImm:
            if (o.size == 1)
                w.u8(0xc6), w.u8(0x83), w.u32(uint32_t(reg8At(o.rm))), w.u8(uint8_t(o.imm)); // mov byte [rbx + d], imm
            else
                storeImm32(regAt(o.rm), o.imm);
            break;
        case Kind::kLea:
            address(o, false);
            storeReg(o.reg, kEax, 4);
            break;
        case Kind::kPushReg:
        case Kind::kPushImm:
            // Cpu::push: the value first, then ESP down, then the store.
            if (o.kind == Kind::kPushReg)
                loadReg(kEdx, o.rm, 4);
            else
                w.u8(0xba), w.u32(o.imm);
            w.rbx({0x8b}, kEax, regAt(4));   // mov eax, [esp]
            w.u8(0x83), w.u8(0xe8), w.u8(4); // sub eax, 4
            w.rbx({0x89}, kEax, regAt(4));   // mov [esp], eax
            store(o, kEdx, 4);
            break;
        case Kind::kPopReg:
            // Cpu::pop: the load, then ESP up, then the register.
            w.rbx({0x8b}, kEax, regAt(4));
            load(o, kEdx, 4);
            w.rbx({0x83}, 0, regAt(4)), w.u8(4); // add dword [esp], 4
            storeReg(o.rm, kEdx, 4);
            break;
        case Kind::kSimd: {
            // The jumps to the handler's call, for what isn't run here.
            uint8_t *slow[12];
            int nSlow = 0;
            auto toSlow = [&] { slow[nSlow++] = w.rel32(); };
            auto jumpIf = [&](uint8_t cc) { w.u8(0x0f), w.u8(cc), toSlow(); }; // jcc slow
            const auto op = SimdOp(o.alu);
            const bool arith = op == kXmmArith;
            const bool guestBefore = guest;
            // The processor runs the instruction (Cpu::runsSse, runsSse2).
            if (op != kMmx) {
                w.rbx({0x80}, 7, L.simdLevel), w.u8(o.cc & 2 ? 2 : 1); // cmp byte [simdLevel], level
                jumpIf(0x82);                                          // jb slow
            }
            // Every exception masked: none can fault.
            if (arith) {
                w.rbx({0x8b}, kEax, L.mxcsr); // mov eax, [mxcsr]
                w.u8(0xf7), w.u8(0xd0);       // not eax
                w.u8(0xa9), w.u32(0x1f80);    // test eax, 0x1f80
                jumpIf(0x85);                 // jnz slow
            }
            // An MMX register an MMX instruction wrote, so its 64 bits are
            // in fpu.mm (Cpu::mmRead's first case).
            auto mmHeld = [&](int r) {
                w.rbx({0xf6}, 0, L.fpuMmValid), w.u8(uint8_t(1u << r));   // test byte [mmValid], bit
                jumpIf(0x84);                                             // jz slow
                w.rbx({0x48, 0x8b}, kEax, L.fpuRegs + 8 * size_t(r));     // mov rax, [regs + 8r]
                w.rbx({0x48, 0x3b}, kEax, L.fpuMmDouble + 8 * size_t(r)); // cmp rax, [mmDouble + 8r]
                jumpIf(0x85);                                             // jne slow
            };
            const uint8_t form = o.form;
            const bool store =
                op == kXmmFromReg || (op == kMovss && form == 0x11) || (op == kMmx && (form == 0x7e || form == 0x7f));
            if (op == kMmx) {
                const bool readsDst = form != 0x6e && form != 0x6f;
                if (readsDst)
                    mmHeld(o.reg);
                if (!o.mem && form != 0x6e && form != 0x7e && (readsDst || form == 0x6f) && !store)
                    mmHeld(o.rm);
            }
            // The memory operand: in memory, and aligned where it must be,
            // else the handler, which faults as it does.
            const int size = o.size;
            if (o.mem) {
                address(o);
                w.u8(0x8d), w.u8(0x88), w.u32(0u - L.low);              // lea ecx, [rax - low]
                w.u8(0x81), w.u8(0xf9), w.u32(L.span - uint32_t(size)); // cmp ecx, span - size
                jumpIf(0x87);                                           // ja slow
                if (o.cc & 1) {
                    w.u8(0xa8), w.u8(15); // test al, 15
                    jumpIf(0x85);         // jnz slow
                }
            }
            // A write's pages: the first and the last byte's (marks as for
            // a store).
            auto markPages = [&] {
                for (int k = 0; k < 2; ++k) {
                    if (k == 0)
                        w.u8(0x89), w.u8(0xc1); // mov ecx, eax
                    else
                        w.u8(0x8d), w.u8(0x48), w.u8(uint8_t(size - 1));                    // lea ecx, [rax + size - 1]
                    w.u8(0xc1), w.u8(0xe9), w.u8(12);                                       // shr ecx, 12
                    w.u8(0x41), w.u8(0x80), w.u8(0x7c), w.u8(0x0d), w.u8(0x00), w.u8(0x00); // cmp byte [r13 + rcx], 0
                    w.u8(0x0f), w.u8(0x85);
                    uint8_t *from = w.rel32();
                    marks[nMarks++] = {from, w.at};
                }
            };
            if (arith && !guest)
                enterGuest();
            switch (op) {
            case kXmmToReg:
                if (o.mem)
                    sseMemory(0, 0x10, form ? 1 : 0); // movups xmm, [r12 + rax]
                else
                    sseRbx(0, 0x10, form ? 1 : 0, xmmAt(o.rm));
                if (form) {
                    sseRbx(0, 0x10, 0, xmmAt(o.reg)); // movups xmm0, the destination
                    w.u8(0x0f), w.u8(form == 0xef ? 0x57 : form),
                        w.u8(0xc1); // andps..xorps xmm0, xmm1: the bits' logic
                }
                sseRbx(0, 0x11, 0, xmmAt(o.reg)); // movups the destination, xmm0
                break;
            case kXmmFromReg:
                sseRbx(0, 0x10, 0, xmmAt(o.reg));
                if (o.mem) {
                    markPages();
                    sseMemory(0, 0x11, 0); // movups [r12 + rax], xmm0
                } else
                    sseRbx(0, 0x11, 0, xmmAt(o.rm));
                break;
            case kMovss:
                if (form == 0x10 && o.mem) {
                    sseMemory(0x66, 0x6e, 0); // movd xmm0, [r12 + rax]: the others zeroed
                    sseRbx(0, 0x11, 0, xmmAt(o.reg));
                } else if (form == 0x11 && o.mem) {
                    w.rbx({0x8b}, kEdx, xmmAt(o.reg)); // mov edx, the lowest float
                    markPages();
                    w.u8(0x41), w.u8(0x89), w.u8(0x14), w.u8(0x04); // mov [r12 + rax], edx
                } else {
                    const int from = form == 0x10 ? o.rm : o.reg;
                    const int to = form == 0x10 ? o.reg : o.rm;
                    w.rbx({0x8b}, kEax, xmmAt(from));
                    w.rbx({0x89}, kEax, xmmAt(to));
                }
                break;
            case kXmmArith:
                sseRbx(0, 0x10, 0, xmmAt(o.reg)); // movups xmm0, the destination
                if (!o.mem)
                    sseRbx(0, 0x10, 1, xmmAt(o.rm));
                else if (size == 16)
                    sseMemory(0, 0x10, 1);
                else if (size == 8)
                    sseMemory(0xf3, 0x7e, 1); // movq xmm1, [r12 + rax]
                else
                    sseMemory(0x66, 0x6e, 1); // movd xmm1, [r12 + rax]
                if (o.imm)
                    w.u8(uint8_t(o.imm));
                w.u8(0x0f), w.u8(form), w.u8(0xc1); // the operation: xmm0 <- xmm0 op xmm1
                sseRbx(0, 0x11, 0, xmmAt(o.reg));
                break;
            case kMmx: {
                // Cpu::mmx's order: the stack top and tags, then the
                // operands, then the result.
                w.rbx({0xc6}, 0, L.fpuTop), w.u8(0);  // mov byte [top], 0
                w.rbx({0xc6}, 0, L.fpuTags), w.u8(0); // mov byte [tags], 0
                // Cpu::mmWrite of rdx: the NaN in the double, the 64 bits
                // beside it, the register marked so.
                auto mmWrite = [&](int r) {
                    const uint64_t nan = 0xfff84d4d58000000ull | uint64_t(r);
                    w.u8(0x48), w.u8(0xb8), w.u64(nan);                           // mov rax, the NaN
                    w.rbx({0x48, 0x89}, kEax, L.fpuRegs + 8 * size_t(r));         // mov [regs + 8r], rax
                    w.rbx({0x48, 0x89}, kEax, L.fpuMmDouble + 8 * size_t(r));     // mov [mmDouble + 8r], rax
                    w.rbx({0x48, 0x89}, kEdx, mmAt(r));                           // mov [mm + 8r], rdx
                    w.rbx({0x80}, 1, L.fpuMmValid), w.u8(uint8_t(1u << r));       // or byte [mmValid], bit
                    w.rbx({0x80}, 4, L.fpuExactValid), w.u8(uint8_t(~(1u << r))); // and byte [exactValid], ~bit
                };
                if (form == 0x7e || form == 0x7f) {
                    w.rbx({0x48, 0x8b}, kEdx, mmAt(o.reg)); // mov rdx, [mm + 8reg]
                    if (!o.mem && form == 0x7e)
                        w.rbx({0x89}, kEdx, regAt(o.rm));
                    else if (!o.mem)
                        mmWrite(o.rm);
                    else {
                        markPages();
                        if (form == 0x7f)
                            w.u8(0x49), w.u8(0x89), w.u8(0x14), w.u8(0x04); // mov [r12 + rax], rdx
                        else
                            w.u8(0x41), w.u8(0x89), w.u8(0x14), w.u8(0x04); // mov [r12 + rax], edx
                    }
                    break;
                }
                // The source into xmm1, the destination into xmm0.
                if (form == 0x6e && o.mem)
                    sseMemory(0x66, 0x6e, 1);
                else if (form == 0x6e)
                    sseRbx(0x66, 0x6e, 1, regAt(o.rm)); // movd xmm1, the register
                else if (o.mem)
                    sseMemory(0xf3, 0x7e, 1);
                else
                    sseRbx(0xf3, 0x7e, 1, mmAt(o.rm)); // movq xmm1, [mm + 8rm]
                if (form == 0x6e || form == 0x6f) {
                    w.u8(0x66), w.u8(0x48), w.u8(0x0f), w.u8(0x7e), w.u8(0xca); // movq rdx, xmm1
                } else {
                    sseRbx(0xf3, 0x7e, 0, mmAt(o.reg));
                    w.u8(0x66), w.u8(0x0f), w.u8(form), w.u8(0xc1);             // the operation, on the low 64 bits
                    w.u8(0x66), w.u8(0x48), w.u8(0x0f), w.u8(0x7e), w.u8(0xc2); // movq rdx, xmm0
                }
                mmWrite(o.reg);
                break;
            }
            }
            if (arith)
                guest = true;
            w.u8(0xe9);
            uint8_t *done = w.rel32();
            // The handler, called as for kCall, with the host's MXCSR its
            // own, and the guest's modes put back after where the made
            // code has them.
            for (int k = 0; k < nSlow; ++k)
                Emitter::patch(slow[k], w.at);
            if (guestBefore)
                leaveGuest();
            storeImm32(L.eip, o.start);
            storeImm32(L.start, o.start);
            w.bytes(kFirstArgCpu);
            w.bytes(kSecondArgImm64), w.u64(reinterpret_cast<uint64_t>(copies + size_t(i) * entrySize));
            w.call(o.handler);
            if (guest)
                enterGuest();
            Emitter::patch(done, w.at);
            break;
        }
        case Kind::kCall:
            storeImm32(L.eip, o.start);
            storeImm32(L.start, o.start);
            w.bytes(kFirstArgCpu);
            w.bytes(kSecondArgImm64), w.u64(reinterpret_cast<uint64_t>(copies + size_t(i) * entrySize)); // its copy
            w.call(o.handler);
            eipSet = true;
            break;
        }
    }
    if (guest)
        leaveGuest();
    if (!eipSet) { // the last instruction made here: where it goes on, and its start
        storeImm32(L.eip, end);
        storeImm32(L.start, ops[count - 1].start);
    }
    // On to the next block: straight to its code by a link (the code the
    // dispatch last found for it there, if the code epoch hasn't moved
    // since: none of the code's bytes written), else by the dispatch. The
    // link in rax; `target` the address, or kIndirect for edx's, which
    // the link's must match. (Jumps within the buffer: unwinding from the
    // call before doesn't take them for an epilogue.)
    constexpr uint32_t kIndirect = 0xffffffffu;
    auto linkAt = [&](uint32_t target) {
        const bool indirect = target == kIndirect;
        w.rbx({0x8b}, kEcx, L.epoch); // mov ecx, [codeEpoch]
        w.u8(0x39), w.u8(0x08);       // cmp [rax], ecx
        w.u8(0x0f), w.u8(0x85);
        uint8_t *miss1 = w.rel32(); // jne miss
        uint8_t *miss4 = nullptr;
        if (indirect) {
            w.u8(0x39), w.u8(0x50), w.u8(4); // cmp [rax + 4], edx: the address
            w.u8(0x0f), w.u8(0x85);
            miss4 = w.rel32();                  // jne miss
            w.u8(0x41), w.u8(0x89), w.u8(0xd1); // mov r9d, edx
        }
        w.rbx({0x80}, 7, L.stop), w.u8(0); // cmp byte [stop], 0
        w.u8(0x0f), w.u8(0x85);
        uint8_t *miss2 = w.rel32();                     // jne miss
        w.u8(0x48), w.u8(0x8b), w.u8(0x50), w.u8(8);    // mov rdx, [rax + 8]: the code
        w.u8(0x44), w.u8(0x8b), w.u8(0x42), w.u8(0xf8); // mov r8d, [rdx - 8]: its count
        w.u8(0x44), w.u8(0x89), w.u8(0xc1);             // mov ecx, r8d
        w.rbx({0x4c, 0x03}, 0, L.executed);             // add r8, [executed]
        w.rbx({0x4c, 0x3b}, 0, L.runEnd);               // cmp r8, [end]
        w.u8(0x0f), w.u8(0x87);
        uint8_t *miss3 = w.rel32();                     // ja miss
        w.rbx({0x4c, 0x89}, 0, L.executed);             // mov [executed], r8
        w.u8(0x4c), w.u8(0x8b), w.u8(0x42), w.u8(0xf0); // mov r8, [rdx - 16]: its entries
        w.rbx({0x4c, 0x89}, 0, L.countingOps);
        w.rbx({0x89}, kEcx, L.countingCount);
        if (indirect)
            w.rbx({0x44, 0x89}, 1, L.countingStart); // mov [counting start], r9d
        else
            storeImm32(L.countingStart, target);
        w.u8(0xff), w.u8(0xe2); // jmp rdx
        Emitter::patch(miss1, w.at), Emitter::patch(miss2, w.at), Emitter::patch(miss3, w.at);
        if (miss4)
            Emitter::patch(miss4, w.at);
        w.u8(0x49), w.u8(0x89), w.u8(0xc2);               // mov r10, rax: to fill
        w.u8(0xe9), Emitter::patch(w.rel32(), _dispatch); // jmp dispatch
    };
    auto link = [&](Link *l, uint32_t target) {
        w.u8(0x48), w.u8(0xb8), w.u64(reinterpret_cast<uint64_t>(l)); // mov rax, link
        linkAt(target);
    };
    // A call's return address onto the returns, with the link to the code
    // after it (links[1]).
    auto pushReturn = [&](uint32_t address) {
        w.u8(0x48), w.u8(0xb8), w.u64(reinterpret_cast<uint64_t>(&_returns)); // mov rax, returns
        w.u8(0x8b), w.u8(0x08);                                               // mov ecx, [rax]
        w.u8(0xff), w.u8(0xc1);                                               // inc ecx
        w.u8(0x83), w.u8(0xe1), w.u8(kReturns - 1);                           // and ecx, mask
        w.u8(0x89), w.u8(0x08);                                               // mov [rax], ecx
        w.u8(0xc1), w.u8(0xe1), w.u8(4);                                      // shl ecx, 4
        w.u8(0xc7), w.u8(0x44), w.u8(0x08), w.u8(16), w.u32(address);         // mov [rax + rcx + 16], address
        w.u8(0x49), w.u8(0xb8), w.u64(reinterpret_cast<uint64_t>(&links[1])); // mov r8, link
        w.u8(0x4c), w.u8(0x89), w.u8(0x44), w.u8(0x08), w.u8(24);             // mov [rax + rcx + 24], r8
    };
    const Op &last = ops[count - 1];
    if (!eipSet) {
        link(&links[0], end);
    } else if (last.kind == Kind::kJmp || last.kind == Kind::kCallRel) {
        if (last.kind == Kind::kCallRel)
            pushReturn(last.start + last.length);
        link(&links[0], last.start + last.length + last.imm);
    } else if (last.kind == Kind::kJmpRm || last.kind == Kind::kCallRm) {
        if (last.kind == Kind::kCallRm) {
            pushReturn(last.start + last.length);
            w.u8(0x44), w.u8(0x89), w.u8(0xca); // mov edx, r9d: the target
        }
        link(&links[0], kIndirect);
    } else if (last.kind == Kind::kRet) {
        // The address on top of the returns, if it's the one taken (edx),
        // by its link; else this RET's own, the last it went to.
        w.u8(0x48), w.u8(0xb8), w.u64(reinterpret_cast<uint64_t>(&_returns)); // mov rax, returns
        w.u8(0x8b), w.u8(0x08);                                               // mov ecx, [rax]
        w.u8(0x41), w.u8(0x89), w.u8(0xc8);                                   // mov r8d, ecx
        w.u8(0xff), w.u8(0xc9);                                               // dec ecx
        w.u8(0x83), w.u8(0xe1), w.u8(kReturns - 1);                           // and ecx, mask
        w.u8(0x89), w.u8(0x08);                                               // mov [rax], ecx: popped
        w.u8(0x41), w.u8(0xc1), w.u8(0xe0), w.u8(4);                          // shl r8d, 4
        w.u8(0x42), w.u8(0x39), w.u8(0x54), w.u8(0x00), w.u8(16);             // cmp [rax + r8 + 16], edx
        w.u8(0x0f), w.u8(0x85);
        uint8_t *own1 = w.rel32();                                // jne own
        w.u8(0x4a), w.u8(0x8b), w.u8(0x44), w.u8(0x00), w.u8(24); // mov rax, [rax + r8 + 24]: its link
        w.u8(0x48), w.u8(0x85), w.u8(0xc0);                       // test rax, rax
        w.u8(0x0f), w.u8(0x84);
        uint8_t *own2 = w.rel32(); // jz own
        linkAt(kIndirect);
        Emitter::patch(own1, w.at), Emitter::patch(own2, w.at);
        link(&links[0], kIndirect);
    } else if (last.kind == Kind::kJcc) {
        const uint32_t after = last.start + last.length;
        const uint32_t taken = after + last.imm;
        w.u8(0x81), w.u8(0xfa), w.u32(taken); // cmp edx, taken (eip, as the condition made it)
        w.u8(0x0f), w.u8(0x84);
        uint8_t *toTaken = w.rel32(); // je taken
        link(&links[0], after);
        Emitter::patch(toTaken, w.at);
        link(&links[1], taken);
    } else {
        w.u8(0x45), w.u8(0x31), w.u8(0xd2); // xor r10d, r10d: no link
        w.u8(0xe9);
        Emitter::patch(w.rel32(), _dispatch);
    }
    // A write to a page holding cached code: _codeEpoch on (inc dword), then back.
    for (int i = 0; i < nMarks; ++i) {
        Emitter::patch(marks[i].from, w.at);
        w.rbx({0xff}, 0, L.epoch);
        w.u8(0xe9);
        Emitter::patch(w.rel32(), marks[i].back);
    }
    // Faults: eip and the start as the handler would have had them, then
    // Cpu::memoryFault (which throws; int3 after it, never reached, so
    // the return address isn't taken for an epilogue).
    for (int i = 0; i < nFaults; ++i) {
        Emitter::patch(faults[i].from, w.at);
        storeImm32(L.eip, faults[i].op->start + faults[i].op->length);
        storeImm32(L.start, faults[i].op->start);
        w.bytes(kFirstArgCpu);
        w.bytes(kSecondArgEax);
        w.bytes(kThirdArgImm32), w.u32(faults[i].access);
        w.call(reinterpret_cast<const void *>(L.memoryFault));
        w.u8(0xcc);
    }
    _used = (size_t(w.at - _base) + 15) & ~size_t(15);
#if defined(RELUVA_JIT_WINDOWS)
    FlushInstructionCache(GetCurrentProcess(), code, size_t(w.at - code));
#endif
    return code;
}

#endif

void Jit::reset() {
    _used = _bodyStart;
    _dataUsed = 0;
    _returns = Returns{}; // their links are gone with the data
    ++_generation;
    for (Entry &e : _index)
        e.code = 0;
}

void Jit::setEntry(uint32_t slot, uint32_t start, uint32_t epoch, const uint8_t *code, uint32_t count) {
    _index[slot] = {start, epoch, code ? uint32_t(code - _base) : 0u, count};
}

} // namespace reluva::x86
