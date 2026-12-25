// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The releases of Windows a hosted program can be told it runs on, from
// Windows 95 to XP's second service pack
// (docs/common/x86/windows.md#windows-versions): what GetVersion,
// GetVersionEx, VerifyVersionInfo and the C runtimes say of each.

#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace reluva::x86 {

/** The windows_version setting's value for no version: the default's answers, Windows XP's, which no version describes. */
inline constexpr std::string_view kLegacyWindows = "legacy";

/** dwPlatformId's values. */
///@{
inline constexpr uint32_t kPlatformWindows = 1; // VER_PLATFORM_WIN32_WINDOWS: 95, 98 and Me
inline constexpr uint32_t kPlatformNt = 2;      // VER_PLATFORM_WIN32_NT
///@}

/** A release of Windows, as its version calls describe it. */
struct WindowsVersion {
    std::string_view id;   // the windows_version setting's value: "98se"
    std::string_view name; // to list it by: "Windows 98 Second Edition"
    uint32_t major = 0;
    uint32_t minor = 0;
    uint32_t build = 0; // the build alone: 2222, never 98's version above it
    uint32_t platform = 0;
    std::string_view servicePack; // szCSDVersion: "Service Pack 2"; on 95 to Me, a letter or nothing
    uint16_t servicePackMajor = 0;
    uint16_t servicePackMinor = 0;
    uint16_t suites = 0;     // wSuiteMask's VER_SUITE_ bits
    uint8_t productType = 0; // wProductType: VER_NT_WORKSTATION (1) on NT, 0 where there's none
    bool extended = false;   // whether GetVersionEx takes an OSVERSIONINFOEX
    uint32_t packed = 0;     // what GetVersion returns

    /** Whether it's of Windows NT's line, not 95's. */
    bool nt() const { return platform == kPlatformNt; }
    /** dwBuildNumber: on 95, 98 and Me, with the major and minor version in its high word. */
    uint32_t buildNumber() const { return nt() ? build : major << 24 | minor << 16 | (build & 0xffff); }
};

/** The versions offered, oldest first, in the order a list of them gives them. */
std::span<const WindowsVersion> windowsVersions();

/**
 * The version whose id is `id`.
 * @return Null for kLegacyWindows, and for an id no version has.
 */
const WindowsVersion *findWindowsVersion(std::string_view id);

} // namespace reluva::x86
