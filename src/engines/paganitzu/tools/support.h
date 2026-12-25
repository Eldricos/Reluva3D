// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What reluva-tool's Paganitzu commands share.

#pragma once

#include "common/types.h"
#include "engines/paganitzu/detection.h"
#include "engines/paganitzu/formats/rooms.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::paganitzu {

/** Prints why a command failed; returns its exit code. */
inline int fail(const std::string &why) {
    std::fprintf(stderr, "%s\n", why.c_str());
    return 1;
}

/** Prints how a command is used, as its line in the table has it; returns its exit code. */
inline int usage(const char *command) {
    std::fprintf(stderr, "usage: reluva-tool paganitzu %s\n", command);
    return 2;
}

/** A checksum of what's added to it (FNV-1a, 64 bits). */
struct Checksum {
    uint64_t sum = 0xcbf29ce484222325ull;

    void add(int byte) { sum = (sum ^ uint8_t(byte)) * 0x100000001b3ull; }
    void add16(int value) {
        add(value);
        add(value >> 8);
    }
    void add(const Surface &picture) {
        add16(picture.w);
        add16(picture.h);
        for (const uint8_t pixel : picture.pixels)
            add(pixel);
    }
    void add(const std::string &text) {
        add16(int(text.size()));
        for (const char c : text)
            add(c);
    }
    void add(const Room &room) {
        for (const uint16_t kind : room)
            add16(kind);
    }
};

/** The part in a game's folder: the first there, and the reading of its files. */
struct Folder {
    std::filesystem::path root;
    const Part *part = nullptr;

    explicit Folder(const char *path) : root(path) {
        const std::vector<DetectedGame> found = detectGames("paganitzu", root);
        if (found.empty())
            fail(root.string() + " holds no part of Paganitzu");
        else
            part = findPart(found.front().gameId);
    }

    bool read(const std::string &extension, std::vector<uint8_t> &out) const {
        return readPartFile(*part, root, extension, out);
    }
    /** Reads a file with its format's reader, saying so when it can't. */
    template<class Reader>
    bool read(const std::string &extension, const Reader &reader) const {
        std::vector<uint8_t> data;
        Error err = read(extension, data) ? reader(data) : Error::fail("can't be read");
        if (err)
            fail(part->prefix + extension + ": " + err.message);
        return !err;
    }
};

} // namespace reluva::paganitzu
