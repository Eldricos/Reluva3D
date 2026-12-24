// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/formats/packfile.h"

#include "common/bytes.h"

#include <cstring>
#include <fstream>

namespace reluva::starfighter {

namespace {

constexpr size_t kHeader = 41;
// The 16 bytes of the name, then what both versions have after it.
constexpr char kMark[] = "Europa Packfile\0\x1a";
constexpr size_t kMarkSize = sizeof kMark;

// What the header says; false if the directory is outside the packfile.
struct Place {
    uint32_t at = 0;
    uint32_t size = 0;
    uint32_t count = 0;
    bool old = false; ///< version 3
};
// Version 3 (some of the models') has no byte between the version and the
// first number; version 4 has a 0.
bool isPackfile(const uint8_t *header) {
    const uint16_t version = readLE16(header + kMarkSize);
    return std::memcmp(header, kMark, kMarkSize) == 0 && (version == 3 || (version == 4 && header[20] == 0));
}
bool readHeader(const uint8_t *header, uint64_t size, Place &out) {
    const bool old = readLE16(header + kMarkSize) == 3;
    const uint8_t *numbers = header + (old ? 20 : 21);
    out = {readLE32(numbers), readLE32(numbers + 4), readLE32(numbers + 8), old};
    return out.at >= kHeader && out.at <= size && out.size <= size - out.at;
}

Error notPackfile() {
    return Error::fail("isn't a Europa packfile");
}
Error damaged() {
    return Error::fail("its directory is damaged");
}

} // namespace

Error Packfile::open(const std::filesystem::path &file) {
    _entries.clear();
    _data.clear();
    _file = file;
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Couldn't read " + file.string());
    const uint64_t size = uint64_t(in.tellg());
    uint8_t header[kHeader];
    in.seekg(0);
    if (!in.read(reinterpret_cast<char *>(header), kHeader) || !isPackfile(header))
        return notPackfile();
    Place place;
    if (!readHeader(header, size, place))
        return damaged();
    std::vector<uint8_t> directory(place.size);
    in.seekg(std::streamoff(place.at));
    if (!in.read(reinterpret_cast<char *>(directory.data()), std::streamsize(place.size)))
        return damaged();
    return readDirectory(directory, size, place.count, place.old);
}

Error Packfile::open(std::vector<uint8_t> data) {
    _entries.clear();
    _file.clear();
    _data = std::move(data);
    if (_data.size() < kHeader || !isPackfile(_data.data()))
        return notPackfile();
    Place place;
    if (!readHeader(_data.data(), _data.size(), place))
        return damaged();
    const auto from = _data.begin() + std::ptrdiff_t(place.at);
    return readDirectory({from, from + std::ptrdiff_t(place.size)}, _data.size(), place.count, place.old);
}

Error Packfile::read(const Entry &entry, std::vector<uint8_t> &out) const {
    out.clear();
    if (_file.empty()) {
        if (entry.offset > _data.size() || entry.size > _data.size() - entry.offset)
            return Error::fail(entry.name + " runs past its end");
        const auto from = _data.begin() + std::ptrdiff_t(entry.offset);
        out.assign(from, from + std::ptrdiff_t(entry.size));
        return Error::success();
    }
    std::ifstream in(_file, std::ios::binary);
    in.seekg(std::streamoff(entry.offset));
    out.resize(entry.size);
    if (!in.read(reinterpret_cast<char *>(out.data()), std::streamsize(entry.size))) {
        out.clear();
        return Error::fail("Couldn't read " + entry.name + " in " + _file.string());
    }
    return Error::success();
}

Error Packfile::readDirectory(const std::vector<uint8_t> &directory, uint64_t size, uint32_t count, bool old) {
    // Each entry: its name's length with the NUL, the name, its place and
    // size, two bytes of ff in version 3, and its time.
    const size_t words = old ? 14 : 12;
    size_t pos = 0;
    while (pos < directory.size() && directory[pos] != 0) {
        const size_t name = directory[pos++];
        if (name + words > directory.size() - pos || directory[pos + name - 1] != 0) {
            _entries.clear();
            return damaged();
        }
        Entry entry;
        entry.name.assign(reinterpret_cast<const char *>(&directory[pos]), name - 1);
        const uint8_t *numbers = &directory[pos + name];
        entry.offset = readLE32(numbers);
        entry.size = readLE32(numbers + 4);
        entry.time = readLE32(numbers + words - 4);
        if (entry.offset > size || entry.size > size - entry.offset) {
            _entries.clear();
            return Error::fail(entry.name + " runs past its end");
        }
        _entries.push_back(std::move(entry));
        pos += name + words;
    }
    if (_entries.size() != count) {
        _entries.clear();
        return damaged();
    }
    return Error::success();
}

} // namespace reluva::starfighter
