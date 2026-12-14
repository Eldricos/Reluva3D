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

#if defined(_WIN32)
/** Absolute native spelling for Win32 APIs, including long paths. */
inline std::wstring contentWindowsPath(const std::filesystem::path &path) {
    auto name = path.lexically_normal().make_preferred().native();
    if (name.starts_with(L"\\\\?\\"))
        return name;
    if (name.starts_with(L"\\\\"))
        return L"\\\\?\\UNC\\" + name.substr(2);
    if (path.is_absolute())
        return L"\\\\?\\" + name;
    return name;
}
#endif

/**
 * `path` as std::filesystem and the streams are to be given it to write:
 * on Windows its long form, so a path past MAX_PATH (260) still works.
 */
inline std::filesystem::path contentLongPath(const std::filesystem::path &path) {
#if defined(_WIN32)
    return std::filesystem::path(contentWindowsPath(path));
#else
    return path;
#endif
}

/** Reject links, including Windows junctions and other reparse points. */
inline bool plainContentEntry(const std::filesystem::path &path, std::filesystem::file_status status) {
    if (std::filesystem::is_symlink(status))
        return false;
#if defined(_WIN32)
    const auto attributes = GetFileAttributesW(contentWindowsPath(path).c_str());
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
