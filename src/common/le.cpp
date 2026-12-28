// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/le.h"

#include "common/bytes.h"
#include "common/exe_packer.h"
#include "common/text.h"

#include <algorithm>
#include <limits>
#include <optional>

namespace reluva {

namespace {

// Up to the data pages' offset, the last field both readers of the format
// need; the fields after it are read as 0 where a short header ends.
constexpr size_t kMinimumHeader = 0x84;
constexpr size_t kObjectEntry = 24;

struct Reader {
    std::span<const uint8_t> bytes;

    bool fits(uint64_t at, uint64_t count) const { return at <= bytes.size() && count <= bytes.size() - at; }
    uint8_t u8(uint64_t at) const { return fits(at, 1) ? bytes[at] : 0; }
    uint16_t u16(uint64_t at) const { return fits(at, 2) ? readLE16(bytes.data() + at) : 0; }
    uint32_t u32(uint64_t at) const { return fits(at, 4) ? readLE32(bytes.data() + at) : 0; }
    // A length byte, then that many characters.
    std::optional<std::string> pascal(uint64_t at) const {
        if (!fits(at, 1) || !fits(at + 1, bytes[at]))
            return std::nullopt;
        const auto *first = reinterpret_cast<const char *>(bytes.data() + at + 1);
        return std::string(first, bytes[at]);
    }
};

uint32_t clamp32(uint64_t v) {
    return uint32_t(std::min<uint64_t>(v, std::numeric_limits<uint32_t>::max()));
}

// "LE" or "LX", little-endian bytes and words, format level 0: the start of
// a header both the published LX description and DEEP.EXE's agree on.
bool isHeader(const Reader &r, uint64_t at) {
    if (!r.fits(at, kMinimumHeader) || r.bytes[at] != 'L' || (r.bytes[at + 1] != 'E' && r.bytes[at + 1] != 'X'))
        return false;
    for (int i = 2; i < 8; ++i)
        if (r.bytes[at + i])
            return false;
    return true;
}

// Names with their ordinals from `at` up to an empty one; the first is the
// module's own name or description.
void readNames(const Reader &r, uint64_t at, uint64_t end, std::string &first, std::vector<LeImage::Name> &out) {
    bool isFirst = true;
    while (at < end) {
        const auto name = r.pascal(at);
        if (!name || name->empty() || !r.fits(at + 1 + name->size(), 2))
            return;
        at += 1 + name->size();
        const uint16_t ordinal = r.u16(at);
        at += 2;
        if (isFirst)
            first = *name;
        else
            out.push_back({*name, ordinal});
        isFirst = false;
    }
}

void readEntries(const Reader &r, uint64_t at, std::vector<LeImage::Entry> &out) {
    constexpr uint8_t kUnused = 0;
    uint32_t ordinal = 1;
    while (r.fits(at, 2) && r.bytes[at]) {
        const uint8_t count = r.bytes[at];
        const uint8_t type = r.bytes[at + 1];
        at += 2;
        if (type == kUnused) {
            ordinal += count;
            continue;
        }
        size_t each = 0;
        switch (type) {
        case LeImage::Entry::k16Bit:
            each = 3;
            break;
        case LeImage::Entry::kCallGate:
        case LeImage::Entry::k32Bit:
            each = 5;
            break;
        case LeImage::Entry::kForwarder:
            each = 7;
            break;
        default: // and those with 0x80, parameter typing, whose size isn't given
            return;
        }
        // A forwarder's bundle has a reserved word where the others' object is.
        const uint16_t object = r.u16(at);
        at += 2;
        for (int i = 0; i < count; ++i, ++ordinal) {
            if (!r.fits(at, each) || ordinal > 0xffff)
                return;
            LeImage::Entry e;
            e.ordinal = uint16_t(ordinal);
            e.kind = type;
            e.flags = r.bytes[at];
            e.object = object;
            if (type == LeImage::Entry::k32Bit) {
                e.offset = r.u32(at + 1);
            } else if (type == LeImage::Entry::kForwarder) {
                e.object = r.u16(at + 1);
                e.offset = r.u32(at + 3);
            } else {
                e.offset = r.u16(at + 1);
            }
            out.push_back(e);
            at += each;
        }
    }
}

} // namespace

const LeImage::Entry *LeImage::entry(uint16_t ordinal) const {
    for (const Entry &e : entries)
        if (e.ordinal == ordinal)
            return &e;
    return nullptr;
}

uint32_t LeImage::address(uint32_t object, uint32_t offset) const {
    return object >= 1 && object <= objects.size() ? objects[object - 1].base + offset : offset;
}

bool findLeHeader(std::span<const uint8_t> file, uint32_t &stub, uint32_t &header) {
    const Reader r{file};
    stub = 0;
    header = 0;
    if (isHeader(r, 0))
        return true;
    // DEEP.EXE is DOS/4GW and then the program with its own stub, whose
    // e_lfanew is from that stub (docs/engines/stharbinger/formats/executable.md).
    for (uint64_t i = 0; i + 0x40 <= file.size(); ++i) {
        if (file[i] != 'M' || file[i + 1] != 'Z')
            continue;
        const uint64_t candidate = i + r.u32(i + 0x3c);
        if (isHeader(r, candidate)) {
            stub = uint32_t(i);
            header = uint32_t(candidate);
            return true;
        }
    }
    return false;
}

Error parseLe(std::span<const uint8_t> file, LeImage &out) {
    out = LeImage();
    const Reader r{file};
    uint32_t stub = 0;
    uint32_t header = 0;
    if (!findLeHeader(file, stub, header)) {
        const std::string packer = findExePacker(file);
        return Error::fail(packer.empty() ? "no LE or LX header found" : "packed with " + packer);
    }
    const uint64_t h = header;
    if (const std::string packer = findExePacker(file.subspan(h)); !packer.empty())
        return Error::fail("packed with " + packer);

    out.lx = file[h + 1] == 'X';
    out.stub = stub;
    out.header = header;
    out.cpu = r.u16(h + 0x08);
    out.system = r.u16(h + 0x0a);
    out.moduleVersion = r.u32(h + 0x0c);
    out.moduleFlags = r.u32(h + 0x10);
    out.eipObject = r.u32(h + 0x18);
    out.eip = r.u32(h + 0x1c);
    out.espObject = r.u32(h + 0x20);
    out.esp = r.u32(h + 0x24);
    out.pageSize = r.u32(h + 0x28);
    out.lastPageOrShift = r.u32(h + 0x2c);
    out.dataPages = clamp32(uint64_t(stub) + r.u32(h + 0x80));
    out.autoData = r.u32(h + 0x94);
    out.heapSize = r.u32(h + 0xa8);
    out.stackSize = out.lx ? r.u32(h + 0xac) : 0;

    const uint64_t objectTable = h + r.u32(h + 0x40);
    const uint32_t objectCount = r.u32(h + 0x44);
    if (!r.fits(objectTable, uint64_t(objectCount) * kObjectEntry))
        return Error::fail("the object table runs past the end");
    for (uint32_t i = 0; i < objectCount; ++i) {
        const uint64_t o = objectTable + kObjectEntry * uint64_t(i);
        LeImage::Object obj;
        obj.size = r.u32(o);
        obj.base = r.u32(o + 4);
        obj.flags = r.u32(o + 8);
        obj.firstPage = r.u32(o + 12);
        obj.pageCount = r.u32(o + 16);
        out.objects.push_back(obj);
    }

    const uint32_t pageCount = r.u32(h + 0x14);
    const uint64_t pageTable = h + r.u32(h + 0x48);
    const uint64_t pageEntry = out.lx ? 8 : 4;
    if (!r.fits(pageTable, uint64_t(pageCount) * pageEntry))
        return Error::fail("the page table runs past the end");
    for (uint32_t i = 0; i < pageCount; ++i) {
        const uint64_t p = pageTable + pageEntry * i;
        LeImage::Page page;
        if (out.lx) {
            // LX: where the page is, shifted, from the data pages; its size; its kind.
            page.offset = clamp32(out.dataPages + (uint64_t(r.u32(p)) << (out.lastPageOrShift & 31)));
            page.size = r.u16(p + 4);
            page.kind = r.u16(p + 6);
        } else {
            // LE: a page number from 1 in three bytes, high byte first, then
            // the kind; pages are pageSize apart, the last lastPageOrShift long.
            const uint32_t n = uint32_t(file[p]) << 16 | uint32_t(file[p + 1]) << 8 | file[p + 2];
            page.offset = n ? clamp32(out.dataPages + uint64_t(n - 1) * out.pageSize) : 0;
            page.size = i == pageCount - 1 ? out.lastPageOrShift : out.pageSize;
            page.kind = file[p + 3];
        }
        out.pages.push_back(page);
    }

    if (const uint32_t names = r.u32(h + 0x58))
        readNames(r, h + names, file.size(), out.name, out.residentNames);
    if (const uint32_t names = r.u32(h + 0x88))
        readNames(r, uint64_t(stub) + names, uint64_t(stub) + names + r.u32(h + 0x8c), out.description,
                  out.nonResidentNames);
    if (const uint32_t entries = r.u32(h + 0x5c))
        readEntries(r, h + entries, out.entries);
    if (const uint32_t modules = r.u32(h + 0x70)) {
        uint64_t at = h + modules;
        for (uint32_t i = 0; i < r.u32(h + 0x74); ++i) {
            const auto name = r.pascal(at);
            if (!name)
                break;
            out.importNames.push_back(*name);
            at += 1 + name->size();
        }
    }
    if (const uint32_t fixupPages = r.u32(h + 0x68);
        fixupPages && r.fits(h + fixupPages, 4 * (uint64_t(pageCount) + 1))) {
        for (uint32_t i = 0; i <= pageCount; ++i)
            out.fixupPages.push_back(r.u32(h + fixupPages + 4 * uint64_t(i)));
    }
    out.fixupRecords = clamp32(h + r.u32(h + 0x6c));
    out.importProcedures = clamp32(h + r.u32(h + 0x78));
    return Error::success();
}

Error readLeFixups(std::span<const uint8_t> file, const LeImage &image, std::vector<LeFixup> &out) {
    out.clear();
    const Reader r{file};
    constexpr uint8_t kSourceList = 0x20;
    constexpr uint8_t kAdditive = 0x04;
    constexpr uint8_t kTarget32 = 0x10;
    constexpr uint8_t kAdditive32 = 0x20;
    constexpr uint8_t kObject16 = 0x40;
    constexpr uint8_t kOrdinal8 = 0x80;
    if (image.fixupPages.size() < 2)
        return Error::success();
    const auto pastEnd = [] { return Error::fail("the fixup records run past the end"); };
    for (uint32_t pg = 0; pg + 1 < image.fixupPages.size(); ++pg) {
        uint64_t p = uint64_t(image.fixupRecords) + image.fixupPages[pg];
        const uint64_t end = uint64_t(image.fixupRecords) + image.fixupPages[pg + 1];
        while (p < end) {
            LeFixup f;
            f.page = pg;
            if (!r.fits(p, 2))
                return pastEnd();
            f.sourceByte = file[p];
            f.flags = file[p + 1];
            p += 2;
            uint8_t count = 0;
            if (f.sourceByte & kSourceList) {
                if (!r.fits(p, 1))
                    return pastEnd();
                count = file[p];
                p += 1;
            } else {
                if (!r.fits(p, 2))
                    return pastEnd();
                f.offset = int16_t(r.u16(p));
                p += 2;
            }
            // Reads one field of 1, 2 or 4 bytes.
            bool fits = true;
            const auto field = [&](int size) -> uint32_t {
                if (!r.fits(p, uint64_t(size))) {
                    fits = false;
                    return 0;
                }
                const uint32_t v = size == 1 ? r.u8(p) : size == 2 ? r.u16(p) : r.u32(p);
                p += uint64_t(size);
                return v;
            };
            const int objectSize = (f.flags & kObject16) ? 2 : 1;
            const int offsetSize = (f.flags & kTarget32) ? 4 : 2;
            switch (f.target()) {
            case LeFixup::kInternal:
                f.object = uint16_t(field(objectSize));
                if (f.source() != LeFixup::kSelector)
                    f.targetOffset = field(offsetSize);
                break;
            case LeFixup::kImportOrdinal:
                f.object = uint16_t(field(objectSize));
                f.targetOffset = field((f.flags & kOrdinal8) ? 1 : offsetSize);
                break;
            case LeFixup::kImportName:
                f.object = uint16_t(field(objectSize));
                f.targetOffset = field(offsetSize);
                break;
            case LeFixup::kEntry:
                f.object = uint16_t(field(objectSize));
                break;
            }
            if (f.target() != LeFixup::kInternal && (f.flags & kAdditive))
                f.additive = field((f.flags & kAdditive32) ? 4 : 2);
            if (!fits)
                return pastEnd();
            if (f.target() == LeFixup::kInternal && (f.object < 1 || f.object > image.objects.size()))
                return Error::fail("a fixup's target is object " + std::to_string(f.object) + ", which isn't there");
            if (f.sourceByte & kSourceList) {
                if (!r.fits(p, 2 * uint64_t(count)))
                    return pastEnd();
                for (int i = 0; i < count; ++i) {
                    f.offset = int16_t(r.u16(p));
                    p += 2;
                    out.push_back(f);
                }
            } else {
                out.push_back(f);
            }
        }
    }
    return Error::success();
}

Error readLeObject(std::span<const uint8_t> file, const LeImage &image, uint32_t number, std::vector<uint8_t> &out) {
    out.clear();
    if (number < 1 || number > image.objects.size())
        return Error::fail("there is no object " + std::to_string(number));
    const LeImage::Object &obj = image.objects[number - 1];
    out.assign(obj.size, 0);
    if (!obj.firstPage)
        return Error::success();
    for (uint32_t k = 0; k < obj.pageCount; ++k) {
        const uint64_t pg = uint64_t(obj.firstPage) - 1 + k;
        if (pg >= image.pages.size())
            break;
        const LeImage::Page &page = image.pages[pg];
        const uint64_t at = uint64_t(k) * image.pageSize;
        switch (page.kind) {
        case LeImage::Page::kStored:
            break;
        case LeImage::Page::kInvalid:
        case LeImage::Page::kZeroFilled:
            continue;
        case LeImage::Page::kIterated:
        case LeImage::Page::kCompressed:
            return Error::fail(text::format("object %u's page %llu is %s, which isn't read", number,
                                            static_cast<unsigned long long>(pg + 1),
                                            page.kind == LeImage::Page::kIterated ? "iterated" : "compressed"));
        default:
            return Error::fail(text::format("object %u's page %llu is of kind %u, which isn't known", number,
                                            static_cast<unsigned long long>(pg + 1), unsigned(page.kind)));
        }
        if (!page.offset || page.offset >= file.size() || at >= obj.size)
            continue;
        const size_t n = std::min({size_t(page.size), file.size() - page.offset, size_t(obj.size - at)});
        std::copy_n(file.begin() + page.offset, n, out.begin() + ptrdiff_t(at));
    }
    return Error::success();
}

namespace {

// An imported procedure's name: a length, then its letters, at `offset`
// in the import procedures' table.
bool importName(std::span<const uint8_t> file, const LeImage &image, uint32_t offset, std::string &name) {
    const uint64_t at = uint64_t(image.importProcedures) + offset;
    if (at >= file.size() || at + 1 + file[size_t(at)] > file.size())
        return false;
    name.assign(reinterpret_cast<const char *>(file.data() + at + 1), file[size_t(at)]);
    return true;
}

} // namespace

Error loadLe(std::span<const uint8_t> file, const LeImage &image, const LeLoadOptions &options,
             std::vector<LeLoadedObject> &out) {
    out.clear();
    const size_t count = image.objects.size();
    if (!options.addresses.empty() && options.addresses.size() != count)
        return Error::fail("an address is needed for each of the " + std::to_string(uint32_t(count)) + " objects");
    for (uint32_t i = 1; i <= count; ++i) {
        LeLoadedObject loaded;
        loaded.address = options.addresses.empty() ? image.objects[i - 1].base : options.addresses[i - 1];
        if (Error e = readLeObject(file, image, i, loaded.bytes))
            return e;
        out.push_back(std::move(loaded));
    }
    std::vector<LeFixup> fixups;
    if (Error e = readLeFixups(file, image, fixups))
        return e;

    for (const LeFixup &f : fixups) {
        // The object the page is in, and which of its pages.
        uint32_t object = 0;
        uint32_t k = 0;
        for (uint32_t i = 0; i < count && !object; ++i) {
            const LeImage::Object &o = image.objects[i];
            if (o.firstPage && f.page + 1 >= o.firstPage && f.page + 1 < uint64_t(o.firstPage) + o.pageCount) {
                object = i + 1;
                k = f.page + 1 - o.firstPage;
            }
        }
        if (!object)
            return Error::fail("page " + std::to_string(f.page + 1) + " belongs to no object");

        uint32_t targetObject = 0; // 0 for an import, at `imported`
        uint32_t offset = f.targetOffset;
        uint32_t imported = 0;
        switch (f.target()) {
        case LeFixup::kInternal:
            targetObject = f.object;
            break;
        case LeFixup::kEntry: {
            const LeImage::Entry *e = image.entry(f.object);
            if (!e || e->kind == LeImage::Entry::kForwarder || e->object < 1 || e->object > count)
                return Error::fail("a fixup is to entry " + std::to_string(f.object) + ", which isn't there");
            targetObject = e->object;
            offset = e->offset + f.additive;
            break;
        }
        case LeFixup::kImportOrdinal:
        case LeFixup::kImportName: {
            const std::string module =
                f.object >= 1 && f.object <= image.importNames.size() ? image.importNames[f.object - 1] : "?";
            std::string name;
            if (f.target() == LeFixup::kImportName && !importName(file, image, f.targetOffset, name))
                return Error::fail("a fixup imports a name from " + module + " that runs past the file's end");
            const std::optional<uint32_t> address =
                options.import && module != "?" ? options.import(module, f.targetOffset, name) : std::nullopt;
            if (!address)
                return Error::fail("a fixup imports " +
                                   (name.empty() ? "ordinal " + std::to_string(f.targetOffset) : name) + " from " +
                                   module + ", which DOS hasn't");
            imported = *address + f.additive;
            break;
        }
        }
        const bool wantsSelector =
            f.source() == LeFixup::kSelector || f.source() == LeFixup::kPointer16 || f.source() == LeFixup::kPointer32;
        if (targetObject == 0 && wantsSelector)
            return Error::fail("a fixup wants an imported procedure's selector, which has none of its own");
        const uint32_t target = targetObject ? out[targetObject - 1].address + offset : imported;
        // A 16-bit offset is from the object's own segment; a 32-bit one,
        // used through the flat segments, is the address.
        const uint32_t base = targetObject && options.bases.size() == count ? options.bases[targetObject - 1] : 0;
        if (wantsSelector && options.selectors.size() != count)
            return Error::fail("a fixup wants object " + std::to_string(targetObject) +
                               "'s selector, and none was given");
        const uint16_t selector = wantsSelector ? options.selectors[targetObject - 1] : 0;

        LeLoadedObject &dest = out[object - 1];
        const int64_t at = int64_t(k) * image.pageSize + f.offset;
        // Bytes outside the object (a fixup listed in the page it crosses into) are left.
        const auto put = [&](int64_t where, uint32_t value, int size) {
            for (int i = 0; i < size; ++i)
                if (where + i >= 0 && uint64_t(where + i) < dest.bytes.size())
                    dest.bytes[size_t(where + i)] = uint8_t(value >> (8 * i));
        };
        switch (f.source()) {
        case LeFixup::kByte:
            put(at, target, 1);
            break;
        case LeFixup::kSelector:
            put(at, selector, 2);
            break;
        case LeFixup::kPointer16:
            put(at, target - base, 2);
            put(at + 2, selector, 2);
            break;
        case LeFixup::kOffset16:
            put(at, target - base, 2);
            break;
        case LeFixup::kPointer32:
            put(at, target, 4);
            put(at + 4, selector, 2);
            break;
        case LeFixup::kOffset32:
            put(at, target, 4);
            break;
        case LeFixup::kRelative32:
            put(at, target - uint32_t(int64_t(dest.address) + at + 4), 4);
            break;
        default:
            return Error::fail("a fixup is of kind " + std::to_string(f.source()) + ", which isn't known");
        }
    }
    return Error::success();
}

} // namespace reluva
