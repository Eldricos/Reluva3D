// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The file formats of Windows 3.1: 16-bit executables (NE) and their
// resources, icons and cursors, bitmap and vector fonts, metafiles, the
// shapes metafiles draw, and the palette programs share.
//
//   reluva-tests common.unit.windows_formats

#include "common/ne.h"
#include "common/winhelp.h"
#include "graphics/shapes.h"
#include "graphics/halftone.h"
#include "graphics/system_palette.h"
#include "graphics/windows_font.h"
#include "gui/game_icon.h"
#include "image/icon.h"
#include "image/metafile.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <set>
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

    // A resource moved to the end, in the table's units (T50); the rest kept.
    NeImage image;
    CHECK(!parseNe(file, image) && image.resources.size() == 2 && image.resourceShift == 4);
    if (image.resources.size() == 2) {
        std::vector<uint8_t> moved = file;
        const std::vector<uint8_t> bigger(40, 7);
        CHECK(!replaceNeResource(moved, image, image.resources[1], bigger));
        CHECK(moved.size() % 16 == 0 && moved.size() >= file.size() + bigger.size());
        NeImage after;
        CHECK(!parseNe(moved, after) && after.resources.size() == 2);
        if (after.resources.size() == 2) {
            CHECK(after.resources[1].offset >= file.size() && after.resources[1].size == 48);
            const auto data = neResourceData(moved, after.resources[1]);
            CHECK(std::equal(bigger.begin(), bigger.end(), data.begin()));
            CHECK(readNeStrings(moved, after) == strings);
        }
        // Past where a 16-bit count of units reaches, the file is left as it was.
        std::vector<uint8_t> big = file;
        big.resize(size_t(0x10000) * 16 + 1);
        const std::vector<uint8_t> before = big;
        CHECK(replaceNeResource(big, image, image.resources[1], bigger) && big == before);
    }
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

// A font of 'A' and 'B' 8 pixels high: a header, then the table and glyphs.
Builder fontHeader(uint16_t version, uint16_t type, int height, int maxWidth, bool proportional) {
    Builder f;
    f.u16(version).u32(0).padTo(66);
    f.u16(type).u16(10).u16(96).u16(96).u16(6).u16(1).u16(0);
    f.u8(0).u8(0).u8(0).u16(700).u8(0).u16(proportional ? 0 : 9).u16(uint32_t(height)).u8(proportional ? 1 : 0);
    f.u16(9).u16(uint32_t(maxWidth)).u8('A').u8('B').u8(1).u8(0).u16(2);
    f.u32(0).u32(0).u32(0).u32(0);
    if (version != 0x100)
        f.u8(0);
    if (version == 0x300)
        f.padTo(148);
    return f;
}

void finishFont(Builder &f, size_t bits) {
    f.put32(113, uint32_t(bits));
    f.put32(105, uint32_t(f.bytes.size()));
    f.text("Tester").u8(0);
    f.put32(2, uint32_t(f.bytes.size()));
}

std::vector<uint8_t> rasterFont(uint16_t version) {
    Builder f = fontHeader(version, 0, 8, 9, true);
    const bool wide = version == 0x300;
    const size_t bits = f.bytes.size() + 2 * (wide ? 6 : 4);
    f.u16(9);
    wide ? f.u32(uint32_t(bits)) : f.u16(uint32_t(bits));
    f.u16(3);
    wide ? f.u32(uint32_t(bits + 16)) : f.u16(uint32_t(bits + 16));
    f.u8(0x80).padTo(bits + 8).u8(0x80).padTo(bits + 16); // 'A': its first row's first and ninth pixels
    f.u8(0xe0).padTo(bits + 24);                          // 'B': its first row
    finishFont(f, bits);
    return f.bytes;
}

std::vector<uint8_t> vectorFont() {
    Builder f = fontHeader(0x100, 1, 8, 9, true);
    const size_t bits = f.bytes.size() + 3 * 4;
    f.u16(0).u16(5).u16(5).u16(8).u16(7).u16(0); // each one's start and width, then the end
    f.u8(0x80).u8(1).u8(1).u8(0).u8(4);          // 'A': up to (1, 1), down 4
    f.u8(3).u8(0);                               // 'B': 3 right along the top
    finishFont(f, bits);
    return f.bytes;
}

