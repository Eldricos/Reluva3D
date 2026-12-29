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

constexpr std::array kProfiles = {
    CpuProfile{"pentium", "Pentium", 133, kPentium, CpuProfile::Beyond::kHighestBasic},
    CpuProfile{"pentium-mmx", "Pentium MMX", 200, kPentiumMmx, CpuProfile::Beyond::kHighestBasic},
    CpuProfile{"pentium-pro", "Pentium Pro", 200, kPentiumPro, CpuProfile::Beyond::kHighestBasic},
    CpuProfile{"pentium-ii", "Pentium II", 266, kPentiumII, CpuProfile::Beyond::kHighestBasic},
    CpuProfile{"pentium-iii", "Pentium III", 500, kPentiumIII, CpuProfile::Beyond::kHighestBasic},
    CpuProfile{"k6", "AMD-K6", 233, kK6, CpuProfile::Beyond::kZero},
};

void appendText(std::string &s, uint32_t word) {
    for (int i = 0; i < 4; ++i)
        s += char(word >> (8 * i));
}

} // namespace

CpuidLeaf CpuProfile::cpuid(uint32_t leaf) const {
    if (beyond == Beyond::kHighestBasic) {
        leaf &= 0x7fffffffu;
        const uint32_t highest = leaves.front().eax;
        if (leaf > highest)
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
