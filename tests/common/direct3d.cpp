// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 7's stencil buffer, texture operations and dithering in the
// DirectX stand-in: what's offered, each operation's result, and the same
// drawing on one thread, several and the GPU.
//
//   reluva-tests common.unit.direct3d

#include "backends/graphics/sdl3/sdl_compute.h"
#include "emulation/x86/com.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/gpu_raster.h"
#include "emulation/x86/win32.h"
#include "graphics/gpu_compute.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kSize = 32; // the target's width and height

// Render states, and texture stage states.
enum : uint32_t {
    kZEnable = 7,
    kZWriteEnable = 14,
    kAlphaTestEnable = 15,
    kCullMode = 22,
    kZFunc = 23,
    kAlphaRef = 24,
    kAlphaFunc = 25,
    kDitherEnable = 26,
    kStencilEnable = 52,
    kStencilFail = 53,
    kStencilZFail = 54,
    kStencilPass = 55,
    kStencilFunc = 56,
    kStencilRef = 57,
    kStencilMask = 58,
    kStencilWriteMask = 59,
    kTextureFactor = 60,
};
enum : uint32_t { kNever = 1, kLess = 2, kEqual = 3, kLessEqual = 4, kGreater = 5, kAlways = 8 };
enum : uint32_t { kKeep = 1, kZero = 2, kReplace = 3, kIncrSat = 4, kDecrSat = 5, kInvert = 6, kIncr = 7, kDecr = 8 };

uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

// A target's DDPIXELFORMAT: its flags, bits and three masks.
const std::vector<uint32_t> kX888 = {0x40, 32, 0xff0000, 0xff00, 0xff};
const std::vector<uint32_t> kRgb565 = {0x40, 16, 0xf800, 0x07e0, 0x001f};
const std::vector<uint32_t> kRgb555 = {0x40, 16, 0x7c00, 0x03e0, 0x001f};

// A device drawing into a surface of `format`, with a Z buffer of 24 bits
// and 8 of stencil.
struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    x86::DirectX dx{process};
    uint32_t out = block(4);
    uint32_t desc = block(236);
    uint32_t verts = block(4 * 20);
    uint32_t target = 0;
    uint32_t depth = 0;
    uint32_t dd = 0;
    uint32_t d3d = 0;
    uint32_t device = 0;

    uint32_t targetBytes = 4;

    explicit Harness(x86::DirectX::DrawThreads threads, bool offered = true,
                     const std::vector<uint32_t> &format = kX888, bool dither = false) {
        dx.dither = dither;
        dx.formats = offered ? x86::DirectX::Formats::kAll : x86::DirectX::Formats::kPlain;
        dx.drawThreads = threads;
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreateEx"),
                        {0, out, guid("{15e65ec0-3b9c-11d2-b92f-00609797ea5b}"), 0}, r) &&
              r == 0);
        dd = cpu.read32(out);
        CHECK(call(dd, 20, {0, 0x8}) == 0); // SetCooperativeLevel: NORMAL
        targetBytes = format[1] / 8;
        target = surface(dd, 0x2040, format); // OFFSCREENPLAIN, 3DDEVICE
        // ZBUFFER; DDPF_ZBUFFER and DDPF_STENCILBUFFER
        depth = surface(dd, 0x20000, {0x4400, 32, 8, 0xffffff, 0xff000000u});
        CHECK(call(target, 3, {depth}) == 0); // AddAttachedSurface
        CHECK(call(dd, 0, {guid("{f5049e77-4861-11d2-a407-00a0c90629a8}"), out}) == 0);
        d3d = cpu.read32(out);
        CHECK(call(d3d, 4, {guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), target, out}) == 0); // CreateDevice
        device = cpu.read32(out);
        state(kCullMode, 1);
        stage(1, 3); // COLOROP: SELECTARG2, the vertices' colour
        stage(3, 0);
        stage(4, 3); // ALPHAOP
        stage(6, 0);
    }
    uint32_t block(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0);
        return a;
    }
    uint32_t guid(const char *g) {
        const uint32_t a = block(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    }
    // Method `index` of the interface at `self`.
    uint32_t call(uint32_t self, uint32_t index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        uint32_t r = 0;
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * index), args, r));
        return r;
    }
    // `format`: DDPIXELFORMAT's flags, bits and three masks.
    uint32_t surface(uint32_t dd, uint32_t caps, const std::vector<uint32_t> &format) {
        clearDesc();
        cpu.write32(desc + 4, 0x1 | 0x2 | 0x4 | 0x1000); // CAPS, HEIGHT, WIDTH, PIXELFORMAT
        cpu.write32(desc + 8, kSize);
        cpu.write32(desc + 12, kSize);
        cpu.write32(desc + 72, 32);
        cpu.write32(desc + 76, format[0]);
        for (uint32_t i = 1; i < 5; ++i)
            cpu.write32(desc + 80 + 4 * i, format[i]);
        cpu.write32(desc + 104, caps);
        CHECK(call(dd, 6, {desc, out, 0}) == 0); // CreateSurface
        return cpu.read32(out);
    }
    void clearDesc() {
        for (uint32_t i = 0; i < 124; i += 4)
            cpu.write32(desc + i, i ? 0 : 124);
    }
    void state(uint32_t which, uint32_t value) { CHECK(call(device, 20, {which, value}) == 0); }
    void stage(uint32_t which, uint32_t value) { CHECK(call(device, 37, {0, which, value}) == 0); }
    void clear(uint32_t flags, uint32_t color, float z, uint32_t stencil) {
        CHECK(call(device, 10, {0, 0, flags, color, bits(z), stencil}) == 0);
    }
    // A triangle on the screen, all at one depth and in one colour.
    void triangle(const float (&xy)[3][2], float z, uint32_t color) {
        for (uint32_t i = 0; i < 3; ++i) {
            const uint32_t p = verts + 20 * i; // XYZRHW, DIFFUSE
            const uint32_t words[] = {bits(xy[i][0]), bits(xy[i][1]), bits(z), bits(1.0f), color};
            for (uint32_t w = 0; w < 5; ++w)
                cpu.write32(p + 4 * w, words[w]);
        }
        CHECK(call(device, 25, {4, 0x44, verts, 3, 0}) == 0); // DrawPrimitive: a triangle list
    }
    // The whole target covered.
    void cover(float z, uint32_t color) { triangle({{-1, -1}, {90, -1}, {-1, 90}}, z, color); }
    std::vector<uint32_t> pixels(uint32_t from) {
        clearDesc();
        CHECK(call(from, 25, {0, desc, 1, 0}) == 0); // Lock
        const uint32_t at = cpu.read32(desc + 36);
        const uint32_t pitch = cpu.read32(desc + 16);
        const uint32_t bytes = from == target ? targetBytes : 4;
        std::vector<uint32_t> all;
        for (uint32_t y = 0; y < kSize; ++y)
            for (uint32_t x = 0; x < kSize; ++x)
                all.push_back(bytes == 2 ? cpu.read16(at + y * pitch + 2 * x) : cpu.read32(at + y * pitch + 4 * x));
        CHECK(call(from, 32, {0}) == 0); // Unlock
        return all;
    }
    uint32_t color(uint32_t x = 5, uint32_t y = 5) { return pixels(target)[y * kSize + x] & 0xffffff; }
    uint32_t stencil(uint32_t x = 5, uint32_t y = 5) { return pixels(depth)[y * kSize + x] >> 24; }
    uint32_t z(uint32_t x = 5, uint32_t y = 5) { return pixels(depth)[y * kSize + x] & 0xffffff; }
};

