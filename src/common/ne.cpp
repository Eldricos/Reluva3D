// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/ne.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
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

constexpr uint16_t kIterated = 8;
constexpr uint16_t kHasRelocations = 0x100;
constexpr size_t kMaxSegment = 0x10000;

// The names from `at`, each with the ordinal it's for. The first is the
// module's own name or description, and has none.
void readNames(const Reader &r, size_t at, size_t end, std::map<std::string, uint16_t> &out) {
    bool first = true;
    while (at < end) {
        const auto name = r.pascal(at);
        if (!name || name->empty())
            return;
        at += 1 + name->size();
        const uint16_t ordinal = r.u16(at);
        at += 2;
        if (!first && ordinal)
            out.emplace(text::windows1252ToUtf8(*name), ordinal);
        first = false;
    }
}

void readEntries(const Reader &r, size_t at, size_t size, std::vector<NeImage::Entry> &out) {
    constexpr uint8_t kMovable = 0xff;
    const size_t end = std::min(at + size, r.bytes.size());
    uint32_t ordinal = 1;
    while (at + 2 <= end && r.bytes[at]) {
        const uint8_t count = r.bytes[at];
        const uint8_t segment = r.bytes[at + 1];
        at += 2;
        const size_t each = segment == kMovable ? 6 : 3;
        for (int i = 0; i < count; ++i, ++ordinal) {
            if (!segment) // ordinals nothing has
                continue;
            if (at + each > end || ordinal > 0xffff)
                return;
            NeImage::Entry e;
            e.ordinal = uint16_t(ordinal);
            e.flags = r.bytes[at];
            e.segment = segment == kMovable ? r.bytes[at + 3] : segment;
            e.offset = r.u16(at + each - 2);
            out.push_back(e);
            at += each;
        }
    }
}

} // namespace

const NeImage::Resource *NeImage::find(uint16_t type, uint16_t id) const {
    for (const Resource &r : resources)
        if (r.type.is(type) && r.id.is(id))
            return &r;
    return nullptr;
}

const NeImage::Entry *NeImage::entry(uint16_t ordinal) const {
    const auto it = std::ranges::lower_bound(entries, ordinal, {}, &Entry::ordinal);
    return it != entries.end() && it->ordinal == ordinal ? &*it : nullptr;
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

    out.autoData = r.u16(ne + 0x0e);
    out.heapSize = r.u16(ne + 0x10);
    out.stackSize = r.u16(ne + 0x12);
    out.codeOffset = r.u16(ne + 0x14);
    out.codeSegment = r.u16(ne + 0x16);
    out.stackOffset = r.u16(ne + 0x18);
    out.stackSegment = r.u16(ne + 0x1a);
    readEntries(r, ne + r.u16(ne + 0x04), r.u16(ne + 0x06), out.entries);
    readNames(r, ne + r.u16(ne + 0x26), file.size(), out.exportedAs);
    const size_t nonResident = r.u32(ne + 0x2c);
    readNames(r, nonResident, nonResident + r.u16(ne + 0x20), out.exportedAs);

    const size_t importedNames = ne + r.u16(ne + 0x2a);
    out.importedNames = uint32_t(importedNames);
    for (size_t i = 0; i < r.u16(ne + 0x1e); ++i)
        if (const auto name = r.pascal(importedNames + r.u16(ne + r.u16(ne + 0x28) + i * 2)))
            out.modules.push_back(text::windows1252ToUtf8(*name));
        else
            break; // relocations go by their place here

    const size_t table = ne + r.u16(ne + 0x24);
    // A file with no resources gives its resident names' place for the table's.
    if (r.u16(ne + 0x24) == r.u16(ne + 0x26))
        return Error::success();
    const uint16_t resourceShift = r.u16(table);
    if (!r.fits(table, 2) || resourceShift > 15)
        return Error::fail("The executable's resource table can't be read");
    out.resourceShift = resourceShift;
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
            resource.entry = uint32_t(at);
            if (r.fits(resource.offset, resource.size))
                out.resources.push_back(std::move(resource));
        }
    }
    return Error::success();
}

