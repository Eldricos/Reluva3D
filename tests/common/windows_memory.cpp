// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Memory as a program sees it (docs/common/x86/windows.md#memory-under-a-profile):
// GlobalMemoryStatus and GlobalMemoryStatusEx, VirtualAlloc's reservations
// and commits as VirtualQuery tells them, and the stacks of the main thread
// and CreateThread's, called as a program calls them. Without a memory
// profile they're as the engine tests' records have them: those answers
// are pinned first.
//
//   reluva-tests common.unit.windows_memory

#include "common/pe.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/memory_profile.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/windows_version.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

using x86::Cpu;
using Module = x86::Win32Process::Module;

constexpr const char *kKernel = "KERNEL32.dll";
constexpr uint32_t kCommit = 0x1000;
constexpr uint32_t kReserve = 0x2000;
constexpr uint32_t kDecommit = 0x4000;
constexpr uint32_t kRelease = 0x8000;

struct Machine {
    Cpu cpu;
    x86::Win32Process process;
    uint32_t out = 0; // where the answers go; a block of their own each, if 0

    explicit Machine(uint32_t memory = 16u << 20) : cpu(memory), process(cpu) {}
    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(process.provides(kKernel, name));
        CHECK(!cpu.call(process.provided(kKernel, name), args, r));
        return r;
    }
    // MEMORYSTATUS's eight dwords.
    std::vector<uint32_t> status() {
        const uint32_t at = out ? out : process.memory().alloc(32);
        call("GlobalMemoryStatus", {at});
        std::vector<uint32_t> v;
        for (uint32_t i = 0; i < 8; ++i)
            v.push_back(cpu.read32(at + 4 * i));
        return v;
    }
    // MEMORY_BASIC_INFORMATION's seven dwords, and VirtualQuery's result.
    std::vector<uint32_t> query(uint32_t address, uint32_t *result = nullptr) {
        const uint32_t at = out ? out : process.memory().alloc(28);
        const uint32_t r = call("VirtualQuery", {address, at, 28});
        if (result)
            *result = r;
        std::vector<uint32_t> v;
        for (uint32_t i = 0; i < 7; ++i)
            v.push_back(cpu.read32(at + 4 * i));
        return v;
    }
};

std::string hex(const std::vector<uint32_t> &v) {
    std::string s;
    for (uint32_t x : v) {
        char b[16];
        std::snprintf(b, sizeof b, "%s%08x", s.empty() ? "" : " ", x);
        s += b;
    }
    return s;
}

void same(const std::vector<uint32_t> &got, const std::vector<uint32_t> &expected) {
    if (got != expected)
        test::fail("got " + hex(got) + ", expected " + hex(expected));
}

// Without a profile: 256 MB, the process's free memory, a reservation's
// pages all committed, every page in memory committed and the rest free a
// page at a time; setting none adds no function.
void testLegacy() {
    Machine m;
    const uint32_t natives = m.cpu.nativeCount();
    m.process.setMemoryProfile(nullptr);
    CHECK(m.cpu.nativeCount() == natives && !m.process.provides(kKernel, "GlobalMemoryStatusEx"));
    same(m.status(), {32, 0x60, 0x10000000, 0xbdcfb0, 0x20000000, 0x10bdcfb0, 0x7ffe0000, 0xbdcfb0});
    const uint32_t reserved = m.call("VirtualAlloc", {0, 0x40000, kReserve, 4});
    CHECK(reserved == 0x420000);
    CHECK(m.call("VirtualAlloc", {reserved + 0x1000, 0x1000, kCommit, 4}) == reserved + 0x1000);
    same(m.query(reserved + 0x2345), {0x422000, 0x420000, 4, 0x3e000, kCommit, 4, 0x20000});
    same(m.query(0x2345), {0x2000, 0x2000, 4, 0x1000, kCommit, 4, 0x20000});
    same(m.query(0x800000), {0x800000, 0x800000, 4, 0x1000, kCommit, 4, 0x20000});
    same(m.query(0x20000000), {0x20000000, 0, 0, 0x1000, 0x10000, 1, 0});
    same(m.query(0x7fff0000), {0x7fff0000, 0, 0, 0x1000, 0x10000, 1, 0});
    m.process.setLastError(0);
    CHECK(m.call("VirtualAlloc", {0, 512u << 20, kReserve, 4}) == 0 && m.process.lastError() == 8);
    // Committing pages not reserved claims them.
    CHECK(m.call("VirtualAlloc", {0x900000, 0x1000, kCommit, 4}) == 0x900000);
    same(m.status(), {32, 0x60, 0x10000000, 0xb9bef0, 0x20000000, 0x10b9bef0, 0x7ffe0000, 0xb9bef0});
    CHECK(m.call("VirtualFree", {reserved, 0x1000, kDecommit}) == 1);
    CHECK(m.call("VirtualFree", {reserved, 0x1000, kRelease}) == 1);
}

