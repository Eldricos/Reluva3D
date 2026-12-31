// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/registry_file.h"

#include <cstdlib>
#include <fstream>
#include <utility>

namespace reluva::x86 {

std::vector<RegistryEntry> readRegistryFile(const std::filesystem::path &file) {
    std::vector<RegistryEntry> entries;
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        const size_t type = line.find('\t');
        const size_t bytes = type == std::string::npos ? type : line.find('\t', type + 1);
        if (bytes == std::string::npos)
            continue;
        RegistryEntry entry;
        entry.name = line.substr(0, type);
        entry.type = uint32_t(std::strtoul(line.substr(type + 1, bytes - type - 1).c_str(), nullptr, 10));
        for (size_t i = bytes + 1; i + 1 < line.size(); i += 2)
            entry.data.push_back(uint8_t(std::strtoul(line.substr(i, 2).c_str(), nullptr, 16)));
        entries.push_back(std::move(entry));
    }
    return entries;
}

bool writeRegistryFile(const std::filesystem::path &file, const std::vector<RegistryEntry> &entries) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::ofstream out(file);
    for (const RegistryEntry &entry : entries) {
        out << entry.name << '\t' << entry.type << '\t';
        for (const uint8_t byte : entry.data)
            out << kHex[byte >> 4] << kHex[byte & 15];
        out << '\n';
    }
    return bool(out.flush());
}

} // namespace reluva::x86
