// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What reluva-tool's Phoenix VR checks share, for their -v listings, which
// the game-files test keeps as records (tests/engines/phoenixvr/gamedata.cmake).

#include "common/fs.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace reluva::phoenixvr::checks {

/** FNV-1a, 64 bits: the same on every machine. */
struct Checksum {
    uint64_t h = 0xcbf29ce484222325ull;

    /** Adds `n` bytes. */
    void bytes(const void *data, size_t n) {
        const auto *p = static_cast<const uint8_t *>(data);
        for (size_t i = 0; i < n; ++i)
            h = (h ^ p[i]) * 0x100000001b3ull;
    }

    /** In the machine's byte order: little-endian on every machine Reluva builds for. */
    template<typename T>
    void values(const std::vector<T> &v) {
        bytes(v.data(), v.size() * sizeof(T));
    }

    /** The sum so far, as 16 hex digits. */
    std::string hex() const {
        char s[17];
        std::snprintf(s, sizeof s, "%016llx", static_cast<unsigned long long>(h));
        return s;
    }
};

/**
 * The files under `dir` with one of `extensions` (lower case, with the
 * dot), each with its path from `dir` in lower case and with `/`, in that
 * name's order: so a listing is the same whatever the disk's order and
 * the copy's letter case.
 */
inline std::vector<std::pair<std::string, std::filesystem::path>>
gameFiles(const std::filesystem::path &dir, std::initializer_list<const char *> extensions, std::error_code &ec) {
    std::vector<std::pair<std::string, std::filesystem::path>> files;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(dir, ec)) {
        if (!entry.is_regular_file())
            continue;
        const std::string ext = fs::toLower(entry.path().extension().string());
        if (std::find_if(extensions.begin(), extensions.end(), [&](const char *e) { return ext == e; }) ==
            extensions.end())
            continue;
        files.emplace_back(fs::toLower(entry.path().lexically_relative(dir).generic_string()), entry.path());
    }
    std::sort(files.begin(), files.end());
    return files;
}

} // namespace reluva::phoenixvr::checks
