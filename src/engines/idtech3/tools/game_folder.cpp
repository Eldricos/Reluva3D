// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/tools/game_folder.h"

#include "engines/idtech3/eliteforce/translation.h"
#include "engines/idtech3/filesystem.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace reluva::idtech3::tool {

std::pair<std::filesystem::path, std::string> idTech3Folders(const char *folder) {
    const std::filesystem::path dir = std::filesystem::path(folder).lexically_normal();
    const std::filesystem::path path = dir.has_filename() ? dir : dir.parent_path();
    return {path.parent_path(), path.filename().string()};
}

bool mountIdTech3(const char *folder, reluva::SearchSet &set, const std::vector<std::string> &skip) {
    const std::filesystem::path dir = std::filesystem::path(folder).lexically_normal();
    const std::filesystem::path path = dir.has_filename() ? dir : dir.parent_path();
    std::vector<std::string> warnings;
    if (reluva::Error err =
            reluva::idtech3::mountGameDir(set, path.parent_path(), path.filename().string(), 0, warnings, skip)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    for (const std::string &w : warnings)
        std::fprintf(stderr, "warning: %s\n", w.c_str());
    return true;
}

bool translateIdTech3(const char *pack, reluva::SearchSet &set, const char *written,
                      std::optional<reluva::text::CodePage> *typed) {
    std::vector<std::string> log;
    const size_t before = set.size();
    const reluva::Error err = reluva::idtech3::eliteforce::translateMounted(set, nullptr, pack, &log, typed);
    for (const std::string &line : log)
        std::printf("translation: %s\n", line.c_str());
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    // The translation's files are the archive it added, searched first.
    if (written && set.size() > before) {
        const reluva::Archive &files = *set.archives().front();
        for (const std::string &name : files.list()) {
            std::vector<uint8_t> bytes;
            const std::filesystem::path path = std::filesystem::path(written) / name;
            std::error_code ec;
            std::filesystem::create_directories(path.parent_path(), ec);
            std::ofstream out(path, std::ios::binary);
            if (files.read(name, bytes) ||
                !out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()))) {
                std::fprintf(stderr, "%s can't be written\n", path.string().c_str());
                return false;
            }
        }
        std::printf("translation: %zu files written to %s\n", files.list().size(), written);
    }
    return true;
}

std::string picturesDigest(const std::vector<Picture> &pictures,
                           const std::function<std::string(int32_t)> &shaderName) {
    // FNV-1a over each picture as printed, its numbers rounded as the
    // listings show them.
    uint64_t hash = 14695981039346656037ull;
    const auto add = [&hash](const std::string &s) {
        for (const char c : s) {
            hash ^= static_cast<unsigned char>(c);
            hash *= 1099511628211ull;
        }
    };
    for (const Picture &p : pictures) {
        char line[256];
        std::snprintf(line, sizeof line, "%.1f %.1f %.1f %.1f %.3f %.3f %.3f %.3f %.2f %.2f %.2f %.2f %.1f ", p.x, p.y,
                      p.w, p.h, p.s1, p.t1, p.s2, p.t2, p.color[0], p.color[1], p.color[2], p.color[3], p.angle);
        add(line);
        add(shaderName(p.shader) + "\n");
    }
    char out[17];
    std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(hash));
    return out;
}

} // namespace reluva::idtech3::tool
