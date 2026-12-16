// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Indeo 5 video (video/indeo5.h), an Indeo AVI read through avi::Decoder
// as the movie player does, and a hosted program's codec (MSVFW32).
//
//   reluva-tests common.unit.indeo

#include "common/stream.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "video/avi.h"
#include "video/indeo5.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;

// Bits written as Indeo 5 reads them: a field's lowest bit first, each
// byte filled from its lowest bit.
struct LeBits {
    std::vector<uint8_t> bytes;
    size_t pos = 0;
    void put(uint32_t v, int n) {
        for (int i = 0; i < n; ++i, ++pos) {
            if (pos / 8 >= bytes.size())
                bytes.push_back(0);
            bytes[pos / 8] |= uint8_t(((v >> i) & 1) << (pos % 8));
        }
    }
    void align() { pos = (pos + 7) & ~size_t(7); }
    void pad() { // up to the next byte, as bytes
        align();
        bytes.resize(pos / 8);
    }
};

// A transparency mask for a 16x16 picture (rows padded to 32): a key
// frame's draws the bottom left 8x8 only, by runs of changes from the row
// above, an 8-bit code each; another's draws it all, a tile of one value.
static void indeo5Mask(LeBits &b, bool key) {
    const size_t start = b.pos;
    b.put(0, 24); // its size, set below
    b.put(1, 3);  // a rectangle bounding what's drawn
    for (uint32_t v : {0u, 8u, 8u, 8u})
        b.put(v, 16);
    b.put(1, 1); // rows give changes
    b.put(1, 1); // its own code: one row of 8 bits
    b.put(1, 4);
    b.put(8, 4);
    b.align();
    if (key) {
        b.put(0, 1); // not all one value
        b.put(0, 1); // no size
        b.align();
        b.put(0, 1); // first undrawn
        // 256 undrawn (255 kept, then 1), 8 drawn, 248 undrawn
        for (uint32_t run : {0u, 1u, 8u, 248u})
            for (int i = 7; i >= 0; --i)
                b.put(run >> i, 1);
    } else {
        b.put(1, 1); // all one value: drawn
        b.put(1, 1);
    }
    b.align();
    const uint32_t size = uint32_t((b.pos - start) / 8);
    for (int i = 0; i < 3; ++i)
        b.bytes[start / 8 + size_t(i)] = uint8_t(size >> (8 * i));
}

// A 16x16 key frame by docs/common/video/indeo5.md, every block uncoded,
// so a flat grey picture: one luma band of 16x16 macroblocks of 8x8
// blocks, chroma bands of 4x4. With `transparent`, a mask follows.
static std::vector<uint8_t> indeo5GreyFrame(int type, bool transparent = false) {
    LeBits b;
    b.put(0x1f, 5);
    b.put(uint32_t(type), 3);
    b.put(0, 8); // frame number
    if (type == 0) {
        b.put(transparent ? 8 : 0, 8); // GOP flags: 8, some pixels transparent
        b.put(0, 2);                   // one luma band
        b.put(0, 1);                   // one chroma band
        b.put(15, 4);                  // size given:
        b.put(16, 13);                 // height
        b.put(16, 13);                 // width
        b.put(0, 1);                   // luma: full-pel, macroblocks twice the blocks, 8x8
        b.put(0, 1);
        b.put(0, 1);
        b.put(0, 1);
        b.put(0, 2);
        b.put(0, 1); // chroma: full-pel, macroblocks of one block, 4x4
        b.put(1, 1);
        b.put(1, 1);
        b.put(0, 1);
        b.put(0, 2);
        if (transparent)
            b.put(0, 4); // no transparent colour
        b.align();
        b.put(0, 23);
        b.put(0, 1); // no extension
        b.align();
    }
    if (type == 4) {
        b.pad();
        return b.bytes;
    }
    b.put(0, 8); // frame flags
    b.put(0, 3);
    b.align();
    for (int band = 0; band < 3; ++band) {
        b.put(0, 8); // band flags: defaults
        b.put(0, 1); // no checksum
        b.put(0, 5); // quantiser
        b.align();
        b.put(0, 1); // the tile isn't empty
        b.put(1, 1); // its size follows
        b.put(3, 8);
        b.align();
        b.put(0, 1); // the macroblock isn't empty
        if (type != 0)
            b.put(0, 1);        // intra
        b.put(0, band ? 1 : 4); // no blocks coded
        b.align();
    }
    if (transparent)
        indeo5Mask(b, type == 0);
    b.pad();
    return b.bytes;
}

