// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DJGPP's programs: the COFF file, optional and section headers, after
// the stub that the MZ header's size says (docs/common/coff.md).

#include "common/coff.h"

#include <algorithm>
#include <string_view>

namespace reluva {

namespace {

constexpr uint16_t kI386 = 0x014c;
constexpr uint16_t kZmagic = 0x010b;
constexpr size_t kFileHeader = 20;
constexpr size_t kOptionalHeader = 28;
constexpr size_t kSectionHeader = 40;
constexpr std::string_view kStubMagic = "go32stub, v 2.0";

uint32_t read16(std::span<const uint8_t> d, size_t at) {
    return uint32_t(d[at]) | uint32_t(d[at + 1]) << 8;
}

uint32_t read32(std::span<const uint8_t> d, size_t at) {
    return read16(d, at) | read16(d, at + 2) << 16;
}

} // namespace

uint32_t CoffImage::end() const {
    uint32_t e = 0;
    for (const Section &s : sections)
        e = std::max(e, s.address + s.size);
    return e;
}

Error parseCoff(std::span<const uint8_t> file, CoffImage &image) {
    image = {};
    if (file.size() >= 0x1c && file[0] == 'M' && file[1] == 'Z') {
        // The stub's size: its blocks of 512, the last one's bytes (0 a
        // whole block), as DJGPP's EXE page gives it.
        const uint32_t last = read16(file, 2);
        const uint32_t blocks = read16(file, 4);
        image.start = blocks * 512 - (last ? 512 - last : 0);
        const uint32_t header = read16(file, 8) * 16;
        // The stub's information, at the start of its code.
        if (header + CoffImage::kStubInfoBytes <= image.start && image.start <= file.size() &&
            std::string_view(reinterpret_cast<const char *>(file.data() + header), kStubMagic.size()) == kStubMagic)
            image.stubInfo.assign(file.begin() + header, file.begin() + header + CoffImage::kStubInfoBytes);
    }
    const size_t at = image.start;
    if (at + kFileHeader > file.size() || read16(file, at) != kI386)
        return Error::fail("not a DJGPP program: no 386 COFF header");
    const uint32_t sections = read16(file, at + 2);
    const uint32_t optional = read16(file, at + 16);
    if (optional < kOptionalHeader || at + kFileHeader + optional > file.size() ||
        read16(file, at + kFileHeader) != kZmagic)
        return Error::fail("not a DJGPP program: no ZMAGIC header");
    image.entry = read32(file, at + kFileHeader + 16);
    const size_t table = at + kFileHeader + optional;
    if (table + uint64_t(sections) * kSectionHeader > file.size())
        return Error::fail("the program's section table is cut short");
    for (uint32_t i = 0; i < sections; ++i) {
        const size_t s = table + i * kSectionHeader;
        CoffImage::Section section;
        const auto name = reinterpret_cast<const char *>(file.data() + s);
        section.name.assign(name, std::find(name, name + 8, '\0'));
        section.address = read32(file, s + 12);
        section.size = read32(file, s + 16);
        // A section's offset is from the COFF header, not the stub.
        section.offset = read32(file, s + 20) + image.start;
        section.flags = read32(file, s + 36);
        if (section.stored() && uint64_t(section.offset) + section.size > file.size())
            return Error::fail("the program's " + section.name + " is cut short");
        if (uint64_t(section.address) + section.size > 0xffffffffu)
            return Error::fail("the program's " + section.name + " is past 4 GB");
        image.sections.push_back(std::move(section));
    }
    if (image.sections.empty())
        return Error::fail("the program has no sections");
    return {};
}

} // namespace reluva
