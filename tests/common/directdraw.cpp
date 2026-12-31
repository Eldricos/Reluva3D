// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectDraw's less used methods as a program calls them
// (docs/common/x86/directx.md): surfaces listed, duplicated, clipped, in the
// program's own memory and with its own data, and what a display with no
// overlays answers; Direct3D's clip planes and picking.
//
//   reluva-tests common.unit.directdraw

#include "emulation/x86/directx/directx.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <random>
#include <string>
#include <vector>

using namespace reluva;

namespace {

uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

struct Display : test::ComProgram {
    x86::MediaLibraries media{process, x86::MediaLibraries::Machine{}};
    uint32_t out = memory(16);
    uint32_t dd = 0;

    Display() {
        x86::DirectX &dx = media.directX();
        dx.drawThreads = x86::DirectX::DrawThreads::kOne;
        dx.modes = {{64, 48, 16}};
        uint32_t r = 1;
        const uint32_t dd7 = guid("{15e65ec0-3b9c-11d2-b92f-00609797ea5b}");
        CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreateEx"), {0, out, dd7, 0}, r) && r == 0);
        dd = cpu.read32(out);
        CHECK(call(dd, "SetCooperativeLevel", {0, 0x11}) == 0);
        CHECK(call(dd, "SetDisplayMode", {64, 48, 16, 0, 0}) == 0);
    }
    uint32_t description(uint32_t flags, uint32_t caps, uint32_t width, uint32_t height) {
        const uint32_t desc = memory(124);
        const uint32_t values[4] = {124, flags | 0x7, height, width};
        for (uint32_t i = 0; i < 4; ++i)
            cpu.write32(desc + 4 * i, values[i]);
        cpu.write32(desc + 104, caps);
        return desc;
    }
    uint32_t made(uint32_t desc) {
        CHECK(call(dd, "CreateSurface", {desc, out, 0}) == 0);
        return cpu.read32(out);
    }
    uint32_t plain(uint32_t width, uint32_t height) { return made(description(0, 0x840, width, height)); }
    // A fill with a colour of `r`, or of all of it.
    void fill(uint32_t surface, uint32_t color, uint32_t rect = 0) {
        const uint32_t fx = memory(100);
        cpu.write32(fx, 100);
        cpu.write32(fx + 80, color);
        CHECK(call(surface, "Blt", {rect, 0, 0, 0x400, fx}) == 0);
    }
    uint32_t rectangle(uint32_t l, uint32_t t, uint32_t r, uint32_t b) {
        const uint32_t p = memory(16);
        const uint32_t values[4] = {l, t, r, b};
        for (uint32_t i = 0; i < 4; ++i)
            cpu.write32(p + 4 * i, values[i]);
        return p;
    }
    uint32_t at(uint32_t surface, uint32_t x, uint32_t y) {
        const uint32_t desc = description(0, 0, 0, 0);
        CHECK(call(surface, "Lock", {0, desc, 1, 0}) == 0);
        const uint32_t v = cpu.read16(cpu.read32(desc + 36) + y * cpu.read32(desc + 16) + 2 * x);
        CHECK(call(surface, "Unlock", {0}) == 0);
        return v;
    }
};

void testLists() {
    Display d;
    const uint32_t small = d.plain(8, 8);
    const uint32_t large = d.plain(32, 16);
    std::vector<uint32_t> told;
    uint32_t keepGoing = 1;
    d.process.provideStdcall("test", "Told", 3, [&](x86::Cpu &c) {
        CHECK(c.read32(c.arg(1)) == 124 && c.arg(2) == 77);
        told.push_back(c.arg(0));
        return keepGoing;
    });
    const uint32_t callback = d.process.provided("test", "Told");
    CHECK(d.call(d.dd, "EnumSurfaces", {0x11, 0, 77, callback}) == 0);
    CHECK(told == (std::vector<uint32_t>{small, large}));
    keepGoing = 0;
    told.clear();
    CHECK(d.call(d.dd, "EnumSurfaces", {0x11, 0, 77, callback}) == 0 && told.size() == 1);
    keepGoing = 1;
    const uint32_t wide = d.memory(124);
    d.cpu.write32(wide, 124);
    d.cpu.write32(wide + 4, 4); // WIDTH
    d.cpu.write32(wide + 12, 32);
    told.clear();
    CHECK(d.call(d.dd, "EnumSurfaces", {0x12, wide, 77, callback}) == 0 && told == std::vector<uint32_t>{large});
    told.clear();
    CHECK(d.call(d.dd, "EnumSurfaces", {0x14, wide, 77, callback}) == 0 && told == std::vector<uint32_t>{small});
    // One that could be made, there only to be shown; not one that couldn't.
    told.clear();
    CHECK(d.call(d.dd, "EnumSurfaces", {0x0a, d.description(0, 0x840, 8, 8), 77, callback}) == 0 && told.size() == 1);
    CHECK(d.call(d.dd, "EnumSurfaces", {0x0a, d.description(0, 0x80, 8, 8), 77, callback}) == 0 && told.size() == 1);

    const uint32_t other = d.plain(32, 16);
    CHECK(d.call(large, "AddAttachedSurface", {other}) == 0);
    told.clear();
    CHECK(d.call(large, "EnumAttachedSurfaces", {77, callback}) == 0 && told == std::vector<uint32_t>{other});

    // By its device context.
    CHECK(d.call(small, "GetDC", {d.out}) == 0);
    const uint32_t dc = d.cpu.read32(d.out);
    CHECK(d.call(d.dd, "GetSurfaceFromDC", {dc, d.out}) == 0 && d.cpu.read32(d.out) == small);
    CHECK(d.call(small, "ReleaseDC", {dc}) == 0);
    CHECK(d.call(d.dd, "GetSurfaceFromDC", {dc, d.out}) == 0x887600ffu);
    CHECK(d.call(d.dd, "GetGDISurface", {d.out}) == 0x887600ffu); // no primary yet
    const uint32_t primary = d.made(d.description(0, 0x200, 0, 0));
    CHECK(d.call(d.dd, "GetGDISurface", {d.out}) == 0 && d.cpu.read32(d.out) == primary);
}

void testMemory() {
    Display d;
    // A duplicate has the same pixels, still there when the first is gone.
    const uint32_t first = d.plain(8, 8);
    CHECK(d.call(d.dd, "DuplicateSurface", {first, d.out}) == 0);
    const uint32_t second = d.cpu.read32(d.out);
    d.fill(first, 0x1234);
    CHECK(d.at(second, 3, 3) == 0x1234);
    d.fill(second, 0x4321);
    CHECK(d.at(first, 3, 3) == 0x4321);
    CHECK(d.call(first, "Release", {}) == 0);
    CHECK(d.at(second, 3, 3) == 0x4321);
    const uint32_t primary = d.made(d.description(0, 0x200, 0, 0));
    CHECK(d.call(d.dd, "DuplicateSurface", {primary, d.out}) == 0x88760247u);

    // The program's memory, drawn into; its own afterwards.
    const uint32_t own = d.memory(256);
    const uint32_t desc = d.description(0x808, 0x840, 8, 8);
    d.cpu.write32(desc + 16, 32);
    d.cpu.write32(desc + 36, own);
    const uint32_t mine = d.made(desc);
    d.fill(mine, 0x7777);
    CHECK(d.cpu.read16(own + 32 * 7 + 14) == 0x7777 && d.cpu.read16(own + 16) == 0);
    d.cpu.write32(desc + 36, own + 16);
    CHECK(d.call(mine, "SetSurfaceDesc", {desc, 0}) == 0);
    d.fill(mine, 0x5555);
    CHECK(d.cpu.read16(own + 16) == 0x5555 && d.cpu.read16(own) == 0x7777);
    CHECK(d.call(mine, "Release", {}) == 0);
    CHECK(d.cpu.read16(own) == 0x7777);
}

void testPrivateData() {
    Display d;
    const uint32_t surface = d.plain(8, 8);
    const uint32_t key = d.guid("{00112233-4455-6677-8899-aabbccddeeff}");
    const uint32_t data = d.memory(8);
    const uint32_t size = d.memory(4);
    d.cpu.write32(data, 0x01020304);
    CHECK(d.call(surface, "GetPrivateData", {key, d.out, size}) == 0x887600ffu);
    CHECK(d.call(surface, "SetPrivateData", {key, data, 8, 0}) == 0);
    d.cpu.write32(size, 4);
    CHECK(d.call(surface, "GetPrivateData", {key, d.out, size}) == 0x887602b2u && d.cpu.read32(size) == 8);
    CHECK(d.call(surface, "GetPrivateData", {key, d.out, size}) == 0 && d.cpu.read32(d.out) == 0x01020304);
    // Gone once the pixels change, if it's said to be of them.
    CHECK(d.call(surface, "SetPrivateData", {key, data, 8, 2}) == 0);
    CHECK(d.call(surface, "GetPrivateData", {key, d.out, size}) == 0);
    d.fill(surface, 1);
    CHECK(d.call(surface, "GetPrivateData", {key, d.out, size}) == 0x887602b3u);
    CHECK(d.call(surface, "FreePrivateData", {key}) == 0);
    CHECK(d.call(surface, "FreePrivateData", {key}) == 0x887600ffu);
    // An object, held while it's kept.
    const uint32_t object = d.plain(4, 4);
    CHECK(d.call(surface, "SetPrivateData", {key, object, 4, 1}) == 0);
    CHECK(d.call(object, "Release", {}) == 1);
    CHECK(d.at(object, 0, 0) == 0);
    CHECK(d.call(object, "AddRef", {}) == 2);
    CHECK(d.call(surface, "Release", {}) == 0);
    CHECK(d.call(object, "Release", {}) == 0);
}

void testClipLists() {
    Display d;
    const uint32_t surface = d.plain(32, 16);
    const uint32_t source = d.plain(8, 8);
    d.fill(source, 0x07e0);
    CHECK(d.call(surface, "GetClipper", {d.out}) == 0x88760238u);
    CHECK(d.call(d.dd, "CreateClipper", {0, d.out, 0}) == 0);
    const uint32_t clipper = d.cpu.read32(d.out);
    const uint32_t size = d.memory(4);
    CHECK(d.call(clipper, "GetClipList", {0, 0, size}) == 0x887600cdu);
    const uint32_t region = d.memory(64); // two rectangles: 0..8 and 16..24 across
    const uint32_t values[16] = {32, 1, 2, 32, 0, 0, 24, 16, 0, 0, 8, 16, 16, 0, 24, 16};
    for (uint32_t i = 0; i < 16; ++i)
        d.cpu.write32(region + 4 * i, values[i]);
    CHECK(d.call(clipper, "SetClipList", {region, 0}) == 0);
    CHECK(d.call(surface, "SetClipper", {clipper}) == 0);
    CHECK(d.call(surface, "GetClipper", {d.out}) == 0 && d.cpu.read32(d.out) == clipper);
    d.fill(surface, 0xf800);
    CHECK(d.at(surface, 7, 3) == 0xf800 && d.at(surface, 8, 3) == 0 && d.at(surface, 15, 3) == 0);
    CHECK(d.at(surface, 16, 3) == 0xf800 && d.at(surface, 24, 3) == 0);
    // A stretched copy keeps its scale however it's cut.
    CHECK(d.call(surface, "Blt", {d.rectangle(4, 0, 20, 16), source, 0, 0, 0}) == 0);
    CHECK(d.at(surface, 3, 3) == 0xf800 && d.at(surface, 4, 3) == 0x07e0 && d.at(surface, 12, 3) == 0);
    CHECK(d.at(surface, 19, 3) == 0x07e0 && d.at(surface, 20, 3) == 0xf800);
    const uint32_t got = d.memory(64);
    CHECK(d.call(clipper, "GetClipList", {d.rectangle(20, 4, 40, 40), 0, size}) == 0 && d.cpu.read32(size) == 48);
    CHECK(d.call(clipper, "GetClipList", {d.rectangle(20, 4, 40, 40), got, size}) == 0);
    CHECK(d.cpu.read32(got + 8) == 1 && d.cpu.read32(got + 32) == 20 && d.cpu.read32(got + 36) == 4);
    CHECK(d.cpu.read32(got + 40) == 24 && d.cpu.read32(got + 44) == 16);
    d.cpu.write32(size, 40);
    CHECK(d.call(clipper, "GetClipList", {0, got, size}) == 0x88760236u);
    CHECK(d.call(clipper, "SetClipList", {0, 0}) == 0);
    d.fill(surface, 0x001f);
    CHECK(d.at(surface, 12, 3) == 0x001f);
}

// Copies between the formats, stretched, keyed and past the edges: each
// pixel worked out by itself here.
void testCopies() {
    struct Format {
        uint32_t flags; // 0x20 palettized, 0x40 RGB, 1 alpha
        uint32_t bits;
        std::array<uint32_t, 4> masks; // r, g, b, a
    };
    const Format formats[] = {{0x60, 8, {}},
                              {0x40, 16, {0xf800, 0x07e0, 0x001f, 0}},
                              {0x41, 16, {0x7c00, 0x03e0, 0x001f, 0x8000}},
                              {0x40, 24, {0xff0000, 0xff00, 0xff, 0}},
                              {0x41, 32, {0xff0000, 0xff00, 0xff, 0xff000000u}}};
    constexpr int kWidth = 24;
    constexpr int kHeight = 18;
    Display d;
    std::array<uint32_t, 256> palette{};
    const uint32_t entries = d.memory(1024);
    for (uint32_t i = 0; i < 256; ++i) {
        const uint32_t r = i * 7 & 255;
        const uint32_t g = i * 31 & 255;
        const uint32_t b = i ^ 0x5a;
        palette[i] = 0xff000000u | r << 16 | g << 8 | b;
        d.cpu.write32(entries + 4 * i, r | g << 8 | b << 16);
    }
    CHECK(d.call(d.dd, "CreatePalette", {0x44, entries, d.out, 0}) == 0);
    const uint32_t colours = d.cpu.read32(d.out);

    struct Made {
        uint32_t surface = 0;
        uint32_t memory = 0;
        uint32_t pitch = 0;
    };
    const auto make = [&](const Format &f) {
        const uint32_t desc = d.description(0x1000, 0x840, kWidth, kHeight);
        const uint32_t values[8] = {32, f.flags, 0, f.bits, f.masks[0], f.masks[1], f.masks[2], f.masks[3]};
        for (uint32_t i = 0; i < 8; ++i)
            d.cpu.write32(desc + 72 + 4 * i, values[i]);
        Made m;
        m.surface = d.made(desc);
        if (f.bits == 8)
            CHECK(d.call(m.surface, "SetPalette", {colours}) == 0);
        const uint32_t locked = d.description(0, 0, 0, 0);
        CHECK(d.call(m.surface, "Lock", {0, locked, 1, 0}) == 0 && d.call(m.surface, "Unlock", {0}) == 0);
        m.memory = d.cpu.read32(locked + 36), m.pitch = d.cpu.read32(locked + 16);
        return m;
    };
    const auto pixel = [&](const Made &m, const Format &f, int x, int y) {
        const uint32_t v = d.cpu.read32(m.memory + uint32_t(y) * m.pitch + uint32_t(x) * f.bits / 8);
        return f.bits == 32 ? v : v & ((1u << f.bits) - 1);
    };
    const auto colour = [&](uint32_t v, const Format &f) { // as 0xAARRGGBB
        if (f.bits == 8)
            return palette[v];
        uint32_t argb = f.masks[3] ? 0 : 0xff000000u;
        for (size_t i = 0; i < 4; ++i)
            if (const uint32_t mask = f.masks[i]) {
                const uint32_t most = mask >> std::countr_zero(mask);
                const uint32_t part = (v & mask) >> std::countr_zero(mask);
                argb |= ((part * 255 + most / 2) / most) << (i == 3 ? 24 : 16 - 8 * i);
            }
        return argb;
    };
    const auto value = [&](uint32_t argb, const Format &f) {
        uint32_t v = 0;
        for (size_t i = 0; i < 4; ++i)
            if (const uint32_t mask = f.masks[i]) {
                const uint32_t part = argb >> (i == 3 ? 24 : 16 - 8 * i) & 255;
                v |= (part >> (8 - std::popcount(mask))) << std::countr_zero(mask);
            }
        return f.bits == 8 ? argb & 255 : v;
    };
    std::mt19937 random(7);
    const auto between = [&](int low, int high) { return low + int(random() % uint32_t(high - low + 1)); };
    const uint32_t fx = d.memory(100);
    d.cpu.write32(fx, 100);
    bool right = true;
    for (size_t from = 0; from < std::size(formats); ++from)
        for (size_t to = 0; to < std::size(formats); ++to) {
            const Format &f = formats[from];
            const Format &t = formats[to];
            const Made source = make(f);
            const Made target = make(t);
            for (int y = 0; y < kHeight; ++y)
                for (uint32_t i = 0; i < source.pitch; ++i)
                    d.cpu.write8(source.memory + uint32_t(y) * source.pitch + i, uint8_t(random()));
            for (int n = 0; n < 12; ++n) {
                const int sl = between(0, kWidth - 2);
                const int st = between(0, kHeight - 2);
                const int sr = between(sl + 1, kWidth);
                const int sb = between(st + 1, kHeight);
                const int tl = between(0, kWidth - 2);
                const int tt = between(0, kHeight - 2);
                const bool stretched = n % 3 != 0;
                const int tr = stretched ? between(tl + 1, kWidth) : std::min(tl + sr - sl, kWidth);
                const int tb = stretched ? between(tt + 1, kHeight) : std::min(tt + sb - st, kHeight);
                const bool keyed = n % 2 != 0;
                const uint32_t key = pixel(source, f, sl, st);
                const uint32_t last = key + (keyed ? 0x1000 : 0);
                d.cpu.write32(fx + 92, key);
                d.cpu.write32(fx + 96, last);
                std::vector<uint32_t> expected;
                for (int y = 0; y < kHeight; ++y)
                    for (int x = 0; x < kWidth; ++x) {
                        uint32_t v = pixel(target, t, x, y);
                        if (x >= tl && x < tr && y >= tt && y < tb) {
                            const int sx = sl + int((x - tl + 0.5) * (double(sr - sl) / (tr - tl)));
                            const int sy = st + int((y - tt + 0.5) * (double(sb - st) / (tb - tt)));
                            const uint32_t s = pixel(source, f, sx, sy);
                            if (!keyed || s < key || s > last)
                                v = from == to ? s : value(colour(s, f), t);
                        }
                        expected.push_back(v);
                    }
                CHECK(d.call(target.surface, "Blt",
                             {d.rectangle(uint32_t(tl), uint32_t(tt), uint32_t(tr), uint32_t(tb)), source.surface,
                              d.rectangle(uint32_t(sl), uint32_t(st), uint32_t(sr), uint32_t(sb)),
                              keyed ? 0x10000u : 0u, fx}) == 0);
                for (int y = 0; y < kHeight; ++y)
                    for (int x = 0; x < kWidth; ++x)
                        right = right && pixel(target, t, x, y) == expected[size_t(y * kWidth + x)];
            }
        }
    CHECK(right);
}

void testOverlaysAndModes() {
    Display d;
    CHECK(d.call(d.dd, "CreateSurface", {d.description(0, 0x80, 8, 8), d.out, 0}) == 0x88760104u);
    const uint32_t surface = d.plain(8, 8);
    CHECK(d.call(surface, "UpdateOverlay", {0, surface, 0, 0, 0}) == 0x88760244u);
    CHECK(d.call(surface, "EnumOverlayZOrders", {0, 0, 0}) == 0);
    CHECK(d.call(d.dd, "StartModeTest", {0, 0, 1}) == 0x887602b4u);
    CHECK(d.call(d.dd, "EvaluateMode", {0, d.out}) == 0x887602b4u);
}

void testClipPlanes() {
    Display d;
    const uint32_t target = d.made(d.description(0, 0x2840, 64, 48));
    CHECK(d.call(d.dd, "QueryInterface", {d.guid("{f5049e77-4861-11d2-a407-00a0c90629a8}"), d.out}) == 0);
    const uint32_t d3d = d.cpu.read32(d.out);
    CHECK(d.call(d3d, "CreateDevice", {d.guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), target, d.out}) == 0);
    const uint32_t device = d.cpu.read32(d.out);
    // The view moved a half to the right: x = 0 in the world is at 48.
    const uint32_t matrix = d.memory(64);
    for (uint32_t i = 0; i < 4; ++i)
        d.cpu.write32(matrix + 20 * i, bits(1));
    d.cpu.write32(matrix + 48, bits(0.5f));
    CHECK(d.call(device, "SetTransform", {2, matrix}) == 0);
    const uint32_t plane = d.memory(16);
    d.cpu.write32(plane, bits(1)); // x >= 0
    CHECK(d.call(device, "SetClipPlane", {1, plane}) == 0);
    CHECK(d.call(device, "GetClipPlane", {1, d.out}) == 0 && d.cpu.read32(d.out) == bits(1));
    CHECK(d.call(device, "SetClipPlane", {6, plane}) == 0x80070057u);
    CHECK(d.call(device, "SetRenderState", {152, 2}) == 0);
    CHECK(d.call(device, "SetRenderState", {137, 0}) == 0);
    CHECK(d.call(device, "SetRenderState", {22, 1}) == 0);
    const uint32_t v = d.memory(64);
    for (uint32_t i = 0; i < 4; ++i) {
        d.cpu.write32(v + 16 * i, bits(i % 2 ? 1.0f : -2.0f));
        d.cpu.write32(v + 16 * i + 4, bits(i < 2 ? 1.0f : -1.0f));
        d.cpu.write32(v + 16 * i + 8, bits(0.5f));
        d.cpu.write32(v + 16 * i + 12, 0xffff0000u);
    }
    CHECK(d.call(device, "DrawPrimitive", {5, 0x42, v, 4, 0}) == 0);
    CHECK(d.at(target, 46, 20) == 0 && d.at(target, 49, 20) == 0xf800);
    CHECK(d.call(device, "GetInfo", {1, d.out, 16}) == 1);