// The formats a Z buffer may have, and what the device says it does.
void testOffered() {
    for (const bool offered : {false, true}) {
        Harness h(x86::DirectX::DrawThreads::kOne, offered);
        x86::Cpu &cpu = h.cpu;
        std::vector<uint32_t> stencilBits;
        const uint32_t callback = cpu.addNative("format", [&](x86::Cpu &c) {
            const uint32_t format = c.arg(0);
            stencilBits.push_back(c.read32(format + 4) & 0x4000 ? c.read32(format + 16) : 0);
            if (stencilBits.back())
                CHECK(c.read32(format + 12) == 32 && c.read32(format + 20) == 0xffffff &&
                      c.read32(format + 24) == 0xff000000u);
            c.reg[x86::Cpu::EAX] = 1;
            return 8u;
        });
        CHECK(h.call(h.d3d, 6, {h.guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), callback, 0}) == 0);
        CHECK(stencilBits == (offered ? std::vector<uint32_t>{0, 0, 0, 8} : std::vector<uint32_t>{0, 0, 0}));
        CHECK(h.call(h.device, 3, {h.desc}) == 0); // GetCaps
        CHECK(cpu.read32(h.desc + 172) == (offered ? 0xffu : 0u));
        CHECK(cpu.read32(h.desc + 180) == (offered ? 0xfeffffu : 0xffffu));
    }
}

// Each operation, on each of the three outcomes; the masks; the clears.
void testStencil(x86::DirectX::DrawThreads threads) {
    Harness h(threads);
    h.state(kStencilEnable, 1);
    struct Case {
        uint32_t op;
        uint32_t from;
        uint32_t to;
    };
    const Case cases[] = {{kKeep, 7, 7},        {kZero, 7, 0},    {kReplace, 7, 0x2a}, {kIncrSat, 7, 8},
                          {kIncrSat, 255, 255}, {kDecrSat, 7, 6}, {kDecrSat, 0, 0},    {kInvert, 0x0f, 0xf0},
                          {kIncr, 7, 8},        {kIncr, 255, 0},  {kDecr, 7, 6},       {kDecr, 0, 255}};
    h.state(kStencilRef, 0x2a);
    for (const Case &c : cases) {
        // Both tests passed: drawn.
        h.state(kStencilFail, kKeep), h.state(kStencilZFail, kKeep), h.state(kStencilPass, c.op);
        h.state(kStencilFunc, kAlways);
        h.clear(7, 0, 0.5f, c.from);
        h.cover(0.25f, 0xffff0000u);
        CHECK(h.stencil() == c.to && h.color() == 0xff0000 && h.z() == 0x400000);
        // Behind what's there: not drawn, its depth not kept.
        h.state(kStencilZFail, c.op), h.state(kStencilPass, kKeep);
        h.clear(7, 0, 0.5f, c.from);
        h.cover(0.75f, 0xffff0000u);
        CHECK(h.stencil() == c.to && h.color() == 0 && h.z() == 0x800000);
        // The stencil test failed, whatever the depth.
        h.state(kStencilFail, c.op), h.state(kStencilZFail, kKeep), h.state(kStencilFunc, kNever);
        h.clear(7, 0, 0.5f, c.from);
        h.cover(0.25f, 0xffff0000u);
        CHECK(h.stencil() == c.to && h.color() == 0 && h.z() == 0x800000);
    }

    // The reference is on the comparison's left, both through the mask.
    h.state(kStencilFail, kKeep), h.state(kStencilRef, 5), h.state(kStencilFunc, kLess);
    h.clear(7, 0, 1.0f, 6);
    h.cover(0.5f, 0xff00ff00u);
    CHECK(h.color() == 0x00ff00);
    h.state(kStencilFunc, kGreater);
    h.cover(0.4f, 0xff0000ffu);
    CHECK(h.color() == 0x00ff00);
    h.state(kStencilFunc, kEqual), h.state(kStencilMask, 0xfc); // 5 and 6 alike without the low bits
    h.cover(0.4f, 0xff0000ffu);
    CHECK(h.color() == 0x0000ff);
    h.state(kStencilMask, 0xffffffffu);
    // Only the write mask's bits change.
    h.state(kStencilFunc, kAlways), h.state(kStencilPass, kReplace), h.state(kStencilRef, 0xff);
    h.state(kStencilWriteMask, 0x3c);
    h.clear(4, 0, 0, 0x81);
    h.cover(0.3f, 0xffffffffu);
    CHECK(h.stencil() == 0xbd);
    h.state(kStencilWriteMask, 0xffffffffu);

    // Without the depth test there's a stencil still, and no depth written.
    h.clear(7, 0, 0.5f, 1);
    h.state(kZEnable, 0);
    h.cover(0.9f, 0xffffffffu);
    CHECK(h.stencil() == 0xff && h.color() == 0xffffff && h.z() == 0x800000);
    h.state(kZEnable, 1);
    // A pixel the alpha test drops leaves the stencil alone, seen or hidden.
    h.state(kAlphaTestEnable, 1), h.state(kAlphaFunc, kGreater), h.state(kAlphaRef, 0x80);
    h.state(kStencilZFail, kReplace);
    h.clear(7, 0, 0.5f, 1);
    h.cover(0.25f, 0x40ffffffu);
    h.cover(0.75f, 0x40ffffffu);
    CHECK(h.stencil() == 1 && h.color() == 0);
    h.cover(0.75f, 0xc0ffffffu);
    CHECK(h.stencil() == 0xff && h.color() == 0 && h.z() == 0x800000);
    h.state(kAlphaTestEnable, 0);

    // Depth and stencil cleared one without the other, and depth written
    // with the stencil off.
    h.clear(7, 0, 1.0f, 0x55);
    h.clear(2, 0, 0.5f, 0x99);
    CHECK(h.stencil() == 0x55 && h.z() == 0x800000);
    h.clear(4, 0, 1.0f, 0x99);
    CHECK(h.stencil() == 0x99 && h.z() == 0x800000);
    h.state(kStencilEnable, 0);
    h.cover(0.25f, 0xffffffffu);
    CHECK(h.stencil() == 0x99 && h.z() == 0x400000);
}