void testFonts() {
    for (const uint16_t version : {0x200, 0x300}) {
        const auto data = rasterFont(version);
        WindowsFont font;
        CHECK(!font.load(data) && !font.isVector());
        const auto &m = font.metrics();
        CHECK(m.face == "Tester" && m.height == 8 && m.ascent == 6 && m.weight == 700 && m.points == 10);
        CHECK(font.width("AB") == 12 && font.width("z") == 3); // the default, 'B', for others
        CHECK(font.pixel('A', 0, 0) && font.pixel('A', 8, 0) && !font.pixel('A', 1, 0) && !font.pixel('A', 9, 0));
        Surface s;
        s.create(14, 4, PixelFormat::kCLUT8);
        CHECK(font.draw(s, 1, 1, "AB", uint8_t(5)) == 13);
        CHECK(s.row(1)[1] == 5 && s.row(1)[9] == 5 && s.row(1)[10] == 5 && s.row(1)[12] == 5 && s.row(1)[13] == 0);
        CHECK(font.draw(s, -4, -2, "AB", uint8_t(6)) == 8); // clipped
        s.create(3, 1, PixelFormat::kRGBA32);
        font.draw(s, 0, 0, "B", Color{1, 2, 3});
        CHECK(s.row(0)[4] == 1 && s.row(0)[6] == 3 && s.row(0)[7] == 255);
        for (size_t size = 0; size < data.size(); ++size)
            CHECK(WindowsFont().load(std::span(data).first(size)));
    }

    WindowsFont font;
    CHECK(!font.load(vectorFont()) && font.isVector());
    CHECK(font.width('A') == 5 && font.width('B') == 8);
    CHECK((font.strokes('A') == std::vector<std::vector<Point>>{{{1, 1}, {1, 5}}}));
    CHECK((font.strokes('B') == std::vector<std::vector<Point>>{{{0, 0}, {3, 0}}}));
    Surface s;
    s.create(12, 4, PixelFormat::kCLUT8);
    CHECK(font.draw(s, 0, 1, "B", uint8_t(9), 16) == 16); // at twice its size
    CHECK(s.row(1)[0] == 9 && s.row(1)[6] == 9 && s.row(1)[7] == 0);

    std::vector<WindowsFont> fonts;
    CHECK(!readWindowsFonts(neFile({{kResourceFont, 1, rasterFont(0x200)}, {kResourceFont, 2, vectorFont()}}), fonts));
    CHECK(fonts.size() == 2 && fonts[1].isVector());
    CHECK(!readWindowsFonts(rasterFont(0x300), fonts) && fonts.size() == 1);
    CHECK(readWindowsFonts(neFile({{kResourceBitmap, 1, {1}}}), fonts) && fonts.empty());
}

// The region's pixels, a row to a line.
std::string drawn(const shapes::Region &region, const shapes::Region *except = nullptr) {
    const Rect &c = region.clip();
    std::vector<std::string> rows(size_t(c.height()), std::string(size_t(c.width()), '.'));
    region.emit(
        [&](int y, int x0, int x1) {
            for (int x = x0; x < x1; ++x)
                rows[size_t(y)][size_t(x)] = rows[size_t(y)][size_t(x)] == '.' ? '#' : '!';
        },
        except);
    std::string all;
    for (const auto &row : rows)
        all += row + "\n";
    return all;
}

