// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MMFW resource files: the header and the tables all four kinds share
// (docs/engines/scoobydoo/games/jinx/formats/mmfw.md).

#include "engines/scoobydoo/formats/mmfw.h"

#include "common/text.h"

#include <array>
#include <cstring>
#include <fstream>

namespace reluva::scoobydoo {

namespace {

constexpr uint32_t kHeaderSize = 0x24; // to the offsets
constexpr uint32_t kChecksumFrom = 0x18;
constexpr uint32_t kNameSize = 32;
constexpr uint16_t kVersion = 3;

// Reads numbers in the file's byte order from a buffer, failing past its end.
class Reader {
public:
    Reader(const std::vector<uint8_t> &data, bool bigEndian) : _data(data), _bigEndian(bigEndian) {}

    bool ok() const { return _ok; }
    uint32_t pos() const { return _pos; }
    void seek(uint32_t pos) { _pos = pos; }

    uint16_t u16() {
        if (!need(2))
            return 0;
        const uint8_t *p = _data.data() + _pos;
        _pos += 2;
        return _bigEndian ? uint16_t(p[0] << 8 | p[1]) : uint16_t(p[1] << 8 | p[0]);
    }
    uint32_t u32() {
        const uint32_t a = u16();
        const uint32_t b = u16();
        return _bigEndian ? a << 16 | b : b << 16 | a;
    }
    std::string fixedString(uint32_t size) {
        if (!need(size))
            return {};
        const char *p = reinterpret_cast<const char *>(_data.data() + _pos);
        _pos += size;
        return {p, strnlen(p, size)};
    }

private:
    bool need(uint32_t n) {
        if (_pos + uint64_t(n) > _data.size())
            _ok = false;
        return _ok;
    }

    const std::vector<uint8_t> &_data;
    bool _bigEndian;
    uint32_t _pos = 0;
    bool _ok = true;
};

const std::array<uint32_t, 256> &crcTable() {
    // As the program builds it (0x428580).
    static const std::array<uint32_t, 256> kTable = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; i++)
            for (int b = 0; b < 8; b++)
                if (i >> b & 1)
                    t[i] ^= 0x04C11DB7u << b;
        return t;
    }();
    return kTable;
}

Error readAt(const std::filesystem::path &path, uint64_t offset, size_t size, std::vector<uint8_t> &out) {
    std::ifstream in(path, std::ios::binary);
    out.resize(size);
    if (!in || !in.seekg(std::streamoff(offset)) ||
        !in.read(reinterpret_cast<char *>(out.data()), std::streamsize(size)))
        return Error::fail("can't read " + path.filename().string());
    return Error::success();
}

} // namespace

const char *resourceTag(ResourceKind kind) {
    switch (kind) {
    case ResourceKind::kPictures:
        return "MMFW Pictures";
    case ResourceKind::kSounds:
        return "MMFW Sounds";
    case ResourceKind::kFilms:
        return "MMFW Films";
    case ResourceKind::kScripts:
        return "MMFW Scripts";
    }
    return "";
}

uint32_t mmfwCrc(uint32_t crc, const uint8_t *data, size_t size) {
    const std::array<uint32_t, 256> &table = crcTable();
    for (size_t i = 0; i < size; i++)
        crc = crc << 8 ^ table[(crc >> 24 ^ data[i]) & 0xff];
    return crc;
}