static void testVideo() {
    using namespace reluva::video;
    // A key frame: grey; a null frame keeps it.
    Indeo5Decoder dec;
    std::vector<uint8_t> frame = indeo5GreyFrame(0);
    CHECK(!dec.decode(frame.data(), frame.size()));
    CHECK(dec.width() == 16 && dec.height() == 16);
    std::vector<uint8_t> y;
    std::vector<uint8_t> cb;
    std::vector<uint8_t> cr;
    dec.yuv(y, cb, cr);
    CHECK(y.size() == 256 && cb.size() == 16 && cr.size() == 16);
    CHECK(std::all_of(y.begin(), y.end(), [](uint8_t v) { return v == 128; }));
    CHECK(std::all_of(cb.begin(), cb.end(), [](uint8_t v) { return v == 128; }));
    std::vector<uint8_t> rgba(16 * 16 * 4);
    dec.rgba(rgba.data(), 16 * 4);
    CHECK(rgba[0] == 130 && rgba[1] == 130 && rgba[2] == 130 && rgba[3] == 255);
    frame = indeo5GreyFrame(4);
    CHECK(!dec.decode(frame.data(), frame.size()));
    frame = indeo5GreyFrame(1); // an inter frame of intra macroblocks
    CHECK(!dec.decode(frame.data(), frame.size()));
    CHECK(!dec.decode(nullptr, 0)); // a dropped frame
    CHECK(!dec.hasTransparency() && dec.opaque(0, 0));

    // A mask: the key frame's, then an inter frame's.
    Indeo5Decoder masked;
    frame = indeo5GreyFrame(0, true);
    CHECK(!masked.decode(frame.data(), frame.size()) && masked.hasTransparency());
    CHECK(!masked.opaque(0, 0) && !masked.opaque(7, 7) && !masked.opaque(8, 8) && !masked.opaque(15, 15));
    CHECK(masked.opaque(0, 8) && masked.opaque(7, 15));
    frame = indeo5GreyFrame(1, true);
    CHECK(!masked.decode(frame.data(), frame.size()) && masked.opaque(15, 15) && masked.opaque(0, 0));
    // A run past the tile spoils the mask, not the picture: drawn whole.
    frame = indeo5GreyFrame(0, true);
    frame[frame.size() - 2] ^= 0x80;
    CHECK(!masked.decode(frame.data(), frame.size()) && !masked.hasTransparency() && masked.opaque(0, 0));
    // Damage: no start code; an inter frame before any key frame.
    frame[0] ^= 1;
    CHECK(dec.decode(frame.data(), frame.size()));
    Indeo5Decoder fresh;
    frame = indeo5GreyFrame(1);
    CHECK(fresh.decode(frame.data(), frame.size()));

    // An AVI: a video stream (IV50) and a PCM one, their chunks in a
    // "rec " list inside "movi".
    std::vector<uint8_t> a;
    auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            a.push_back(uint8_t(v >> (8 * i)));
    };
    auto id = [&](const char *s) { a.insert(a.end(), s, s + 4); };
    std::vector<size_t> sizes;
    auto open = [&](const char *list, const char *type) {
        id(list);
        sizes.push_back(a.size());
        u32(0);
        if (type)
            id(type);
    };
    auto close = [&] {
        const size_t at = sizes.back();
        sizes.pop_back();
        const uint32_t n = uint32_t(a.size() - at - 4);
        for (int i = 0; i < 4; ++i)
            a[at + size_t(i)] = uint8_t(n >> (8 * i));
        if (n & 1)
            a.push_back(0);
    };
    open("RIFF", "AVI ");
    open("LIST", "hdrl");
    open("avih", nullptr); // microseconds a frame: 15 a second
    u32(66667);
    for (int i = 0; i < 13; ++i)
        u32(0);
    close();
    open("LIST", "strl");
    open("strh", nullptr);
    id("vids");
    id("IV50");
    for (int i = 0; i < 3; ++i)
        u32(0);
    u32(1);  // scale
    u32(15); // rate
    for (int i = 0; i < 9; ++i)
        u32(0);
    close();
    open("strf", nullptr);
    u32(40);
    u32(16);
    u32(16);
    for (int i = 0; i < 7; ++i)
        u32(0);
    close();
    close();
    open("LIST", "strl");
    open("strh", nullptr);
    id("auds");
    for (int i = 0; i < 13; ++i)
        u32(0);
    close();
    open("strf", nullptr);
    for (uint32_t v : {0x00020001u, 22050u, 88200u, 0x00100004u})
        u32(v);
    close();
    close();
    close(); // hdrl
    open("LIST", "movi");
    open("LIST", "rec ");
    const std::vector<uint8_t> key = indeo5GreyFrame(0);
    open("00dc", nullptr);
    a.insert(a.end(), key.begin(), key.end());
    close();
    open("01wb", nullptr);
    for (int i = 0; i < 4; ++i)
        a.insert(a.end(), {uint8_t(i), 0});
    close();
    close();
    open("00dc", nullptr); // a dropped frame
    close();
    close(); // movi
    close(); // RIFF
    avi::Decoder avi;
    CHECK(avi.load(std::make_unique<MemoryReadStream>(a)));
    CHECK(avi.width() == 16 && avi.height() == 16 && avi.videoCodec() == avi::fourcc("IV50"));
    CHECK(avi.frameMicros() > 66000 && avi.frameMicros() < 67000); // 15 a second
    std::vector<uint8_t> first;
    std::vector<uint8_t> second;
    CHECK(avi.frameCount() == 2 && avi.readFrame(0, first) && first.size() == key.size());
    CHECK(avi.readFrame(1, second) && second.empty());
    CHECK(avi.audioChannels() == 2 && avi.audioRate() == 22050 && avi.audioBits() == 16);
    CHECK(avi.audio().size() == 8 && avi.audio()[6] == 3);
    Indeo5Decoder fromAvi;
    CHECK(!fromAvi.decode(first.data(), first.size()) && fromAvi.width() == 16);
    a[0] = 'X';
    avi::Decoder damaged;
    CHECK(!damaged.load(std::make_unique<MemoryReadStream>(a)));
}