void testShapes() {
    const Rect clip{0, 0, 6, 5};
    const std::vector<Point> square = {{1, 1}, {4, 1}, {4, 4}, {1, 4}};
    const int four[] = {4};
    shapes::Region inside(clip);
    shapes::fill(square, four, false, inside);
    CHECK(drawn(inside) == "......\n.###..\n.###..\n.###..\n......\n");
    shapes::Region border(clip);
    shapes::stroke(square, true, 1, shapes::PenStyle::kSolid, border);
    CHECK(drawn(border) == "......\n.####.\n.#..#.\n.#..#.\n.####.\n");
    CHECK(drawn(inside, &border) == "......\n......\n..##..\n..##..\n......\n");

    // An open line leaves out its last point; one clipped draws what's left.
    shapes::Region line(clip);
    const std::vector<Point> across = {{-3, 0}, {3, 0}};
    shapes::stroke(across, false, 1, shapes::PenStyle::kSolid, line);
    CHECK(drawn(line).starts_with("###...\n"));
    shapes::Region dotted(clip);
    const std::vector<Point> dots = {{0, 0}, {6, 0}};
    shapes::stroke(dots, false, 1, shapes::PenStyle::kDot, dotted);
    CHECK(drawn(dotted).starts_with("###...\n"));
    shapes::Region wide(clip);
    const std::vector<Point> middle = {{2, 2}, {2, 2}};
    shapes::stroke(middle, false, 3, shapes::PenStyle::kSolid, wide);
    CHECK(drawn(wide) == "......\n.###..\n.###..\n.###..\n......\n");

    // Two squares, one in the other: a hole, unless wound around twice.
    const Rect large{0, 0, 7, 7};
    const std::vector<Point> nested = {{0, 0}, {7, 0}, {7, 7}, {0, 7}, {2, 2}, {5, 2}, {5, 5}, {2, 5}};
    const int both[] = {4, 4};
    shapes::Region hole(large);
    shapes::fill(nested, both, false, hole);
    CHECK(drawn(hole).substr(3 * 8, 7) == "##...##");
    shapes::Region filled(large);
    shapes::fill(nested, both, true, filled);
    CHECK(drawn(filled).substr(3 * 8, 7) == "#######");

    shapes::Region round(large);
    const auto points = shapes::ellipse({0, 0, 7, 7});
    shapes::stroke(points, true, 1, shapes::PenStyle::kSolid, round);
    const std::string ring = drawn(round);
    CHECK(ring[3] == '#' && ring[0] == '.' && ring[3 * 8] == '#' && ring[3 * 8 + 6] == '#' && ring[3 * 8 + 3] == '.');
    const auto quarter = shapes::arc({0, 0, 7, 7}, {10, 3}, {3, -10});
    CHECK(quarter.front() == Point(6, 3) && quarter.back() == Point(3, 0));

    CHECK(shapes::rasterOp3(0xcc, 1, 2, 4) == 2 && shapes::rasterOp3(0xf0, 1, 2, 4) == 1);
    CHECK(shapes::rasterOp3(0x5a, 0xff, 0, 0x0f) == 0xf0);
    CHECK(shapes::rasterOpOf(13) == 0xf0 && shapes::rasterOpOf(7) == 0x5a && shapes::rasterOpOf(11) == 0xaa &&
          shapes::rasterOpOf(1) == 0 && shapes::rasterOpOf(16) == 0xff);
    CHECK(shapes::usesSource(0xcc) && !shapes::usesSource(0xf0) && shapes::usesPattern(0xf0) &&
          !shapes::usesPattern(0x66));
}

using Records = std::vector<std::pair<uint16_t, std::vector<uint8_t>>>;

std::vector<uint8_t> metafile(const Records &records, const Rect *bounds = nullptr) {
    Builder f;
    if (bounds) {
        f.u32(0x9ac6cdd7).u16(0);
        f.u16(uint32_t(bounds->left)).u16(uint32_t(bounds->top));
        f.u16(uint32_t(bounds->right)).u16(uint32_t(bounds->bottom)).u16(1440).u32(0).u16(0);
    }
    f.u16(1).u16(9).u16(0x0300).u32(0).u16(4).u32(0).u16(0);
    for (const auto &[function, parameters] : records)
        f.u32(uint32_t(3 + parameters.size() / 2)).u16(function).add(parameters);
    f.u32(3).u16(0);
    return f.bytes;
}

