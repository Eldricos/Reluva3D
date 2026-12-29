// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The processor a program is told it runs on (docs/common/x86/cpu-profiles.md):
// CPUID, GetSystemInfo, IsProcessorFeaturePresent, the registry's
// CentralProcessor key and RDTSC's clock. Without a profile each gives
// the default's answer, which the engine tests' records rest on: those
// answers are pinned here first.
//
//   reluva-tests common.unit.cpu_profiles

#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;

namespace {

using x86::Cpu;

constexpr const char *kKernel = "KERNEL32.dll";
constexpr const char *kRegistry = "ADVAPI32.dll";
constexpr uint32_t kCode = 0x2000;
constexpr uint32_t kNopCode = 0x2800; // the NOP form's, leaving the CPUID form's block as it is
constexpr uint32_t kOut = 0x3000;
constexpr uint32_t kHklm = 0x80000002u;
constexpr const char *kProcessorKey = "HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";

// EAX, EBX, ECX, EDX after CPUID.
using Registers = std::array<uint32_t, 4>;

// A process whose stand-ins tests call, and which runs hand-encoded code.
struct Machine {
    Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};

    // Runs `code` (ending in RET) at `at`: whether it ran without a fault.
    bool run(const std::vector<uint8_t> &code, uint32_t at = kCode) {
        std::copy(code.begin(), code.end(), cpu.memory().begin() + at);
        uint32_t result = 0;
        return !cpu.call(at, {}, result);
    }
    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(process.provides(dll, name));
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    uint32_t block(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0);
        return a;
    }
    uint32_t text(const std::string &s) {
        const uint32_t a = block(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    }
};

void put32(std::vector<uint8_t> &code, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        code.push_back(uint8_t(v >> (8 * i)));
}

// mov eax, leaf; mov ecx, subleaf; mov ebx, junk; mov edx, junk; cpuid (or
// a two-byte NOP, 66 90, to count against); mov [kOut..], eax, ebx, ecx,
// edx; ret. EBX and EDX hold junk so that a leaf leaving one alone shows.
std::vector<uint8_t> cpuidCode(uint32_t leaf, uint32_t subleaf, bool nop = false) {
    std::vector<uint8_t> code = {0xb8};
    put32(code, leaf);
    code.push_back(0xb9);
    put32(code, subleaf);
    code.push_back(0xbb);
    put32(code, 0xa5a5a5a5u);
    code.push_back(0xba);
    put32(code, 0x3c3c3c3cu);
    if (nop)
        code.insert(code.end(), {0x66, 0x90});
    else
        code.insert(code.end(), {0x0f, 0xa2});
    code.push_back(0xa3);
    put32(code, kOut);
    for (const uint8_t modrm : {0x1d, 0x0d, 0x15}) { // ebx, ecx, edx to [disp32]
        code.insert(code.end(), {0x89, modrm});
        put32(code, kOut + 4 * ((modrm == 0x1d) ? 1 : (modrm == 0x0d) ? 2 : 3));
    }
    code.push_back(0xc3);
    return code;
}

// What CPUID gives for `leaf`, run interpreted, by the cache and by its
// native code; each way must agree, and count CPUID as one instruction.
// Each way runs the code twice and reads the second: a block's native code
// is made on its second run with the same bytes (jit.md), and a new leaf
// changes the block's MOVs.
std::optional<Registers> cpuid(Machine &m, uint32_t leaf, uint32_t subleaf = 0) {
    std::optional<Registers> first;
    for (int way = 0; way < 3; ++way) {
        m.cpu.cacheOn = way > 0;
        m.cpu.jitOn = way > 1;
        if (!m.run(cpuidCode(leaf, subleaf)))
            return std::nullopt;
        for (uint32_t i = 0; i < 16; ++i)
            m.cpu.write8(kOut + i, 0);
        const uint64_t before = m.cpu.executed();
        if (!m.run(cpuidCode(leaf, subleaf)))
            return std::nullopt;
        const uint64_t counted = m.cpu.executed() - before;
        const Registers r = {m.cpu.read32(kOut), m.cpu.read32(kOut + 4), m.cpu.read32(kOut + 8),
                             m.cpu.read32(kOut + 12)};
        const uint64_t nopBefore = m.cpu.executed();
        CHECK(m.run(cpuidCode(leaf, subleaf, true), kNopCode));
        CHECK(counted == m.cpu.executed() - nopBefore);
        if (!first)
            first = r;
        else if (*first != r)
            return std::nullopt;
    }
    m.cpu.cacheOn = true;
    m.cpu.jitOn = true;
    return first;
}

