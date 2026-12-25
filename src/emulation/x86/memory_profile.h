// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The memory a hosted program can be told its machine has
// (docs/common/x86/windows.md#memory-under-a-profile): what
// GlobalMemoryStatus and GlobalMemoryStatusEx report, and the emulated
// memory a process under one is given.

#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace reluva::x86 {

/** The memory setting's value for no profile: the default's answers, 256 MB and the process's memory free. */
inline constexpr std::string_view kLegacyMemory = "legacy";

/**
 * The emulated memory a process under a profile has (Cpu's memorySize):
 * the 2 GB a program's addresses reach on Windows without 4GT, so large
 * reservations fit. Only the pages used take the host's memory.
 */
inline constexpr uint32_t kProfileMemorySize = 0x80000000u;

/** A machine's memory, as Windows reports it. */
struct MemoryProfile {
    std::string_view id;   // the memory setting's value: "64mb"
    std::string_view name; // to list it by: "64 MB"
    uint32_t ramMb = 0;
    uint32_t pageFileMb = 0; // the page file on its disk

    /** The memory and the page file, in bytes. */
    ///@{
    uint64_t ram() const { return uint64_t(ramMb) << 20; }
    uint64_t pageFile() const { return uint64_t(pageFileMb) << 20; }
    ///@}
};

/** The profiles offered, smallest first, in the order a list of them gives them. */
std::span<const MemoryProfile> memoryProfiles();

/**
 * The profile whose id is `id`.
 * @return Null for kLegacyMemory, and for an id no profile has.
 */
const MemoryProfile *findMemoryProfile(std::string_view id);

/** The emulated memory for a process under `profile`: kProfileMemorySize, or `usual`, the host's own, without one. */
inline uint32_t memorySizeFor(const MemoryProfile *profile, uint32_t usual) {
    return profile ? kProfileMemorySize : usual;
}

} // namespace reluva::x86
