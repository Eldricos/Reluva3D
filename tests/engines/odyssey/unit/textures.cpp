// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: textures (TPC) and their settings (TXI), built here
// as docs/engines/odyssey/games/kotor/formats/tpc.md and txi.md lay them
// out.

#include "common/bytes.h"
#include "engines/odyssey/formats/tpc.h"
#include "engines/odyssey/formats/txi.h"

#include "tests/support/test.h"

#include <cstring>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::odyssey;

namespace {

using Bytes = std::vector<uint8_t>;

// A TPC's header: the size field (0 for raw pixels), the float, the size,
// the encoding and the levels, then NULs to 128 bytes.
Bytes header(uint32_t size, int w, int h, int encoding, int levels, float mean = 1) {
    Bytes out(128, 0);
    writeLE32(out.data(), size);
    std::memcpy(out.data() + 4, &mean, 4);
    writeLE16(out.data() + 8, uint16_t(w));
    writeLE16(out.data() + 10, uint16_t(h));
    out[12] = uint8_t(encoding);
    out[13] = uint8_t(levels);
    return out;
}

void append(Bytes &out, std::string_view s) {
    out.insert(out.end(), s.begin(), s.end());
}

// A DXT1 block of one colour, 5:6:5, every pixel code 0.
void block(Bytes &out, uint16_t color) {
    const uint8_t b[8] = {uint8_t(color), uint8_t(color >> 8), uint8_t(color), uint8_t(color >> 8), 0, 0, 0, 0};
    out.insert(out.end(), b, b + 8);
}

const uint8_t *pixel(const image::Image &img, int x, int y) {
    return img.pixel(x, y);
}

void testRaw() {
    // 2 x 2 RGB, its rows from the bottom up: bottom red, green; top blue,
    // white. Then a TXI with no line end after its last line.
    Bytes data = header(0, 2, 2, 2, 1);
    for (const uint8_t v : {255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255})
        data.push_back(v);
    append(data, "mipmap 0\r\nclamp 3");
    TPC tpc;
    CHECK(!tpc.load(data));
    CHECK(tpc.format() == TPC::Format::kRGB && tpc.width() == 2 && tpc.height() == 2 && !tpc.cube());
    CHECK(tpc.layers().size() == 1 && tpc.layers()[0].size() == 1 && tpc.text() == "mipmap 0\r\nclamp 3");
    CHECK(tpc.txi().number("clamp") == 3);
    image::Image img;
    CHECK(!tpc.decode(0, 0, img));
    CHECK(img.w == 2 && pixel(img, 0, 0)[2] == 255 && pixel(img, 1, 0)[0] == 255 && pixel(img, 1, 0)[1] == 255);
    CHECK(pixel(img, 0, 1)[0] == 255 && pixel(img, 0, 1)[1] == 0 && pixel(img, 1, 1)[1] == 255);
    CHECK(pixel(img, 0, 0)[3] == 255);
    // Grey and RGBA: grey in all three, alpha kept.
    Bytes grey = header(0, 1, 1, 1, 1);
    grey.push_back(77);
    CHECK(!tpc.load(grey) && tpc.format() == TPC::Format::kGrey && tpc.text().empty());
    CHECK(!tpc.decode(0, 0, img) && pixel(img, 0, 0)[0] == 77 && pixel(img, 0, 0)[2] == 77 &&
          pixel(img, 0, 0)[3] == 255);
    Bytes rgba = header(0, 1, 1, 4, 1, 0.5f);
    for (const uint8_t v : {1, 2, 3, 128})
        rgba.push_back(v);
    CHECK(!tpc.load(rgba) && tpc.format() == TPC::Format::kRGBA && tpc.alphaMean() == 0.5f);
    CHECK(!tpc.decode(0, 0, img) && pixel(img, 0, 0)[2] == 3 && pixel(img, 0, 0)[3] == 128);
    CHECK(tpc.decode(0, 1, img) && img.rgba.empty());
}

void testDXTLevels() {
    // 8 x 4 DXT1 with its whole chain: 8 x 4 (two blocks), 4 x 2, 2 x 1 and
    // 1 x 1, each smaller one still a block. The size field is the top
    // level's bytes.
    Bytes data = header(16, 8, 4, 2, 4);
    block(data, 0xf800);
    block(data, 0x07e0);
    for (int i = 0; i < 3; ++i)
        block(data, 0x001f);
    TPC tpc;
    CHECK(!tpc.load(data));
    CHECK(tpc.format() == TPC::Format::kDXT1 && tpc.layers()[0].size() == 4);
    const std::vector<TPC::Level> &levels = tpc.layers()[0];
    CHECK(levels[1].width == 4 && levels[1].height == 2 && levels[2].width == 2 && levels[2].height == 1);
    CHECK(levels[3].width == 1 && levels[3].height == 1 && levels[3].offset == 128 + 32 && levels[3].size == 8);
    image::Image img;
    CHECK(!tpc.decode(0, 0, img) && img.w == 8 && img.h == 4);
    CHECK(pixel(img, 0, 0)[0] == 255 && pixel(img, 7, 3)[1] == 255);
    CHECK(!tpc.decode(0, 3, img) && img.w == 1 && pixel(img, 0, 0)[2] == 255);
    // DXT5 is told by encoding 4 with a size: its blocks are 16 bytes.
    Bytes five = header(16, 4, 4, 4, 1);
    five.resize(five.size() + 16, 0);
    CHECK(!tpc.load(five) && tpc.format() == TPC::Format::kDXT5 && tpc.layers()[0][0].size == 16);
}

void testCube() {
    // A cube map: six 4 x 4 DXT5 faces, its height six times its width,
    // each face with its chain of 3 levels (4, 2, 1), then `cube 1`.
    Bytes data = header(16, 4, 24, 4, 3);
    for (int face = 0; face < 6; ++face)
        for (int level = 0; level < 3; ++level) {
            Bytes b(16, 0);
            b[0] = uint8_t(face * 40); // alpha: the face's
            b[1] = uint8_t(face * 40);
            data.insert(data.end(), b.begin(), b.end());
        }
    append(data, "cube 1\r\n");
    TPC tpc;
    CHECK(!tpc.load(data));
    CHECK(tpc.cube() && tpc.layers().size() == 6 && tpc.width() == 4 && tpc.height() == 4 && tpc.txi().cube());
    CHECK(tpc.layers()[5][2].offset == 128 + 17 * 16 && tpc.text() == "cube 1\r\n");
    image::Image img;
    CHECK(!tpc.decode(5, 0, img) && img.w == 4 && img.h == 4 && pixel(img, 0, 0)[3] == 200);
}

// An animated sheet: 8 x 4, two frames across, so two 4 x 4 frames, each
// with its whole chain (4, 2, 1) though the header says one level. The
// last pixel bytes are `tail`, which may look like text.
Bytes sheet(std::string_view tail, std::string_view text) {
    Bytes data = header(48, 8, 4, 2, 1);
    for (int frame = 0; frame < 2; ++frame)
        for (int level = 0; level < 3; ++level)
            block(data, frame == 0 ? 0xf800 : 0x07e0);
    std::copy(tail.begin(), tail.end(), data.end() - std::ptrdiff_t(tail.size()));
    append(data, text);
    return data;
}

void testSheet() {
    TPC tpc;
    CHECK(!tpc.load(sheet("", "proceduretype cycle\r\nnumx 2\r\nnumy 1\r\nfps 16\r\n")));
    CHECK(tpc.layers().size() == 2 && tpc.width() == 4 && tpc.height() == 4 && tpc.layers()[1].size() == 3);
    CHECK(tpc.layers()[1][0].offset == 128 + 24 && tpc.txi().frames()[0] == 2);
    CHECK(tpc.text().substr(0, 13) == "proceduretype");
    image::Image img;
    CHECK(!tpc.decode(1, 0, img) && pixel(img, 0, 0)[1] == 255 && pixel(img, 0, 0)[0] == 0);
    // Pixel bytes that look like text join the TXI's first line, whether
    // that's the sheet's keyword or its counts: found either way.
    for (const std::string_view text :
         {"proceduretype cycle\r\nnumx 2\r\nnumy 1\r\n", "numx 2\r\nnumy 1\r\nproceduretype cycle\r\n"}) {
        CHECK(!tpc.load(sheet("xy", text)) && tpc.layers().size() == 2 && tpc.text() == text);
    }
    // Without `proceduretype cycle`, a sheet's pixels aren't laid out as
    // frames, and what follows the one level isn't text.
    CHECK(tpc.load(sheet("", "numx 2\r\nnumy 1\r\n")));
}

void testRejects() {
    TPC tpc;
    Error err = tpc.load(Bytes(100, 0));
    CHECK(err && err.message.find("128") != std::string::npos);
    err = tpc.load(header(0, 4, 4, 3, 1));
    CHECK(err && err.message.find("encoding 3") != std::string::npos);
    err = tpc.load(header(8, 4, 4, 1, 1));
    CHECK(err && err.message.find("compressed") != std::string::npos);
    err = tpc.load(header(0, 3, 4, 4, 1));
    CHECK(err && err.message.find("3 x 4") != std::string::npos);
    err = tpc.load(header(0, 4, 4, 4, 0));
    CHECK(err && err.message.find("0 levels") != std::string::npos);
    // Pixels cut short, and bytes after them that aren't a TXI.
    Bytes data = header(0, 2, 2, 4, 1);
    data.resize(data.size() + 15, 0);
    err = tpc.load(data);
    CHECK(err && err.message.find("need 144 bytes") != std::string::npos && tpc.layers().empty());
    data.resize(data.size() + 2, 0);
    err = tpc.load(data);
    CHECK(err && err.message.find("1 bytes after its pixels") != std::string::npos);
}

void testTXI() {
    // Keywords without case, values as written, a keyword twice (the last
    // read), tabs between values, a bare LF, and lines of numbers in the
    // block before them.
    const TXI txi("EnvMapTexture CM_Baremetal\r\nmipmap 0\r\n\r\nMipmap\t1\nchannelscale 4\r\n1\r\n0.5\r\n.25\r\n"
                  "-1\r\nnotanumber\r\n");
    CHECK(txi.lines().size() == 5 && txi.value("envmaptexture") == "CM_Baremetal");
    CHECK(txi.number("mipmap") == 1 && txi.number("missing", 7) == 7 && txi.value("missing").empty());
    const TXI::Line *scale = txi.find("ChannelScale");
    CHECK(scale && scale->numbers.size() == 4 && scale->numbers[2][0] == 0.25f && scale->numbers[3][0] == -1);
    CHECK(txi.lines().back().keyword == "notanumber" && !txi.cube());
    CHECK(txi.frames()[0] == 1 && txi.frames()[1] == 1);
    // Frames only with `proceduretype cycle`.
    CHECK(TXI("numx 4\r\nnumy 2\r\n").frames()[0] == 1);
    const TXI sheet("proceduretype Cycle\r\nnumx 4\r\nnumy 2\r\n");
    CHECK(sheet.frames()[0] == 4 && sheet.frames()[1] == 2);
    // A font: each character's box, top left then bottom right, y 1 at
    // the top.
    const TXI font("numchars 2\r\nupperleftcoords 2\r\n0 1 0\r\n0.5 1 0\r\nlowerrightcoords 2\r\n0.5 0.75 0\r\n"
                   "1.001953 0.75 0\r\n");
    const std::vector<TXI::Glyph> glyphs = font.glyphs();
    CHECK(glyphs.size() == 2 && glyphs[0].top == 1 && glyphs[0].right == 0.5f && glyphs[1].left == 0.5f);
    CHECK(glyphs[1].right > 1 && glyphs[1].bottom == 0.75f && TXI("mipmap 0").glyphs().empty());
}

} // namespace

static const reluva::test::Suite kSuite("odyssey.unit.textures",
                                        {
                                            {"raw tpc", [](const std::filesystem::path &) { testRaw(); }},
                                            {"dxt tpc levels", [](const std::filesystem::path &) { testDXTLevels(); }},
                                            {"cube map", [](const std::filesystem::path &) { testCube(); }},
                                            {"animated sheet", [](const std::filesystem::path &) { testSheet(); }},
                                            {"tpc rejects", [](const std::filesystem::path &) { testRejects(); }},
                                            {"txi", [](const std::filesystem::path &) { testTXI(); }},
                                        });