// Texture operations on two colours: the texture factor (argument 1) and
// the vertices' (argument 2).
void testOperations(x86::DirectX::DrawThreads threads) {
    Harness h(threads);
    h.stage(2, 3); // COLORARG1: TFACTOR
    const auto result = [&](uint32_t op, uint32_t one, uint32_t two) {
        h.state(kTextureFactor, one);
        h.stage(1, op);
        h.clear(3, 0, 1.0f, 0);
        h.cover(0.5f, two);
        return h.color();
    };
    const auto near = [](uint32_t a, uint32_t b) {
        for (int shift = 0; shift < 24; shift += 8)
            if (std::abs(int(a >> shift & 0xff) - int(b >> shift & 0xff)) > 1)
                return false;
        return true;
    };
    const uint32_t one = 0x33804020u;            // alpha 0.2, red 0.5, green 0.25, blue 0.125
    const uint32_t two = 0xffff8000u;            // red 1, green 0.5, blue 0
    CHECK(near(result(4, one, two), 0x802000));  // MODULATE
    CHECK(near(result(18, one, two), 0xb35a20)); // MODULATEALPHA_ADDCOLOR: 1 + 1's alpha x 2
    CHECK(near(result(19, one, two), 0xb35333)); // MODULATECOLOR_ADDALPHA: 1 x 2 + 1's alpha
    CHECK(near(result(20, one, two), 0xffa620)); // MODULATEINVALPHA_ADDCOLOR: 1 + (1 - 1's alpha) x 2
    CHECK(near(result(21, one, two), 0xb29333)); // MODULATEINVCOLOR_ADDALPHA: (1 - 1) x 2 + 1's alpha
    // DOTPRODUCT3: two vectors alike, at right angles, and opposed.
    CHECK(near(result(24, 0x008080ffu, 0xff8080ffu), 0xffffff));
    CHECK(near(result(24, 0x008080ffu, 0xffff8080u), 0x010101));
    CHECK(result(24, 0x008080ffu, 0xff808000u) == 0);
}

// World matrices for the blending tests: a translation, or a turn of a
// quarter about y (the vertices are rows, as Direct3D has them).
std::vector<float> moved(float x, float y) {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, 0, 1};
}
std::vector<float> turned() {
    return {0, 0, -1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1};
}

// A vertex as ProcessVertices puts it on the screen: x and y in pixels,
// and its lit colour.
struct Processed {
    float x = 0;
    float y = 0;
    uint32_t diffuse = 0;
};

// One vertex of `fvf` through ProcessVertices (D3DVOP_ `operations`), into a
// buffer of XYZRHW and DIFFUSE.
Processed processed(Harness &h, uint32_t fvf, const std::vector<float> &vertex, uint32_t operations = 1) {
    const auto buffer = [&](uint32_t layout) {
        const uint32_t desc = h.block(16);
        h.cpu.write32(desc, 16);
        h.cpu.write32(desc + 8, layout);
        h.cpu.write32(desc + 12, 1);
        CHECK(h.call(h.d3d, 5, {desc, h.out, 0}) == 0); // CreateVertexBuffer
        return h.cpu.read32(h.out);
    };
    const auto locked = [&](uint32_t vb) {
        CHECK(h.call(vb, 3, {0, h.out, 0}) == 0); // Lock
        return h.cpu.read32(h.out);
    };
    const uint32_t from = buffer(fvf);
    const uint32_t at = locked(from);
    for (size_t i = 0; i < vertex.size(); ++i)
        h.cpu.write32(at + 4 * uint32_t(i), bits(vertex[i]));
    CHECK(h.call(from, 4, {}) == 0); // Unlock
    const uint32_t to = buffer(0x44);
    CHECK(h.call(to, 5, {operations, 0, 1, from, 0, h.device, 0}) == 0); // ProcessVertices
    const uint32_t result = locked(to);
    Processed p;
    std::memcpy(&p.x, h.cpu.memory().data() + result, 4);
    std::memcpy(&p.y, h.cpu.memory().data() + result + 4, 4);
    p.diffuse = h.cpu.read32(result + 16);
    CHECK(h.call(to, 4, {}) == 0);
    return p;
}

bool at(const Processed &p, float x, float y) {
    return std::abs(p.x - x) < 0.01f && std::abs(p.y - y) < 0.01f;
}

