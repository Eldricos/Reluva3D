// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained.h"

#include <cstdio>

namespace reluva::x86 {

std::optional<std::vector<uint8_t>> Direct3DRM::State::readFile(const std::string &name) const {
    std::vector<std::string> tries{name}; // in the current folder, or where its own path says
    for (size_t at = 0; at < searchPath.size();) {
        const size_t end = std::min(searchPath.find(';', at), searchPath.size());
        std::string folder = searchPath.substr(at, end - at);
        if (!folder.empty() && folder.back() != '\\' && folder.back() != ':')
            folder += '\\';
        if (!folder.empty())
            tries.push_back(folder + name);
        at = end + 1;
    }
    for (const std::string &path : tries) {
        const uint32_t handle = process.openFile(path, "rb");
        if (!handle)
            continue;
        std::vector<uint8_t> bytes;
        uint8_t buffer[65536];
        for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, process.file(handle)->file)) > 0;)
            bytes.insert(bytes.end(), buffer, buffer + n);
        process.closeFile(handle);
        return bytes;
    }
    return std::nullopt;
}

std::optional<std::vector<uint8_t>> Direct3DRM::State::readMemory(uint32_t address, uint32_t size) const {
    if (!address || !cpu.valid(address, size))
        return std::nullopt;
    const uint8_t *from = cpu.memory().data() + address;
    return std::vector<uint8_t>(from, from + size);
}

} // namespace reluva::x86