constexpr Registers kGenuineIntel1 = {1, 0x756e6547, 0x6c65746e, 0x49656e69}; // leaf 0: one more leaf

// Every leaf but 0 answers as leaf 1, whatever ECX holds: a Pentium MMX's
// signature (family 5, model 4, stepping 3), the FPU, the time stamp
// counter and CMPXCHG8B, MMX only when asked.
void testLegacyCpuid() {
    Machine m;
    for (const bool mmx : {false, true}) {
        m.cpu.reportMmx = mmx;
        const Registers leaf1 = {0x543, 0, 0, 0x111u | (mmx ? 1u << 23 : 0u)};
        for (const uint32_t subleaf : {0u, 1u, 0x5a5a5a5au}) {
            CHECK(cpuid(m, 0, subleaf) == kGenuineIntel1);
            for (const uint32_t leaf : {1u, 2u, 3u, 4u, 0x80000000u, 0x80000001u, 0x80000004u, 0xffffffffu})
                CHECK(cpuid(m, leaf, subleaf) == leaf1);
        }
    }
}

// What KERNEL32 says of the processor, and that the registry hasn't the
// key Windows NT keeps it under.
void testLegacyWindows() {
    Machine m;
    // GetSystemInfo writes all 36 bytes and no more: one Pentium (586)
    // whose level is 6 and revision 0.
    const uint32_t info = m.block(40);
    for (uint32_t i = 0; i < 40; ++i)
        m.cpu.write8(info + i, 0xcc);
    m.call(kKernel, "GetSystemInfo", {info});
    const uint32_t words[9] = {0, 4096, 0x10000, 0x7ffeffff, 1, 1, 586, 0x10000, 6};
    for (uint32_t i = 0; i < 9; ++i)
        CHECK(m.cpu.read32(info + 4 * i) == words[i]);
    CHECK(m.cpu.read32(info + 36) == 0xccccccccu);
    // Under Windows XP's calls, GetNativeSystemInfo is the same function.
    m.process.provideXpCalls();
    CHECK(m.process.provided(kKernel, "GetNativeSystemInfo") == m.process.provided(kKernel, "GetSystemInfo"));
    // IsProcessorFeaturePresent: CMPXCHG8B (2) and RDTSC (8), MMX (3) as
    // CPUID reports it, nothing else.
    for (const bool mmx : {false, true}) {
        m.cpu.reportMmx = mmx;
        for (uint32_t feature = 0; feature <= 24; ++feature) {
            const uint32_t expected = feature == 2 || feature == 8 ? 1u : feature == 3 && mmx ? 1u : 0u;
            CHECK(m.call(kKernel, "IsProcessorFeaturePresent", {feature}) == expected);
        }
    }
    m.cpu.reportMmx = false;
    // No HARDWARE key at all.
    CHECK(!m.process.registryValue(kProcessorKey, "~MHz"));
    CHECK(!m.process.registryValue(kProcessorKey, "Identifier"));
    const uint32_t handle = m.block(4);
    CHECK(m.call(kRegistry, "RegOpenKeyExA",
                 {kHklm, m.text("HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"), 0, 0x20019, handle}) == 2);
    CHECK(m.call(kRegistry, "RegOpenKeyExA", {kHklm, m.text("HARDWARE"), 0, 0x20019, handle}) == 2);
}

// rdtsc; mov [kOut], eax; mov [kOut + 4], edx; ret.
uint64_t rdtsc(Machine &m) {
    std::vector<uint8_t> code = {0x0f, 0x31, 0xa3};
    put32(code, kOut);
    code.insert(code.end(), {0x89, 0x15});
    put32(code, kOut + 4);
    code.push_back(0xc3);
    CHECK(m.run(code));
    return uint64_t(m.cpu.read32(kOut + 4)) << 32 | m.cpu.read32(kOut);
}

// mov ecx, n; l: dec ecx; jnz l; ret: 2n + 2 instructions.
void spin(Machine &m, uint32_t n) {
    std::vector<uint8_t> code = {0xb9};
    put32(code, n);
    code.insert(code.end(), {0x49, 0x75, 0xfd, 0xc3});
    CHECK(m.run(code));
}

