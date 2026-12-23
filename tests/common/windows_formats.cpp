// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The file formats of Windows 3.1: 16-bit executables (NE) and their
// resources, and icons and cursors.
//
//   reluva-tests common.unit.windows_formats

#include "common/ne.h"
#include "gui/game_icon.h"
#include "image/icon.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

// Bytes added in order, little-endian.
struct Builder {
    std::vector<uint8_t> bytes;

    Builder &u8(uint32_t v) {
        bytes.push_back(uint8_t(v));
        return *this;
    }
    Builder &u16(uint32_t v) { return u8(v).u8(v >> 8); }
    Builder &u32(uint32_t v) { return u16(v).u16(v >> 16); }
    Builder &text(std::string_view s) {
        bytes.insert(bytes.end(), s.begin(), s.end());
        return *this;
    }
    Builder &pascal(std::string_view s) { return u8(uint32_t(s.size())).text(s); }
    Builder &add(const std::vector<uint8_t> &b) {
        bytes.insert(bytes.end(), b.begin(), b.end());
        return *this;
    }
    Builder &padTo(size_t size) {
        bytes.resize(size, 0);
        return *this;
    }
    void put16(size_t at, uint32_t v) {
        bytes[at] = uint8_t(v);
        bytes[at + 1] = uint8_t(v >> 8);
    }
    void put32(size_t at, uint32_t v) {
        put16(at, v);
        put16(at + 2, v >> 16);
    }
};

struct TestResource {
    uint16_t type;
    uint16_t id;
    std::vector<uint8_t> data;
};

// A library with one segment, one import, and the resources given, each at
// its own 16-byte unit.
std::vector<uint8_t> neFile(const std::vector<TestResource> &resources) {
    constexpr size_t kNe = 0x40;
    constexpr size_t kShift = 4;
    Builder table;
    table.u16(kShift);
    // The table's size: 2 bytes, 20 a resource (each in a type of its own
    // here), the end mark, then a name.
    const size_t tableAt = kNe + 0x40 + 8;
    const size_t namesAt = 2 + resources.size() * 20 + 2;
    size_t dataAt = (tableAt + namesAt + 64 + 15) / 16 * 16;
    Builder data;
    for (const TestResource &r : resources) {
        const size_t units = (r.data.size() + 15) / 16;
        table.u16(0x8000 | r.type).u16(1).u32(0);
        table.u16(uint32_t((dataAt + data.bytes.size()) >> kShift)).u16(uint32_t(units)).u16(0);
        table.u16(r.id ? 0x8000 | r.id : uint32_t(namesAt)).u32(0);
        data.add(r.data).padTo((data.bytes.size() + 15) / 16 * 16);
    }
    table.u16(0).pascal("NAMED");

    Builder f;
    f.text("MZ").padTo(0x3c);
    f.u32(kNe).text("NE").padTo(tableAt);
    f.put16(kNe + 0x0c, 0x8000);
    f.put16(kNe + 0x1c, 1);
    f.put16(kNe + 0x1e, 1);
    f.put16(kNe + 0x22, 0x40);
    f.put16(kNe + 0x24, 0x48);
    f.put16(kNe + 0x32, kShift);
    f.bytes[kNe + 0x36] = 2;
    f.put16(kNe + 0x3e, 0x030a);
    // The segment: nothing in the file, 64 KB in memory.
    f.put16(kNe + 0x40 + 4, 1);
    f.add(table.bytes);
    f.put16(kNe + 0x26, uint32_t(f.bytes.size() - kNe));
    f.pascal("MODULE").u16(0).u8(0);
    f.put16(kNe + 0x28, uint32_t(f.bytes.size() - kNe));
    f.u16(1);
    f.put16(kNe + 0x2a, uint32_t(f.bytes.size() - kNe));
    f.u8(0).pascal("GDI");
    f.padTo(dataAt).add(data.bytes);
    return f.bytes;
}

std::vector<uint8_t> stringBlock() {
    Builder strings;
    strings.pascal("").pascal("Caf\xe9");
    for (int i = 2; i < 16; ++i)
        strings.u8(0);
    return strings.bytes;
}

