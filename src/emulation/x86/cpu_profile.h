// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The processors a hosted program can be told it runs on
// (docs/common/x86/cpu-profiles.md): what CPUID answers for each, with
// only the features Reluva's processor runs, and its clock, for RDTSC and
// what Windows says of the processor.

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace reluva::x86 {

/** What CPUID leaves in EAX, EBX, ECX and EDX for one leaf (its input EAX). */
struct CpuidLeaf {
    uint32_t leaf = 0;
    uint32_t eax = 0;
    uint32_t ebx = 0;
    uint32_t ecx = 0;
    uint32_t edx = 0;
};

/** Leaf 1's EDX bits for the features Reluva's processor runs (AP-485, Table 5). */
///@{
inline constexpr uint32_t kCpuidFpu = 1u << 0;
inline constexpr uint32_t kCpuidTsc = 1u << 4;
inline constexpr uint32_t kCpuidCx8 = 1u << 8;
inline constexpr uint32_t kCpuidCmov = 1u << 15; // with the FPU's, FCMOVcc and FCOMI too
inline constexpr uint32_t kCpuidClfsh = 1u << 19;
inline constexpr uint32_t kCpuidMmx = 1u << 23;
inline constexpr uint32_t kCpuidFxsr = 1u << 24;
inline constexpr uint32_t kCpuidSse = 1u << 25; // with SSE's MMX-register instructions
inline constexpr uint32_t kCpuidSse2 = 1u << 26;
inline constexpr uint32_t kImplementedFeatures =
    kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidCmov | kCpuidMmx | kCpuidFxsr | kCpuidSse | kCpuidSse2 | kCpuidClfsh;
///@}
/**
 * Leaf 0x80000001's EDX bits for AMD's additions Reluva's processor runs
 * (AMD 20734, Table 4): its MMX extensions, SSE's MMX-register instructions
 * without SSE; 3DNow!'s, and the Athlon's to it.
 */
///@{
inline constexpr uint32_t kCpuidAmdMmx = 1u << 22;
inline constexpr uint32_t kCpuid3dNowExt = 1u << 30;
inline constexpr uint32_t kCpuid3dNow = 1u << 31;
/** With the bits AMD's extended EDX repeats from leaf 1's. */
inline constexpr uint32_t kImplementedExtendedFeatures = kCpuidFpu | kCpuidTsc | kCpuidCx8 | kCpuidCmov | kCpuidMmx |
                                                         kCpuidFxsr | kCpuidAmdMmx | kCpuid3dNowExt | kCpuid3dNow;
///@}
/** Leaf 1's ECX bit for SSE3, without MONITOR and MWAIT, which have their own (bit 3) and aren't run. */
inline constexpr uint32_t kCpuidSse3 = 1u << 0;

/** The cpu setting's value for no profile: CPUID's default answers, which no profile describes. */
inline constexpr std::string_view kLegacyCpu = "legacy";

/**
 * A processor of the time: the leaves its CPUID answers, its feature bits
 * cut down to kImplementedFeatures, and its usual clock.
 */
struct CpuProfile {
    /** What CPUID gives for a leaf the processor hasn't. */
    enum class Beyond : uint8_t {
        // Intel's before the Pentium 4: no extended leaves, bit 31 of the
        // input taken as clear, and a leaf above the highest basic one
        // answered as that one (SDM vol. 1, 21.1.3).
        kHighestBasic,
        // The Pentium 4's: a basic leaf above the highest, or an extended
        // one above the highest extended, answered as the highest basic one
        // (SDM vol. 2, CPUID).
        kIntelExtended,
        // AMD's: zero in all four registers (20734 rev. 3.13, 2.1).
        kZero,
    };

    std::string_view id;               // the cpu setting's value: "pentium-mmx"
    std::string_view name;             // to list it by: "Pentium MMX"
    uint32_t mhz = 0;                  // the clock it's taken to run at, unless another is asked for
    std::span<const CpuidLeaf> leaves; // by leaf: the basic ones from 0, then any extended ones
    Beyond beyond = Beyond::kHighestBasic;

    /** What CPUID leaves in the registers for input EAX `leaf`; none of these processors reads ECX. */
    CpuidLeaf cpuid(uint32_t leaf) const;
    /** Leaf 1's signature, and its fields. */
    ///@{
    uint32_t signature() const { return cpuid(1).eax; }
    uint32_t family() const { return (signature() >> 8) & 0xf; }
    uint32_t model() const { return (signature() >> 4) & 0xf; }
    uint32_t stepping() const { return signature() & 0xf; }
    ///@}
    /** Leaf 1's EDX. */
    uint32_t features() const { return cpuid(1).edx; }
    /** Leaf 1's ECX. */
    uint32_t moreFeatures() const { return cpuid(1).ecx; }
    /** Leaf 0x80000001's EDX; 0 for a processor without extended leaves. */
    uint32_t extendedFeatures() const;
    /** Leaf 0's vendor: "GenuineIntel", "AuthenticAMD". */
    std::string vendor() const;
    /** The name leaves 0x80000002 to 0x80000004 spell, up to its NUL; empty for a processor without them. */
    std::string nameString() const;
    /** Windows' name for it, from the signature: "x86 Family 5 Model 4 Stepping 3". */
    std::string identifier() const;
};

/** The processors offered, in the order a list of them gives them. */
std::span<const CpuProfile> cpuProfiles();

/**
 * The profile whose id is `id`.
 * @return Null for kLegacyCpu, and for an id no profile has.
 */
const CpuProfile *findCpuProfile(std::string_view id);

} // namespace reluva::x86
