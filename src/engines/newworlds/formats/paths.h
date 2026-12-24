// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The shared file helpers (common/fs.h), with paths to and from UTF-8 text:
// the engine's messages and names keep a path's characters whatever the
// system's code page.

#pragma once

#include "common/fs.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace reluva::newworlds::fs {

using namespace reluva::fs;

inline std::filesystem::path fromUtf8(std::string_view utf8) {
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

inline std::string toUtf8(const std::filesystem::path &path) {
    const std::u8string u = path.u8string();
    return std::string(u.begin(), u.end());
}

} // namespace reluva::newworlds::fs