std::vector<uint8_t> words(std::initializer_list<int> values) {
    Builder b;
    for (const int v : values)
        b.u16(uint32_t(v));
    return b.bytes;
}

image::Image blank(int w, int h) {
    return {w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 255)};
}

uint32_t rgb(const image::Image &i, int x, int y) {
    const uint8_t *p = i.pixel(x, y);
    return uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2];
}

void testMetafile() {
    // A red 10 x 10 rectangle with a blue border, in a 20 x 20 window drawn at half size.
    const Records records = {
        {0x020b, words({0, 0})},
        {0x020c, words({20, 20})},
        {0x0234, words({7})},                // a palette there isn't, in one word
        {0x02fc, words({0, 0x00ff, 0, 0})},  // a red brush: object 0
        {0x02fa, words({0, 0, 0, 0, 0xff})}, // a blue pen: object 1
        {0x012d, words({0})},
        {0x012d, words({1})},
        {0x041b, words({14, 14, 4, 4})},
    };
    auto picture = blank(10, 10);
    const auto file = metafile(records);
    CHECK(!image::drawMetafile(file, picture));
    CHECK(rgb(picture, 2, 2) == 0x0000ff && rgb(picture, 6, 6) == 0x0000ff && rgb(picture, 4, 4) == 0xff0000);
    CHECK(rgb(picture, 1, 4) == 0xffffff && rgb(picture, 7, 4) == 0xffffff);
    image::MetafileInfo info;
    CHECK(!image::readMetafileInfo(file, info) && info.bounds.right == 20 && info.unitsPerInch == 0);
    for (size_t size = 0; size < file.size(); ++size) {
        image::MetafileInfo cutInfo;
        const auto cut = std::span(file).first(size);
        auto scrap = blank(4, 4);
        (void)image::drawMetafile(cut, scrap); // read or refused, as the next
        (void)image::readMetafileInfo(cut, cutInfo);
    }

    // A placeable one gives its own bounds, here running upwards.
    const Rect bounds{0, 10, 10, 0};
    const auto up = metafile({{0x041f, words({0x00ff, 0, 10, 0})}}, &bounds);
    CHECK(!image::readMetafileInfo(up, info) && info.unitsPerInch == 1440 && info.bounds.top == 10);
    picture = blank(10, 10);
    CHECK(!image::drawMetafile(up, picture) && rgb(picture, 0, 0) == 0xff0000);

    // XOR over the same place twice puts back what was there, the figure's corners too.
    const Records inverted = {{0x0104, words({7})},
                              {0x02fc, words({0, -1, 0xff, 0})},
                              {0x012d, words({0})},
                              {0x041b, words({8, 8, 1, 1})},
                              {0x041b, words({8, 8, 1, 1})}};
    picture = blank(10, 10);
    CHECK(!image::drawMetafile(metafile(inverted), picture));
    CHECK(rgb(picture, 1, 1) == 0xffffff && rgb(picture, 4, 4) == 0xffffff);

    // A 2 x 2 bitmap stretched to 4 x 4, and only its bottom left pixel (counted from the DIB's last row).
    Builder dib;
    dib.u32(40).u32(2).u32(2).u16(1).u16(8).u32(0).u32(0).u32(0).u32(0).u32(4).u32(0);
    dib.u32(0xff0000).u32(0x00ff00).u32(0x0000ff).u32(0);
    dib.u32(0x0100).u32(0x0302); // the bottom row red, green; the top blue, black
    auto stretch = [&](std::initializer_list<int> placing) {
        Builder b;
        b.u32(0x00cc0020).add(words(placing)).add(dib.bytes);
        return b.bytes;
    };
    picture = blank(4, 4);
    CHECK(!image::drawMetafile(metafile({{0x0f43, stretch({0, 2, 2, 0, 0, 4, 4, 0, 0})}}), picture));
    CHECK(rgb(picture, 0, 0) == 0x0000ff && rgb(picture, 3, 3) == 0x00ff00 && rgb(picture, 1, 2) == 0xff0000);
    CHECK(!image::drawMetafile(metafile({{0x0f43, stretch({0, 1, 1, 0, 0, 4, 4, 0, 0})}}), picture));
    CHECK(rgb(picture, 0, 0) == 0xff0000 && rgb(picture, 3, 3) == 0xff0000);
    // Mirrored left to right.
    CHECK(!image::drawMetafile(metafile({{0x0f43, stretch({0, 2, 2, 0, 0, 4, -4, 0, 4})}}), picture));
    CHECK(rgb(picture, 3, 3) == 0xff0000 && rgb(picture, 0, 3) == 0x00ff00);

    // Text in the font of the name asked for, and in the built-in one.
    std::vector<WindowsFont> fonts(1);
    CHECK(!fonts[0].load(rasterFont(0x200)));
    Builder fontRecord;
    fontRecord.add(words({8, 0, 0, 0, 400})).u32(0).u32(0).text("TESTER").u16(0);
    Builder textRecord;
    textRecord.u16(1).text("B").u8(0).u16(1).u16(2);
    const auto written = metafile({{0x02fb, fontRecord.bytes},
                                   {0x012d, words({0})},
                                   {0x0102, words({1})},
                                   {0x0209, words({0x00ff, 0})},
                                   {0x0521, textRecord.bytes}});
    picture = blank(16, 16);
    CHECK(!image::drawMetafile(written, picture, {fonts, nullptr}));
    CHECK(rgb(picture, 2, 1) == 0xff0000 && rgb(picture, 4, 1) == 0xff0000 && rgb(picture, 5, 1) == 0xffffff);
    picture = blank(16, 16);
    CHECK(!image::drawMetafile(written, picture));
    CHECK(std::count(picture.rgba.begin(), picture.rgba.end(), 0) > 0);

    // What isn't drawn is said, and the rest still is.
    std::set<uint16_t> skipped;
    picture = blank(4, 4);
    CHECK(!image::drawMetafile(metafile({{0x0419, words({0, 0, 0, 0})}, {0x041f, words({0, 0, 1, 1})}}), picture,
                               {{}, &skipped}));
    CHECK(skipped == std::set<uint16_t>{0x0419} && rgb(picture, 1, 1) == 0);
    CHECK(image::drawMetafile(metafile({{0x041b, words({1})}}), picture));

    winhelp::Picture help{4, 4, std::vector<uint8_t>(64, 255)};
    CHECK(!image::drawHelpMetafile(metafile({{0x041f, words({0, 0, 1, 1})}}), help));
    CHECK(help.rgba.size() == 64 && help.rgba[20] == 0 && help.rgba[23] == 255);
}

