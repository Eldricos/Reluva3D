// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/dat.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <algorithm>
#include <array>
#include <fstream>

namespace reluva::stacademy {

namespace {

constexpr uint32_t kMaxFolders = 0x10000; // far more than any has: a larger number isn't an archive's
constexpr size_t kHeaderSize = 16;
constexpr size_t kWindow = 4096;
constexpr size_t kWindowStart = kWindow - 18; // 18 is the longest copy

std::string readName(MemoryReadStream &in) {
    std::string name(in.readByte(), '\0');
    if (in.read(name.data(), uint32_t(name.size())) != name.size())
        in.readByte(); // sets err()
    return name;
}

} // namespace

Error DatArchive::open(const std::filesystem::path &path) {
    _path = path;
    _entries.clear();
    _byName.clear();
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
        return Error::fail("can't open " + path.generic_string());
    const auto fileSize = uint64_t(file.tellg());
    const Error notOne = Error::fail(path.generic_string() + " isn't one of the game's archives");

    // The folders come first and say nothing of their length: read more until they fit.
    std::vector<uint8_t> head;
    for (uint64_t want = std::min<uint64_t>(fileSize, 0x100000);; want = std::min(fileSize, want * 4)) {
        head.resize(size_t(want));
        file.seekg(0);
        if (!file.read(reinterpret_cast<char *>(head.data()), std::streamsize(head.size())))
            return notOne;
        MemoryReadStream in(head);
        const uint32_t folders = in.readUint32BE();
        if (in.err() || !folders || folders > kMaxFolders || !in.seek(kHeaderSize))
            return notOne;
        std::vector<std::string> names;
        for (uint32_t i = 0; i < folders && !in.err(); ++i)
            names.push_back(readName(in));
        std::vector<Entry> entries;
        for (const std::string &folder : names) {
            const uint32_t files = in.readUint32BE();
            for (int i = 0; i < 3; ++i)
                in.readUint32BE();
            for (uint32_t i = 0; i < files && !in.err(); ++i) {
                Entry e;
                e.name = readName(in);
                std::replace(e.name.begin(), e.name.end(), '\\', '/');
                if (folder != ".") {
                    std::string prefix = folder;
                    std::replace(prefix.begin(), prefix.end(), '\\', '/');
                    e.name = prefix + "/" + e.name;
                }
                in.readUint32BE(); // its attributes, always 0x20 but for the packed ones' 0x40
                e.offset = in.readUint32BE();
                e.size = in.readUint32BE();
                const uint32_t packed = in.readUint32BE();
                e.packed = packed != 0;
                e.stored = packed ? packed : e.size;
                if (!in.err() && uint64_t(e.offset) + e.stored > fileSize)
                    return notOne;
                entries.push_back(std::move(e));
            }
        }
        if (in.err()) {
            if (want == fileSize)
                return notOne;
            continue;
        }
        _entries = std::move(entries);
        break;
    }
    for (size_t i = 0; i < _entries.size(); ++i)
        _byName.emplace(normalizeArchiveName(_entries[i].name), i);
    return Error::success();
}

std::vector<std::string> DatArchive::list() const {
    std::vector<std::string> names;
    names.reserve(_entries.size());
    for (const Entry &e : _entries)
        names.push_back(e.name);
    return names;
}

bool DatArchive::has(std::string_view name) const {
    return _byName.count(normalizeArchiveName(name)) != 0;
}

Error DatArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    out.clear();
    const auto found = _byName.find(normalizeArchiveName(name));
    if (found == _byName.end())
        return Error::fail("no " + std::string(name) + " in " + describe());
    const Entry &e = _entries[found->second];
    std::ifstream file(_path, std::ios::binary);
    std::vector<uint8_t> stored(e.stored);
    if (!file || !file.seekg(e.offset) || !file.read(reinterpret_cast<char *>(stored.data()), e.stored))
        return Error::fail("can't read " + e.name + " from " + describe());
    if (!e.packed) {
        out = std::move(stored);
        return Error::success();
    }
    if (Error err = unpackDat(stored.data(), stored.size(), e.size, out))
        return Error::fail(e.name + ": " + err.message);
    return Error::success();
}

Error unpackDat(const uint8_t *data, size_t dataSize, size_t size, std::vector<uint8_t> &out) {
    out.clear();
    out.reserve(std::min(size, dataSize * 18)); // no more than it could come to
    size_t at = 0;
    while (out.size() < size && at + 2 <= dataSize) {
        const int length = readBE16(data + at); // with a top bit for a block that isn't packed
        at += 2;
        if (!length)
            break;
        const size_t end = at + size_t(length & 0x7fff);
        if (end > dataSize)
            break;
        if (length & 0x8000) {
            out.insert(out.end(), data + at, data + end);
            at = end;
            continue;
        }
        std::array<uint8_t, kWindow> window;
        window.fill(' ');
        size_t to = kWindowStart;
        const auto put = [&](uint8_t byte) {
            out.push_back(byte);
            window[to] = byte;
            to = (to + 1) % kWindow;
        };
        while (at < end) {
            const int flags = data[at++];
            for (int bit = 0; bit < 8 && at < end; ++bit) {
                if (flags >> bit & 1) {
                    put(data[at++]);
                    continue;
                }
                if (at + 2 > end)
                    return Error::fail("packed data cut short");
                const size_t from = data[at] | size_t(data[at + 1] & 0xf0) << 4;
                const size_t count = size_t(data[at + 1] & 15) + 3;
                at += 2;
                for (size_t i = 0; i < count; ++i)
                    put(window[(from + i) % kWindow]);
            }
        }
    }
    return out.size() == size ? Error::success() : Error::fail("doesn't unpack to its length");
}

} // namespace reluva::stacademy