// Vertex blending (DirectX::vertexBlending) as a program of Direct3D 7 uses
// it: the caps, and vertices blended between WORLD to WORLD3 (1, 4, 5, 6)
// by their weights. The view and projection are left as they are, so the
// viewport's 32 pixels show -1 to 1: x = 0 is pixel 16, and 1/16 a pixel.
void testBlending() {
    for (const bool on : {false, true}) {
        Harness h(x86::DirectX::DrawThreads::kOne);
        h.dx.vertexBlending = on;
        CHECK(h.call(h.device, 3, {h.desc}) == 0); // GetCaps: wMaxVertexBlendMatrices
        CHECK(h.cpu.read16(h.desc + 214) == (on ? 4 : 0));
        const auto world = [&](uint32_t which, const std::vector<float> &m) {
            const uint32_t matrix = h.block(64);
            for (uint32_t i = 0; i < 16; ++i)
                h.cpu.write32(matrix + 4 * i, bits(m[i]));
            CHECK(h.call(h.device, 11, {which, matrix}) == 0); // SetTransform
        };
        world(4, moved(0.5f, 0));
        world(5, moved(0, 0.5f));
        world(6, moved(-0.25f, -0.25f));
        const uint32_t xyz = 0x2;
        const uint32_t b1 = 0x6;
        const uint32_t b2 = 0x8;
        const uint32_t b3 = 0xa;
        // Off, VERTEXBLEND changes nothing: the world matrix alone, x = 0.
        const auto blended = [&](uint32_t fvf, const std::vector<float> &vertex, float x, float y) {
            return on ? at(processed(h, fvf, vertex), x, y) : at(processed(h, fvf, vertex), 16, 16);
        };
        h.state(151, 1);
        CHECK(blended(b1, {0, 0, 0.5f, 0.25f}, 22, 16)); // 0.25 of WORLD, 0.75 of WORLD1: x = 0.375
        h.state(151, 2);
        CHECK(blended(b2, {0, 0, 0.5f, 0.5f, 0.25f}, 18, 14)); // x, y = 0.125
        h.state(151, 3);
        CHECK(blended(b3, {0, 0, 0.5f, 0.25f, 0.25f, 0.25f}, 17, 15)); // 0.0625
        // Fewer weights than asked for: those there are. More: those asked for.
        CHECK(blended(b1, {0, 0, 0.5f, 0.25f}, 22, 16));
        h.state(151, 1);
        CHECK(blended(b3, {0, 0, 0.5f, 0.25f, 0.5f, 0.5f}, 22, 16));
        // TWEENING (255) isn't done: the world matrix alone.
        h.state(151, 255);
        CHECK(at(processed(h, b1, {0, 0, 0.5f, 0.25f}), 16, 16));
        h.state(151, 1);
        // None to blend by, or blending off: the world matrix alone, to the bit.
        const Processed plain = processed(h, xyz, {0.3f, -0.7f, 0.5f});
        CHECK(at(plain, 16 + 16 * 0.3f, 16 + 16 * 0.7f));
        h.state(151, 0);
        CHECK(at(processed(h, b1, {0, 0, 0.5f, 0.25f}), 16, 16));
        const Processed same = processed(h, xyz, {0.3f, -0.7f, 0.5f});
        CHECK(std::memcmp(&same, &plain, sizeof plain) == 0);

        // Normals blended as the positions are, then lit: a directional light
        // straight ahead, on a normal facing it under WORLD and turned aside
        // under WORLD1.
        world(4, turned());
        const uint32_t material = h.block(68);
        for (uint32_t i = 0; i < 4; ++i)
            h.cpu.write32(material + 4 * i, bits(1)); // diffuse
        CHECK(h.call(h.device, 16, {material}) == 0); // SetMaterial
        const uint32_t light = h.block(104);
        h.cpu.write32(light, 3); // directional
        for (uint32_t i = 0; i < 4; ++i)
            h.cpu.write32(light + 4 + 4 * i, bits(1));
        h.cpu.write32(light + 72, bits(1));                                                // pointing along z
        CHECK(h.call(h.device, 18, {0, light}) == 0 && h.call(h.device, 44, {0, 1}) == 0); // SetLight, LightEnable
        h.state(151, 1);
        const uint32_t normal = 0x10;
        const std::vector<float> facing = {0, 0, 0.5f, 0.5f, 0, 0, -1};
        CHECK((processed(h, b1 | normal, facing, 0x401).diffuse & 0xffffff) == (on ? 0x808080u : 0xffffffu));
        h.state(143, 1); // NORMALIZENORMALS: the half-turned normal at full length
        CHECK((processed(h, b1 | normal, facing, 0x401).diffuse & 0xffffff) == (on ? 0xb4b4b4u : 0xffffffu));
    }
}

// On one thread, then on the GPU (on several threads where there's none).
void onBoth(void (*test)(x86::DirectX::DrawThreads)) {
    test(x86::DirectX::DrawThreads::kOne);
    gfx::setComputeFactory(makeSdlCompute);
    test(x86::DirectX::DrawThreads::kGpu);
    gfx::setComputeFactory(nullptr);
}

