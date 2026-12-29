// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/cpu_profile.h"

#include <array>
#include <cstdio>

namespace reluva::x86 {

namespace {

// The vendor strings, as leaf 0 leaves them in EBX, ECX and EDX.
constexpr uint32_t kGenuine = 0x756e6547;  // "Genu"
constexpr uint32_t kIntelEcx = 0x6c65746e; // "ntel"
constexpr uint32_t kIntelEdx = 0x49656e69; // "ineI"
constexpr uint32_t kAuth = 0x68747541;     // "Auth"
constexpr uint32_t kAmdEcx = 0x444d4163;   // "cAMD"
constexpr uint32_t kAmdEdx = 0x69746e65;   // "enti"

// Each signature is one stepping Intel's specification updates list for
// that clock (docs/common/x86/cpu-profiles.md). Leaf 1's EBX and ECX are
// reserved on all of them, and zero here.

// 133 MHz, stepping cC0 (242480-041).
constexpr std::array kPentium = {
    CpuidLeaf{0, 1, kGenuine, kIntelEcx, kIntelEdx},
    CpuidLeaf{1, 0x52c, 0, 0, kCpuidFpu | kCpuidTsc | kCpuidCx8},
};

// 200 MHz, stepping xB1 (242480-041): the default's signature, without a
// profile.
constexpr std::array kPentiumMmx = {
    CpuidLeaf{0, 1, kGenuine, kIntelEcx, kIntelEdx},
    CpuidLeaf{1, 0x543, 0, 0, kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidMmx},
};

// 200 MHz, stepping sB1, 256 KB of L2 (242689-035); leaf 2 is AP-485's
// Table 8. Its SEP bit is left out, as AP-485 says to ignore it on this
// model.
constexpr std::array kPentiumPro = {
    CpuidLeaf{0, 2, kGenuine, kIntelEcx, kIntelEdx},
    CpuidLeaf{1, 0x619, 0, 0, kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidCmov},
    CpuidLeaf{2, 0x03020101, 0, 0, 0x06040a42},
};

// Model 3 at 266 MHz, stepping C1, 512 KB of L2 (243337-022); leaf 2 is
// AP-485's Table 9.
constexpr std::array kPentiumII = {
    CpuidLeaf{0, 2, kGenuine, kIntelEcx, kIntelEdx},
    CpuidLeaf{1, 0x634, 0, 0, kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidCmov | kCpuidMmx},
    CpuidLeaf{2, 0x03020101, 0, 0, 0x0c040843},
};

// Katmai (model 7) at 500 MHz, stepping kC0, 512 KB of L2 (244453); its
// caches are the Pentium II's above, and so its leaf 2. The processor
// serial number is off, as the BIOS could set it, which takes leaf 3 and
// its bit away.
constexpr std::array kPentiumIII = {
    CpuidLeaf{0, 2, kGenuine, kIntelEcx, kIntelEdx},
    CpuidLeaf{1, 0x673, 0, 0, kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidCmov | kCpuidMmx | kCpuidFxsr | kCpuidSse},
    CpuidLeaf{2, 0x03020101, 0, 0, 0x0c040843},
};
// The Pentium 4's names are right-justified in their 48 bytes, with
// spaces before *(inferred)*.
constexpr uint32_t kSpaces = 0x20202020;

// Northwood (model 2) at 2.4 GHz, stepping C1, 512 KB of L2 (249199). Leaf
// 1's EBX: brand index 9, CLFLUSH's line of 8 quadwords, one logical
// processor; leaf 2 is AP-485's descriptors for its caches (8 KB of L1
// data, a trace cache of 12K micro-operations, 512 KB of L2).
constexpr std::array kPentium4 = {
    CpuidLeaf{0, 2, kGenuine, kIntelEcx, kIntelEdx},
    CpuidLeaf{1, 0xf27, 0x00010809, 0,
              kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidCmov | kCpuidClfsh | kCpuidMmx | kCpuidFxsr | kCpuidSse |
                  kCpuidSse2},
    CpuidLeaf{2, 0x665b5001, 0, 0, 0x007b7040},
    CpuidLeaf{0x80000000u, 0x80000004u, 0, 0, 0},
    CpuidLeaf{0x80000001u, 0, 0, 0, 0},
    CpuidLeaf{0x80000002u, kSpaces, kSpaces, kSpaces, 0x6e492020},          // "              In"
    CpuidLeaf{0x80000003u, 0x286c6574, 0x50202952, 0x69746e65, 0x52286d75}, // "tel(R) Pentium(R"
    CpuidLeaf{0x80000004u, 0x20342029, 0x20555043, 0x30342e32, 0x007a4847}, // ") 4 CPU 2.40GHz"
};

// Prescott (model 3) at 3 GHz, stepping D0, 1 MB of L2 (302352), as with
// its BIOS's "Limit CPUID Maxval" on, which Windows NT 4.0 and 2000 needed:
// the highest basic leaf is then 2 (SDM vol. 4, IA32_MISC_ENABLE bit 22),
// so leaves 4 and 5 aren't typed in. SSE3 without MONITOR, which isn't
// run, and Hyper-Threading off. Leaf 2's descriptors are AP-485's for its
// caches (16 KB of L1 data, the trace cache, 1 MB of L2); 0x80000006 has
// the L2 and 0x80000008 the address sizes, 36 bits physical, 32 linear.
constexpr std::array kPentium4Prescott = {
    CpuidLeaf{0, 2, kGenuine, kIntelEcx, kIntelEdx},
    CpuidLeaf{1, 0xf34, 0x00010800, kCpuidSse3,
              kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidCmov | kCpuidClfsh | kCpuidMmx | kCpuidFxsr | kCpuidSse |
                  kCpuidSse2},
    CpuidLeaf{2, 0x605b5001, 0, 0, 0x007c7040},
    CpuidLeaf{0x80000000u, 0x80000008u, 0, 0, 0},
    CpuidLeaf{0x80000001u, 0, 0, 0, 0},
    CpuidLeaf{0x80000002u, kSpaces, kSpaces, kSpaces, 0x6e492020},          // "              In"
    CpuidLeaf{0x80000003u, 0x286c6574, 0x50202952, 0x69746e65, 0x52286d75}, // "tel(R) Pentium(R"
    CpuidLeaf{0x80000004u, 0x20342029, 0x20555043, 0x30302e33, 0x007a4847}, // ") 4 CPU 3.00GHz"
    CpuidLeaf{0x80000005u, 0, 0, 0, 0},
    CpuidLeaf{0x80000006u, 0, 0, 0x04006040, 0},
    CpuidLeaf{0x80000007u, 0, 0, 0, 0},
    CpuidLeaf{0x80000008u, 0x00002024, 0, 0, 0},
};

// Model 6 at 233 MHz: AMD's Table 23 (20734R), its stepping (X there) 2
// by guess. The extended EDX lacks SYSCALL (bit 10), which the processor
// here hasn't.
constexpr std::array kK6 = {
    CpuidLeaf{0, 1, kAuth, kAmdEcx, kAmdEdx},
    CpuidLeaf{1, 0x562, 0, 0, kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidMmx},
    CpuidLeaf{0x80000000u, 0x80000005u, 0, 0, 0},
    CpuidLeaf{0x80000001u, 0x662, 0, 0, kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidMmx},
    CpuidLeaf{0x80000002u, 0x2d444d41, 0x6d74364b, 0x202f7720, 0x746c756d}, // "AMD-K6tm w/ mult"
    CpuidLeaf{0x80000003u, 0x64656d69, 0x65206169, 0x6e657478, 0x6e6f6973}, // "imedia extension"
    CpuidLeaf{0x80000004u, 0x00000073, 0, 0, 0},                            // "s"
    CpuidLeaf{0x80000005u, 0, 0x02800140, 0x20020220, 0x20020220},          // the L1 caches and TLBs
};

// AMD's Tables 22 and 23 (20734R) for the K6-2, the K6-III and the
// Athlon; the steppings, which AMD gives as X, are guesses. The extended
// EDX keeps, of what Reluva runs, AMD's MMX extensions and 3DNow!.
constexpr uint32_t kAmdBasic = kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidMmx;
constexpr uint32_t kAthlonBasic = kAmdBasic | kCpuidCmov | kCpuidFxsr;
constexpr uint32_t kAthlonExtended = kAthlonBasic | kCpuidAmdMmx | kCpuid3dNowExt | kCpuid3dNow;

// Model 8 at 350 MHz.
constexpr std::array kK62 = {
    CpuidLeaf{0, 1, kAuth, kAmdEcx, kAmdEdx},
    CpuidLeaf{1, 0x58c, 0, 0, kAmdBasic},
    CpuidLeaf{0x80000000u, 0x80000005u, 0, 0, 0},
    CpuidLeaf{0x80000001u, 0x68c, 0, 0, kAmdBasic | kCpuid3dNow},
    CpuidLeaf{0x80000002u, 0x2d444d41, 0x7428364b, 0x3320296d, 0x72702044}, // "AMD-K6(tm) 3D pr"
    CpuidLeaf{0x80000003u, 0x7365636f, 0x00726f73, 0, 0},                   // "ocessor"
    CpuidLeaf{0x80000004u, 0, 0, 0, 0},
    CpuidLeaf{0x80000005u, 0, 0x02800140, 0x20020220, 0x20020220},
};

// Model 9 at 450 MHz, its 256 KB of L2 in 0x80000006.
constexpr std::array kK6III = {
    CpuidLeaf{0, 1, kAuth, kAmdEcx, kAmdEdx},
    CpuidLeaf{1, 0x591, 0, 0, kAmdBasic},
    CpuidLeaf{0x80000000u, 0x80000006u, 0, 0, 0},
    CpuidLeaf{0x80000001u, 0x691, 0, 0, kAmdBasic | kCpuid3dNow},
    CpuidLeaf{0x80000002u, 0x2d444d41, 0x7428364b, 0x3320296d, 0x50202b44}, // "AMD-K6(tm) 3D+ P"
    CpuidLeaf{0x80000003u, 0x65636f72, 0x726f7373, 0, 0},                   // "rocessor"
    CpuidLeaf{0x80000004u, 0, 0, 0, 0},
    CpuidLeaf{0x80000005u, 0, 0x02800140, 0x20020220, 0x20020220},
    CpuidLeaf{0x80000006u, 0, 0, 0x01004220, 0},
};

// Model 4 at 1 GHz, with 256 KB of L2, 16-way (Table 22's note 3).
constexpr std::array kAthlon = {
    CpuidLeaf{0, 1, kAuth, kAmdEcx, kAmdEdx},
    CpuidLeaf{1, 0x642, 0, 0, kAthlonBasic},
    CpuidLeaf{0x80000000u, 0x80000006u, 0, 0, 0},
    CpuidLeaf{0x80000001u, 0x742, 0, 0, kAthlonExtended},
    CpuidLeaf{0x80000002u, 0x20444d41, 0x6c687441, 0x74286e6f, 0x5020296d}, // "AMD Athlon(tm) P"
    CpuidLeaf{0x80000003u, 0x65636f72, 0x726f7373, 0, 0},                   // "rocessor"
    CpuidLeaf{0x80000004u, 0, 0, 0, 0},
    CpuidLeaf{0x80000005u, 0x0408ff08, 0xff18ff10, 0x40020140, 0x40020140},
    CpuidLeaf{0x80000006u, 0, 0x41004100, 0x01008140, 0},
};

// Model 6 (Palomino), 0x662, as an Athlon XP 1800+ at 1533 MHz (20734
// rev. 3.13, Tables 3, 10 and 13), with SSE, which its BIOS turns on.
// Its other leaves are the Athlon model 4's, with the same 256 KB of L2,
// for want of AMD's values for it *(inferred)*.
constexpr std::array kAthlonXp = {
    CpuidLeaf{0, 1, kAuth, kAmdEcx, kAmdEdx},
    CpuidLeaf{1, 0x662, 0, 0, kAthlonBasic | kCpuidSse},
    CpuidLeaf{0x80000000u, 0x80000006u, 0, 0, 0},
    CpuidLeaf{0x80000001u, 0x762, 0, 0, kAthlonExtended},
    CpuidLeaf{0x80000002u, 0x20444d41, 0x6c687441, 0x74286e6f, 0x5820296d}, // "AMD Athlon(tm) X"
    CpuidLeaf{0x80000003u, 0x38312050, 0x002b3030, 0, 0},                   // "P 1800+"
    CpuidLeaf{0x80000004u, 0, 0, 0, 0},
    CpuidLeaf{0x80000005u, 0x0408ff08, 0xff18ff10, 0x40020140, 0x40020140},
    CpuidLeaf{0x80000006u, 0, 0x41004100, 0x01008140, 0},
};

constexpr std::array kProfiles = {
    CpuProfile{"pentium", "Pentium", 133, kPentium, CpuProfile::Beyond::kHighestBasic},
    CpuProfile{"pentium-mmx", "Pentium MMX", 200, kPentiumMmx, CpuProfile::Beyond::kHighestBasic},
    CpuProfile{"pentium-pro", "Pentium Pro", 200, kPentiumPro, CpuProfile::Beyond::kHighestBasic},
    CpuProfile{"pentium-ii", "Pentium II", 266, kPentiumII, CpuProfile::Beyond::kHighestBasic},
    CpuProfile{"pentium-iii", "Pentium III", 500, kPentiumIII, CpuProfile::Beyond::kHighestBasic},
    CpuProfile{"pentium-4", "Pentium 4", 2400, kPentium4, CpuProfile::Beyond::kIntelExtended},
    CpuProfile{"pentium-4-prescott", "Pentium 4 Prescott", 3000, kPentium4Prescott, CpuProfile::Beyond::kIntelExtended},
    CpuProfile{"k6", "AMD-K6", 233, kK6, CpuProfile::Beyond::kZero},
    CpuProfile{"k6-2", "AMD-K6-2", 350, kK62, CpuProfile::Beyond::kZero},
    CpuProfile{"k6-iii", "AMD-K6-III", 450, kK6III, CpuProfile::Beyond::kZero},
    CpuProfile{"athlon", "AMD Athlon", 1000, kAthlon, CpuProfile::Beyond::kZero},
    CpuProfile{"athlon-xp", "AMD Athlon XP", 1533, kAthlonXp, CpuProfile::Beyond::kZero},
};

void appendText(std::string &s, uint32_t word) {
    for (int i = 0; i < 4; ++i)
        s += char(word >> (8 * i));
}

} // namespace

CpuidLeaf CpuProfile::cpuid(uint32_t leaf) const {
    const uint32_t highest = leaves.front().eax;
    if (beyond == Beyond::kHighestBasic) {
        leaf &= 0x7fffffffu;
        if (leaf > highest)
            leaf = highest;
    } else if (beyond == Beyond::kIntelExtended) {
        uint32_t highestExtended = 0;
        for (const CpuidLeaf &l : leaves)
            if (l.leaf == 0x80000000u)
                highestExtended = l.eax;
        if (leaf & 0x80000000u ? leaf > highestExtended : leaf > highest)
            leaf = highest;
    }
    for (const CpuidLeaf &l : leaves)
        if (l.leaf == leaf)
            return l;
    return CpuidLeaf{leaf};
}

uint32_t CpuProfile::extendedFeatures() const {
    return cpuid(0x80000000u).eax >= 0x80000001u ? cpuid(0x80000001u).edx : 0;
}

std::string CpuProfile::vendor() const {
    const CpuidLeaf l = cpuid(0);
    std::string s;
    for (const uint32_t word : {l.ebx, l.edx, l.ecx})
        appendText(s, word);
    return s;
}

std::string CpuProfile::nameString() const {
    if (cpuid(0x80000000u).eax < 0x80000004u)
        return {};
    std::string s;
    for (uint32_t leaf = 0x80000002u; leaf <= 0x80000004u; ++leaf) {
        const CpuidLeaf l = cpuid(leaf);
        for (const uint32_t word : {l.eax, l.ebx, l.ecx, l.edx})
            appendText(s, word);
    }
    return s.substr(0, s.find('\0'));
}

std::string CpuProfile::identifier() const {
    char text[64];
    std::snprintf(text, sizeof text, "x86 Family %u Model %u Stepping %u", unsigned(family()), unsigned(model()),
                  unsigned(stepping()));
    return text;
}

std::span<const CpuProfile> cpuProfiles() {
    return kProfiles;
}

const CpuProfile *findCpuProfile(std::string_view id) {
    for (const CpuProfile &p : kProfiles)
        if (p.id == id)
            return &p;
    return nullptr;
}

} // namespace reluva::x86
