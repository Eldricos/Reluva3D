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

#include <cstdint>
#include <cstring>
#include <filesystem>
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

} // namespace

static const test::Suite
    kSuite("common.unit.directdraw",
           {
               {"lists", [](const std::filesystem::path &) { testLists(); }},
               {"memory", [](const std::filesystem::path &) { testMemory(); }},
               {"private data", [](const std::filesystem::path &) { testPrivateData(); }},
               {"clip lists", [](const std::filesystem::path &) { testClipLists(); }},
               {"overlays and modes", [](const std::filesystem::path &) { testOverlaysAndModes(); }},
               {"clip planes", [](const std::filesystem::path &) { testClipPlanes(); }},
               {"picking", [](const std::filesystem::path &) { testPicking(); }},
           });