// RDTSC: by default the instructions run; timeStampFromClock's 1 GHz
// counter, a millisecond's 1,000,000, moving on within one by 1 plus the
// instructions run since the last reading, at most to the last count
// before the next millisecond's.
void testLegacyClock() {
    {
        Machine m;
        const uint64_t before = m.cpu.executed();
        const uint64_t t = rdtsc(m);
        CHECK(t > before && t <= m.cpu.executed());
    }
    Machine m;
    uint32_t ms = 0;
    m.process.milliseconds = [&] { return ms; };
    m.process.timeStampFromClock();
    // At 0 ms the first reading is 1 and the instructions run till then.
    uint64_t executed = m.cpu.executed();
    CHECK(m.cpu.timeStamp() == 1 + executed);
    ms = 5;
    CHECK(m.cpu.timeStamp() == 5000000);
    executed = m.cpu.executed();
    spin(m, 100);
    const uint64_t ran = m.cpu.executed() - executed;
    CHECK(ran == 202);
    CHECK(m.cpu.timeStamp() == 5000000 + 1 + ran);
    CHECK(m.cpu.timeStamp() == 5000000 + 2 + ran);
    spin(m, 600000); // past the millisecond: held at its last count
    CHECK(m.cpu.timeStamp() == 5999999);
    CHECK(m.cpu.timeStamp() == 5999999);
    ms = 6;
    CHECK(m.cpu.timeStamp() == 6000000);
    ms = 5000; // past 32 bits, as RDTSC reads it: EDX 1
    CHECK(rdtsc(m) == 5000000000ull);
    CHECK(m.cpu.read32(kOut + 4) == 1 && m.cpu.read32(kOut) == 705032704u);
}

// What each profile is expected to answer, typed from the sources
// (docs/common/x86/cpu-profiles.md) rather than read back from the table.
struct Expected {
    std::string_view id;
    uint32_t mhz;
    std::vector<std::pair<uint32_t, Registers>> leaves; // every leaf it has
    std::string_view vendor;
    std::string_view identifier;
    std::string_view name; // the CPUID name string, if it has one
    uint16_t level;        // GetSystemInfo's
    uint16_t revision;
    bool mmx; // IsProcessorFeaturePresent(3)
};

constexpr Registers kGenuineIntel2 = {2, 0x756e6547, 0x6c65746e, 0x49656e69};
constexpr Registers kAuthenticAmd1 = {1, 0x68747541, 0x444d4163, 0x69746e65};

