// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What reluva-tool stlegacy's commands that read every file of a kind
// share: their options, a line a file, and a hash of what was read, so
// that the output changes when a reader does with none of the game's own
// text or data in it.

#pragma once

#include "common/text.h"
#include "engines/stlegacy/game_files.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::stlegacy::listing {

/** FNV-1a, 64 bits, of strings and numbers each ended so that "ab" "c" isn't "a" "bc". */
struct Hash {
    uint64_t value = 0xcbf29ce484222325ull;
    void add(std::string_view s) {
        for (const char c : s)
            value = (value ^ uint8_t(c)) * 0x100000001b3ull;
        value = (value ^ 0xff) * 0x100000001b3ull;
    }
    void add(uint64_t n) { add(std::to_string(n)); }
    /** Bytes as they are, for numbers read from a file. */
    void addBytes(const void *data, size_t size) {
        const auto *p = static_cast<const uint8_t *>(data);
        for (size_t i = 0; i < size; ++i)
            value = (value ^ p[i]) * 0x100000001b3ull;
        value = (value ^ 0xff) * 0x100000001b3ull;
    }
    std::string hex() const { return text::format("%016llx", static_cast<unsigned long long>(value)); }
};

/** A command's options: the game's folder, -q, and the one file or object some commands take. */
struct Options {
    const char *install = nullptr;
    bool quiet = false;
    const char *name = nullptr;
};

/** Reads the options after the command's name; false, with the usage printed, when they don't fit it. */
inline bool parseOptions(int argc, char **argv, const char *usage, Options &out) {
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-q")
            out.quiet = true;
        else if (!out.install)
            out.install = argv[i];
        else if (!out.name)
            out.name = argv[i];
        else
            out.install = nullptr;
    }
    if (!out.install) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy %s\n", usage);
        return false;
    }
    return true;
}

/** Opens the install; false, with the reason printed, when it can't. */
inline bool openFiles(const Options &opt, GameFiles &files) {
    if (Error err = files.open(opt.install)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    return true;
}

inline std::string_view asText(const std::vector<uint8_t> &data) {
    return {reinterpret_cast<const char *>(data.data()), data.size()};
}

/** A file's line: printed unless quiet, and always when it failed. */
inline void report(const Options &opt, const std::string &path, const std::string &line, bool failed) {
    if (failed)
        std::printf("%s: FAILED: %s\n", path.c_str(), line.c_str());
    else if (!opt.quiet)
        std::printf("%s: %s\n", path.c_str(), line.c_str());
}

/** A path's folder, "." for none. */
inline std::string folderOf(const std::string &path) {
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? "." : path.substr(0, slash);
}

inline std::string baseName(const std::string &path) {
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

} // namespace reluva::stlegacy::listing