void testNe() {
    const auto file = neFile({{kResourceString, 2, stringBlock()}, {kResourceBitmap, 0, {1, 2, 3}}});
    NeImage ne;
    CHECK(!parseNe(file, ne));
    CHECK(ne.name == "MODULE" && ne.isLibrary() && ne.targetSystem == 2 && ne.windowsVersion == 0x030a);
    CHECK(ne.segments.size() == 1 && ne.segments[0].offset == 0 && ne.segments[0].size == 0 &&
          ne.segments[0].memorySize == 0x10000);
    CHECK(ne.modules == std::vector<std::string>{"GDI"});
    CHECK(ne.resources.size() == 2);
    if (ne.resources.size() == 2) {
        CHECK(ne.resources[1].id.name == "NAMED" && !ne.resources[1].id.is(0));
        const auto data = neResourceData(file, ne.resources[1]);
        CHECK(data.size() == 16 && data[2] == 3);
    }
    CHECK(ne.find(kResourceString, 2) && !ne.find(kResourceString, 1) && !ne.find(kResourceBitmap, 0));
    const auto strings = readNeStrings(file, ne);
    CHECK(strings.size() == 1 && strings.contains(17) && strings.at(17) == "Café");

    // Cut anywhere, it fails or gives less, and reads nothing past its end.
    for (size_t size = 0; size < file.size(); ++size) {
        const std::vector<uint8_t> cut(file.begin(), file.begin() + ptrdiff_t(size));
        NeImage image;
        if (!parseNe(cut, image)) {
            readNeStrings(cut, image);
            CHECK(image.resources.size() < 2);
        }
    }
    CHECK(parseNe({'M', 'Z'}, ne) && ne.resources.empty());
}

// A 2 x 2 icon of 16 colours: red, white / black, black, its mask see-through
// on the right, so that the white pixel inverts the screen.
std::vector<uint8_t> smallIcon() {
    Builder b;
    b.u32(40).u32(2).u32(4).u16(1).u16(4);
    b.u32(0).u32(0).u32(0).u32(0).u32(0).u32(0);
    for (int i = 0; i < 16; ++i)
        b.u32(i == 1 ? 0xff0000 : i == 15 ? 0xffffff : 0);
    b.u32(0x00).u32(0x1f); // bottom row first
    b.u32(0x40).u32(0x40);
    return b.bytes;
}

void testIcons(const std::filesystem::path &tmp) {
    const auto data = smallIcon();
    image::Icon icon;
    CHECK(!image::decodeIcon(data, icon) && icon.picture.w == 2 && icon.picture.h == 2 && icon.bits == 4);
    CHECK(icon.picture.pixel(0, 0)[0] == 255 && icon.picture.pixel(0, 0)[1] == 0 && icon.picture.pixel(0, 0)[3] == 255);
    CHECK(icon.picture.pixel(1, 0)[3] == 0 && icon.picture.pixel(1, 1)[3] == 0);
    CHECK(icon.inverts == std::vector<uint8_t>({0, 1, 0, 0}));
    const Cursor cursor = icon.cursor();
    CHECK(cursor.w == 2 && cursor.rgba[4] == 0 && cursor.rgba[7] == 255 && cursor.rgba[15] == 0);
    for (size_t size = 0; size < data.size(); ++size)
        CHECK(image::decodeIcon(std::span(data).first(size), icon));

    // A cursor resource starts with its hotspot.
    Builder resource;
    resource.u16(1).u16(2).add(data);
    CHECK(!image::decodeCursorResource(resource.bytes, icon) && icon.hotX == 1 && icon.hotY == 2);

    // A CUR file, its second entry past the end.
    Builder file;
    file.u16(0).u16(2).u16(2);
    file.u8(2).u8(2).u16(0).u16(1).u16(0).u32(uint32_t(data.size())).u32(38);
    file.u8(2).u8(2).u16(0).u16(1).u16(0).u32(uint32_t(data.size())).u32(0xfffffff0);
    file.add(data);
    std::vector<image::Icon> icons;
    CHECK(!image::readIconFile(file.bytes, icons) && icons.size() == 1 && icons[0].hotX == 1);
    CHECK(image::readIconFile(std::span(file.bytes).first(40), icons) && icons.empty());

    // The launcher finds a 16-bit program's icon through its group.
    Builder group;
    group.u16(0).u16(1).u16(1);
    group.u8(2).u8(2).u8(16).u8(0).u16(1).u16(4).u32(uint32_t(data.size())).u16(7);
    CHECK(image::readIconGroup(group.bytes) == std::vector<uint16_t>{7});
    CHECK(image::readIconGroup(std::span(group.bytes).first(19)).empty());
    const auto program = neFile({{kResourceIcon, 7, data}, {kResourceGroupIcon, 1, group.bytes}});
    const auto path = tmp / "game.bin";
    {
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char *>(program.data()), std::streamsize(program.size()));
    }
    image::Image found;
    CHECK(decodeGameIcon(path, found) && found.w == 2 && found.pixel(0, 0)[0] == 255);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.windows_formats",
                                        {
                                            {"16-bit executables", [](const std::filesystem::path &) { testNe(); }},
                                            {"icons and cursors", testIcons},
                                        });