    const uint32_t light = d.memory(104);
    CHECK(d.call(device, "GetLight", {0, light}) == 0x80070057u);
    d.cpu.write32(light, 3);
    d.cpu.write32(light + 72, bits(1));
    CHECK(d.call(device, "SetLight", {0, light}) == 0);
    const uint32_t back = d.memory(104);
    CHECK(d.call(device, "GetLight", {0, back}) == 0);
    CHECK(d.cpu.read32(back) == 3 && d.cpu.read32(back + 72) == bits(1));
}

// Pick finds an execute buffer's triangle at a point, and draws nothing.
void testPicking() {
    Display d;
    const uint32_t target = d.made(d.description(0, 0x2840, 64, 48));
    CHECK(d.call(target, "QueryInterface", {d.guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), d.out}) == 0);
    const uint32_t device = d.cpu.read32(d.out);
    const uint32_t desc = d.memory(20);
    d.cpu.write32(desc, 20);
    d.cpu.write32(desc + 4, 1); // D3DDEB_BUFSIZE
    d.cpu.write32(desc + 12, 256);
    CHECK(d.call(device, "CreateExecuteBuffer", {desc, d.out, 0}) == 0);
    const uint32_t buffer = d.cpu.read32(d.out);
    CHECK(d.call(buffer, "Lock", {desc}) == 0);
    const uint32_t p = d.cpu.read32(desc + 16);
    const float corners[3][2] = {{10, 10}, {40, 10}, {10, 40}};
    for (uint32_t i = 0; i < 3; ++i) {
        d.cpu.write32(p + 32 * i, bits(corners[i][0]));
        d.cpu.write32(p + 32 * i + 4, bits(corners[i][1]));
        d.cpu.write32(p + 32 * i + 8, bits(0.25f));
        d.cpu.write32(p + 32 * i + 12, bits(1));
        d.cpu.write32(p + 32 * i + 16, 0xffffffffu);
    }
    const uint32_t code[8] = {9 | 16 << 8 | 1 << 16, 2,       0, 3, 0,
                              3 | 8 << 8 | 1 << 16,  1 << 16, 2}; // vertices, triangle
    for (uint32_t i = 0; i < 8; ++i)
        d.cpu.write32(p + 96 + 4 * i, code[i]);
    d.cpu.write32(p + 128, 11); // EXIT
    CHECK(d.call(buffer, "Unlock", {}) == 0);
    const uint32_t execute = d.memory(48);
    d.cpu.write32(execute, 48);
    d.cpu.write32(execute + 8, 3);
    d.cpu.write32(execute + 12, 96);
    d.cpu.write32(execute + 16, 36);
    CHECK(d.call(buffer, "SetExecuteData", {execute}) == 0);
    auto found = [&](uint32_t x, uint32_t y) {
        CHECK(d.call(device, "Pick", {buffer, 0, 0, d.rectangle(x, y, x, y)}) == 0);
        const uint32_t count = d.memory(4);
        d.cpu.write32(count, 1);
        CHECK(d.call(device, "GetPickRecords", {count, d.out}) == 0);
        return d.cpu.read32(count);
    };
    CHECK(found(15, 15) == 1);
    CHECK(d.cpu.read8(d.out) == 3 && d.cpu.read32(d.out + 4) == 120 && d.cpu.read32(d.out + 8) == bits(0.25f));
    CHECK(found(39, 39) == 0);
    CHECK(d.at(target, 15, 15) == 0);
}