const std::vector<Expected> &expected() {
    static const std::vector<Expected> kList = {
        {"pentium",
         133,
         {{0, kGenuineIntel1}, {1, {0x52c, 0, 0, 0x111}}},
         "GenuineIntel",
         "x86 Family 5 Model 2 Stepping 12",
         "",
         5,
         0x020c,
         false},
        {"pentium-mmx",
         200,
         {{0, kGenuineIntel1}, {1, {0x543, 0, 0, 0x800111}}},
         "GenuineIntel",
         "x86 Family 5 Model 4 Stepping 3",
         "",
         5,
         0x0403,
         true},
        // AP-485's Table 8: one pass of leaf 2 (AL 1); TLBs 01, 02, 03,
        // 04; caches 06, 0A, and 42, 256 KB of L2.
        {"pentium-pro",
         200,
         {{0, kGenuineIntel2}, {1, {0x619, 0, 0, 0x8111}}, {2, {0x03020101, 0, 0, 0x06040a42}}},
         "GenuineIntel",
         "x86 Family 6 Model 1 Stepping 9",
         "",
         6,
         0x0109,
         false},
        // AP-485's Table 9: caches 08, 0C, and 43, 512 KB of L2.
        {"pentium-ii",
         266,
         {{0, kGenuineIntel2}, {1, {0x634, 0, 0, 0x808111}}, {2, {0x03020101, 0, 0, 0x0c040843}}},
         "GenuineIntel",
         "x86 Family 6 Model 3 Stepping 4",
         "",
         6,
         0x0304,
         true},
        // Katmai's kC0 (244453), with the Pentium II's caches, the serial
        // number off: FXSR and SSE besides.
        {"pentium-iii",
         500,
         {{0, kGenuineIntel2}, {1, {0x673, 0, 0, 0x3808111}}, {2, {0x03020101, 0, 0, 0x0c040843}}},
         "GenuineIntel",
         "x86 Family 6 Model 7 Stepping 3",
         "",
         6,
         0x0703,
         true},
        // Northwood's C1 (249199): CLFSH and SSE2 besides; AP-485's
        // descriptors 50, 5B, 66, 40, 70, 7B; brand index 9 and CLFLUSH's
        // 64 bytes in EBX; the name right-justified.
        {"pentium-4",
         2400,
         {{0, kGenuineIntel2},
          {1, {0xf27, 0x00010809, 0, 0x7888111}},
          {2, {0x665b5001, 0, 0, 0x007b7040}},
          {0x80000000u, {0x80000004u, 0, 0, 0}},
          {0x80000001u, {0, 0, 0, 0}},
          {0x80000002u, {0x20202020, 0x20202020, 0x20202020, 0x6e492020}},
          {0x80000003u, {0x286c6574, 0x50202952, 0x69746e65, 0x52286d75}},
          {0x80000004u, {0x20342029, 0x20555043, 0x30342e32, 0x007a4847}}},
         "GenuineIntel",
         "x86 Family 15 Model 2 Stepping 7",
         "              Intel(R) Pentium(R) 4 CPU 2.40GHz",
         15,
         0x0207,
         true},
        // Prescott's D0, as with "Limit CPUID Maxval": SSE3 in ECX; 1 MB
        // of L2, descriptor 7C and 0x80000006's 1024 KB, 8 ways, 64 bytes.
        {"pentium-4-prescott",
         3000,
         {{0, kGenuineIntel2},
          {1, {0xf34, 0x00010800, 1, 0x7888111}},
          {2, {0x605b5001, 0, 0, 0x007c7040}},
          {0x80000000u, {0x80000008u, 0, 0, 0}},
          {0x80000001u, {0, 0, 0, 0}},
          {0x80000002u, {0x20202020, 0x20202020, 0x20202020, 0x6e492020}},
          {0x80000003u, {0x286c6574, 0x50202952, 0x69746e65, 0x52286d75}},
          {0x80000004u, {0x20342029, 0x20555043, 0x30302e33, 0x007a4847}},
          {0x80000005u, {0, 0, 0, 0}},
          {0x80000006u, {0, 0, 0x04006040, 0}},
          {0x80000007u, {0, 0, 0, 0}},
          {0x80000008u, {0x00002024, 0, 0, 0}}},
         "GenuineIntel",
         "x86 Family 15 Model 3 Stepping 4",
         "              Intel(R) Pentium(R) 4 CPU 3.00GHz",
         15,
         0x0304,
         true},
        // AMD's Table 23, model 6, less SYSCALL in the extended EDX.
        {"k6",
         233,
         {{0, kAuthenticAmd1},
          {1, {0x562, 0, 0, 0x800111}},
          {0x80000000u, {0x80000005u, 0, 0, 0}},
          {0x80000001u, {0x662, 0, 0, 0x800111}},
          {0x80000002u, {0x2d444d41, 0x6d74364b, 0x202f7720, 0x746c756d}},
          {0x80000003u, {0x64656d69, 0x65206169, 0x6e657478, 0x6e6f6973}},
          {0x80000004u, {0x73, 0, 0, 0}},
          {0x80000005u, {0, 0x02800140, 0x20020220, 0x20020220}}},
         "AuthenticAMD",
         "x86 Family 5 Model 6 Stepping 2",
         "AMD-K6tm w/ multimedia extensions",
         5,
         0x0602,
         true},
        // Table 23's model 8 and 9, less PGE and SYSCALL; 3DNow! in the
        // extended EDX (bit 31).
        {"k6-2",
         350,
         {{0, kAuthenticAmd1},
          {1, {0x58c, 0, 0, 0x800111}},
          {0x80000000u, {0x80000005u, 0, 0, 0}},
          {0x80000001u, {0x68c, 0, 0, 0x80800111}},
          {0x80000002u, {0x2d444d41, 0x7428364b, 0x3320296d, 0x72702044}},
          {0x80000003u, {0x7365636f, 0x00726f73, 0, 0}},
          {0x80000004u, {0, 0, 0, 0}},
          {0x80000005u, {0, 0x02800140, 0x20020220, 0x20020220}}},
         "AuthenticAMD",
         "x86 Family 5 Model 8 Stepping 12",
         "AMD-K6(tm) 3D processor",
         5,
         0x080c,
         true},
        {"k6-iii",
         450,
         {{0, kAuthenticAmd1},
          {1, {0x591, 0, 0, 0x800111}},
          {0x80000000u, {0x80000006u, 0, 0, 0}},
          {0x80000001u, {0x691, 0, 0, 0x80800111}},
          {0x80000002u, {0x2d444d41, 0x7428364b, 0x3320296d, 0x50202b44}},
          {0x80000003u, {0x65636f72, 0x726f7373, 0, 0}},
          {0x80000004u, {0, 0, 0, 0}},
          {0x80000005u, {0, 0x02800140, 0x20020220, 0x20020220}},
          {0x80000006u, {0, 0, 0x01004220, 0}}},
         "AuthenticAMD",
         "x86 Family 5 Model 9 Stepping 1",
         "AMD-K6(tm) 3D+ Processor",
         5,
         0x0901,
         true},
        // Table 22's model 4: 0x0183F9FF less what isn't run, and in the
        // extended EDX AMD's MMX (22), 3DNow!'s extensions (30) and 3DNow!.
        {"athlon",
         1000,
         {{0, kAuthenticAmd1},
          {1, {0x642, 0, 0, 0x01808111}},
          {0x80000000u, {0x80000006u, 0, 0, 0}},
          {0x80000001u, {0x742, 0, 0, 0xc1c08111}},
          {0x80000002u, {0x20444d41, 0x6c687441, 0x74286e6f, 0x5020296d}},
          {0x80000003u, {0x65636f72, 0x726f7373, 0, 0}},
          {0x80000004u, {0, 0, 0, 0}},
          {0x80000005u, {0x0408ff08, 0xff18ff10, 0x40020140, 0x40020140}},
          {0x80000006u, {0, 0x41004100, 0x01008140, 0}}},
         "AuthenticAMD",
         "x86 Family 6 Model 4 Stepping 2",
         "AMD Athlon(tm) Processor",
         6,
         0x0402,
         true},
        // Model 6 as the XP 1800+, with SSE (bit 25).
        {"athlon-xp",
         1533,
         {{0, kAuthenticAmd1},
          {1, {0x662, 0, 0, 0x03808111}},
          {0x80000000u, {0x80000006u, 0, 0, 0}},
          {0x80000001u, {0x762, 0, 0, 0xc1c08111}},
          {0x80000002u, {0x20444d41, 0x6c687441, 0x74286e6f, 0x5820296d}},
          {0x80000003u, {0x38312050, 0x002b3030, 0, 0}},
          {0x80000004u, {0, 0, 0, 0}},
          {0x80000005u, {0x0408ff08, 0xff18ff10, 0x40020140, 0x40020140}},
          {0x80000006u, {0, 0x41004100, 0x01008140, 0}}},
         "AuthenticAMD",
         "x86 Family 6 Model 6 Stepping 2",
         "AMD Athlon(tm) XP 1800+",
         6,
         0x0602,
         true},
    };
    return kList;
}