void testSystemPalette() {
    SystemPalette palette;
    CHECK(palette.colors()[0] == 0 && palette.colors()[1] == 0x000080 && palette.colors()[9] == 0xf0caa6);
    CHECK(palette.colors()[10] == 0 && palette.colors()[246] == 0xf0fbff && palette.colors()[255] == 0xffffff);
    CHECK(palette.nearest(0x0000fe) == 249);

    // One already there, one that must have its own, a new one twice, one
    // to be animated, and a slot by its number.
    const auto flag = [](uint8_t f) { return uint32_t(f) << 24; };
    const std::vector<uint32_t> front = {0x0000ff, 0x0000ff | flag(kPaletteNoCollapse), 0x123456,
                                         0x123456, 0x654321 | flag(kPaletteReserved),   77 | flag(kPaletteExplicit)};
    SystemPalette::Realized r = palette.realize(front, true);
    CHECK(r.slots == std::vector<uint8_t>({249, 10, 11, 11, 12, 77}) && r.changed == 3);
    CHECK(palette.realize(front, true).changed == 0);
    // Only the reserved one can be animated; nothing else is matched to it.
    CHECK(palette.animate(12, 0x99010203) && palette.colors()[12] == 0x010203 && !palette.animate(11, 0));
    CHECK(palette.nearest(0x010203) == 0);

    // One behind shares what's there, and takes slots after it.
    const std::vector<uint32_t> behind = {0x123456, 0x112233};
    r = palette.realize(behind, false);
    CHECK(r.slots == std::vector<uint8_t>({11, 13}) && r.changed == 1);
    // One of 256 in front has 236 slots, then the nearest colours; what's behind finds none free.
    std::vector<uint32_t> many;
    for (uint32_t i = 0; i < 256; ++i)
        many.push_back(0x400000 | i << 8);
    r = palette.realize(many, true);
    CHECK(r.slots[0] == 10 && r.slots[235] == 245 && r.slots[236] == 245 && palette.colors()[245] == 0x40eb00);
    CHECK(palette.realize(behind, false).changed == 0);
    // With all slots, only black and white stay; and back again.
    palette.setAllSlots(true);
    r = palette.realize(many, true);
    CHECK(palette.allSlots() && r.slots[0] == 1 && r.slots[253] == 254 && palette.colors()[255] == 0xffffff);
    palette.setAllSlots(false);
    CHECK(palette.colors()[1] == 0x000080 && palette.colors()[254] == 0xffff00);
}

} // namespace