// D3DRENDERSTATE_DITHERENABLE: a grey between two 565 levels, dithered by
// the 4x4 ordered pattern only when DirectX::dither lets the game's
// asking, its mean kept; a 555 target too, and 32 bits never.
void testDither(x86::DirectX::DrawThreads threads) {
    constexpr int kOrder[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    const double grey = 132.0 / 255; // red at 16.05 of 31, green at 32.61 of 63
    const auto level = [&](double max, double rounding) { return uint32_t(grey * max + rounding); };
    const auto rounded = [&](int r, int g, int b) {
        return level(r, 0.5) << (g == 63 ? 11 : 10) | level(g, 0.5) << 5 | level(b, 0.5);
    };
    const auto dithered = [&](uint32_t x, uint32_t y, int r, int g, int b) {
        const double t = (kOrder[y & 3][x & 3] + 0.5) / 16;
        return level(r, t) << (g == 63 ? 11 : 10) | level(g, t) << 5 | level(b, t);
    };
    const auto draw = [&](const std::vector<uint32_t> &format, bool allowed, bool asked, int samples = 1) {
        Harness h(threads, true, format, allowed);
        h.dx.supersampling = samples;
        h.clear(3, 0xff000000u, 1.0f, 0);
        h.state(kDitherEnable, asked);
        h.cover(0.5f, 0xff848484u);
        return h.pixels(h.target);
    };
    for (const bool allowed : {false, true})
        for (const bool asked : {false, true}) {
            const std::vector<uint32_t> p = draw(kRgb565, allowed, asked);
            for (uint32_t y = 0; y < kSize; ++y)
                for (uint32_t x = 0; x < kSize; ++x)
                    CHECK(p[y * kSize + x] == (allowed && asked ? dithered(x, y, 31, 63, 31) : rounded(31, 63, 31)));
        }
    // Over a block of the pattern, the levels' mean is the grey's, within a 16th.
    const std::vector<uint32_t> p = draw(kRgb565, true, true);
    double green = 0;
    for (uint32_t y = 0; y < 4; ++y)
        for (uint32_t x = 0; x < 4; ++x)
            green += p[y * kSize + x] >> 5 & 63;
    CHECK(std::abs(green / 16 - grey * 63) <= 1.0 / 16);
    const std::vector<uint32_t> p555 = draw(kRgb555, true, true);
    for (uint32_t y = 0; y < kSize; ++y)
        for (uint32_t x = 0; x < kSize; ++x)
            CHECK(p555[y * kSize + x] == dithered(x, y, 31, 31, 31));
    const std::vector<uint32_t> p888 = draw(kX888, true, true);
    for (const uint32_t v : p888)
        CHECK((v & 0xffffff) == 0x848484u);
    // Supersampled on the GPU, a pixel's samples share its threshold: the
    // pixels read back as at one sample.
    if (threads == x86::DirectX::DrawThreads::kGpu)
        CHECK(draw(kRgb565, true, true, 2) == p);
}

// Triangles counting themselves in the stencil, then drawn where the count
// is right: the same on several threads and the GPU as on one. Each time,
// everything goes with draws still waiting on the device.
void testAlike() {
    struct Image {
        std::vector<uint32_t> color;
        std::vector<uint32_t> depth;
    };
    const auto draw = [](x86::DirectX::DrawThreads threads) {
        Harness h(threads);
        h.process.output = [](const std::string &text) { std::printf("%s\n", text.c_str()); };
        uint32_t seed = 11;
        const auto next = [&] { return (seed = seed * 1103515245u + 12345u) >> 8; };
        const auto scatter = [&](int count) {
            for (int t = 0; t < count; ++t) {
                float xy[3][2];
                for (auto &corner : xy)
                    for (float &v : corner)
                        v = float(next() % 460) / 10 - 7;
                h.triangle(xy, float(1 + next() % 15) / 16, next() | 0xff000000u);
            }
        };
        h.clear(7, 0xff202020u, 1.0f, 0);
        h.state(kStencilEnable, 1);
        h.state(kStencilPass, kIncr), h.state(kStencilZFail, kInvert);
        scatter(30);
        h.state(kStencilFunc, kLessEqual), h.state(kStencilRef, 3), h.state(kStencilFail, kDecrSat);
        h.state(kZWriteEnable, 0);
        scatter(20);
        h.clear(4, 0, 0, 2);
        h.state(kStencilRef, 2);
        scatter(10);
        h.clear(2, 0, 0.75f, 0);
        h.state(kStencilEnable, 0);
        h.state(kZWriteEnable, 1);
        scatter(5);
        Image image{h.pixels(h.target), h.pixels(h.depth)};
        scatter(5);
        return image;
    };
    const Image one = draw(x86::DirectX::DrawThreads::kOne);
    const Image many = draw(x86::DirectX::DrawThreads::kAlways);
    CHECK(many.color == one.color && many.depth == one.depth);
    gfx::setComputeFactory(makeSdlCompute);
    const Image gpu = draw(x86::DirectX::DrawThreads::kGpu);
    gfx::setComputeFactory(nullptr);
    int stencils = 0;
    int colors = 0;
    int depths = 0;
    for (size_t i = 0; i < one.color.size(); ++i) {
        stencils += gpu.depth[i] >> 24 != one.depth[i] >> 24;
        depths += std::abs(int(gpu.depth[i] & 0xffffff) - int(one.depth[i] & 0xffffff)) > 16;
        for (int shift = 0; shift < 24; shift += 8)
            colors += std::abs(int(gpu.color[i] >> shift & 0xff) - int(one.color[i] >> shift & 0xff)) > 1;
    }
    std::printf("direct3d gpu: of %zu pixels, %d stencils, %d depths and %d channels differ\n", one.color.size(),
                stencils, depths, colors);
    CHECK(stencils == 0 && depths == 0 && colors == 0);
}

// A flipping chain drawn on the GPU, as a game draws it: into the back
// buffer, a flip, again. Each buffer's memory keeps its copy on the GPU
// across the flips, so nothing is sent again that hasn't changed; and what
// comes back at a flip is the rows drawn, not those between.
void testFlips() {
    gfx::setComputeFactory(makeSdlCompute);
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    process.screenWidth = 64, process.screenHeight = 64, process.screenBits = 32;
    x86::DirectX dx{process};
    dx.drawThreads = x86::DirectX::DrawThreads::kGpu;
    const auto block = [&](uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0);
        return a;
    };
    const auto guid = [&](const char *g) {
        const uint32_t a = block(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    const auto call = [&](uint32_t self, uint32_t index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        uint32_t r = 0;
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * index), args, r));
        return r;
    };
    const uint32_t out = block(4);
    uint32_t r = 0;
    CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreateEx"),
                    {0, out, guid("{15e65ec0-3b9c-11d2-b92f-00609797ea5b}"), 0}, r) &&
          r == 0);
    const uint32_t dd = cpu.read32(out);
    CHECK(call(dd, 20, {0, 0x8}) == 0); // SetCooperativeLevel: NORMAL
    const uint32_t desc = block(124);
    cpu.write32(desc, 124);
    cpu.write32(desc + 4, 0x1 | 0x20);                    // CAPS, BACKBUFFERCOUNT
    cpu.write32(desc + 20, 1);                            // one back buffer
    cpu.write32(desc + 104, 0x200 | 0x10 | 0x8 | 0x2000); // PRIMARYSURFACE, FLIP, COMPLEX, 3DDEVICE
    CHECK(call(dd, 6, {desc, out, 0}) == 0);              // CreateSurface
    const uint32_t primary = cpu.read32(out);
    const uint32_t caps = block(16);
    cpu.write32(caps, 0x4);                     // BACKBUFFER
    CHECK(call(primary, 12, {caps, out}) == 0); // GetAttachedSurface
    const uint32_t back = cpu.read32(out);
    CHECK(call(dd, 0, {guid("{f5049e77-4861-11d2-a407-00a0c90629a8}"), out}) == 0);
    const uint32_t d3d = cpu.read32(out);
    CHECK(call(d3d, 4, {guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), back, out}) == 0); // CreateDevice
    const uint32_t device = cpu.read32(out);
    CHECK(call(device, 20, {kZEnable, 0}) == 0);
    CHECK(call(device, 20, {kCullMode, 1}) == 0);
    CHECK(call(device, 37, {0, 1, 3}) == 0); // COLOROP: SELECTARG2, the vertices' colour
    CHECK(call(device, 37, {0, 4, 3}) == 0);
    const uint32_t verts = block(60);
    // A band across rows `top` to `top + 3`, in one colour.
    const auto band = [&](int top, uint32_t color) {
        const float y0 = float(top);
        const float y1 = float(top + 4);
        const float corners[2][3][2] = {{{0, y0}, {64, y0}, {0, y1}}, {{64, y0}, {64, y1}, {0, y1}}};
        for (const auto &tri : corners) {
            for (uint32_t i = 0; i < 3; ++i) {
                const uint32_t words[] = {bits(tri[i][0]), bits(tri[i][1]), bits(0.5f), bits(1.0f), color};
                for (uint32_t w = 0; w < 5; ++w)
                    cpu.write32(verts + 20 * i + 4 * w, words[w]);
            }
            CHECK(call(device, 25, {4, 0x44, verts, 3, 0}) == 0); // DrawPrimitive
        }
    };
    const auto at = [&](uint32_t surface, int x, int y) {
        for (uint32_t i = 4; i < 124; i += 4)
            cpu.write32(desc + i, 0);
        CHECK(call(surface, 25, {0, desc, 1, 0}) == 0); // Lock
        const uint32_t v = cpu.read32(cpu.read32(desc + 36) + uint32_t(y) * cpu.read32(desc + 16) + uint32_t(x) * 4);
        CHECK(call(surface, 32, {0}) == 0);
        return v & 0xffffff;
    };
    constexpr uint64_t kRow = 64 * 4; // a row of the GPU's copy: a word a pixel
    constexpr uint64_t kWhole = 64 * kRow;
    constexpr uint64_t kBand = 5 * kRow; // its 4 rows and the one its lower edge is on, in its bounds
    const auto flip = [&] { CHECK(call(primary, 11, {0, 1}) == 0); };

    // The first frame: one buffer's copy made, two bands drawn, brought back
    // at the flip as the two, not the 41 rows they span.
    band(4, 0xff0000u);
    band(40, 0x00ff00u);
    flip();
    x86::DirectX::GpuTraffic t = dx.gpuTraffic();
    if (t.sent == 0) {
        std::printf("direct3d flips: no GPU here, so not tested\n");
        gfx::setComputeFactory(nullptr);
        return;
    }
    CHECK(t.sent == kWhole && t.brought == 2 * kBand);
    CHECK(at(primary, 5, 5) == 0xff0000u && at(primary, 5, 41) == 0x00ff00u && at(primary, 5, 20) == 0);
    // The second: the other buffer's memory, its own copy made.
    band(20, 0x0000ffu);
    flip();
    CHECK(dx.gpuTraffic().sent == 2 * kWhole && dx.gpuTraffic().brought == 3 * kBand);
    // The third: the first buffer's memory again, its copy still right: nothing sent.
    band(30, 0xffffffu);
    flip();
    CHECK(dx.gpuTraffic().sent == 2 * kWhole && dx.gpuTraffic().brought == 4 * kBand);
    CHECK(at(primary, 5, 5) == 0xff0000u && at(primary, 5, 31) == 0xffffffu && at(primary, 5, 21) == 0);
    // What the program writes itself is sent before the next draw there: a
    // row of the back buffer (the second's memory), then a band over the
    // rest of it.
    for (uint32_t i = 4; i < 124; i += 4)
        cpu.write32(desc + i, 0);
    CHECK(call(back, 25, {0, desc, 1, 0}) == 0);
    cpu.write32(cpu.read32(desc + 36) + 60 * cpu.read32(desc + 16), 0x123456u);
    CHECK(call(back, 32, {0}) == 0);
    band(0, 0x808080u);
    flip();
    CHECK(dx.gpuTraffic().sent == 2 * kWhole + kRow && dx.gpuTraffic().brought == 5 * kBand);
    CHECK(at(primary, 0, 60) == 0x123456u && at(primary, 5, 2) == 0x808080u && at(primary, 5, 21) == 0x0000ffu);
    call(device, 2, {});
    gfx::setComputeFactory(nullptr);
}