const x86::CpuProfile &profile(std::string_view id) {
    const x86::CpuProfile *p = x86::findCpuProfile(id);
    CHECK(p);
    static const x86::CpuProfile kNone{};
    return p ? *p : kNone;
}

// The profiles a list offers, in its order; legacy and unknown ids find none.
void testListed() {
    const std::span<const x86::CpuProfile> all = x86::cpuProfiles();
    CHECK(all.size() == expected().size());
    for (size_t i = 0; i < all.size() && i < expected().size(); ++i) {
        CHECK(all[i].id == expected()[i].id);
        CHECK(x86::findCpuProfile(all[i].id) == &all[i]);
        CHECK(!all[i].name.empty() && all[i].mhz == expected()[i].mhz);
    }
    CHECK(x86::kLegacyCpu == "legacy");
    CHECK(!x86::findCpuProfile(x86::kLegacyCpu));
    CHECK(!x86::findCpuProfile(""));
    CHECK(!x86::findCpuProfile("athlon-64"));
    CHECK(!x86::findCpuProfile("Pentium"));
}

// Each profile's leaves, run, whatever ECX holds and reportMmx says; and
// what a leaf it hasn't gives: Intel's the highest basic leaf's, bit 31
// of the leaf not looked at, AMD's zeros.
void testLeaves() {
    for (const Expected &e : expected()) {
        const x86::CpuProfile &p = profile(e.id);
        Machine m;
        m.cpu.cpuProfile = &p;
        for (const bool mmx : {false, true}) {
            m.cpu.reportMmx = mmx;
            for (const auto &[leaf, registers] : e.leaves)
                for (const uint32_t subleaf : {0u, 0x5a5a5a5au})
                    CHECK(cpuid(m, leaf, subleaf) == registers);
        }
        m.cpu.reportMmx = false;
        const Registers highest = e.leaves[e.leaves.size() > 2 && e.leaves[2].first == 2 ? 2 : 1].second;
        if (e.vendor == "GenuineIntel" && e.name.empty()) {
            for (const auto &[leaf, registers] : e.leaves)
                CHECK(cpuid(m, leaf | 0x80000000u) == registers);
            for (const uint32_t leaf : {3u, 4u, 0x7fffffffu, 0xffffffffu, 0x80000004u})
                CHECK(cpuid(m, leaf) == highest);
        } else if (e.vendor == "GenuineIntel") { // the Pentium 4's: extended leaves too
            const uint32_t beyond = e.leaves[3].second[0] + 1;
            for (const uint32_t leaf : {3u, 4u, 0x7fffffffu, beyond, 0xffffffffu})
                CHECK(cpuid(m, leaf) == highest);
        } else {
            // Above the highest standard leaf (1) and the highest extended.
            const uint32_t beyond = e.leaves[2].second[0] + 1;
            for (const uint32_t leaf : {2u, 3u, 0x40000000u, 0x7fffffffu, beyond, 0xffffffffu})
                CHECK(cpuid(m, leaf) == (Registers{0, 0, 0, 0}));
        }
        CHECK(p.vendor() == e.vendor);
        CHECK(p.identifier() == e.identifier);
        CHECK(p.nameString() == e.name);
        CHECK(p.family() == uint32_t(e.level) && (p.model() << 8 | p.stepping()) == e.revision);
        // Only what the processor here runs.
        CHECK(!(p.features() & ~x86::kImplementedFeatures));
        CHECK(!(p.moreFeatures() & ~x86::kCpuidSse3));
        CHECK(!(p.extendedFeatures() & ~x86::kImplementedExtendedFeatures));
    }
}