// What the arena gives again is zero, whatever was written there, a large
// block's whole pages handed back to the host and its ends cleared.
void testZeroedAgain() {
    Machine m;
    const uint32_t size = (4u << 20) + 0x123;
    const uint32_t at = m.process.memory().alloc(size, 0x10);
    CHECK(at != 0);
    for (uint32_t offset : {0u, 0x7u, 0xfffu, 0x1000u, 0x200000u, size - 4})
        m.cpu.write32(at + offset, 0xdeadbeef);
    m.process.memory().free(at);
    CHECK(m.process.memory().alloc(size, 0x10) == at);
    for (uint32_t offset : {0u, 0x7u, 0xfffu, 0x1000u, 0x200000u, size - 4})
        CHECK(m.cpu.read32(at + offset) == 0);
    const size_t n = 3u << 20;
    auto *bytes = static_cast<uint8_t *>(x86::allocatePages(n));
    CHECK(bytes);
    if (!bytes)
        return;
    std::memset(bytes, 0xaa, n);
    x86::zeroPages(bytes + 1, n - 2);
    CHECK(bytes[0] == 0xaa && bytes[n - 1] == 0xaa && bytes[1] == 0 && bytes[n / 2] == 0 && bytes[n - 2] == 0);
    x86::freePages(bytes, n);
}

// The stack's bounds from the thread's block, as fs:[4] and fs:[8] give them.
struct Bounds {
    uint32_t top = 0;
    uint32_t bottom = 0;
    uint32_t size() const { return top - bottom; }
};
Bounds bounds(Cpu &c) {
    return {c.read32(c.fsBase + 4), c.read32(c.fsBase + 8)};
}

// Runs `program` with host threads, `main` as its entry; each thread made
// with `sizes` (CreateThread's size and flags) gives its stack's bounds,
// or none and CreateThread's error in its bottom if it wasn't made.
std::vector<Bounds> runThreads(Machine &m, Module program, const std::vector<std::pair<uint32_t, uint32_t>> &sizes,
                               Bounds &main) {
    m.process.useHostThreads();
    Bounds seen;
    const uint32_t start = m.cpu.addNative("start", [&seen](Cpu &c) {
        seen = bounds(c);
        c.reg[Cpu::EAX] = 0;
        return 4u;
    });
    std::vector<Bounds> stacks;
    program.entry = m.cpu.addNative("entry", [&](Cpu &c) {
        main = bounds(c);
        for (const auto &[size, flags] : sizes) {
            seen = {};
            const uint32_t thread = m.call("CreateThread", {0, size, start, 0, flags, 0});
            if (thread)
                m.call("WaitForSingleObject", {thread, 5000});
            else
                seen.bottom = m.process.lastError();
            stacks.push_back(seen);
        }
        c.reg[Cpu::EAX] = 0;
        return 0u;
    });
    uint32_t code = 1;
    CHECK(!m.process.run(program, code) && code == 0);
    return stacks;
}

// A thread's stack is 1 MB whatever CreateThread asks; the main thread's 4
// MB whatever the EXE's header says.
void testLegacyStacks() {
    Machine m;
    Module program;
    program.image.stackReserve = 16u << 20;
    Bounds main;
    const std::vector<Bounds> threads = runThreads(m, program, {{8u << 20, 0}, {0, 0}}, main);
    CHECK(main.top == 0x410000 && main.bottom == 0x10000);
    CHECK(threads.size() == 2 && threads[0].top == 0x520000 && threads[0].size() == 1u << 20);
    CHECK(threads.size() == 2 && threads[1].size() == 1u << 20);
}

