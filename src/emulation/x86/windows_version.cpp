// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/windows_version.h"

#include <array>

namespace reluva::x86 {

namespace {

// Where each value comes from, and how sure it is, is in
// docs/common/x86/windows.md#windows-versions.

// VER_SUITE_TERMINAL and VER_SUITE_SINGLEUSERTS: Remote Desktop, one
// session at a time, as XP Professional has it.
constexpr uint16_t kXpSuites = 0x0010 | 0x0100;
constexpr uint8_t kWorkstation = 1; // VER_NT_WORKSTATION

// GetVersion on 95 to Me: bit 31 set, and the rest of the high word
// reserved, here bit 30 as Reluva's NFS and Yahtzee hosts have it.
constexpr uint32_t packed9x(uint32_t major, uint32_t minor) {
    return 0xc0000000u | minor << 8 | major;
}

// On NT, the build above the version.
constexpr uint32_t packedNt(uint32_t major, uint32_t minor, uint32_t build) {
    return build << 16 | minor << 8 | major;
}

constexpr std::array kVersions = {
    WindowsVersion{"95", "Windows 95", 4, 0, 950, kPlatformWindows, "", 0, 0, 0, 0, false, packed9x(4, 0)},
    WindowsVersion{"95osr2", "Windows 95 OSR2", 4, 0, 1111, kPlatformWindows, " B", 0, 0, 0, 0, false, packed9x(4, 0)},
    WindowsVersion{"98", "Windows 98", 4, 10, 1998, kPlatformWindows, "", 0, 0, 0, 0, false, packed9x(4, 10)},
    WindowsVersion{"98se", "Windows 98 Second Edition", 4, 10, 2222, kPlatformWindows, " A ", 0, 0, 0, 0, false,
                   packed9x(4, 10)},
    WindowsVersion{"me", "Windows Me", 4, 90, 3000, kPlatformWindows, "", 0, 0, 0, 0, false, packed9x(4, 90)},
    WindowsVersion{"nt4sp6", "Windows NT 4.0 SP6", 4, 0, 1381, kPlatformNt, "Service Pack 6", 6, 0, 0, kWorkstation,
                   true, packedNt(4, 0, 1381)},
    WindowsVersion{"2000sp4", "Windows 2000 SP4", 5, 0, 2195, kPlatformNt, "Service Pack 4", 4, 0, 0, kWorkstation,
                   true, packedNt(5, 0, 2195)},
    WindowsVersion{"xp", "Windows XP", 5, 1, 2600, kPlatformNt, "", 0, 0, kXpSuites, kWorkstation, true,
                   packedNt(5, 1, 2600)},
    WindowsVersion{"xpsp1", "Windows XP SP1", 5, 1, 2600, kPlatformNt, "Service Pack 1", 1, 0, kXpSuites, kWorkstation,
                   true, packedNt(5, 1, 2600)},
    WindowsVersion{"xpsp2", "Windows XP SP2", 5, 1, 2600, kPlatformNt, "Service Pack 2", 2, 0, kXpSuites, kWorkstation,
                   true, packedNt(5, 1, 2600)},
};

} // namespace

std::span<const WindowsVersion> windowsVersions() {
    return kVersions;
}

const WindowsVersion *findWindowsVersion(std::string_view id) {
    for (const WindowsVersion &version : kVersions)
        if (version.id == id)
            return &version;
    return nullptr;
}

} // namespace reluva::x86