Error ResourceFile::open(const std::filesystem::path &path) {
    _path = path;
    _entries.clear();
    std::error_code ec;
    _fileSize = std::filesystem::file_size(path, ec);
    const std::string file = path.filename().string();
    if (ec || _fileSize < kHeaderSize + 4)
        return Error::fail(file + " is too small to be an MMFW resource file");

    std::vector<uint8_t> head;
    if (Error err = readAt(path, 0, kHeaderSize, head))
        return err;
    const std::string tag(reinterpret_cast<const char *>(head.data()),
                          strnlen(reinterpret_cast<const char *>(head.data()), 16));
    bool known = false;
    for (ResourceKind kind :
         {ResourceKind::kPictures, ResourceKind::kSounds, ResourceKind::kFilms, ResourceKind::kScripts})
        if (tag == resourceTag(kind)) {
            _kind = kind;
            known = true;
        }
    if (!known)
        return Error::fail(file + " isn't an MMFW resource file");
    if (head[16] == 'M' && head[17] == 'M')
        _bigEndian = true;
    else if (head[16] == 'I' && head[17] == 'I')
        _bigEndian = false;
    else
        return Error::fail(file + ": no byte order in its header");

    Reader r(head, _bigEndian);
    r.seek(18);
    _version = r.u16();
    _checksum = r.u32();
    _field18 = r.u16();
    _field1a = r.u32();
    _field1e = r.u32();
    const uint16_t count = r.u16();
    if (_version != kVersion)
        return Error::fail(file + ": version " + std::to_string(_version) + ", not 3");

    // The offsets, then (but in scripts) a version, the names and the times.
    const bool named = _kind != ResourceKind::kScripts;
    const uint64_t tables = uint64_t(count + 1) * 4 + (named ? 2 + uint64_t(count) * (kNameSize + 4) : 0);
    if (kHeaderSize + tables > _fileSize)
        return Error::fail(file + ": its tables run past its end");
    std::vector<uint8_t> data;
    if (Error err = readAt(path, kHeaderSize, size_t(tables), data))
        return err;
    Reader t(data, _bigEndian);
    std::vector<uint32_t> offsets(count + 1);
    for (uint32_t &o : offsets)
        o = t.u32();
    for (size_t i = 0; i < count; i++)
        if (offsets[i] > offsets[i + 1] || offsets[i] < kHeaderSize + tables)
            return Error::fail(file + ": entry " + std::to_string(i) + "'s offset is out of order");
    if (offsets[count] != _fileSize)
        return Error::fail(file + ": its last offset isn't its size");
    _entries.resize(count);
    for (size_t i = 0; i < count; i++) {
        _entries[i].offset = offsets[i];
        _entries[i].size = offsets[i + 1] - offsets[i];
    }
    if (named) {
        if (const uint16_t names = t.u16(); names != 0)
            return Error::fail(file + ": its names' table is version " + std::to_string(names) + ", not 0");
        for (ResourceEntry &e : _entries)
            e.name = t.fixedString(kNameSize);
        for (ResourceEntry &e : _entries)
            e.modified = t.u32();
    }
    _tableOffset = kHeaderSize + t.pos();
    return Error::success();
}

int ResourceFile::find(const std::string &name) const {
    for (size_t i = 0; i < _entries.size(); i++)
        if (text::equalsIgnoreCase(_entries[i].name, name))
            return int(i);
    return -1;
}

Error ResourceFile::read(size_t index, std::vector<uint8_t> &out) const {
    if (index >= _entries.size())
        return Error::fail("no entry " + std::to_string(index));
    return readAt(_path, _entries[index].offset, _entries[index].size, out);
}

Error ResourceFile::readTables(std::vector<uint8_t> &out) const {
    const uint32_t end = _entries.empty() ? uint32_t(_fileSize) : _entries[0].offset;
    return readAt(_path, _tableOffset, end - _tableOffset, out);
}

Error ResourceFile::checksum(uint32_t &out) const {
    std::ifstream in(_path, std::ios::binary);
    if (!in.seekg(kChecksumFrom))
        return Error::fail("can't read " + _path.filename().string());
    std::vector<uint8_t> buffer(1 << 20);
    uint32_t crc = 0;
    while (in) {
        in.read(reinterpret_cast<char *>(buffer.data()), std::streamsize(buffer.size()));
        crc = mmfwCrc(crc, buffer.data(), size_t(in.gcount()));
    }
    out = crc;
    return Error::success();
}

} // namespace reluva::scoobydoo