Error readNeSegment(const std::vector<uint8_t> &file, const NeImage &image, uint16_t number,
                    std::vector<uint8_t> &out) {
    out.clear();
    if (!number || number > image.segments.size())
        return Error::fail("The executable has no segment " + std::to_string(number));
    const NeImage::Segment &s = image.segments[number - 1u];
    if (!s.offset)
        return Error::success();
    const Reader r{file};
    if (!r.fits(s.offset, s.size))
        return Error::fail("The executable's segment " + std::to_string(number) + " is past its end");
    if (!(s.flags & kIterated)) {
        out.assign(file.begin() + s.offset, file.begin() + s.offset + s.size);
        return Error::success();
    }
    // Blocks of data, each with how many times to write it.
    const size_t end = size_t(s.offset) + s.size;
    for (size_t at = s.offset; at + 4 <= end;) {
        const size_t times = r.u16(at);
        const size_t length = r.u16(at + 2);
        at += 4;
        if (length > end - at || times * length > kMaxSegment - out.size())
            return Error::fail("The executable's segment " + std::to_string(number) + " can't be unpacked");
        for (size_t i = 0; length && i < times; ++i)
            out.insert(out.end(), file.begin() + ptrdiff_t(at), file.begin() + ptrdiff_t(at + length));
        at += length;
    }
    return Error::success();
}

Error readNeRelocations(const std::vector<uint8_t> &file, const NeImage &image, uint16_t number,
                        std::vector<NeRelocation> &out) {
    out.clear();
    if (!number || number > image.segments.size())
        return Error::fail("The executable has no segment " + std::to_string(number));
    const NeImage::Segment &s = image.segments[number - 1u];
    if (!(s.flags & kHasRelocations) || !s.offset)
        return Error::success();
    const auto bad = [&](const char *what) {
        return Error::fail("A relocation in the executable's segment " + std::to_string(number) + " " + what);
    };
    const Reader r{file};
    const size_t table = size_t(s.offset) + s.size;
    const size_t count = r.u16(table);
    if (!r.fits(table, 2) || !r.fits(table + 2, count * 8))
        return bad("is past its end");
    for (size_t i = 0; i < count; ++i) {
        const size_t at = table + 2 + i * 8;
        const int source = file[at] & 0xf;
        NeRelocation n;
        if (source != 0 && source != 2 && source != 3 && source != 5)
            return bad("fills in something unknown");
        n.source = NeRelocation::Source(source);
        n.target = NeRelocation::Target(file[at + 1] & 3);
        n.additive = file[at + 1] & 4;
        n.offset = r.u16(at + 2);
        const uint16_t first = r.u16(at + 4);
        const uint16_t second = r.u16(at + 6);
        switch (n.target) {
        case NeRelocation::Target::kInternal: {
            n.segment = first & 0xff;
            n.segmentOffset = second;
            if (n.segment == 0xff) { // movable: by its entry
                const NeImage::Entry *e = image.entry(second);
                if (!e)
                    return bad("leads to an entry that isn't there");
                n.segment = e->segment;
                n.segmentOffset = e->offset;
            }
            if (!n.segment || n.segment > image.segments.size())
                return bad("leads to a segment that isn't there");
            break;
        }
        case NeRelocation::Target::kOrdinal:
        case NeRelocation::Target::kName:
            if (!first || first > image.modules.size())
                return bad("leads to a module that isn't there");
            n.module = image.modules[first - 1u];
            n.ordinal = second;
            if (n.target == NeRelocation::Target::kName) {
                const auto name = r.pascal(size_t(image.importedNames) + second);
                if (!name || name->empty())
                    return bad("has no name to import");
                n.ordinal = 0;
                n.name = text::windows1252ToUtf8(*name);
            }
            break;
        case NeRelocation::Target::kFloatingPoint:
            break;
        }
        out.push_back(std::move(n));
    }
    return Error::success();
}

Error replaceNeResource(std::vector<uint8_t> &file, const NeImage &image, const NeImage::Resource &resource,
                        std::span<const uint8_t> data) {
    const size_t unit = size_t(1) << image.resourceShift;
    const size_t start = (file.size() + unit - 1) / unit * unit;
    const size_t units = (data.size() + unit - 1) / unit;
    constexpr size_t kMostUnits = 0xffff;
    if (start / unit > kMostUnits || units > kMostUnits || resource.entry + 4 > file.size())
        return Error::fail("The executable's resource can't be moved past where its table reaches");
    file.resize(start, 0);
    file.insert(file.end(), data.begin(), data.end());
    file.resize(start + units * unit, 0);
    writeLE16(file.data() + resource.entry, uint16_t(start / unit));
    writeLE16(file.data() + resource.entry + 2, uint16_t(units));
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