// Every feature a profile's CPUID reports runs: one instruction (or a
// pair) for each, as the E1 test in common.unit.x86 does for the default.
void testFeaturesRun() {
    struct Probe {
        uint32_t bit;
        std::vector<uint8_t> code;
    };
    const std::vector<Probe> probes = {
        {x86::kCpuidFpu, {0xd9, 0xe8, 0xdd, 0xd8, 0xc3}},                                     // fld1; fstp st0
        {x86::kCpuidTsc, {0x0f, 0x31, 0xc3}},                                                 // rdtsc
        {x86::kCpuidCx8, {0xf0, 0x0f, 0xc7, 0x0d, 0x00, 0x30, 0x00, 0x00, 0xc3}},             // lock cmpxchg8b [0x3000]
        {x86::kCpuidCmov,                                                                     // cmove eax, ecx; fld1;
         {0x0f, 0x44, 0xc1, 0xd9, 0xe8, 0xd9, 0xee, 0xda, 0xc1, 0xdb, 0xf1, 0xdd, 0xd8, 0xdd, // fldz; fcmovb st1;
          0xd8, 0xc3}},                                                                       // fcomi st1; 2x fstp
        {x86::kCpuidMmx, {0x0f, 0xfc, 0xc1, 0x0f, 0x77, 0xc3}},                               // paddb mm0, mm1; emms
        {x86::kCpuidFxsr,                                             // mov eax, esp; and eax, -16;
         {0x89, 0xe0, 0x83, 0xe0, 0xf0, 0x2d, 0, 2, 0, 0,             // sub eax, 512;
          0x0f, 0xae, 0x00, 0x0f, 0xae, 0x08, 0xc3}},                 // fxsave [eax]; fxrstor [eax]
        {x86::kCpuidSse, {0x0f, 0x57, 0xc0, 0x0f, 0x58, 0xc0, 0xc3}}, // xorps xmm0, xmm0; addps xmm0, xmm0
        {x86::kCpuidSse2,
         {0x66, 0x0f, 0xef, 0xc0, 0x66, 0x0f, 0x58, 0xc0, 0x66, 0x0f, 0xd4, 0xc0, 0xc3}}, // pxor, addpd, paddq xmm0
        {x86::kCpuidClfsh, {0x0f, 0xae, 0x3c, 0x24, 0xc3}},                               // clflush [esp]
    };
    // SSE3, in leaf 1's ECX: haddps xmm0, xmm0; movddup xmm0, xmm0; lddqu xmm0, [esp]
    const std::vector<uint8_t> sse3 = {0xf2, 0x0f, 0x7c, 0xc0, 0xf2, 0x0f, 0x12,
                                       0xc0, 0xf2, 0x0f, 0xf0, 0x04, 0x24, 0xc3};
    // AMD's, in 0x80000001's EDX: run exactly where reported, but AMD's MMX,
    // which SSE has too.
    const std::vector<Probe> amd = {
        {x86::kCpuidAmdMmx, // pshufw mm0, mm1, 1bh; sfence;
         {0x0f, 0x70, 0xc1, 0x1b, 0x0f, 0xae, 0xf8, 0x0f, 0x18, 0x04, 0x24, 0x0f, 0x77, 0xc3}}, // prefetchnta [esp]
        {x86::kCpuid3dNow,                                                                // femms; pfadd mm0, mm1;
         {0x0f, 0x0e, 0x0f, 0x0f, 0xc1, 0x9e, 0x0f, 0x0d, 0x04, 0x24, 0x0f, 0x0e, 0xc3}}, // prefetch [esp]; femms
        {x86::kCpuid3dNowExt, {0x0f, 0x0f, 0xc1, 0xbb, 0x0f, 0x0e, 0xc3}},                // pswapd mm0, mm1; femms
    };
    for (const Expected &e : expected()) {
        const x86::CpuProfile &p = profile(e.id);
        Machine m;
        m.cpu.cpuProfile = &p;
        const std::optional<Registers> leaf1 = cpuid(m, 1);
        const std::optional<Registers> top = cpuid(m, 0x80000000u);
        CHECK(leaf1 && top);
        if (!leaf1 || !top)
            continue;
        uint32_t reported = (*leaf1)[3];
        uint32_t extendedEdx = 0;
        if ((*top)[0] >= 0x80000001u) {
            const std::optional<Registers> extended = cpuid(m, 0x80000001u);
            CHECK(extended);
            extendedEdx = extended ? (*extended)[3] : 0;
        }
        CHECK(!(extendedEdx & ~x86::kImplementedExtendedFeatures));
        reported |= extendedEdx & x86::kImplementedFeatures;
        CHECK(!(reported & ~x86::kImplementedFeatures));
        for (const Probe &probe : amd) {
            const bool ran = m.run(probe.code);
            CHECK(ran == bool(extendedEdx & probe.bit) ||
                  (probe.bit == x86::kCpuidAmdMmx && ran && (p.features() & x86::kCpuidSse)));
        }
        uint32_t ran = 0;
        for (const Probe &probe : probes)
            if (reported & probe.bit) {
                const bool ok = m.run(probe.code);
                CHECK(ok);
                ran |= ok ? probe.bit : 0;
            }
        CHECK(ran == reported);
        CHECK(m.run(sse3) == bool((*leaf1)[2] & x86::kCpuidSse3));
    }
}