const x86::MemoryProfile &profile(const char *id) {
    const x86::MemoryProfile *p = x86::findMemoryProfile(id);
    CHECK(p);
    return p ? *p : x86::memoryProfiles().front();
}

const x86::WindowsVersion &version(const char *id) {
    const x86::WindowsVersion *v = x86::findWindowsVersion(id);
    CHECK(v);
    return v ? *v : x86::windowsVersions().front();
}

// A machine under a profile, with the memory memorySizeFor gives it.
struct Profiled : Machine {
    explicit Profiled(const char *id, const char *windows = nullptr)
        : Machine(x86::memorySizeFor(&profile(id), 16u << 20)) {
        if (windows)
            process.setWindowsVersion(&version(windows));
        process.setMemoryProfile(&profile(id));
        out = process.memory().alloc(64);
    }
    // MEMORYSTATUSEX's counts after its two dwords; its result in `result`.
    std::vector<uint64_t> statusEx(uint32_t *result = nullptr, uint32_t length = 64) {
        const uint32_t at = out;
        cpu.write32(at, length);
        uint32_t r = 0;
        CHECK(!cpu.call(exAddress(), {at}, r));
        if (result)
            *result = r;
        std::vector<uint64_t> v{cpu.read32(at + 4)};
        for (uint32_t i = 0; i < 7; ++i)
            v.push_back(uint64_t(cpu.read32(at + 8 + 8 * i)) | uint64_t(cpu.read32(at + 12 + 8 * i)) << 32);
        return v;
    }
    // GlobalMemoryStatusEx, as a program importing it is bound to it.
    uint32_t exAddress() {
        if (!ex) {
            const Module *m = importer("ex.dll", "GlobalMemoryStatusEx");
            ex = m ? cpu.read32(m->base + 0x1030)
                   : 0; // its address table's first, after two descriptors and the lookup table
        }
        return ex;
    }
    // A DLL importing `function` from KERNEL32.
    const Module *importer(const char *name, const char *function, bool largeAware = false) {
        test::TestPe pe;
        pe.imports = {{kKernel, {function}}};
        pe.dll = !largeAware;
        pe.largeAddressAware = largeAware;
        const Module *m = nullptr;
        CHECK(!process.load(name, test::writePe(pe), m) && m);
        return m;
    }
    uint32_t ex = 0;
};

// Each profile's memory, its page file half as large again and the address
// space NT gives; less free as the process commits, not as it reserves.
void testStatus() {
    for (const x86::MemoryProfile &p : x86::memoryProfiles()) {
        Profiled m(std::string(p.id).c_str());
        m.exAddress();
        const std::vector<uint32_t> s = m.status();
        const uint64_t ram = p.ram();
        const uint64_t commitLimit = ram * 5 / 2;
        CHECK(s[0] == 32 && s[1] <= 100);
        CHECK(s[2] == (ram > (2ull << 30) ? 0x80000000u : uint32_t(ram)));
        CHECK(s[3] <= s[2] && s[3] >= ram / 16 && s[3] <= ram * 3 / 4);
        CHECK(s[4] == (commitLimit > 0xffffffffu ? 0xffffffffu : uint32_t(commitLimit)));
        CHECK(s[5] <= s[4] && s[6] == 0x7ffe0000);
        CHECK(s[7] <= s[6] && s[7] == m.process.memory().freeBytes());
        // GlobalMemoryStatusEx gives the same, whole.
        uint32_t result = 0;
        const std::vector<uint64_t> ex = m.statusEx(&result);
        CHECK(result == 1 && ex[0] == s[1] && ex[1] == ram && ex[3] == commitLimit && ex[5] == 0x7ffe0000);
        CHECK(ex[2] >= s[3] && ex[6] == s[7] && ex[7] == 0);
    }
    // A fresh process: the system's 16 MB in use, and the process's stack and blocks.
    Profiled m("64mb");
    same(m.status(), {32, 31, 0x4000000, 0x2bfdf90, 0xa000000, 0x8bfdf90, 0x7ffe0000, 0x7fbdcf90});
    // Reserving takes address space; committing, memory.
    const uint32_t reserved = m.call("VirtualAlloc", {0, 64u << 20, kReserve, 1});
    std::vector<uint32_t> s = m.status();
    CHECK(s[3] == 0x2bfdf90 && s[5] == 0x8bfdf90 && s[7] == 0x7fbdcf90 - (64u << 20));
    CHECK(m.call("VirtualAlloc", {reserved, 8u << 20, kCommit, 4}) == reserved);
    s = m.status();
    CHECK(s[3] == 0x2bfdf90 - (8u << 20) && s[5] == 0x8bfdf90 - (8u << 20) && s[1] == 43);
    // Past what's left free, the least it leaves.
    CHECK(m.call("VirtualAlloc", {reserved, 64u << 20, kCommit, 4}) == reserved);
    s = m.status();
    CHECK(s[3] == 4u << 20 && s[5] == 0x8bfdf90 - (64u << 20) && s[1] == 93);
    uint32_t result = 1;
    m.process.setLastError(0);
    m.statusEx(&result, 32);
    CHECK(result == 0 && m.process.lastError() == 87);
}