// An 8-bit screen, its palette's first and last ten entries read only, the
// rest free; and a Direct3D 2 device on it.
struct Palettized : Display {
    static constexpr const char *kRamp = "{f2086b20-259f-11cf-a31a-00aa00b93356}";
    static constexpr const char *kRgb = "{a4665c60-2673-11cf-a31a-00aa00b93356}";
    uint32_t palette = 0;
    uint32_t target = 0;
    uint32_t d3d = 0;
    uint32_t device = 0;

    explicit Palettized(const char *kind) {
        media.directX().offerPalettized();
        media.directX().modes.push_back({64, 48, 8});
        CHECK(call(dd, "SetDisplayMode", {64, 48, 8, 0, 0}) == 0);
        const uint32_t entries = memory(1024);
        for (uint32_t i = 0; i < 256; ++i)
            cpu.write32(entries + 4 * i, i < 10 || i >= 246 ? 0x40000000 | (i < 10 ? 0 : 0xffffff) : 0);
        CHECK(call(dd, "CreatePalette", {4, entries, out, 0}) == 0);
        palette = cpu.read32(out);
        const uint32_t desc = description(0, 0x2840, 64, 48);
        target = made(desc);
        CHECK(call(target, "SetPalette", {palette}) == 0);
        CHECK(call(dd, "QueryInterface", {guid("{6aae1ec1-662a-11d0-889d-00aa00bbb76a}"), out}) == 0);
        d3d = cpu.read32(out);
        CHECK(call(target, "QueryInterface", {guid("{6c14db81-a733-11ce-a521-0020af0be560}"), out}) == 0);
        const uint32_t surface = cpu.read32(out);
        CHECK(call(d3d, "CreateDevice", {guid(kind), surface, out}) == 0);
        device = cpu.read32(out);
        CHECK(call(d3d, "CreateViewport", {out, 0}) == 0);
        const uint32_t viewport = cpu.read32(out);
        CHECK(call(device, "AddViewport", {viewport}) == 0);
        const uint32_t area = memory(44);
        const uint32_t values[11] = {44, 0, 0, 64, 48, bits(-1), bits(1), bits(2), bits(2), 0, bits(1)};
        for (uint32_t i = 0; i < 11; ++i)
            cpu.write32(area + 4 * i, values[i]);
        CHECK(call(viewport, "SetViewport2", {area}) == 0 && call(device, "SetCurrentViewport", {viewport}) == 0);
    }
    // A material of three colours, a power and so many shades, in use.
    void material(uint32_t diffuse, uint32_t ambient, uint32_t specular, uint32_t shades) {
        CHECK(call(d3d, "CreateMaterial", {out, 0}) == 0);
        const uint32_t made = cpu.read32(out);
        const uint32_t p = memory(80);
        cpu.write32(p, 80);
        const uint32_t colors[3] = {diffuse, ambient, specular};
        for (uint32_t i = 0; i < 3; ++i)
            for (uint32_t k = 0; k < 3; ++k)
                cpu.write32(p + 4 + 16 * i + 4 * k, bits(float(colors[i] >> (16 - 8 * k) & 255) / 255));
        cpu.write32(p + 68, specular ? bits(10) : 0);
        cpu.write32(p + 76, shades);
        CHECK(call(made, "SetMaterial", {p}) == 0);
        cpu.write32(p + 76, 0);
        CHECK(call(made, "GetMaterial", {p}) == 0 && cpu.read32(p + 76) == shades);
        CHECK(call(made, "GetHandle", {device, out}) == 0);
        CHECK(call(device, "SetLightState", {1, cpu.read32(out)}) == 0);
    }
    // The colour in the middle after a square of `color` is drawn over it all, and its entry.
    uint32_t drawn(uint32_t color) {
        const uint32_t p = memory(128);
        for (uint32_t i = 0; i < 4; ++i) {
            const float v[4] = {i & 1 ? 64.0f : 0.0f, i & 2 ? 48.0f : 0.0f, 0.5f, 1};
            for (uint32_t k = 0; k < 4; ++k)
                cpu.write32(p + 32 * i + 4 * k, bits(v[k]));
            cpu.write32(p + 32 * i + 16, color);
        }
        CHECK(call(device, "SetRenderState", {22, 1}) == 0);
        CHECK(call(device, "DrawPrimitive", {5, 3, p, 4, 0}) == 0);
        return entry(middle());
    }
    uint32_t middle() {
        const uint32_t desc = description(0, 0, 0, 0);
        CHECK(call(target, "Lock", {0, desc, 1, 0}) == 0);
        const uint32_t v = cpu.read8(cpu.read32(desc + 36) + 24 * cpu.read32(desc + 16) + 32);
        CHECK(call(target, "Unlock", {0}) == 0);
        return v;
    }
    uint32_t entry(uint32_t i) {
        CHECK(call(palette, "GetEntries", {0, i, 1, out}) == 0);
        const uint32_t v = cpu.read32(out);
        return (v & 0xff) << 16 | (v & 0xff00) | (v >> 16 & 0xff);
    }
    bool close(uint32_t a, uint32_t b) {
        for (const int shift : {0, 8, 16})
            if (std::abs(int(a >> shift & 255) - int(b >> shift & 255)) > 10)
                return false;
        return true;
    }
    // A device's texture of 8 bits, all `color`, with a palette of its own; its handle.
    uint32_t texture(uint32_t color) {
        const uint32_t desc = description(0x1000, 0x1000, 8, 8);
        const uint32_t format[4] = {32, 0x60, 0, 8};
        for (uint32_t i = 0; i < 4; ++i)
            cpu.write32(desc + 72 + 4 * i, format[i]);
        const uint32_t surface = made(desc);
        const uint32_t entries = memory(1024);
        cpu.write32(entries, (color & 0xff) << 16 | (color & 0xff00) | color >> 16);
        CHECK(call(dd, "CreatePalette", {4, entries, out, 0}) == 0);
        CHECK(call(surface, "SetPalette", {cpu.read32(out)}) == 0);
        CHECK(call(surface, "QueryInterface", {guid("{93281502-8cf8-11d0-89ab-00a0c9054129}"), out}) == 0);
        CHECK(call(cpu.read32(out), "GetHandle", {device, out}) == 0);
        return cpu.read32(out);
    }
};