// The halftone palette holds its own on a display, and its patterns come to
// the colour asked for.
void testHalftone() {
    const std::array<uint32_t, 256> &colors = halftonePalette();
    SystemPalette display;
    const SystemPalette::Realized r = display.realize(colors, true);
    for (size_t i = 0; i < 256; ++i)
        CHECK(r.slots[i] == i && display.colors()[i] == colors[i]);
    for (size_t i = 10; i < 246; ++i)
        CHECK((colors[i] ^ colors[255 - i]) == 0xffffff);
    CHECK(halftoneSlot(0, 0, 0) == 0 && halftoneSlot(5, 5, 5) == 255);
    for (int i = 0; i < 216; ++i)
        CHECK(colors[halftoneSlot(i % 6, i / 6 % 6, i / 36)] ==
              uint32_t(i % 6 * 51 | i / 6 % 6 * 51 << 8 | i / 36 * 51 << 16));

    const auto sums = [&](uint32_t color, HalftoneDither dither) {
        std::array<int, 3> sum{};
        for (const uint8_t slot : halftonePattern(color, dither))
            for (size_t i = 0; i < 3; ++i)
                sum[i] += int(colors[slot] >> (8 * i) & 0xff);
        return sum;
    };
    for (const HalftoneDither dither :
         {HalftoneDither::kDispersed4x4, HalftoneDither::kDispersed8x8, HalftoneDither::kClustered4x4}) {
        const std::array<int, 3> sum = sums(0x3380ff, dither); // blue on a step, green between two, red the most
        CHECK(sum[0] == 255 * 64 && std::abs(sum[1] - 128 * 64) <= 51 * 2 && sum[2] == 51 * 64);
    }
    // Half way: every other place, or one dot.
    const uint8_t low = halftoneSlot(0, 0, 0);
    const std::array<uint8_t, 64> dispersed = halftonePattern(25, HalftoneDither::kDispersed4x4);
    CHECK((dispersed[0] == low) != (dispersed[1] == low) && (dispersed[0] == low) == (dispersed[9] == low));
    const std::array<uint8_t, 64> clustered = halftonePattern(13, HalftoneDither::kClustered4x4);
    CHECK(clustered[9] != low && clustered[10] != low && clustered[17] != low && clustered[18] != low &&
          clustered[0] == low && clustered[8] == low);
}

static const reluva::test::Suite
    kSuite("common.unit.windows_formats",
           {
               {"16-bit executables", [](const std::filesystem::path &) { testNe(); }},
               {"icons and cursors", testIcons},
               {"fonts", [](const std::filesystem::path &) { testFonts(); }},
               {"shapes", [](const std::filesystem::path &) { testShapes(); }},
               {"metafiles", [](const std::filesystem::path &) { testMetafile(); }},
               {"halftone", [](const std::filesystem::path &) { testHalftone(); }},
               {"system palette", [](const std::filesystem::path &) { testSystemPalette(); }},
           });
