// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/ne.h"

#include "common/bytes.h"
#include "common/text.h"

#include <optional>

namespace reluva {

namespace {

constexpr size_t kHeaderSize = 0x40;
constexpr uint16_t kIsNumber = 0x8000;
constexpr int kStringsPerBlock = 16;

struct Reader {
    std::span<const uint8_t> bytes;

    bool fits(size_t at, size_t count) const { return at <= bytes.size() && count <= bytes.size() - at; }
    uint16_t u16(size_t at) const { return fits(at, 2) ? readLE16(bytes.data() + at) : 0; }
    uint32_t u32(size_t at) const { return fits(at, 4) ? readLE32(bytes.data() + at) : 0; }
    // A length byte, then that many characters.
    std::optional<std::string> pascal(size_t at) const {
        if (!fits(at, 1) || !fits(at + 1, bytes[at]))
            return std::nullopt;
        const auto *first = reinterpret_cast<const char *>(bytes.data() + at + 1);
        return std::string(first, bytes[at]);
    }
};

} // namespace

const NeImage::Resource *NeImage::find(uint16_t type, uint16_t id) const {
    for (const Resource &r : resources)
        if (r.type.is(type) && r.id.is(id))
            return &r;
    return nullptr;
}

Error parseNe(const std::vector<uint8_t> &file, NeImage &out) {
    out = NeImage{};
    const Reader r{file};
    if (!r.fits(0, kHeaderSize) || r.u16(0) != 0x5a4d)
        return Error::fail("Not an executable (no MZ header)");
    const size_t ne = r.u32(0x3c);
    if (!r.fits(ne, kHeaderSize) || file[ne] != 'N' || file[ne + 1] != 'E')
        return Error::fail("Not a 16-bit Windows executable");

    out.flags = r.u16(ne + 0x0c);
    out.targetSystem = file[ne + 0x36];
    out.windowsVersion = r.u16(ne + 0x3e);
    out.name = text::windows1252ToUtf8(r.pascal(ne + r.u16(ne + 0x26)).value_or(""));
    if (r.u16(ne + 0x20)) // the non-resident names' size
        out.description = text::windows1252ToUtf8(r.pascal(r.u32(ne + 0x2c)).value_or(""));

    const uint16_t shift = r.u16(ne + 0x32) ? r.u16(ne + 0x32) : 9; // 0 means 512-byte sectors
    const size_t segmentCount = r.u16(ne + 0x1c);
    const size_t segmentTable = ne + r.u16(ne + 0x22);
    if (shift > 15 || !r.fits(segmentTable, segmentCount * 8))
        return Error::fail("The executable's segment table is past its end");
    for (size_t i = 0; i < segmentCount; ++i) {
        const size_t at = segmentTable + i * 8;
        NeImage::Segment s;
        s.offset = uint32_t(r.u16(at)) << shift;
        // A size of 0 stands for 64 KB, in memory always, in the file if there's data at all.
        s.size = s.offset && !r.u16(at + 2) ? 0x10000 : r.u16(at + 2);
        s.flags = r.u16(at + 4);
        s.memorySize = r.u16(at + 6) ? r.u16(at + 6) : 0x10000;
        out.segments.push_back(s);
    }

    const size_t importedNames = ne + r.u16(ne + 0x2a);
    for (size_t i = 0; i < r.u16(ne + 0x1e); ++i)
        if (const auto name = r.pascal(importedNames + r.u16(ne + r.u16(ne + 0x28) + i * 2)))
            out.modules.push_back(text::windows1252ToUtf8(*name));

    const size_t table = ne + r.u16(ne + 0x24);
    // A file with no resources gives its resident names' place for the table's.
    if (r.u16(ne + 0x24) == r.u16(ne + 0x26))
        return Error::success();
    const uint16_t resourceShift = r.u16(table);
    if (!r.fits(table, 2) || resourceShift > 15)
        return Error::fail("The executable's resource table can't be read");
    auto idOf = [&](uint16_t v) {
        NeImage::Id id;
        if (v & kIsNumber)
            id.number = v & ~kIsNumber;
        else
            id.name = text::windows1252ToUtf8(r.pascal(table + v).value_or("?"));
        return id;
    };
    for (size_t at = table + 2; r.u16(at);) {
        const NeImage::Id type = idOf(r.u16(at));
        const size_t count = r.u16(at + 2);
        at += 8;
        if (!r.fits(at, count * 12))
            return Error::fail("The executable's resource table is past its end");
        for (size_t i = 0; i < count; ++i, at += 12) {
            NeImage::Resource resource;
            resource.type = type;
            resource.id = idOf(r.u16(at + 6));
            resource.offset = uint32_t(r.u16(at)) << resourceShift;
            resource.size = uint32_t(r.u16(at + 2)) << resourceShift;
            if (r.fits(resource.offset, resource.size))
                out.resources.push_back(std::move(resource));
        }
    }
    return Error::success();
}

std::span<const uint8_t> neResourceData(const std::vector<uint8_t> &file, const NeImage::Resource &resource) {
    if (!Reader{file}.fits(resource.offset, resource.size))
        return {};
    return std::span(file).subspan(resource.offset, resource.size);
}

std::map<uint16_t, std::string> readNeStrings(const std::vector<uint8_t> &file, const NeImage &image) {
    std::map<uint16_t, std::string> out;
    for (const NeImage::Resource &resource : image.resources) {
        if (!resource.type.is(kResourceString) || !resource.id.number)
            continue;
        const Reader r{neResourceData(file, resource)};
        size_t at = 0;
        for (int i = 0; i < kStringsPerBlock; ++i) {
            const auto s = r.pascal(at);
            if (!s)
                break;
            at += 1 + s->size();
            if (!s->empty())
                out[uint16_t((resource.id.number - 1) * kStringsPerBlock + i)] = text::windows1252ToUtf8(*s);
        }
    }
    return out;
}

} // namespace reluva