// The Ramp device: a vertex's blue its shade, its material's ramp the
// colours, set in the palette's free entries.
void testRamp() {
    Palettized d(Palettized::kRamp);
    CHECK(d.close(d.drawn(0xffff0080), 0x808080)); // white's, with no material
    d.material(0xff0000, 0, 0, 16);
    CHECK(d.close(d.drawn(0xff0000ff), 0xff0000) && d.close(d.drawn(0xffffff80), 0x800000));
    CHECK(d.drawn(0xff000000) == 0 && d.middle() < 10); // black's there already, and isn't the program's to lose
    d.material(0xff0000, 0, 0x00ffff, 32);              // its last quarter to the highlight's
    CHECK(d.close(d.drawn(0xff0000bf), 0xff0000) && d.close(d.drawn(0xff0000ff), 0x00ffff));

    // A texture's colour, by its shade; and as it is.
    const uint32_t handle = d.texture(0x4080c0);
    d.material(0xffffff, 0, 0, 16);
    CHECK(d.call(d.device, "SetRenderState", {1, handle}) == 0);
    CHECK(d.drawn(0xff0000ff) == 0x4080c0 && d.close(d.drawn(0xff000080), 0x204060));
    CHECK(d.call(d.device, "SetRenderState", {21, 7}) == 0);
    CHECK(d.drawn(0xff000000) == 0x4080c0);
    CHECK(d.entry(0) == 0 && d.entry(255) == 0xffffff);
}

