// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Video for Windows' codecs (MSVFW32.dll): frames decoded as programs ask,
// a program's own codec, and DrawDib.
//
//   reluva-tests common.unit.video_compression

#include "emulation/x86/video_compression.h"

#include "common/stream.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "tests/common/com_program.h"
#include "tests/common/three_colour_movie.h"
#include "tests/support/test.h"
#include "video/avi.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

using namespace reluva;

namespace {

using avi::fourcc;

constexpr uint32_t kVideo = fourcc("VIDC"); // the documentation's case; vfw.h's is lower
constexpr uint32_t kDecompressMode = 2;
constexpr uint32_t kGetFormat = 0x400a;
constexpr uint32_t kQuery = 0x400b;
constexpr uint32_t kBegin = 0x400c;
constexpr uint32_t kEnd = 0x400e;

struct Program : test::ComProgram {
    x86::VideoCompression codecs{process};

    uint32_t vfw(const char *name, const std::vector<uint32_t> &args) { return run("MSVFW32.dll", name, args); }
    uint32_t gdi(const char *name, const std::vector<uint32_t> &args) { return run("GDI32.dll", name, args); }
    uint32_t run(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    uint32_t bytes(const std::vector<uint8_t> &data) {
        const uint32_t at = memory(uint32_t(data.size()) + 4);
        for (uint32_t i = 0; i < data.size(); ++i)
            cpu.write8(at + i, data[i]);
        return at;
    }
    // A BITMAPINFOHEADER with room for 256 colours, greys if it has 8 bits.
    uint32_t format(int width, int height, uint32_t bits, uint32_t compression = 0, uint32_t size = 0) {
        const uint32_t at = memory(40 + 4 * 256);
        cpu.write32(at, 40);
        cpu.write32(at + 4, uint32_t(width));
        cpu.write32(at + 8, uint32_t(height));
        cpu.write32(at + 12, bits << 16 | 1);
        cpu.write32(at + 16, compression);
        cpu.write32(at + 20, size);
        for (uint32_t i = 0; bits == 8 && i < 256; ++i)
            cpu.write32(at + 40 + 4 * i, i * 0x010101);
        return at;
    }
    // One of the film's three frames, as its format and its bytes.
    uint32_t frame(int number, uint32_t &data) {
        avi::Decoder film;
        CHECK(film.load(std::make_unique<MemoryReadStream>(test::threeColourMovie())));
        std::vector<uint8_t> stored;
        CHECK(film.readFrame(number, stored));
        data = bytes(stored);
        return format(8, 4, 16, fourcc("CRAM"), uint32_t(stored.size()));
    }
    // A 32-bit picture in memory to draw into, from the top row: its context.
    uint32_t screen(int width, int height, uint32_t &pixels) {
        const uint32_t out = memory(4);
        const uint32_t dc = gdi("CreateCompatibleDC", {0});
        gdi("SelectObject", {dc, gdi("CreateDIBSection", {dc, format(width, -height, 32), 0, out, 0, 0})});
        pixels = cpu.read32(out);
        return dc;
    }
    uint32_t rgb(uint32_t address) { return cpu.read32(address) & 0xffffff; }
};

// As Birth of the Federation has its films decoded: the codec found by the
// format, begun by a message, and each frame asked for.
void testFrames() {
    Program p;
    uint32_t data = 0;
    const uint32_t in = p.frame(0, data);
    const uint32_t out = p.format(8, 4, 16);
    const uint32_t codec = p.vfw("ICLocate", {kVideo, 0, in, out, kDecompressMode});
    CHECK(codec != 0);
    CHECK(p.vfw("ICSendMessage", {codec, kBegin, in, out}) == 0);
    const uint32_t pixels = p.memory(8 * 4 * 2 + 4);
    p.cpu.write32(pixels + 64, 0x12345678);
    CHECK(p.vfw("ICDecompress", {codec, 0, in, data, out, pixels}) == 0);
    CHECK(p.cpu.read16(pixels) == 0x7c00 && p.cpu.read16(pixels + 62) == 0x7c00);
    const uint32_t second = p.frame(1, data);
    CHECK(p.vfw("ICDecompress", {codec, 0x80000000u, second, data, out, pixels}) == 0); // to hurry past
    CHECK(p.cpu.read16(pixels) == 0x7c00);
    CHECK(p.vfw("ICDecompress", {codec, 0x10000000u, second, 0, out, pixels}) == 0); // nothing new
    CHECK(p.cpu.read16(pixels) == 0x03e0);
    CHECK(p.cpu.read32(pixels + 64) == 0x12345678);
    CHECK(p.vfw("ICSendMessage", {codec, kEnd, 0, 0}) == 0);
    CHECK(p.vfw("ICClose", {codec}) == 0);
    CHECK(int32_t(p.vfw("ICClose", {codec})) == -8);

    // Another size, codec, type or purpose isn't had.
    CHECK(p.vfw("ICLocate", {kVideo, 0, in, p.format(16, 4, 16), kDecompressMode}) == 0);
    CHECK(p.vfw("ICLocate", {kVideo, 0, p.format(8, 4, 24, fourcc("IV32")), 0, kDecompressMode}) == 0);
    CHECK(p.vfw("ICLocate", {fourcc("audc"), 0, in, 0, kDecompressMode}) == 0);
    CHECK(p.vfw("ICLocate", {kVideo, 0, in, 0, 8 /* ICMODE_DRAW */}) == 0);
    CHECK(p.vfw("ICOpen", {kVideo, fourcc("cvid"), 1 /* ICMODE_COMPRESS */}) == 0);
    // The handler wanted, and failing it one that will do.
    CHECK(p.vfw("ICLocate", {kVideo, fourcc("cvid"), in, 0, kDecompressMode}) != 0);
}

void testFormats() {
    Program p;
    uint32_t data = 0;
    const uint32_t in = p.frame(2, data);
    const uint32_t codec = p.vfw("ICOpen", {fourcc("vidc"), fourcc("MSVC"), kDecompressMode});
    CHECK(codec != 0);
    CHECK(p.vfw("ICSendMessage", {codec, kGetFormat, in, 0}) == 40);
    const uint32_t made = p.format(0, 0, 0);
    CHECK(p.vfw("ICSendMessage", {codec, kGetFormat, in, made}) == 0);
    CHECK(p.cpu.read32(made + 4) == 8 && p.cpu.read32(made + 8) == 4 && p.cpu.read16(made + 14) == 24);
    CHECK(p.cpu.read32(made + 20) == 96);
    CHECK(p.vfw("ICSendMessage", {codec, kQuery, in, made}) == 0);
    CHECK(int32_t(p.vfw("ICSendMessage", {codec, kQuery, p.format(8, 4, 24, fourcc("cvid")), 0})) == -2);
    CHECK(int32_t(p.vfw("ICSendMessage", {codec, 0x4007 /* ICM_COMPRESS_BEGIN */, in, made})) == -1);

    // 8 bits, in the palette given: blue is nearest its third.
    const uint32_t eight = p.format(8, 4, 8);
    p.cpu.write32(eight + 40 + 4 * 2, 0x0000f0);
    const uint32_t pixels = p.memory(32);
    CHECK(p.vfw("ICDecompress", {codec, 0, in, data, eight, pixels}) == 0);
    CHECK(p.cpu.read8(pixels) == 2 && p.cpu.read8(pixels + 31) == 2);

    // A part of it, larger, into a part of a picture whose top row is first.
    const uint32_t large = p.format(6, -6, 32);
    const uint32_t part = p.memory(6 * 6 * 4);
    const uint32_t ex = p.memory(52);
    const uint32_t words[13] = {0, in, data, large, part, 1, 2, 4, 3, 0, 0, 2, 1};
    for (uint32_t i = 0; i < 13; ++i)
        p.cpu.write32(ex + 4 * i, words[i]);
    CHECK(p.vfw("ICSendMessage", {codec, 0x403d, ex, 52}) == 0);
    CHECK(p.vfw("ICSendMessage", {codec, 0x403c, ex, 52}) == 0);
    CHECK(p.vfw("ICSendMessage", {codec, 0x403e, ex, 52}) == 0);
    CHECK(p.rgb(part + 4 * (2 * 6 + 1)) == 0xff && p.rgb(part + 4 * (4 * 6 + 4)) == 0xff);
    CHECK(p.rgb(part + 4 * (1 * 6 + 1)) == 0 && p.rgb(part + 4 * (2 * 6 + 5)) == 0);
    p.cpu.write32(ex + 20, 3); // past its edge
    CHECK(int32_t(p.vfw("ICSendMessage", {codec, 0x403e, ex, 52})) == -6);

    // The best for the screen, and a whole picture at once.
    p.process.screenBits = 32;
    CHECK(p.vfw("ICGetDisplayFormat", {codec, in, made, 0, 0, 0}) == codec && p.cpu.read16(made + 14) == 32);
    CHECK(p.vfw("ICGetDisplayFormat", {0, in, made, 8, 0, 0}) != 0 && p.cpu.read32(made + 32) == 256);
    const uint32_t dib = p.vfw("ICImageDecompress", {0, 0, in, data, 0});
    CHECK(dib != 0 && p.cpu.read32(dib) == 40 && p.rgb(dib + 40) == 0x0000ff);

    const uint32_t info = p.memory(568);
    CHECK(p.vfw("ICGetInfo", {codec, info, 568}) == 568);
    CHECK(p.cpu.read32(info + 8) == fourcc("msvc") && p.cpu.read16(info + 24) == 'M');
    int count = 0;
    while (count < 100 && p.vfw("ICInfo", {fourcc("vidc"), uint32_t(count), info}))
        ++count;
    CHECK(count == 4);
    CHECK(p.vfw("ICInfo", {kVideo, fourcc("CVID"), info}) == 1 && p.cpu.read32(info + 8) == fourcc("cvid"));
}

// A codec the program brings: told of its life, and sent each message.
// Films of numbered colours: the numbers stay as they are, in 4 bits too.
void testNumbers() {
    Program p;
    const uint32_t pixels = p.memory(64);
    // Two rows of four, of number 5 and of 6.
    const uint32_t data = p.bytes({4, 5, 0, 0, 4, 6, 0, 0, 0, 1});
    const uint32_t in = p.format(4, 2, 8, 1, 10);
    p.cpu.write32(in + 40 + 4 * 7, 0x050505); // the same colour twice
    const uint32_t codec = p.vfw("ICLocate", {kVideo, fourcc("MRLE"), in, 0, kDecompressMode});
    CHECK(codec != 0 && p.vfw("ICSendMessage", {codec, kGetFormat, in, 0}) == 1064);
    const uint32_t blank = p.format(4, 2, 8);
    for (uint32_t i = 0; i < 256; ++i)
        p.cpu.write32(blank + 40 + 4 * i, 0);
    CHECK(p.vfw("ICDecompress", {codec, 0, in, data, blank, pixels, 0}) == 0);
    CHECK(p.cpu.read32(pixels) == 0x05050505 && p.cpu.read32(pixels + 4) == 0x06060606);
    CHECK(p.vfw("ICDecompress", {codec, 0, in, data, p.format(4, 2, 24), pixels, 0}) == 0);
    CHECK(p.cpu.read32(pixels) == 0x05050505 && p.cpu.read32(pixels + 12) == 0x06060606);

    const uint32_t half = p.format(4, 2, 4, 2, 10); // BI_RLE4
    p.cpu.write32(half + 40 + 4 * 6, 0x112233);
    const uint32_t nibbles = p.bytes({4, 0x56, 0, 0, 4, 0x65, 0, 0, 0, 1});
    CHECK(p.vfw("ICSendMessage", {codec, kGetFormat, half, 0}) == 1064);
    CHECK(p.vfw("ICDecompress", {codec, 0, half, nibbles, blank, pixels, 0}) == 0);
    CHECK(p.cpu.read32(pixels) == 0x06050605 && p.cpu.read32(pixels + 4) == 0x05060506);
    CHECK(p.vfw("ICDecompress", {codec, 0, half, nibbles, p.format(4, -2, 32), pixels, 0}) == 0);
    CHECK(p.cpu.read32(pixels) == 0x112233 && p.cpu.read32(pixels + 20) == 0x112233);
}

void testInstalled() {
    Program p;
    std::vector<uint32_t> heard;
    p.process.provideStdcall("OWN.dll", "DriverProc", 5, [&heard](x86::Cpu &c) {
        heard.push_back(c.arg(2));
        if (c.arg(2) == 3)
            return c.read32(c.arg(4) + 8) == fourcc("OWN1") ? 77u : 0u; // ICOPEN's handler
        if (c.arg(2) == 0x400d)
            c.write32(c.read32(c.arg(3) + 16), c.arg(0));
        return c.arg(2) >= 0x4000 ? 0u : 1u;
    });
    const uint32_t proc = p.process.provided("OWN.dll", "DriverProc");
    CHECK(p.vfw("ICInstall", {kVideo, fourcc("OWN1"), proc, 0, 1}) == 1);
    const uint32_t in = p.format(8, 4, 24, fourcc("OWN1"), 4);
    const uint32_t out = p.format(8, 4, 24);
    const uint32_t codec = p.vfw("ICLocate", {kVideo, 0, in, out, kDecompressMode});
    CHECK(codec != 0);
    const uint32_t pixels = p.memory(96);
    CHECK(p.vfw("ICDecompress", {codec, 0, in, pixels, out, pixels}) == 0);
    CHECK(p.cpu.read32(pixels) == 77);
    CHECK(p.vfw("ICClose", {codec}) == 0);
    CHECK(p.vfw("ICRemove", {kVideo, fourcc("OWN1"), 0}) == 1);
    CHECK((heard == std::vector<uint32_t>{1, 2, 3, 0x400b, 0x400d, 4, 5, 6}));
    CHECK(p.vfw("ICOpen", {kVideo, fourcc("OWN1"), kDecompressMode}) == 0);
    heard.clear();
    CHECK(p.vfw("ICClose", {p.vfw("ICOpenFunction", {kVideo, fourcc("OWN1"), kDecompressMode, proc})}) == 0);
    CHECK((heard == std::vector<uint32_t>{1, 2, 3, 4, 5, 6}));
}

void testDrawDib() {
    Program p;
    uint32_t pixels = 0;
    const uint32_t dc = p.screen(8, 8, pixels);
    const auto at = [&](uint32_t x, uint32_t y) { return p.rgb(pixels + 4 * (y * 8 + x)); };
    const uint32_t all = uint32_t(-1);

    // 2 by 2 in 8 bits: its top row 1 and 2, the bottom 3 and 4. Twice the
    // size; then only its top right.
    const uint32_t small = p.format(2, 2, 8);
    const uint32_t bits = p.bytes({3, 4, 0, 0, 1, 2, 0, 0});
    const uint32_t hdd = p.vfw("DrawDibOpen", {});
    CHECK(hdd != 0);
    CHECK(p.vfw("DrawDibDraw", {hdd, dc, 0, 0, 4, 4, small, bits, 0, 0, all, all, 0}) == 1);
    CHECK(at(0, 0) == 0x010101 && at(3, 1) == 0x020202 && at(1, 3) == 0x030303 && at(3, 3) == 0x040404);
    CHECK(p.vfw("DrawDibDraw", {hdd, dc, 6, 6, all, all, small, bits, 1, 0, 1, 1, 0}) == 1);
    CHECK(at(6, 6) == 0x020202 && at(7, 6) == 0);
    // With no bits given, they follow the header and its 256 colours.
    const uint32_t packed = p.memory(40 + 1024 + 8);
    for (uint32_t i = 0; i < 40 + 1024; ++i)
        p.cpu.write8(packed + i, p.cpu.read8(small + i));
    for (uint32_t i = 0; i < 8; ++i)
        p.cpu.write8(packed + 40 + 1024 + i, uint8_t(5 + i));
    CHECK(p.vfw("DrawDibDraw", {hdd, dc, 4, 4, all, all, packed, 0, 0, 0, all, all, 0}) == 1);
    CHECK(at(4, 4) == 0x090909 && at(5, 4) == 0x0a0a0a && at(4, 5) == 0x050505 && at(5, 5) == 0x060606);

    // A film's frames; one decoded and not drawn, and then drawn.
    uint32_t data = 0;
    const uint32_t film = p.frame(0, data);
    CHECK(p.vfw("DrawDibBegin", {hdd, dc, 4, 2, film, 8, 4, 0}) == 1);
    CHECK(p.vfw("DrawDibDraw", {hdd, dc, 0, 0, 0, 0, film, data, 0, 0, 0, 0, 0x8}) == 1); // DDF_SAME_DRAW
    CHECK(at(0, 0) == 0xff0000 && at(3, 1) == 0xff0000 && at(3, 2) == 0x040404);
    p.frame(1, data);
    CHECK(p.vfw("DrawDibDraw", {hdd, dc, 0, 0, 0, 0, film, data, 0, 0, 0, 0, 0x18}) == 1);
    CHECK(at(0, 0) == 0xff0000);
    CHECK(p.vfw("DrawDibDraw", {hdd, dc, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x2}) == 1); // DDF_UPDATE
    CHECK(at(0, 0) == 0xff0000 && at(4, 0) == 0x00ff00 && at(7, 1) == 0x00ff00);
    const uint32_t info = p.memory(40);
    const uint32_t buffer = p.vfw("DrawDibGetBuffer", {hdd, info, 40, 0});
    CHECK(buffer != 0 && p.rgb(buffer) == 0x00ff00 && p.cpu.read32(info + 4) == 8);
    CHECK(p.vfw("DrawDibEnd", {hdd}) == 1 && p.vfw("DrawDibGetBuffer", {hdd, info, 40, 0}) == 0);

    CHECK(p.vfw("DrawDibDraw", {hdd, dc, 0, 0, 8, 4, p.format(8, 4, 24, fourcc("IV32")), data, 0, 0, 8, 4, 0}) == 0);
    CHECK(p.vfw("DrawDibSetPalette", {hdd, 5}) == 1 && p.vfw("DrawDibGetPalette", {hdd}) == 5);
    CHECK((p.vfw("DrawDibProfileDisplay", {small}) & 3) == 3);
    CHECK(p.vfw("DrawDibClose", {hdd}) == 1 && p.vfw("DrawDibClose", {hdd}) == 0);
}

const test::Suite kSuite("common.unit.video_compression",
                         {{"frames", [](const std::filesystem::path &) { testFrames(); }},
                          {"formats", [](const std::filesystem::path &) { testFormats(); }},
                          {"numbers", [](const std::filesystem::path &) { testNumbers(); }},
                          {"installed", [](const std::filesystem::path &) { testInstalled(); }},
                          {"drawdib", [](const std::filesystem::path &) { testDrawDib(); }}});

} // namespace