// GetSystemInfo, GetNativeSystemInfo and IsProcessorFeaturePresent as the
// profile's CPUID has it, and the registry's key for the processor.
void testWindows() {
    for (const Expected &e : expected()) {
        const x86::CpuProfile &p = profile(e.id);
        Machine m;
        m.process.setCpuProfile(&p);
        CHECK(m.cpu.cpuProfile == &p && m.process.cpuMhz() == e.mhz);
        m.process.provideXpCalls();
        for (const char *name : {"GetSystemInfo", "GetNativeSystemInfo"}) {
            const uint32_t info = m.block(40);
            for (uint32_t i = 0; i < 40; ++i)
                m.cpu.write8(info + i, 0xcc);
            m.call(kKernel, name, {info});
            const uint32_t words[8] = {0, 4096, 0x10000, 0x7ffeffff, 1, 1, 586, 0x10000};
            for (uint32_t i = 0; i < 8; ++i)
                CHECK(m.cpu.read32(info + 4 * i) == words[i]);
            CHECK(m.cpu.read16(info + 32) == e.level && m.cpu.read16(info + 34) == e.revision);
            CHECK(m.cpu.read32(info + 36) == 0xccccccccu);
        }
        for (uint32_t feature = 0; feature <= 24; ++feature) {
            const bool sse = p.features() & x86::kCpuidSse;
            const bool sse2 = p.features() & x86::kCpuidSse2;
            // PF_SSE3_INSTRUCTIONS_AVAILABLE (13) isn't Windows XP's.
            const uint32_t present = feature == 2 || feature == 8 || (feature == 3 && e.mmx) || (feature == 6 && sse) ||
                                     (feature == 10 && sse2) ||
                                     (feature == 7 && (p.extendedFeatures() & x86::kCpuid3dNow));
            CHECK(m.call(kKernel, "IsProcessorFeaturePresent", {feature}) == present);
        }

        // The key, as the program reads it.
        const uint32_t handle = m.block(4);
        CHECK(m.call(kRegistry, "RegOpenKeyExA",
                     {kHklm, m.text("HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"), 0, 0x20019, handle}) == 0);
        const uint32_t key = m.cpu.read32(handle);
        const uint32_t type = m.block(4);
        const uint32_t data = m.block(64);
        const uint32_t size = m.block(4);
        auto query = [&](const char *value) -> std::optional<std::string> {
            m.cpu.write32(size, 64);
            if (m.call(kRegistry, "RegQueryValueExA", {key, m.text(value), 0, type, data, size}) != 0)
                return std::nullopt;
            std::string bytes;
            for (uint32_t i = 0; i < m.cpu.read32(size); ++i)
                bytes += char(m.cpu.read8(data + i));
            return bytes;
        };
        const std::optional<std::string> mhz = query("~MHz");
        CHECK(mhz && m.cpu.read32(type) == 4 && mhz->size() == 4 && m.cpu.read32(data) == e.mhz);
        CHECK(query("VendorIdentifier") == std::string(e.vendor) + '\0' && m.cpu.read32(type) == 1);
        CHECK(query("Identifier") == std::string(e.identifier) + '\0' && m.cpu.read32(type) == 1);
        if (e.name.empty())
            CHECK(!query("ProcessorNameString"));
        else
            CHECK(query("ProcessorNameString") == std::string(e.name) + '\0');
    }
    // A clock asked for is the key's too.
    Machine m;
    m.process.setCpuProfile(&profile("pentium-ii"), 450);
    const std::optional<std::vector<uint8_t>> mhz = m.process.registryValue(kProcessorKey, "~MHz");
    CHECK(mhz && *mhz == (std::vector<uint8_t>{0xc2, 0x01, 0, 0}));
}