// Supersampled on the GPU: a pixel an edge crosses is its samples' mean, a
// depth read back is its middle sample's, and what the program writes
// itself is kept as it wrote it while the samples around it stay.
// Frames at their detail (DirectX::presentDetail): the target's samples
// copied to the primary and shown, the gamma ramp left with the frame.
void testDetailFrames() {
    gfx::setComputeFactory(makeSdlCompute);
    Harness h(x86::DirectX::DrawThreads::kGpu);
    h.dx.supersampling = 2;
    h.dx.presentDetail = true;
    h.process.screenWidth = h.process.screenHeight = 48, h.process.screenBits = 32;
    h.clearDesc();
    h.cpu.write32(h.desc + 4, 0x1);     // CAPS
    h.cpu.write32(h.desc + 104, 0x200); // PRIMARYSURFACE
    CHECK(h.call(h.dd, 6, {h.desc, h.out, 0}) == 0);
    const uint32_t primary = h.cpu.read32(h.out);
    // IDirectDrawGammaControl's SetGammaRamp: red turned over, the rest kept.
    CHECK(h.call(primary, 0, {h.guid("{69c11c3e-b46b-11d1-ad7a-00c04fc29b4e}"), h.out}) == 0);
    const uint32_t gamma = h.cpu.read32(h.out);
    const uint32_t ramp = h.block(1536);
    for (uint32_t i = 0; i < 256; ++i) {
        h.cpu.write16(ramp + 2 * i, uint16_t((255 - i) * 257));
        h.cpu.write16(ramp + 512 + 2 * i, uint16_t(i * 257));
        h.cpu.write16(ramp + 1024 + 2 * i, uint16_t(i * 257));
    }
    CHECK(h.call(gamma, 4, {0, ramp}) == 0);
    // A white edge down x = 10.25, as testSupersampling's: pixel 10's left
    // samples in, its right ones out.
    h.clear(3, 0xff000000u, 1.0f, 0);
    h.triangle({{-1, -1}, {10.25f, -1}, {-1, 40}}, 0.5f, 0xffffffffu);
    h.triangle({{10.25f, -1}, {10.25f, 40}, {-1, 40}}, 0.5f, 0xffffffffu);
    if (h.dx.drawThreads != x86::DirectX::DrawThreads::kGpu) {
        std::printf("direct3d detail frames: no GPU here, so not tested\n");
        gfx::setComputeFactory(nullptr);
        return;
    }
    const uint32_t rect = h.block(16);
    h.cpu.write32(rect + 8, kSize), h.cpu.write32(rect + 12, kSize);
    CHECK(h.call(primary, 5, {rect, h.target, 0, 0, 0}) == 0); // Blt onto the primary, which shows it
    const auto sample = [&](int x, int y) {
        const x86::DirectX::Frame &f = h.dx.frame();
        return f.fine[size_t(y) * size_t(f.width * f.scale) + size_t(x)];
    };
    {
        const x86::DirectX::Frame &f = h.dx.frame();
        CHECK(f.width == 48 && f.scale == 2 && f.fine.size() == size_t(96 * 96));
        CHECK(sample(19, 10) == 0xffffffffu && sample(20, 11) == 0xffffffffu && sample(21, 10) == 0xff000000u);
        // The pixels are the samples' mean, the ramp not on them but with them.
        CHECK(f.pixels[5 * 48 + 10] == 0xff808080u && f.pixels[5 * 48 + 9] == 0xffffffffu);
        CHECK(f.gamma.size() == 768 && f.gamma[0] == 0xffff && f.gamma[256] == 0);
        // Past the copy, each pixel a block of its own value.
        CHECK(sample(80, 10) == 0xff000000u && sample(81, 11) == 0xff000000u);
    }
    // A pixel the program writes on the primary is a block of its value.
    h.clearDesc();
    CHECK(h.call(primary, 25, {0, h.desc, 1, 0}) == 0); // Lock
    const uint32_t at = h.cpu.read32(h.desc + 36);
    const uint32_t pitch = h.cpu.read32(h.desc + 16);
    h.cpu.write32(at + 5 * pitch + 10 * 4, 0x123456u);
    CHECK(h.call(primary, 32, {0}) == 0); // Unlock, which shows it
    CHECK(sample(20, 10) == 0xff123456u && sample(21, 11) == 0xff123456u && sample(19, 10) == 0xffffffffu);
    // Without presentDetail, the frame as before: the ramp on its pixels.
    h.dx.presentDetail = false;
    CHECK(h.call(primary, 5, {rect, h.target, 0, 0, 0}) == 0);
    const x86::DirectX::Frame &f = h.dx.frame();
    CHECK(f.scale == 1 && f.fine.empty() && f.gamma.empty() && f.pixels[5 * 48 + 9] == 0xff00ffffu);
    gfx::setComputeFactory(nullptr);
}