// The other devices draw in colour, by a cube of colours.
void testPalettized() {
    Palettized d(Palettized::kRgb);
    CHECK(d.drawn(0xffff0000) == 0xff0000 && d.drawn(0xff3366cc) == 0x3366cc);
    // An entry the program sets again is its own, not drawn with.
    const uint32_t red = 0xff0000;
    d.drawn(0xffff0000);
    const uint32_t was = d.middle();
    CHECK(d.call(d.palette, "GetEntries", {0, was, 1, d.out}) == 0);
    d.cpu.write32(d.out, 0x80000000 | red >> 16);
    CHECK(d.call(d.palette, "SetEntries", {0, was, 1, d.out}) == 0);
    CHECK(d.drawn(0xffff0000) == red && d.middle() != was);
}

// Which devices there are, by their names; and the one with the colour
// model asked for.
void testDevices() {
    Palettized d(Palettized::kRamp);
    const uint32_t desc = d.memory(420);
    const uint32_t search = d.memory(96);
    d.cpu.write32(search, 96);
    d.cpu.write32(search + 4, 1); // D3DFDS_COLORMODEL
    d.cpu.write32(search + 12, 1);
    auto found = [&] {
        CHECK(d.call(d.d3d, "FindDevice", {search, desc}) == 0);
        return d.cpu.read32(desc + 4);
    };
    CHECK(found() == 0xf2086b20u && d.cpu.read32(desc + 20 + 204 + 8) == 1);
    CHECK((d.cpu.read32(desc + 20 + 204 + 156) & 0x800) != 0);
    d.cpu.write32(search + 12, 2);
    CHECK(found() == 0xa4665c60u);
    int listed = 0;
    const uint32_t count = d.cpu.addNative("the program's", [&](x86::Cpu &c) {
        ++listed;
        c.reg[x86::Cpu::EAX] = 1;
        return 24u; // its six arguments
    });
    CHECK(d.call(d.d3d, "EnumDevices", {count, 0}) == 0 && listed == 3);
    d.media.directX().rampDevice = false;
    CHECK(d.call(d.d3d, "EnumDevices", {count, 0}) == 0 && listed == 5);
}

