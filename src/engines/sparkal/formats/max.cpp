// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Maxis's composite meshes, the .MAX files of the models
// (docs/engines/sparkal/games/streets/formats/max.md).

#include "engines/sparkal/formats/max.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <algorithm>
#include <string_view>
#include <utility>

namespace reluva::sparkal {

namespace {

constexpr size_t kDirectoryEntry = 8; // a tag and where its section starts
constexpr size_t kNameSize = 17;      // a table's name, padded with whatever was there
constexpr size_t kPaletteEntry = 21;  // a name and where its colours are (0x4b19f4)
constexpr size_t kTableEntry = 53;    // a name and nine numbers (0x4b17a5)
constexpr size_t kObjectHeader = 124;
constexpr size_t kFaceHeader = 21;

std::string_view tag(const std::vector<uint8_t> &b, size_t at) {
    return {reinterpret_cast<const char *>(b.data()) + at, 4};
}

// A fixed-size name, cut at its first 0.
std::string fixedName(const uint8_t *p, size_t size) {
    std::string s(reinterpret_cast<const char *>(p), size);
    if (const size_t end = s.find('\0'); end != std::string::npos)
        s.resize(end);
    return s;
}

// Where the directory says the section `want` starts, checked to begin
// with its tag; 0 if it isn't there.
size_t section(const std::vector<uint8_t> &b, std::string_view want) {
    const uint32_t count = readLE32(b.data() + 8);
    for (size_t i = 0; i < count; i++) {
        const size_t at = 12 + i * kDirectoryEntry;
        if (b.size() - at < kDirectoryEntry)
            return 0;
        if (tag(b, at) != want)
            continue;
        const uint32_t start = readLE32(b.data() + at + 4);
        return start <= b.size() - 8 && tag(b, start) == want ? start : 0;
    }
    return 0;
}

Error readFace(const std::vector<uint8_t> &b, size_t at, size_t end, size_t points, MaxFace &face) {
    if (end - at < kFaceHeader || tag(b, at) != "FACE")
        return Error::fail("a face is missing");
    const uint8_t *p = b.data() + at;
    const size_t n = readLE16(p + 8);
    if (readLE32(p + 4) != kFaceHeader + n * 10 || end - at < kFaceHeader + n * 10)
        return Error::fail("a face's size isn't the one its points need");
    face.flags = readLE16(p + 10);
    face.light = readLE16(p + 12);
    face.unknown = readLE32(p + 14);
    face.type = p[18];
    face.colour = p[19];
    face.atlas = p[20];
    for (size_t i = 0; i < n; i++) {
        const uint16_t point = readLE16(p + kFaceHeader + i * 2);
        if (point == 0 || point >= points)
            return Error::fail("a face uses a point its object hasn't");
        face.points.push_back(point);
    }
    const uint8_t *uv = p + kFaceHeader + n * 2;
    for (size_t i = 0; i < n; i++)
        face.uvs.push_back({int32_t(readLE32(uv + i * 8)), int32_t(readLE32(uv + i * 8 + 4))});
    return Error::success();
}

Error readObject(const std::vector<uint8_t> &b, size_t at, MaxObject &object) {
    if (at > b.size() || b.size() - at < kObjectHeader || tag(b, at) != "OBJX")
        return Error::fail(object.name + " isn't where the table says");
    const uint8_t *p = b.data() + at;
    const size_t end = at + 12 + readLE32(p + 4);
    if (end > b.size() || end < at + kObjectHeader)
        return Error::fail(object.name + " runs past the end of the file");
    const size_t points = readLE16(p + 8);
    const size_t faces = readLE16(p + 10);
    object.radius = int32_t(readLE32(p + 16));
    object.label = fixedName(p + 24, 88);
    object.id = readLE32(p + 120);
    size_t next = at + kObjectHeader;
    if (end - next < points * 12)
        return Error::fail(object.name + "'s points run past its end");
    for (size_t i = 0; i < points; i++, next += 12)
        object.points.push_back({int32_t(readLE32(b.data() + next)), int32_t(readLE32(b.data() + next + 4)),
                                 int32_t(readLE32(b.data() + next + 8))});
    for (size_t i = 0; i < faces; i++) {
        MaxFace face;
        if (Error e = readFace(b, next, end, points, face))
            return Error::fail(object.name + ": " + e.message);
        next += readLE32(b.data() + next + 4);
        object.faces.push_back(std::move(face));
    }
    if (next != end)
        return Error::fail(object.name + "'s faces don't fill it");
    return Error::success();
}

} // namespace

Error MaxFile::open(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes))
        return Error::fail("can't read " + path.string());
    return read(bytes);
}

Error MaxFile::read(const std::vector<uint8_t> &bytes) {
    *this = MaxFile();
    if (bytes.size() < 12 || tag(bytes, 0) != "DIRC")
        return Error::fail("not a Maxis model file (no DIRC)");
    if (readLE32(bytes.data() + 4) != bytes.size())
        return Error::fail("the file's length isn't the one its header gives");

    const size_t cmap = section(bytes, "CMAP");
    if (cmap == 0 || bytes.size() - cmap < 12 + kPaletteEntry || readLE32(bytes.data() + cmap + 8) == 0)
        return Error::fail("no palette (CMAP)");
    const uint32_t colours = readLE32(bytes.data() + cmap + 12 + kNameSize);
    if (colours > bytes.size() || bytes.size() - colours < 256 * 3)
        return Error::fail("the palette is past the end of the file");
    for (size_t i = 0; i < 256; i++) {
        const uint8_t *c = bytes.data() + colours + i * 3;
        _palette[i] = {c[0], c[1], c[2]};
    }

    const size_t geom = section(bytes, "GEOM");
    if (geom == 0 || bytes.size() - geom < 24)
        return Error::fail("no models (GEOM)");
    const uint32_t entries = readLE32(bytes.data() + geom + 8);
    const uint32_t table = readLE32(bytes.data() + geom + 16);
    if (entries == 0 || table > bytes.size() || (bytes.size() - table) / kTableEntry < entries)
        return Error::fail("the models' table is past the end of the file");
    // The first entry is the file's whole; each after it one object.
    _name = fixedName(bytes.data() + table, kNameSize);
    for (size_t i = 1; i < entries; i++) {
        const uint8_t *e = bytes.data() + table + i * kTableEntry;
        MaxObject object;
        object.name = fixedName(e, kNameSize);
        if (Error err = readObject(bytes, readLE32(e + kNameSize), object))
            return err;
        _objects.push_back(std::move(object));
    }
    return Error::success();
}

const MaxObject *MaxFile::find(uint32_t id) const {
    const auto it = std::find_if(_objects.begin(), _objects.end(), [&](const MaxObject &o) { return o.id == id; });
    return it == _objects.end() ? nullptr : &*it;
}

} // namespace reluva::sparkal
