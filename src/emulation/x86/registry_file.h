// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::x86 {

/** A value of a registry key. */
struct RegistryEntry {
    std::string name;
    uint32_t type = 0; ///< REG_SZ (1), REG_BINARY (3), REG_DWORD (4)...
    std::vector<uint8_t> data;

    bool operator==(const RegistryEntry &) const = default;
};

/**
 * One registry key's values kept in a file between a hosted program's runs,
 * since Win32Process's registry is only in memory: text, a value a line, its
 * name, type and bytes in hex, separated by tabs.
 */
///@{
/** The values in the file, lines that aren't one left out; none if it can't be read. */
std::vector<RegistryEntry> readRegistryFile(const std::filesystem::path &file);
/** Writes them over the file; false if it couldn't. */
bool writeRegistryFile(const std::filesystem::path &file, const std::vector<RegistryEntry> &entries);
///@}

} // namespace reluva::x86