// RDTSC at the profile's clock, or at one asked for, whichever of
// setCpuProfile and timeStampFromClock comes first; a clock with no
// profile changes only that.
void testClock() {
    for (const bool profileFirst : {true, false}) {
        for (const uint32_t asked : {0u, 450u}) {
            Machine m;
            uint32_t ms = 10;
            m.process.milliseconds = [&] { return ms; };
            if (profileFirst)
                m.process.setCpuProfile(&profile("pentium-ii"), asked);
            m.process.timeStampFromClock();
            if (!profileFirst)
                m.process.setCpuProfile(&profile("pentium-ii"), asked);
            const uint64_t perMs = (asked ? asked : 266) * 1000ull;
            CHECK(m.process.cpuMhz() * 1000ull == perMs);
            CHECK(rdtsc(m) == 10 * perMs);
            spin(m, 600000);
            CHECK(rdtsc(m) == 11 * perMs - 1);
            ms = 11;
            CHECK(rdtsc(m) == 11 * perMs);
        }
    }
    // Without timeStampFromClock, RDTSC still counts instructions.
    {
        Machine m;
        m.process.setCpuProfile(&profile("k6"));
        const uint64_t t = rdtsc(m);
        CHECK(t > 0 && t <= m.cpu.executed());
    }
    // A clock without a profile: the counter's alone.
    Machine m;
    CHECK(m.process.cpuMhz() == 1000);
    uint32_t ms = 10;
    m.process.milliseconds = [&] { return ms; };
    m.process.timeStampFromClock();
    m.process.setCpuProfile(nullptr, 300);
    CHECK(m.process.cpuMhz() == 300 && !m.cpu.cpuProfile);
    CHECK(rdtsc(m) == 3000000);
    CHECK(cpuid(m, 1) == (Registers{0x543, 0, 0, 0x111}));
    CHECK(!m.process.registryValue(kProcessorKey, "~MHz"));
    m.process.setCpuProfile(nullptr);
    CHECK(m.process.cpuMhz() == 1000);
}

// Setting a profile, or none, adds no function, takes no memory and
// writes none of the program's: the next function provided has the
// address it would have had, and memory is byte for byte the same.
void testAddsNothing() {
    auto probe = [](Machine &m) { return m.process.provide("PROBE.dll", "Probe", [](Cpu &) { return 0u; }); };
    Machine plain;
    const uint32_t free = plain.process.memory().freeBytes();
    const uint32_t first = probe(plain);
    plain.process.provideXpCalls();
    const uint32_t afterXp = probe(plain);
    for (const char *id : {"", "pentium-mmx", "k6"}) {
        Machine m;
        m.process.setCpuProfile(*id ? &profile(id) : nullptr, *id == 'k' ? 300 : 0);
        CHECK(m.process.memory().freeBytes() == free);
        CHECK(m.cpu.memory() == plain.cpu.memory());
        CHECK(probe(m) == first);
        m.process.provideXpCalls();
        CHECK(probe(m) == afterXp);
        CHECK(m.cpu.memory() == plain.cpu.memory());
    }
}

} // namespace

static const test::Suite kSuite("common.unit.cpu_profiles",
                                {{"legacy cpuid", [](const std::filesystem::path &) { testLegacyCpuid(); }},
                                 {"legacy windows", [](const std::filesystem::path &) { testLegacyWindows(); }},
                                 {"legacy clock", [](const std::filesystem::path &) { testLegacyClock(); }},
                                 {"listed", [](const std::filesystem::path &) { testListed(); }},
                                 {"leaves", [](const std::filesystem::path &) { testLeaves(); }},
                                 {"features run", [](const std::filesystem::path &) { testFeaturesRun(); }},
                                 {"windows", [](const std::filesystem::path &) { testWindows(); }},
                                 {"clock", [](const std::filesystem::path &) { testClock(); }},
                                 {"adds nothing", [](const std::filesystem::path &) { testAddsNothing(); }}});