// The same frame through MSVFW32's stand-ins, as a hosted program asks a
// codec for it: located, then decompressed whole into 16-bit 565, and a
// part of it doubled into 24-bit RGB.
static void testVideoCodec() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    const auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn("MSVFW32.dll", name), args, r));
        return r;
    };
    const auto header = [&](int width, int height, int bits, uint32_t compression, uint32_t size) {
        const uint32_t at = process.memory().alloc(52);
        std::memset(cpu.memory().data() + at, 0, 52);
        cpu.write32(at, 40);
        cpu.write32(at + 4, uint32_t(width));
        cpu.write32(at + 8, uint32_t(height));
        cpu.write16(at + 12, 1);
        cpu.write16(at + 14, uint16_t(bits));
        cpu.write32(at + 16, compression);
        cpu.write32(at + 20, size);
        cpu.write32(at + 40, 0xf800), cpu.write32(at + 44, 0x07e0), cpu.write32(at + 48, 0x001f);
        return at;
    };
    const std::vector<uint8_t> key = indeo5GreyFrame(0);
    const uint32_t data = process.memory().alloc(uint32_t(key.size()));
    std::memcpy(cpu.memory().data() + data, key.data(), key.size());
    const uint32_t vidc = avi::fourcc("vidc");
    const uint32_t in = header(16, 16, 24, avi::fourcc("IV50"), uint32_t(key.size()));
    const uint32_t rgb565 = header(16, 16, 16, 3, 512);
    CHECK(call("ICLocate", {vidc, 0, header(16, 16, 24, avi::fourcc("cvid"), 0), 0, 2}) == 0); // no Cinepak
    CHECK(call("ICLocate", {vidc, 0, in, header(16, 16, 8, 0, 256), 2}) == 0);                 // nor 8 bits
    const uint32_t codec = call("ICLocate", {vidc, 0, in, rgb565, 2});
    CHECK(codec != 0);
    CHECK(call("ICSendMessage", {codec, 0x400c, in, rgb565}) == 0); // ICM_DECOMPRESS_BEGIN
    const uint32_t pixels = process.memory().alloc(512);
    const uint32_t frame = process.memory().alloc(24);
    cpu.write32(frame, 0), cpu.write32(frame + 4, in), cpu.write32(frame + 8, data);
    cpu.write32(frame + 12, rgb565), cpu.write32(frame + 16, pixels), cpu.write32(frame + 20, 0);
    CHECK(call("ICSendMessage", {codec, 0x400d, frame, 24}) == 0); // ICM_DECOMPRESS
    CHECK(cpu.read16(pixels) == ((130 >> 3) << 11 | (130 >> 2) << 5 | 130 >> 3));
    CHECK(cpu.read16(pixels + 510) == cpu.read16(pixels));
    // ICDECOMPRESSEX: the top left 8 by 8 into a 16 by 16 area of a 32 by
    // 32 picture at (8, 8), bottom up.
    const uint32_t rgb24 = header(32, 32, 24, 0, 32 * 32 * 3);
    const uint32_t big = process.memory().alloc(32 * 32 * 3);
    std::memset(cpu.memory().data() + big, 0xee, 32 * 32 * 3);
    const uint32_t ex = process.memory().alloc(52);
    const std::array<uint32_t, 13> fields{0, in, data, rgb24, big, 8, 8, 16, 16, 0, 0, 8, 8};
    for (uint32_t i = 0; i < fields.size(); ++i)
        cpu.write32(ex + i * 4, fields[i]);
    CHECK(call("ICSendMessage", {codec, 0x403c, ex, 52}) == 0); // ICM_DECOMPRESSEX_QUERY
    CHECK(call("ICSendMessage", {codec, 0x403e, ex, 52}) == 0); // ICM_DECOMPRESSEX
    const auto at = [&](int x, int y) { return cpu.read8(big + uint32_t((31 - y) * 32 * 3 + x * 3)); };
    CHECK(at(8, 8) == 130 && at(23, 23) == 130 && at(7, 8) == 0xee && at(24, 8) == 0xee && at(8, 24) == 0xee);
    CHECK(call("ICSendMessage", {codec, 0x5001, 0, 0}) == 0);           // Indeo's own options: taken
    CHECK(call("ICSendMessage", {codec, 0x4005, 0, 0}) == 0xffffffffu); // ICM_GETINFO: not here

    // Indeo's request to paint transparent pixels green, as Wheel of
    // Fortune 2003 sends it, then a frame with a mask into 24-bit RGB.
    const std::vector<uint8_t> masked = indeo5GreyFrame(0, true);
    const uint32_t maskedData = process.memory().alloc(uint32_t(masked.size()));
    std::memcpy(cpu.memory().data() + maskedData, masked.data(), masked.size());
    const uint32_t options = process.memory().alloc(0x70);
    std::memset(cpu.memory().data() + options, 0, 0x70);
    for (auto [offset, value] : std::array<std::pair<uint32_t, uint32_t>, 7>{
             {{0, 0x70}, {4, avi::fourcc("IV50")}, {8, 0x10002}, {12, 2}, {16, 2}, {20, 0x80000201}, {0x54, 0xff00}}})
        cpu.write32(options + offset, value);
    CHECK(call("ICSendMessage", {codec, 0x5001, options, 0x70}) == 0);
    const uint32_t small24 = header(16, 16, 24, 0, 16 * 16 * 3);
    cpu.write32(in + 20, uint32_t(masked.size()));
    cpu.write32(frame + 8, maskedData), cpu.write32(frame + 12, small24), cpu.write32(frame + 16, big);
    CHECK(call("ICSendMessage", {codec, 0x400d, frame, 24}) == 0);
    const auto rgb = [&](int x, int y) { // as 0xRRGGBB
        const uint32_t p = big + uint32_t((15 - y) * 16 * 3 + x * 3);
        return uint32_t(cpu.read8(p + 2)) << 16 | uint32_t(cpu.read8(p + 1)) << 8 | cpu.read8(p);
    };
    CHECK(rgb(0, 0) == 0x00ff00 && rgb(15, 15) == 0x00ff00 && rgb(0, 8) == 0x828282 && rgb(7, 15) == 0x828282);
    cpu.write32(in + 20, uint32_t(key.size()));
    cpu.write32(frame + 8, data), cpu.write32(frame + 12, rgb565), cpu.write32(frame + 16, pixels);
    cpu.write8(data, uint8_t(key[0] ^ 1));
    CHECK(call("ICSendMessage", {codec, 0x400d, frame, 24}) != 0); // damaged
    CHECK(call("ICClose", {codec}) == 0);
    CHECK(call("ICSendMessage", {codec, 0x400d, frame, 24}) != 0);
}

static const test::Suite kSuite("common.unit.indeo",
                                {
                                    {"indeo 5 and avi", [](const std::filesystem::path &) { testVideo(); }},
                                    {"video codec stand-ins", [](const std::filesystem::path &) { testVideoCodec(); }},
                                });