// Over 2 GB the memory reads as 2 GB, unless the program is large-address
// aware; a count past 32 bits reads as -1. 95 to Me give 4 MB to 2 GB.
void testStatusQuirks() {
    {
        Profiled m("3gb");
        std::vector<uint32_t> s = m.status();
        CHECK(s[2] == 0x80000000u && s[4] == 0xffffffffu && s[5] == 0xffffffffu);
        CHECK(m.statusEx()[1] == 3ull << 30 && m.statusEx()[3] == 7680ull << 20);
        test::TestPe exe;
        exe.dll = false;
        exe.largeAddressAware = true;
        const Module *program = nullptr;
        CHECK(!m.process.load("game.exe", test::writePe(exe), program) && program);
        s = m.status();
        CHECK(s[2] == 0xc0000000u && s[3] > 0x80000000u);
    }
    Profiled two("2gb");
    CHECK(two.status()[2] == 0x80000000u);
    Profiled nine("128mb", "98se");
    CHECK(nine.status()[6] == 0x7fc00000);
}

// GlobalMemoryStatusEx with a profile, under no version or 2000 and later;
// not under 95 to NT 4.0, whichever is set first.
void testStatusExOffered() {
    for (const char *windows : {"95", "98se", "me", "nt4sp6"}) {
        Profiled m("64mb", windows);
        m.importer("ex.dll", "GlobalMemoryStatusEx");
        CHECK(m.process.missingImports() == std::vector<std::string>{"KERNEL32.dll!GlobalMemoryStatusEx"});
    }
    for (const char *windows : {"2000sp4", "xp", "xpsp2"}) {
        Profiled m("64mb", windows);
        m.importer("ex.dll", "GlobalMemoryStatusEx");
        CHECK(m.process.missingImports().empty());
    }
    Machine late(x86::kProfileMemorySize);
    late.process.setMemoryProfile(&profile("64mb"));
    late.process.setWindowsVersion(&version("98"));
    test::TestPe pe;
    pe.imports = {{kKernel, {"GlobalMemoryStatusEx"}}};
    const Module *m = nullptr;
    CHECK(!late.process.load("ex.dll", test::writePe(pe), m) && m);
    CHECK(late.process.missingImports().size() == 1);
    // Without a profile, as before: it's there only with the XP calls.
    Machine none;
    CHECK(!none.process.load("ex.dll", test::writePe(pe), m) && m);
    CHECK(none.process.missingImports().size() == 1);
}