// DirectDraw by its class: as the interface asked for, and nothing for one
// it hasn't, or for a class nobody stands in for.
void testClass() {
    test::ComProgram p;
    const x86::MediaLibraries media{p.process, x86::MediaLibraries::Machine{}};
    const uint32_t out = p.memory(4);
    const auto create = [&](const char *clsid, const char *iid, uint32_t to) {
        uint32_t r = 0;
        CHECK(!p.cpu.call(p.process.provided("ole32.dll", "CoCreateInstance"), {p.guid(clsid), 0, 1, p.guid(iid), to},
                          r));
        return r;
    };
    const char *directDraw = "{d7b70ee0-4340-11cf-b063-0020afc2cd35}";
    const char *directDraw2 = "{b3a6f3e0-2b43-11cf-a2de-00aa00b93356}";
    CHECK(create(directDraw, directDraw2, out) == 0);
    const uint32_t dd = p.cpu.read32(out);
    CHECK(p.interfaceOf(dd) == "IDirectDraw2" && p.call(dd, "Initialize", {0}) == 0);
    CHECK(p.call(dd, "SetCooperativeLevel", {0, 8}) == 0 && p.call(dd, "Release", {}) == 0);
    CHECK(create("{3c305196-50db-11d3-9cfe-00c04fd930c5}", "{15e65ec0-3b9c-11d2-b92f-00609797ea5b}", out) == 0);
    CHECK(p.interfaceOf(p.cpu.read32(out)) == "IDirectDraw7");
    CHECK(create(directDraw, "{6c14db81-a733-11ce-a521-0020af0be560}", out) == 0x80004002u);
    CHECK(p.cpu.read32(out) == 0 && create(directDraw, directDraw2, 0) == 0x80004003u);
    CHECK(create("{00000001-0000-0000-0000-000000000000}", directDraw2, out) == 0x80040154u);
}

} // namespace

static const test::Suite
    kSuite("common.unit.directdraw",
           {
               {"class", [](const std::filesystem::path &) { testClass(); }},
               {"lists", [](const std::filesystem::path &) { testLists(); }},
               {"memory", [](const std::filesystem::path &) { testMemory(); }},
               {"private data", [](const std::filesystem::path &) { testPrivateData(); }},
               {"clip lists", [](const std::filesystem::path &) { testClipLists(); }},
               {"copies", [](const std::filesystem::path &) { testCopies(); }},
               {"overlays and modes", [](const std::filesystem::path &) { testOverlaysAndModes(); }},
               {"clip planes", [](const std::filesystem::path &) { testClipPlanes(); }},
               {"picking", [](const std::filesystem::path &) { testPicking(); }},
               {"ramp", [](const std::filesystem::path &) { testRamp(); }},
               {"palettized", [](const std::filesystem::path &) { testPalettized(); }},
               {"devices", [](const std::filesystem::path &) { testDevices(); }},
           });
