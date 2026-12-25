// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/archives.h"

#include "common/bytes.h"

#include <cstring>
#include <fstream>

namespace reluva::jedi {

namespace {

constexpr size_t kGobEntrySize = 21;
constexpr size_t kGobNameSize = 13;
constexpr size_t kLfdHeaderSize = 16;
constexpr size_t kLfdTypeSize = 4;
constexpr size_t kLfdNameSize = 8;

std::string fixedText(const uint8_t *p, size_t size) {
    const char *text = reinterpret_cast<const char *>(p);
    return std::string(text, strnlen(text, size));
}

/** An archive's bytes, read a part at a time. */
class Reader {
public:
    explicit Reader(const std::filesystem::path &path) : _in(path, std::ios::binary) {
        std::error_code ec;
        _size = std::filesystem::file_size(path, ec);
        _open = !ec && _in;
    }

    bool isOpen() const { return _open; }
    uint64_t size() const { return _size; }
    /** `size` bytes at `offset`; false if they aren't all there. */
    bool read(uint64_t offset, size_t size, std::vector<uint8_t> &out) {
        if (offset > _size || size > _size - offset)
            return false;
        out.resize(size);
        _in.seekg(std::streamoff(offset));
        return bool(_in.read(reinterpret_cast<char *>(out.data()), std::streamsize(size)));
    }

private:
    std::ifstream _in;
    uint64_t _size = 0;
    bool _open = false;
};

} // namespace

void IndexedArchive::reset(const std::filesystem::path &path) {
    _path = path;
    _entries.clear();
    _byName.clear();
}

void IndexedArchive::addEntry(Entry entry) {
    _byName.emplace(normalizeArchiveName(entry.name), _entries.size());
    _entries.push_back(std::move(entry));
}

std::vector<std::string> IndexedArchive::list() const {
    std::vector<std::string> names;
    names.reserve(_entries.size());
    for (const Entry &e : _entries)
        names.push_back(e.name);
    return names;
}

bool IndexedArchive::has(std::string_view name) const {
    return _byName.count(normalizeArchiveName(name)) != 0;
}

Error IndexedArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    out.clear();
    const auto it = _byName.find(normalizeArchiveName(name));
    if (it == _byName.end())
        return Error::fail(std::string(name) + " is not in " + describe());
    const Entry &e = _entries[it->second];
    Reader in(_path);
    if (!in.isOpen() || !in.read(e.offset, e.size, out)) {
        out.clear();
        return Error::fail("Can't read " + e.name + " from " + _path.string());
    }
    return Error::success();
}

Error GobArchive::open(const std::filesystem::path &path) {
    reset(path);
    auto bad = [&](const std::string &why) {
        reset(path);
        return Error::fail(path.string() + " is not a .gob archive: " + why);
    };

    Reader in(path);
    if (!in.isOpen())
        return Error::fail("Can't open " + path.string());
    std::vector<uint8_t> bytes;
    if (!in.read(0, 8, bytes))
        return bad("too short");
    if (std::memcmp(bytes.data(), "GOB\n", 4) != 0)
        return bad("no GOB header");
    const uint64_t indexAt = readLE32(&bytes[4]);
    if (!in.read(indexAt, 4, bytes))
        return bad("its index is past the end");
    const uint64_t count = readLE32(bytes.data());
    if (count > in.size() / kGobEntrySize || !in.read(indexAt + 4, size_t(count) * kGobEntrySize, bytes))
        return bad("its index runs past the end");
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *p = &bytes[i * kGobEntrySize];
        Entry e{fixedText(p + 8, kGobNameSize), readLE32(p), readLE32(p + 4)};
        if (uint64_t(e.offset) + e.size > in.size())
            return bad(e.name + " runs past the end");
        addEntry(std::move(e));
    }
    return Error::success();
}

Error LfdArchive::open(const std::filesystem::path &path) {
    reset(path);
    auto bad = [&](const std::string &why) {
        reset(path);
        return Error::fail(path.string() + " is not an .lfd archive: " + why);
    };

    Reader in(path);
    if (!in.isOpen())
        return Error::fail("Can't open " + path.string());
    std::vector<uint8_t> head;
    if (!in.read(0, kLfdHeaderSize, head))
        return bad("too short");
    if (std::memcmp(head.data(), "RMAP", 4) != 0)
        return bad("no RMAP index");
    std::vector<uint8_t> index;
    const uint32_t indexSize = readLE32(&head[12]);
    if (indexSize % kLfdHeaderSize != 0 || !in.read(kLfdHeaderSize, indexSize, index))
        return bad("its index runs past the end");

    uint64_t at = kLfdHeaderSize + uint64_t(indexSize);
    for (size_t i = 0; i < index.size(); i += kLfdHeaderSize) {
        const uint8_t *listed = &index[i];
        const std::string type = fixedText(listed, kLfdTypeSize);
        const std::string name = fixedText(listed + kLfdTypeSize, kLfdNameSize);
        const uint32_t size = readLE32(listed + 12);
        // What follows a name's end isn't compared: a tool that adds to an
        // archive may leave anything there.
        if (!in.read(at, kLfdHeaderSize, head) || fixedText(head.data(), kLfdTypeSize) != type ||
            fixedText(&head[kLfdTypeSize], kLfdNameSize) != name || readLE32(&head[12]) != size)
            return bad(name + " is not where its index says");
        at += kLfdHeaderSize;
        if (at + size > in.size())
            return bad(name + " runs past the end");
        addEntry({name + "." + type, uint32_t(at), size});
        at += size;
    }
    if (at != in.size())
        return bad("it goes on after its last file");
    return Error::success();
}

} // namespace reluva::jedi