// Which pixels the GPU drew (DirectX::markDrawn), at one sample a pixel
// and at two each way: a triangle's and a clear's are; a copy of the
// processor's pixels onto the target isn't, though the GPU did the
// copying, until a triangle is drawn over it; nor is what the copy onto
// the primary left out.
void testDrawnMark() {
    gfx::setComputeFactory(makeSdlCompute);
    for (const int k : {1, 2}) {
        Harness h(x86::DirectX::DrawThreads::kGpu);
        h.dx.supersampling = k;
        h.dx.presentDetail = k > 1;
        h.dx.markDrawn = true;
        h.process.screenWidth = h.process.screenHeight = 48, h.process.screenBits = 32;
        h.clearDesc();
        h.cpu.write32(h.desc + 4, 0x1);     // CAPS
        h.cpu.write32(h.desc + 104, 0x200); // PRIMARYSURFACE
        CHECK(h.call(h.dd, 6, {h.desc, h.out, 0}) == 0);
        const uint32_t primary = h.cpu.read32(h.out);
        // The processor's picture: green, in system memory.
        const uint32_t art = h.surface(h.dd, 0x40 | 0x800, {0x40, 32, 0xff0000, 0xff00, 0xff}); // SYSTEMMEMORY
        h.clearDesc();
        CHECK(h.call(art, 25, {0, h.desc, 1, 0}) == 0); // Lock
        const uint32_t at = h.cpu.read32(h.desc + 36);
        const uint32_t pitch = h.cpu.read32(h.desc + 16);
        for (uint32_t y = 0; y < kSize; ++y)
            for (uint32_t x = 0; x < kSize; ++x)
                h.cpu.write32(at + y * pitch + x * 4, 0x00ff00u);
        CHECK(h.call(art, 32, {0}) == 0); // Unlock
        h.clear(3, 0xff000000u, 1.0f, 0);
        h.triangle({{0, 0}, {10, 0}, {0, 10}}, 0.5f, 0xffffffffu);
        if (h.dx.drawThreads != x86::DirectX::DrawThreads::kGpu) {
            std::printf("direct3d drawn mark: no GPU here, so not tested\n");
            gfx::setComputeFactory(nullptr);
            return;
        }
        const uint32_t rect = h.block(16);
        const auto blt = [&](uint32_t dst, uint32_t src, uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1) {
            h.cpu.write32(rect, x0), h.cpu.write32(rect + 4, y0);
            h.cpu.write32(rect + 8, x1), h.cpu.write32(rect + 12, y1);
            CHECK(h.call(dst, 5, {rect, src, rect, 0, 0}) == 0); // Blt, the same place on both
        };
        blt(h.target, art, 20, 20, 28, 28);
        blt(primary, h.target, 0, 0, kSize, kSize); // the primary shows it
        const auto drawn = [&](int x, int y) {
            const x86::DirectX::Frame &f = h.dx.frame();
            return f.drawn.size() == size_t(48 * 48) ? int(f.drawn[size_t(y * 48 + x)]) : -1;
        };
        CHECK(drawn(2, 2) == 1);   // the triangle's
        CHECK(drawn(15, 5) == 1);  // the clear's
        CHECK(drawn(24, 24) == 0); // the processor's, copied by the GPU
        CHECK(drawn(40, 40) == 0); // never the GPU's
        // A triangle over the copy: the 3D's again.
        h.triangle({{18, 18}, {30, 18}, {18, 30}}, 0.5f, 0xffff0000u);
        blt(primary, h.target, 0, 0, kSize, kSize);
        CHECK(drawn(21, 21) == 1 && drawn(15, 5) == 1);
        // Without markDrawn, nothing said.
        h.dx.markDrawn = false;
        blt(primary, h.target, 0, 0, kSize, kSize);
        CHECK(h.dx.frame().drawn.empty());
    }
    gfx::setComputeFactory(nullptr);
}

// The game's own full-scene anti-aliasing (DirectX::antialiasing):
// offered in the triangles' raster caps, and D3DRENDERSTATE_ANTIALIAS
// drawn supersampled; refused, neither.
void testGameAntialiasing() {
    gfx::setComputeFactory(makeSdlCompute);
    for (const int offered : {0, 2}) {
        Harness h(x86::DirectX::DrawThreads::kGpu);
        h.dx.antialiasing = offered;
        const uint32_t desc = h.block(236);
        CHECK(h.call(h.device, 3, {desc}) == 0);                              // GetCaps
        CHECK(((h.cpu.read32(desc + 60 + 8) & 0x800) != 0) == (offered > 0)); // ANTIALIASSORTINDEPENDENT
        const auto edge = [&](uint32_t antialias) {
            h.state(2, antialias); // ANTIALIAS
            h.clear(3, 0xff000000u, 1.0f, 0);
            h.triangle({{-1, -1}, {10.25f, -1}, {-1, 40}}, 0.5f, 0xffffffffu);
            h.triangle({{10.25f, -1}, {10.25f, 40}, {-1, 40}}, 0.5f, 0xffffffffu);
            return h.color(10, 5);
        };
        const uint32_t none = edge(0);
        const uint32_t sortIndependent = edge(2);
        const uint32_t sortDependent = edge(1);
        if (h.dx.drawThreads != x86::DirectX::DrawThreads::kGpu) {
            std::printf("direct3d game anti-aliasing: no GPU here, so not tested\n");
            break;
        }
        // At 2x2 pixel 10's left samples are in: half white.
        const uint32_t smoothed = offered ? 0x808080u : 0xffffffu;
        CHECK(none == 0xffffffu && sortIndependent == smoothed && sortDependent == smoothed);
        CHECK(edge(0) == 0xffffffu); // and off again
    }
    gfx::setComputeFactory(nullptr);
}

