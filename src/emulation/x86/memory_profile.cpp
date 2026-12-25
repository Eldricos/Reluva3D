// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/memory_profile.h"

#include <array>

namespace reluva::x86 {

namespace {

// A page file half as large again as the memory, as Windows XP's setup
// makes it (docs/common/x86/windows.md#memory-under-a-profile).
constexpr MemoryProfile profile(std::string_view id, std::string_view name, uint32_t ramMb) {
    return {id, name, ramMb, ramMb + ramMb / 2};
}

constexpr std::array kProfiles = {
    profile("16mb", "16 MB", 16),    profile("32mb", "32 MB", 32),    profile("64mb", "64 MB", 64),
    profile("128mb", "128 MB", 128), profile("256mb", "256 MB", 256), profile("512mb", "512 MB", 512),
    profile("1gb", "1 GB", 1024),    profile("2gb", "2 GB", 2048),    profile("3gb", "3 GB", 3072),
};

} // namespace

std::span<const MemoryProfile> memoryProfiles() {
    return kProfiles;
}

const MemoryProfile *findMemoryProfile(std::string_view id) {
    for (const MemoryProfile &profile : kProfiles)
        if (profile.id == id)
            return &profile;
    return nullptr;
}

} // namespace reluva::x86