// 512 MB reserved, then committed a piece at a time, as VirtualQuery tells it.
void testReservations() {
    Profiled m("256mb");
    const uint32_t base = m.call("VirtualAlloc", {0, 512u << 20, kReserve, 1});
    CHECK(base && base % 0x10000 == 0);
    same(m.query(base + 0x1234), {base + 0x1000, base, 1, (512u << 20) - 0x1000, kReserve, 0, 0x20000});
    const uint32_t piece = base + (1u << 20);
    CHECK(m.call("VirtualAlloc", {piece + 0x10, 0x1ff0, kCommit, 4}) == piece);
    same(m.query(base), {base, base, 1, 1u << 20, kReserve, 0, 0x20000});
    same(m.query(piece + 0x1fff), {piece + 0x1000, base, 1, 0x1000, kCommit, 4, 0x20000});
    same(m.query(piece + 0x2000), {piece + 0x2000, base, 1, (511u << 20) - 0x2000, kReserve, 0, 0x20000});
    // Committing again keeps what's there; decommitting zeroes it.
    m.cpu.write32(piece + 0x100, 0x12345678);
    CHECK(m.call("VirtualAlloc", {piece, 0x3000, kCommit, 2}) == piece);
    CHECK(m.cpu.read32(piece + 0x100) == 0x12345678);
    same(m.query(piece), {piece, base, 1, 0x3000, kCommit, 2, 0x20000});
    CHECK(m.call("VirtualFree", {piece, 0x1000, kDecommit}) == 1);
    same(m.query(piece), {piece, base, 1, 0x1000, kReserve, 0, 0x20000});
    CHECK(m.call("VirtualAlloc", {piece, 0x1000, kCommit, 4}) == piece && m.cpu.read32(piece + 0x100) == 0);
    // A large commit, its pages zero, and decommitted whole.
    CHECK(m.call("VirtualAlloc", {base + (64u << 20), 256u << 20, kCommit, 4}) == base + (64u << 20));
    m.cpu.write32(base + (300u << 20), 7);
    CHECK(m.call("VirtualFree", {base + (64u << 20), 256u << 20, kDecommit}) == 1);
    CHECK(m.cpu.read32(base + (300u << 20)) == 0);
    // Failures: a commit not all reserved, a release not of the whole, a
    // decommit outside every reservation.
    auto fails = [&m](const char *name, const std::vector<uint32_t> &args, uint32_t error) {
        m.process.setLastError(0);
        if (m.call(name, args) != 0 || m.process.lastError() != error)
            test::fail(std::string(name) + " didn't fail with " + std::to_string(error) + " but " +
                       std::to_string(m.process.lastError()));
    };
    fails("VirtualAlloc", {base + (512u << 20) - 0x1000, 0x2000, kCommit, 4}, 487);
    fails("VirtualAlloc", {0x40001000, 0x1000, kCommit, 4}, 487);
    fails("VirtualAlloc", {0, 0x1000, kReserve, 0}, 87);
    fails("VirtualFree", {base, 0x1000, kRelease}, 87);
    fails("VirtualFree", {piece, 0, kRelease}, 87);
    fails("VirtualFree", {0x40000000, 0x1000, kDecommit}, 487);
    fails("VirtualFree", {base, 0, kDecommit | kRelease}, 87);
    // Reserving what's taken, or past the address space.
    fails("VirtualAlloc", {base + 0x10000, 0x1000, kReserve, 4}, 487);
    fails("VirtualAlloc", {0, 0x7ffe0000, kReserve, 1}, 8);
    fails("VirtualAlloc", {0x7fff0000, 0x1000, kReserve, 4}, 87);
    fails("VirtualAlloc", {0x7ffe0000, 0x20000, kReserve, 4}, 87);
    // Released, it's free: the free run's size, to the next block.
    CHECK(m.call("VirtualFree", {base, 0, kRelease}) == 1);
    const std::vector<uint32_t> q = m.query(base);
    CHECK(q[1] == 0 && q[4] == 0x10000 && q[5] == 1 && q[3] >= 512u << 20);
    // Reserving at an address rounds it down to 64 KB, and can commit at once.
    const uint32_t at = 0x30001000;
    CHECK(m.call("VirtualAlloc", {at, 0x1000, kReserve | kCommit, 4}) == 0x30000000);
    same(m.query(0x30000000), {0x30000000, 0x30000000, 4, 0x2000, kCommit, 4, 0x20000});
    // The first 64 KB, and past the address space.
    same(m.query(0x1000), {0x1000, 0, 0, 0xf000, 0x10000, 1, 0});
    uint32_t result = 1;
    m.process.setLastError(0);
    m.query(0x7fff0000, &result);
    CHECK(result == 0 && m.process.lastError() == 87);
    // 95 to Me's go to 2 GB.
    Profiled nine("256mb", "98");
    nine.query(0x7fff0000, &result);
    CHECK(result == 28);
}

