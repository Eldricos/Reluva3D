// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nightfire/host/layout.h"

#include "common/settings.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::nightfire {

namespace {

constexpr uint32_t kDllAlignment = 0x10000;
constexpr uint32_t kDword = 4; // REG_DWORD
constexpr const char *kUserKey = "HKEY_CURRENT_USER\\Software\\Gearbox Software\\Nightfire";
constexpr const char *kMachineKey = "HKEY_LOCAL_MACHINE\\SOFTWARE\\GEARBOX\\NIGHTFIRE";

} // namespace

const std::vector<std::string> &launcherModules() {
    static const std::vector<std::string> kModules = {
        "Platform.dll", "RenderD3D.dll", "Containers.dll", "GUI.dll", "zlib.dll", "Streams.dll", "engine.dll",
    };
    return kModules;
}

uint32_t placeAbove(x86::Arena &arena, uint32_t wanted, uint32_t size, uint32_t end) {
    for (uint64_t at = (uint64_t(wanted) + kDllAlignment - 1) & ~uint64_t(kDllAlignment - 1);
         at + size <= end && at + size <= UINT32_MAX; at += kDllAlignment)
        if (arena.claim(uint32_t(at), size))
            return uint32_t(at);
    return 0;
}

Display displayFrom(const std::map<std::string, std::string> &settings) {
    Display display;
    if (auto it = settings.find(settings::kVsync); it != settings.end())
        display.vsync = it->second != "0";
    return display;
}

void seedRegistry(x86::Win32Process &process, const Display &display) {
    // Compared with "EN" (0x4309ffe0): the English release's, inferred.
    process.setRegistryString(kMachineKey, "region", "EN");
    const std::pair<const char *, uint32_t> values[] = {
        {"DisplayWidth", display.width},
        {"DisplayHeight", display.height},
        {"DisplayDepth", display.depth},
        {"DisplayRefreshRate", display.refreshRate},
        {"DisplayMultisampleCount", display.multisampleCount},
        {"DisplayVSYNC", display.vsync ? 1u : 0u},
    };
    for (const auto &[name, value] : values)
        process.setRegistryValue(kUserKey, name, kDword,
                                 {uint8_t(value), uint8_t(value >> 8), uint8_t(value >> 16), uint8_t(value >> 24)});
}

} // namespace reluva::nightfire
