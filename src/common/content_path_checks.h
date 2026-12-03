// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace reluva {

/** Reject links, including Windows junctions and other reparse points. */
inline bool plainContentEntry(const std::filesystem::path &path, std::filesystem::file_status status) {
    if (std::filesystem::is_symlink(status))
        return false;
#if defined(_WIN32)
    const auto attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        return false;
#else
    (void)path;
#endif
    return true;
}

/** A regular source file with no other observed hard-link names. */
inline bool plainContentFile(const std::filesystem::path &path, std::filesystem::file_status status) {
    if (!std::filesystem::is_regular_file(status) || !plainContentEntry(path, status))
        return false;
    std::error_code ec;
    const auto count = std::filesystem::hard_link_count(path, ec);
    return !ec && count == 1;
}

} // namespace reluva
