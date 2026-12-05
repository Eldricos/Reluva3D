// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <string>

namespace reluva {

/** Stage a complete write in an exclusively reserved sibling directory.
 * Never truncate the destination before the replacement is ready.
 */
inline bool replaceSaveFile(const std::filesystem::path &file, std::span<const uint8_t> bytes,
                            std::span<const uint8_t> tail = {}) {
    namespace fs = std::filesystem;
    const auto maxWrite = static_cast<uintmax_t>(std::numeric_limits<std::streamsize>::max());
    if (file.empty() || file.filename().empty() || bytes.size() > maxWrite || tail.size() > maxWrite)
        return false;
    std::error_code ec;
    if (!file.parent_path().empty())
        fs::create_directories(file.parent_path(), ec);
    if (ec)
        return false;
    const auto status = fs::symlink_status(file, ec);
    if ((ec && ec != std::errc::no_such_file_or_directory) ||
        (fs::exists(status) && !fs::is_regular_file(status)))
        return false;
    for (unsigned i = 0; i < 100; ++i) {
        auto staging = file;
        staging += ".part-" + std::to_string(i);
        ec.clear();
        if (!fs::create_directory(staging, ec)) {
            if (!ec || ec == std::errc::file_exists)
                continue;
            return false;
        }
        const auto partial = staging / "data";
        std::ofstream out(partial, std::ios::binary);
        if (!bytes.empty())
            out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        if (!tail.empty())
            out.write(reinterpret_cast<const char *>(tail.data()), std::streamsize(tail.size()));
        out.close();
        bool success = false;
        if (out) {
            fs::rename(partial, file, ec);
            success = !ec;
        }
        fs::remove(partial, ec);
        fs::remove(staging, ec);
        return success;
    }
    return false;
}

} // namespace reluva
