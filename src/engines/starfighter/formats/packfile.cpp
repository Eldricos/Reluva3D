// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/formats/packfile.h"

#include "common/bytes.h"

#include <cstring>
#include <fstream>

namespace reluva::starfighter {

namespace {

constexpr size_t kHeader = 41;
// The 16 bytes of the name, then what every packfile has after it.
constexpr char kMark[] = "Europa Packfile\0\x1a\0\4\0";
constexpr size_t kMarkSize = sizeof kMark; // its last NUL is the fifth byte's

} // namespace

Error Packfile::open(const std::filesystem::path &file) {
    _entries.clear();
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Couldn't read " + file.string());
    const uint64_t size = uint64_t(in.tellg());
    uint8_t header[kHeader];
    in.seekg(0);
    if (!in.read(reinterpret_cast<char *>(header), kHeader) || std::memcmp(header, kMark, kMarkSize) != 0)
        return Error::fail("isn't a Europa packfile");
    const uint32_t at = readLE32(header + 21);
    const uint32_t length = readLE32(header + 25);
    const uint32_t count = readLE32(header + 29);
    const Error damaged = Error::fail("its directory is damaged");
    if (at < kHeader || at > size || length > size - at)
        return damaged;
    std::vector<uint8_t> directory(length);
    in.seekg(std::streamoff(at));
    if (!in.read(reinterpret_cast<char *>(directory.data()), std::streamsize(length)))
        return damaged;
    // Each entry: its name's length with the NUL, the name, three words.
    size_t pos = 0;
    while (pos < length && directory[pos] != 0) {
        const size_t name = directory[pos++];
        if (name + 12 > length - pos || directory[pos + name - 1] != 0)
            return damaged;
        Entry entry;
        entry.name.assign(reinterpret_cast<const char *>(&directory[pos]), name - 1);
        const uint8_t *words = &directory[pos + name];
        entry.offset = readLE32(words);
        entry.size = readLE32(words + 4);
        entry.time = readLE32(words + 8);
        if (entry.offset > size || entry.size > size - entry.offset)
            return Error::fail(entry.name + " runs past its end");
        _entries.push_back(std::move(entry));
        pos += name + 12;
    }
    if (_entries.size() != count) {
        _entries.clear();
        return damaged;
    }
    return Error::success();
}

} // namespace reluva::starfighter