void testSupersampling() {
    // At most 2^23 samples: a large surface takes fewer.
    CHECK(x86::dx::GpuRaster::scaleFor(4, 640, 480) == 4 && x86::dx::GpuRaster::scaleFor(4, 1024, 768) == 3 &&
          x86::dx::GpuRaster::scaleFor(3, 2048, 1536) == 1 && x86::dx::GpuRaster::scaleFor(9, 8, 8) == 4);
    gfx::setComputeFactory(makeSdlCompute);
    // A white edge down x = 10.25, its pixels' places at whole x: pixel 10
    // in at 1x, and its samples k x + (i - (k - 1) / 2) / k in to the left
    // of the edge, 2 of 4 at 2x, 6 of 9 at 3x, 12 of 16 at 4x.
    const uint32_t edge[] = {0xff, 0x80, 0xaa, 0xbf};
    for (int k = 1; k <= 4; ++k) {
        Harness h(x86::DirectX::DrawThreads::kGpu);
        h.dx.supersampling = k;
        const auto band = [&](float x0, float x1, uint32_t color) {
            h.triangle({{x0, -1}, {x1, -1}, {x0, 40}}, 0.5f, color);
            h.triangle({{x1, -1}, {x1, 40}, {x0, 40}}, 0.5f, color);
        };
        h.clear(3, 0xff000000u, 1.0f, 0);
        band(-1, 10.25f, 0xffffffffu);
        if (h.dx.drawThreads != x86::DirectX::DrawThreads::kGpu) {
            std::printf("direct3d supersampling: no GPU here, so not tested\n");
            break;
        }
        const uint32_t e = edge[k - 1];
        CHECK(h.color(9, 5) == 0xffffffu && h.color(10, 5) == (e * 0x010101u) && h.color(11, 5) == 0);
        // Depth: pixel 10's middle sample is left of the edge.
        CHECK(h.z(10, 5) == h.z(5, 5) && h.z(11, 5) == 0xffffffu && h.z(5, 5) != 0xffffffu);
        // A pixel the program writes, sent as a block; then the same band
        // drawn again, without depth: pixel 10's own samples are drawn as
        // before, not its mean all over, so it's what it was.
        h.clearDesc();
        CHECK(h.call(h.target, 25, {0, h.desc, 1, 0}) == 0); // Lock
        const uint32_t at = h.cpu.read32(h.desc + 36);
        const uint32_t pitch = h.cpu.read32(h.desc + 16);
        h.cpu.write32(at + 5 * pitch + 20 * 4, 0x123456u);
        CHECK(h.call(h.target, 32, {0}) == 0); // Unlock
        h.state(kZEnable, 0);
        band(-1, 10.25f, 0xffffffffu);
        CHECK(h.color(20, 5) == 0x123456u && h.color(10, 5) == (e * 0x010101u) && h.color(9, 5) == 0xffffffu);
        // Black from x = 20.1, over part of the written pixel: the mean of
        // what was written and what's drawn, half of each at 2x and 4x, a
        // third drawn at 3x; at 1x the pixel's place is left of the edge.
        band(20.1f, 30, 0xff000000u);
        const uint32_t part[] = {0x123456u, 0x091a2bu, 0x0c2339u, 0x091a2bu};
        CHECK(h.color(20, 5) == part[k - 1]);
        // A colour fill and a copy onto it, on the GPU in their turn: each
        // of the surface's pixels a block, so their edges stay sharp.
        const uint32_t rect = h.block(16);
        const uint32_t fx = h.block(100);
        const auto setRect = [&](uint32_t at, int l, int t, int r, int b) {
            h.cpu.write32(at, uint32_t(l)), h.cpu.write32(at + 4, uint32_t(t));
            h.cpu.write32(at + 8, uint32_t(r)), h.cpu.write32(at + 12, uint32_t(b));
        };
        h.cpu.write32(fx, 100);
        h.cpu.write32(fx + 80, 0x00ff00u);
        setRect(rect, 22, 20, 26, 24);                            // where the black band is
        CHECK(h.call(h.target, 5, {rect, 0, 0, 0x400, fx}) == 0); // Blt: COLORFILL
        const uint32_t source = h.surface(h.dd, 0x40, {0x40, 32, 0xff0000, 0xff00, 0xff});
        h.clearDesc();
        CHECK(h.call(source, 25, {0, h.desc, 1, 0}) == 0);
        const uint32_t from = h.cpu.read32(h.desc + 36);
        const uint32_t fromPitch = h.cpu.read32(h.desc + 16);
        h.cpu.write32(from + fromPitch + 4, 0xabcdefu);
        CHECK(h.call(source, 32, {0}) == 0);
        const uint32_t sourceRect = h.block(16);
        setRect(sourceRect, 0, 0, 2, 2);
        setRect(rect, 24, 22, 26, 24);
        CHECK(h.call(h.target, 5, {rect, source, sourceRect, 0, 0}) == 0); // Blt: a copy
        CHECK(h.color(21, 21) == 0 && h.color(22, 20) == 0x00ff00u && h.color(25, 21) == 0x00ff00u &&
              h.color(26, 21) == 0 && h.color(22, 24) == 0);
        CHECK(h.color(24, 22) == 0 && h.color(25, 23) == 0xabcdefu && h.color(23, 23) == 0x00ff00u);
    }
    // In 565, each field its samples' mean: 31 and 0 halved to 16, 63 and
    // 0 to 32, at 2x.
    Harness h(x86::DirectX::DrawThreads::kGpu, true, kRgb565);
    h.dx.supersampling = 2;
    h.clear(3, 0xff000000u, 1.0f, 0);
    h.triangle({{-1, -1}, {10.25f, -1}, {-1, 40}}, 0.5f, 0xffffffffu);
    h.triangle({{10.25f, -1}, {10.25f, 40}, {-1, 40}}, 0.5f, 0xffffffffu);
    if (h.dx.drawThreads == x86::DirectX::DrawThreads::kGpu)
        CHECK(h.color(9, 5) == 0xffff && h.color(10, 5) == (16u << 11 | 32u << 5 | 16u) && h.color(11, 5) == 0);
    gfx::setComputeFactory(nullptr);
}

const test::Suite
    kSuite("common.unit.direct3d",
           {
               {"offered", [](const std::filesystem::path &) { testOffered(); }},
               {"stencil", [](const std::filesystem::path &) { onBoth(testStencil); }},
               {"dither",
                [](const std::filesystem::path &) {
                    onBoth(testDither);
                    testDither(x86::DirectX::DrawThreads::kAlways);
                }},
               {"supersampling on the gpu", [](const std::filesystem::path &) { testSupersampling(); }},
               {"drawn mark", [](const std::filesystem::path &) { testDrawnMark(); }},
               {"frames at their detail", [](const std::filesystem::path &) { testDetailFrames(); }},
               {"the game's anti-aliasing", [](const std::filesystem::path &) { testGameAntialiasing(); }},
               {"flips on the gpu", [](const std::filesystem::path &) { testFlips(); }},
               {"texture operations", [](const std::filesystem::path &) { onBoth(testOperations); }},
               {"threads and the gpu", [](const std::filesystem::path &) { testAlike(); }},
               {"vertex blending", [](const std::filesystem::path &) { testBlending(); }},
           });

} // namespace