// With the host's usual memory, a profile has its answers but not the room.
void testSmallMemory() {
    Machine m;
    m.process.setMemoryProfile(&profile("64mb"));
    CHECK(m.status()[2] == 64u << 20);
    m.process.setLastError(0);
    CHECK(m.call("VirtualAlloc", {0, 512u << 20, kReserve, 1}) == 0 && m.process.lastError() == 8);
    same(m.query(0x20000000), {0x20000000, 0, 0, 0x7fff0000 - 0x20000000, 0x10000, 1, 0});
}

// The EXE's reserve for the main thread and for threads that ask for less;
// more, rounded up to 1 MB, or with STACK_SIZE_PARAM_IS_A_RESERVATION, as
// asked to 64 KB; and no thread where there's no room.
void testStacks() {
    test::TestPe exe;
    exe.dll = false;
    exe.stackReserve = 16u << 20;
    exe.stackCommit = 0x2000;
    const std::vector<uint8_t> file = test::writePe(exe);
    PeImage image;
    CHECK(!parsePe(file, image) && image.stackReserve == 16u << 20 && image.stackCommit == 0x2000);
    {
        Profiled m("256mb");
        const Module *program = nullptr;
        CHECK(!m.process.load("game.exe", file, program) && program);
        if (!program)
            return;
        Bounds main;
        const std::vector<Bounds> threads = runThreads(
            m, *program, {{0, 0}, {8u << 20, 0}, {(20u << 20) + 1, 0}, {2u << 20, 0x10000}, {0xf0000000, 0}}, main);
        CHECK(main.size() == 16u << 20 && main.top == m.process.stackTop());
        CHECK(threads.size() == 5);
        if (threads.size() == 5) {
            CHECK(threads[0].size() == 16u << 20 && threads[1].size() == 16u << 20);
            CHECK(threads[2].size() == 21u << 20 && threads[3].size() == 2u << 20);
            CHECK(threads[4].top == 0 && threads[4].bottom == 8); // no room: ERROR_NOT_ENOUGH_MEMORY
        }
    }
    {
        // 98 hasn't the flag: the size is a commit's.
        Profiled m("256mb", "98");
        const Module *program = nullptr;
        CHECK(!m.process.load("game.exe", file, program) && program);
        if (!program)
            return;
        Bounds main;
        const std::vector<Bounds> threads = runThreads(m, *program, {{2u << 20, 0x10000}}, main);
        CHECK(threads.size() == 1 && threads[0].size() == 16u << 20);
    }
    // At most 256 MB for the main thread; without threads, start() makes it too.
    Profiled m("256mb");
    Module program;
    program.image.stackReserve = 1u << 30;
    Bounds main;
    program.entry = m.cpu.addNative("entry", [&main](Cpu &c) {
        main = bounds(c);
        c.reg[Cpu::EAX] = 0;
        return 0u;
    });
    uint32_t code = 1;
    CHECK(!m.process.start(program, code) && code == 0 && main.size() == 256u << 20);
}

} // namespace

static const test::Suite
    kSuite("common.unit.windows_memory",
           {{"legacy", [](const std::filesystem::path &) { testLegacy(); }},
            {"zeroed again", [](const std::filesystem::path &) { testZeroedAgain(); }},
            {"legacy stacks", [](const std::filesystem::path &) { testLegacyStacks(); }},
            {"status", [](const std::filesystem::path &) { testStatus(); }},
            {"status's quirks", [](const std::filesystem::path &) { testStatusQuirks(); }},
            {"GlobalMemoryStatusEx offered", [](const std::filesystem::path &) { testStatusExOffered(); }},
            {"reservations", [](const std::filesystem::path &) { testReservations(); }},
            {"the host's memory", [](const std::filesystem::path &) { testSmallMemory(); }},
            {"stacks", [](const std::filesystem::path &) { testStacks(); }}});
