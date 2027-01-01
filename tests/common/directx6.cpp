// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 6 as a program calls it (docs/common/x86/directx.md): its
// texture formats, stencil, texture stages, viewports and vertex buffers,
// each picture drawn in software and on the GPU.
//
//   reluva-tests common.unit.directx6

#include "backends/graphics/sdl3/sdl_compute.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/internal.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kWidth = 64;
constexpr uint32_t kHeight = 48;
// Transformed vertices: XYZRHW, diffuse, specular, two texture coordinates.
constexpr uint32_t kFvf = 0x2c4;
constexpr uint32_t kVertexSize = 40;
constexpr uint32_t kStrip = 5;
constexpr uint32_t kTriangles = 4;

uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

// A device from IDirect3D3 on a 565 target with a depth and stencil buffer.
struct Scene : test::ComProgram {
    x86::MediaLibraries media{process, x86::MediaLibraries::Machine{}};
    uint32_t out = memory(4);
    uint32_t dd = 0;
    uint32_t d3d = 0;
    uint32_t target = 0;
    uint32_t device = 0;
    uint32_t viewport = 0;
    uint32_t vertices = memory(1024);

    uint32_t made(uint32_t pointer, const std::string &name, std::vector<uint32_t> args, size_t outAt) {
        cpu.write32(out, 0);
        args.insert(args.begin() + long(outAt), out);
        CHECK(call(pointer, name, args) == 0);
        CHECK(cpu.read32(out) != 0);
        return cpu.read32(out);
    }
    uint32_t as(uint32_t pointer, const char *iid) { return made(pointer, "QueryInterface", {guid(iid)}, 1); }

    uint32_t surface(uint32_t caps, uint32_t width, uint32_t height, const x86::dx::PixelFormat &format) {
        const uint32_t desc = memory(124);
        cpu.write32(desc, 124);
        cpu.write32(desc + 4, 0x1007); // CAPS, HEIGHT, WIDTH, PIXELFORMAT
        cpu.write32(desc + 8, height);
        cpu.write32(desc + 12, width);
        format.write(cpu, desc + 72);
        cpu.write32(desc + 104, caps);
        return made(dd, "CreateSurface", {desc, 0}, 1);
    }
    // A texture with `pixels` as the format's bytes, rows tightly packed.
    uint32_t texture(uint32_t size, const x86::dx::PixelFormat &format, const std::vector<uint8_t> &pixels) {
        const uint32_t s = surface(0x1000, size, size, format);
        const uint32_t desc = memory(124);
        cpu.write32(desc, 124);
        CHECK(call(s, "Lock", {0, desc, 1, 0}) == 0);
        const uint32_t row = format.rowBytes(int(size));
        const uint32_t rows = uint32_t(format.rows(int(size)));
        // A compressed one gives its whole size there.
        const bool linear = (cpu.read32(desc + 4) & 0x80000) != 0;
        CHECK(linear == format.compressed());
        const uint32_t pitch = linear ? cpu.read32(desc + 16) / rows : cpu.read32(desc + 16);
        CHECK(pixels.size() == size_t(row) * rows);
        for (uint32_t y = 0; y < rows; ++y)
            std::memcpy(cpu.memory().data() + cpu.read32(desc + 36) + pitch * y, pixels.data() + size_t(row) * y, row);
        CHECK(call(s, "Unlock", {0}) == 0);
        return as(s, "{93281502-8cf8-11d0-89ab-00a0c9054129}"); // IDirect3DTexture2
    }

    explicit Scene(x86::DirectX::DrawThreads threads) {
        x86::DirectX &dx = media.directX();
        dx.drawThreads = threads;
        dx.modes = {{int(kWidth), int(kHeight), 16}};
        uint32_t r = 1;
        CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreate"), {0, out, 0}, r) && r == 0);
        dd = as(cpu.read32(out), "{9c59509a-39bd-11d1-8c4a-00c04fd930c5}"); // IDirectDraw4
        CHECK(call(dd, "SetCooperativeLevel", {0, 0x11}) == 0);
        CHECK(call(dd, "SetDisplayMode", {kWidth, kHeight, 16, 0, 0}) == 0);
        target = surface(0x2040, kWidth, kHeight, x86::dx::rgbFormat(16));
        const x86::dx::PixelFormat depth = x86::dx::depthFormats(x86::DirectX::Formats::kAll).back();
        CHECK(depth.stencilMask() == 0xff000000u);
        CHECK(call(target, "AddAttachedSurface", {surface(0x20000, kWidth, kHeight, depth)}) == 0);
        d3d = as(dd, "{bb223240-e72b-11d0-a9b4-00aa00c0993e}");
        device = made(d3d, "CreateDevice", {guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), target, 0}, 2);
        viewport = made(d3d, "CreateViewport", {0}, 0);
        CHECK(call(device, "AddViewport", {viewport}) == 0);
        volume(-1, 1, 2, 2);
        CHECK(call(device, "SetCurrentViewport", {viewport}) == 0);
        state(137, 0); // LIGHTING, of no effect here
        state(7, 1);   // ZENABLE
    }

    // SetViewport2 on the whole target, showing a part of the clip volume.
    void volume(float x, float y, float width, float height) {
        const uint32_t v = memory(44);
        const uint32_t values[11] = {44,           0,       0,      kWidth, kHeight, bits(x), bits(y), bits(width),
                                     bits(height), bits(0), bits(1)};
        for (uint32_t i = 0; i < 11; ++i)
            cpu.write32(v + 4 * i, values[i]);
        CHECK(call(viewport, "SetViewport2", {v}) == 0);
    }
    void state(uint32_t which, uint32_t value) { CHECK(call(device, "SetRenderState", {which, value}) == 0); }
    void stage(uint32_t n, uint32_t which, uint32_t value) {
        CHECK(call(device, "SetTextureStageState", {n, which, value}) == 0);
    }
    void bind(uint32_t n, uint32_t pointer) { CHECK(call(device, "SetTexture", {n, pointer}) == 0); }
    void clear(uint32_t flags, uint32_t color, float z, uint32_t stencil) {
        const uint32_t whole = memory(16);
        cpu.write32(whole + 8, kWidth);
        cpu.write32(whole + 12, kHeight);
        CHECK(call(viewport, "Clear2", {1, whole, flags, color, bits(z), stencil}) == 0);
    }
    void vertex(uint32_t i, float x, float y, float z, uint32_t color, float u, float v) {
        const uint32_t values[10] = {bits(x), bits(y), bits(z), bits(1), color, 0, bits(u), bits(v), bits(u), bits(v)};
        for (uint32_t k = 0; k < 10; ++k)
            cpu.write32(vertices + kVertexSize * i + 4 * k, values[k]);
    }
    void rectangle(float left, float top, float right, float bottom, float z, uint32_t color) {
        vertex(0, left, top, z, color, 0, 0);
        vertex(1, right, top, z, color, 1, 0);
        vertex(2, left, bottom, z, color, 0, 1);
        vertex(3, right, bottom, z, color, 1, 1);
        CHECK(call(device, "DrawPrimitive", {kStrip, kFvf, vertices, 4, 0}) == 0);
    }
    std::vector<uint16_t> picture() {
        const uint32_t desc = memory(124);
        cpu.write32(desc, 124);
        CHECK(call(target, "Lock", {0, desc, 1, 0}) == 0);
        std::vector<uint16_t> all;
        for (uint32_t y = 0; y < kHeight; ++y)
            for (uint32_t x = 0; x < kWidth; ++x)
                all.push_back(uint16_t(cpu.read16(cpu.read32(desc + 36) + cpu.read32(desc + 16) * y + 2 * x)));
        CHECK(call(target, "Unlock", {0}) == 0);
        return all;
    }
    uint32_t at(uint32_t x, uint32_t y) { return picture()[y * kWidth + x]; }
};

void put16(std::vector<uint8_t> &to, uint32_t v) {
    to.push_back(uint8_t(v));
    to.push_back(uint8_t(v >> 8));
}

// A DXT1 texture, `size` across, its blocks between two colours that differ.
std::vector<uint8_t> dxt1(uint32_t size) {
    std::vector<uint8_t> all;
    for (uint32_t i = 0; i < size / 4 * (size / 4); ++i) {
        put16(all, 0xf800 | (i * 5 & 0x3f) << 5);
        put16(all, 0x001f | (i * 3 & 0x3f) << 5);
        for (uint32_t row = 0; row < 4; ++row)
            all.push_back(uint8_t(0xe4 >> row | i));
    }
    return all;
}

void testFormats() {
    using x86::dx::decodeBlock;
    std::array<uint32_t, 16> p{};
    // Red and blue, the four codes along the first row.
    const uint8_t four[8] = {0x00, 0xf8, 0x1f, 0x00, 0xe4, 0, 0, 0};
    decodeBlock(x86::dx::kDxt1, four, p.data());
    CHECK(p[0] == 0xffff0000u && p[1] == 0xff0000ffu && p[2] == 0xffaa0055u && p[3] == 0xff5500aau);
    // The other way round: their mix, and nothing.
    const uint8_t three[8] = {0x1f, 0x00, 0x00, 0xf8, 0xe4, 0, 0, 0};
    decodeBlock(x86::dx::kDxt1, three, p.data());
    CHECK(p[0] == 0xff0000ffu && p[2] == 0xff800080u && p[3] == 0);
    // DXT3's alpha by 4 bits; its colours are always four.
    uint8_t block[16] = {0xf0, 0x08, 0, 0, 0, 0, 0, 0, 0x1f, 0x00, 0x00, 0xf8, 0xe4, 0, 0, 0};
    decodeBlock(x86::dx::kDxt3, block, p.data());
    CHECK(p[0] == 0x000000ffu && p[1] == 0xffff0000u && p[2] == 0x885500aau && p[3] == 0x00aa0055u);
    // DXT5's alphas: codes 0, 1, 2 and 7 (octal 7210).
    block[0] = 255, block[1] = 0, block[2] = 0x88, block[3] = 0x0e;
    decodeBlock(x86::dx::kDxt5, block, p.data());
    CHECK(p[0] >> 24 == 255 && p[1] >> 24 == 0 && p[2] >> 24 == 219 && p[3] >> 24 == 36);
    block[0] = 0, block[1] = 255;
    decodeBlock(x86::dx::kDxt5, block, p.data());
    CHECK(p[0] >> 24 == 0 && p[1] >> 24 == 255 && p[2] >> 24 == 51 && p[3] >> 24 == 255);

    x86::dx::PixelFormat f;
    f.flags = x86::dx::kPfLuminance | x86::dx::kPfAlphaPixels;
    f.bits = 16, f.r = 0xff, f.a = 0xff00;
    CHECK(f.toArgb(0x8040, nullptr) == 0x80404040u);
    f = {};
    f.flags = x86::dx::kPfBumpDuDv;
    f.bits = 16, f.r = 0xff, f.g = 0xff00;
    CHECK(f.toArgb(0x7f80, nullptr) == 0xff00ffffu); // du -128, dv 127
    f.flags |= x86::dx::kPfBumpLuminance;
    f.r = 0x1f, f.g = 0x3e0, f.b = 0xfc00;
    CHECK(f.toArgb(0xfc10, nullptr) == 0xff0080ffu); // du -16 of 16, dv 0, all its luminance
    CHECK(x86::dx::textureFormats(x86::DirectX::Formats::kPlain).size() == 6);
}

void testStencil(x86::DirectX::DrawThreads threads) {
    Scene s(threads);
    s.clear(7, 0xff000000u, 1, 0);
    s.state(52, 1); // STENCILENABLE
    s.state(57, 1); // STENCILREF
    s.state(55, 3); // STENCILPASS: REPLACE
    s.rectangle(8, 8, 40, 32, 0.5f, 0xffff0000u);
    // Only where the stencil is 1, failing there once drawn to.
    s.state(56, 3); // STENCILFUNC: EQUAL
    s.state(55, 7); // STENCILPASS: INCR
    s.rectangle(0, 0, 32, 48, 0.4f, 0xff00ff00u);
    s.rectangle(0, 0, 64, 48, 0.3f, 0xff0000ffu);
    CHECK(s.at(4, 4) == 0);
    CHECK(s.at(16, 16) == 0x07e0);
    CHECK(s.at(36, 16) == 0x001f);
    CHECK(s.at(44, 16) == 0);
    // The depth test failing counted (ZFAIL: DECR), nothing drawn.
    s.state(56, 8); // ALWAYS
    s.state(54, 8);
    s.state(55, 1);
    s.rectangle(8, 8, 40, 32, 0.9f, 0xffffffffu); // 2 to 1 again
    CHECK(s.at(16, 16) == 0x07e0);
    s.state(56, 3);
    s.rectangle(0, 0, 64, 48, 0.1f, 0xffffff00u);
    CHECK(s.at(16, 16) == 0xffe0);
    CHECK(s.at(4, 4) == 0);
    // Cleared alone, the depths stay: 0.1 is nearer than 0.2.
    s.state(54, 1);
    s.clear(4, 0, 0, 1);
    s.rectangle(0, 0, 64, 48, 0.2f, 0xffff00ffu);
    CHECK(s.at(16, 16) == 0xffe0);
    CHECK(s.at(4, 4) == 0xf81f);
    // And the depths alone, the stencil stays.
    s.clear(2, 0, 1, 7);
    s.rectangle(0, 0, 64, 48, 0.9f, 0xff00ffffu);
    CHECK(s.at(16, 16) == 0x07ff);
}

void testStages(x86::DirectX::DrawThreads threads) {
    Scene s(threads);
    s.clear(7, 0xff000000u, 1, 0);
    s.state(7, 0);
    s.state(60, 0xff8000ffu); // TEXTUREFACTOR
    auto one = [&](uint32_t op, uint32_t color) {
        s.stage(0, 1, op); // COLOROP
        s.stage(0, 2, 3);  // COLORARG1: TFACTOR
        s.stage(0, 3, 0);  // COLORARG2: DIFFUSE
        s.rectangle(0, 0, 64, 48, 0, color);
        return s.at(20, 20);
    };
    // Dot products, as -1 to 1: against the factor's green, and along it.
    CHECK(one(24, 0xff80ff80u) == 0);
    CHECK(one(24, 0xff8000ffu) == 0xffff);
    // The factor times the colour, and its alpha added to all of it.
    CHECK(one(19, 0xff000000u) == 0xffff);
    s.state(60, 0x00ff0000u);
    CHECK(one(19, 0xff8080ffu) == 0x8000);
    CHECK(one(21, 0xff8080ffu) == 0x041f); // the factor inverted, times the colour

    // A bump map moving the next stage's texture by half its width.
    x86::dx::PixelFormat bump;
    bump.flags = x86::dx::kPfBumpDuDv;
    bump.bits = 16, bump.r = 0xff, bump.g = 0xff00;
    std::vector<uint8_t> moves;
    for (int i = 0; i < 16; ++i)
        put16(moves, 0x0040); // du a half, dv none
    std::vector<uint8_t> halves;
    for (int i = 0; i < 64; ++i)
        put16(halves, i % 8 < 4 ? 0xf800 : 0x001f);
    s.bind(0, s.texture(4, bump, moves));
    s.bind(1, s.texture(8, x86::dx::rgbFormat(16), halves));
    s.stage(1, 1, 2); // COLOROP: SELECTARG1, the texture
    s.stage(1, 2, 2);
    s.stage(0, 7, bits(1)); // BUMPENVMAT00
    CHECK(one(22, 0xffffffffu) == 0x001f);
    s.stage(0, 7, 0);
    CHECK(one(22, 0xffffffffu) == 0xf800);
    s.stage(0, 22, bits(0.5f)); // BUMPENVLSCALE: half of a luminance of 1
    CHECK(one(23, 0xffffffffu) == 0x8000);
}

// Every feature at once, at random: the pictures to compare.
std::vector<uint16_t> drawAll(x86::DirectX::DrawThreads threads) {
    Scene s(threads);
    x86::dx::PixelFormat compressed;
    compressed.flags = x86::dx::kPfFourCC;
    compressed.fourCC = x86::dx::kDxt1;
    x86::dx::PixelFormat bump;
    bump.flags = x86::dx::kPfBumpDuDv | x86::dx::kPfBumpLuminance;
    bump.bits = 16, bump.r = 0x1f, bump.g = 0x3e0, bump.b = 0xfc00;
    uint32_t seed = 7;
    auto next = [&] { return (seed = seed * 1103515245u + 12345u) >> 8; };
    std::vector<uint8_t> moves;
    for (int i = 0; i < 64; ++i)
        put16(moves, next());
    const uint32_t blocks = s.texture(16, compressed, dxt1(16));
    const uint32_t bumps = s.texture(8, bump, moves);
    s.clear(7, 0xff203040u, 1, 3);
    s.state(52, 1);
    s.state(60, 0x80a06040u);
    s.state(27, 1); // ALPHABLENDENABLE
    s.state(19, 5); // SRCALPHA
    s.state(20, 6); // INVSRCALPHA
    const uint32_t ops[] = {4, 7, 18, 19, 20, 21, 22, 23, 24};
    for (uint32_t t = 0; t < 36; ++t) {
        const uint32_t op = ops[t % 9];
        s.bind(0, op == 22 || op == 23 ? bumps : blocks);
        s.bind(1, blocks);
        for (uint32_t n = 0; n < 2; ++n) {
            s.stage(n, 16, 2); // linear
            s.stage(n, 17, 2);
            s.stage(n, 1, n ? 4 : op);
            s.stage(n, 2, 2);
            s.stage(n, 3, n ? 1 : 0);
        }
        s.stage(0, 7, bits(0.1f)), s.stage(0, 8, bits(-0.05f));
        s.stage(0, 9, bits(0.07f)), s.stage(0, 10, bits(0.2f));
        s.stage(0, 22, bits(0.8f)), s.stage(0, 23, bits(0.1f));
        s.state(56, 1 + next() % 8);
        for (uint32_t which = 53; which <= 55; ++which)
            s.state(which, 1 + next() % 8);
        s.state(57, next() % 8);
        s.state(58, 0xf);
        s.state(59, t % 5 ? 0xffu : 0x3u);
        for (uint32_t i = 0; i < 3; ++i)
            s.vertex(i, float(next() % 900) / 10 - 13, float(next() % 700) / 10 - 11, float(next() % 1000) / 1000,
                     next() | 0x40000000u, float(next() % 300) / 100, float(next() % 300) / 100);
        CHECK(s.call(s.device, "DrawPrimitive", {kTriangles, kFvf, s.vertices, 3, 0}) == 0);
        if (t == 18)
            s.clear(4, 0, 1, 2);
    }
    return s.picture();
}

void testGeometry() {
    Scene s(x86::DirectX::DrawThreads::kOne);
    // Untransformed: XYZ and diffuse. The volume's left half fills the
    // target, so what was at its middle is at the right.
    const uint32_t v = s.memory(64);
    auto place = [&](uint32_t i, float x, float y) {
        s.cpu.write32(v + 16 * i, bits(x));
        s.cpu.write32(v + 16 * i + 4, bits(y));
        s.cpu.write32(v + 16 * i + 8, bits(0.5f));
        s.cpu.write32(v + 16 * i + 12, 0xffff0000u);
    };
    s.volume(-1, 1, 1, 2);
    place(0, -0.5f, 1), place(1, 0, 1), place(2, -0.5f, -1), place(3, 0, -1);
    s.state(22, 1); // CULLMODE: none
    s.clear(3, 0xff000000u, 1, 0);
    CHECK(s.call(s.device, "DrawPrimitive", {kStrip, 0x42, v, 4, 0}) == 0);
    CHECK(s.at(16, 24) == 0 && s.at(30, 24) == 0 && s.at(34, 24) == 0xf800 && s.at(62, 24) == 0xf800);

    // The same by Begin, Vertex and End, and refused out of order.
    s.clear(3, 0xff000000u, 1, 0);
    CHECK(s.call(s.device, "Vertex", {v}) == 0x88760303u);
    CHECK(s.call(s.device, "Begin", {kStrip, 0x42, 0}) == 0);
    CHECK(s.call(s.device, "Begin", {kStrip, 0x42, 0}) == 0x88760302u);
    for (uint32_t i = 0; i < 4; ++i)
        CHECK(s.call(s.device, "Vertex", {v + 16 * i}) == 0);
    CHECK(s.call(s.device, "End", {0}) == 0);
    CHECK(s.at(30, 24) == 0 && s.at(34, 24) == 0xf800);

    // From strided data, the colours all one (a stride of 0).
    s.clear(3, 0xff000000u, 1, 0);
    const uint32_t blue = s.memory(4);
    s.cpu.write32(blue, 0xff0000ffu);
    const uint32_t strided = s.memory(96);
    s.cpu.write32(strided, v), s.cpu.write32(strided + 4, 16);
    s.cpu.write32(strided + 16, blue);
    CHECK(s.call(s.device, "DrawPrimitiveStrided", {kStrip, 0x42, strided, 4, 0}) == 0);
    CHECK(s.at(30, 24) == 0 && s.at(34, 24) == 0x001f);

    // From a vertex buffer, and transformed into another.
    auto buffer = [&](uint32_t fvf) {
        const uint32_t desc = s.memory(16);
        s.cpu.write32(desc, 16);
        s.cpu.write32(desc + 8, fvf);
        s.cpu.write32(desc + 12, 4);
        return s.made(s.d3d, "CreateVertexBuffer", {desc, 0, 0}, 1);
    };
    auto locked = [&](uint32_t vb) {
        CHECK(s.call(vb, "Lock", {0, s.out, 0}) == 0);
        return s.cpu.read32(s.out);
    };
    const uint32_t from = buffer(0x42);
    std::memcpy(s.cpu.memory().data() + locked(from), s.cpu.memory().data() + v, 64);
    CHECK(s.call(from, "Unlock", {}) == 0);
    const uint32_t to = buffer(0x44);
    CHECK(s.call(to, "ProcessVertices", {1, 0, 4, from, 0, s.device, 0}) == 0);
    float x;
    std::memcpy(&x, s.cpu.memory().data() + locked(to), 4);
    CHECK(std::abs(x - 32) < 0.6f);
    CHECK(s.call(to, "Unlock", {}) == 0);
    for (const uint32_t vb : {from, to}) {
        s.clear(3, 0xff000000u, 1, 0);
        CHECK(s.call(s.device, "DrawPrimitiveVB", {kStrip, vb, 0, 4, 0}) == 0);
        CHECK(s.at(30, 24) == 0 && s.at(34, 24) == 0xf800);
    }

    // Spheres in view, across the left plane (0 in its flat word), and past it.
    s.volume(-1, 1, 2, 2);
    const uint32_t spheres = s.memory(36);
    const float centers[3] = {0, -1, -3};
    const uint32_t radii = s.memory(12);
    for (uint32_t i = 0; i < 3; ++i) {
        s.cpu.write32(spheres + 12 * i, bits(centers[i]));
        s.cpu.write32(spheres + 12 * i + 8, bits(0.5f));
        s.cpu.write32(radii + 4 * i, bits(0.25f));
    }
    const uint32_t results = s.memory(12);
    CHECK(s.call(s.device, "ComputeSphereVisibility", {spheres, radii, 3, 0, results}) == 0);
    CHECK(s.cpu.read32(results) == 0 && s.cpu.read32(results + 4) == 1 && s.cpu.read32(results + 8) == 0x1000);
}

// What's drawn widens the clip status's extents, but for what's off the
// screen, or what's drawn with D3DDP_DONOTUPDATEEXTENTS.
void testExtents() {
    constexpr uint32_t kDoNotUpdateExtents = 8;
    constexpr uint32_t kPlaceAndColour = 0x42;
    Scene s(x86::DirectX::DrawThreads::kOne);
    s.state(22, 1); // CULLMODE: none
    s.volume(-1, 1, 2, 2);
    const uint32_t v = s.memory(64);
    const auto draw = [&](float left, float right, uint32_t flags) {
        for (uint32_t i = 0; i < 4; ++i) {
            s.cpu.write32(v + 16 * i, bits(i % 2 ? right : left));
            s.cpu.write32(v + 16 * i + 4, bits(i < 2 ? 0.5f : -0.5f));
            s.cpu.write32(v + 16 * i + 8, bits(0.5f));
        }
        CHECK(s.call(s.device, "DrawPrimitive", {kStrip, kPlaceAndColour, v, 4, flags}) == 0);
    };
    const uint32_t status = s.memory(32);
    const auto start = [&](uint32_t flags) {
        s.cpu.write32(status, flags);
        for (uint32_t i = 0; i < 3; ++i) {
            s.cpu.write32(status + 8 + 8 * i, bits(1000));
            s.cpu.write32(status + 12 + 8 * i, bits(-1000));
        }
        CHECK(s.call(s.device, "SetClipStatus", {status}) == 0);
    };
    const auto at = [&](uint32_t i) { return std::bit_cast<float>(s.cpu.read32(status + 8 + 4 * i)); };
    start(2);
    draw(-0.5f, 0, 0);
    draw(-1, -0.5f, kDoNotUpdateExtents);
    CHECK(s.call(s.device, "GetClipStatus", {status}) == 0);
    CHECK(at(0) == 16 && at(1) == 32 && at(2) == 12 && at(3) == 36 && at(4) == 0.5f && at(5) == 0.5f);
    draw(0, 5, 0);
    CHECK(s.call(s.device, "GetClipStatus", {status}) == 0 && at(0) == 16 && at(1) == 64);
    start(0);
    draw(-0.5f, 0, 0);
    CHECK(s.call(s.device, "GetClipStatus", {status}) == 0 && at(0) == 1000);
}

// A square facing the viewer, lit by the viewport's light with a material.
void testLights() {
    Scene s(x86::DirectX::DrawThreads::kOne);
    const uint32_t v = s.memory(96);
    for (uint32_t i = 0; i < 4; ++i) {
        s.cpu.write32(v + 24 * i, bits(i % 2 ? 1.0f : -1.0f));
        s.cpu.write32(v + 24 * i + 4, bits(i < 2 ? 1.0f : -1.0f));
        s.cpu.write32(v + 24 * i + 8, bits(0.5f));
        s.cpu.write32(v + 24 * i + 20, bits(-1));
    }
    const uint32_t material = s.made(s.d3d, "CreateMaterial", {0}, 0);
    const uint32_t m = s.memory(80);
    s.cpu.write32(m, 80);
    for (uint32_t i = 0; i < 4; ++i)
        s.cpu.write32(m + 4 + 4 * i, bits(1));
    CHECK(s.call(material, "SetMaterial", {m}) == 0);
    CHECK(s.call(material, "GetHandle", {s.device, s.out}) == 0);
    CHECK(s.call(s.device, "SetLightState", {1, s.cpu.read32(s.out)}) == 0);
    const uint32_t light = s.made(s.d3d, "CreateLight", {0}, 0);
    const uint32_t l = s.memory(80);
    s.cpu.write32(l, 80);
    s.cpu.write32(l + 4, 3);        // directional
    s.cpu.write32(l + 12, bits(1)); // green
    s.cpu.write32(l + 44, bits(1)); // along z
    s.cpu.write32(l + 76, 1);       // active
    CHECK(s.call(light, "SetLight", {l}) == 0);
    s.state(22, 1);
    auto lit = [&](uint32_t flags) {
        s.clear(3, 0xff0000ffu, 1, 0);
        CHECK(s.call(s.device, "DrawPrimitive", {kStrip, 0x12, v, 4, flags}) == 0);
        return s.at(32, 24);
    };
    CHECK(lit(0) == 0);
    CHECK(s.call(s.viewport, "AddLight", {light}) == 0);
    CHECK(lit(0) == 0x07e0);
    CHECK(lit(0x10) == 0xffff); // D3DDP_DONOTLIGHT: white, having no colours
    s.cpu.write32(l + 76, 0);
    CHECK(s.call(light, "SetLight", {l}) == 0);
    CHECK(lit(0) == 0);
    CHECK(s.call(s.viewport, "NextLight", {0, s.out, 2}) == 0 && s.cpu.read32(s.out) == light);
    CHECK(s.call(s.viewport, "DeleteLight", {light}) == 0);
    CHECK(s.call(s.viewport, "NextLight", {0, s.out, 2}) == 0 && s.cpu.read32(s.out) == 0);
}

void testOnGpu() {
    using Threads = x86::DirectX::DrawThreads;
    const std::vector<uint16_t> software = drawAll(Threads::kOne);
    CHECK(drawAll(Threads::kAlways) == software);
    gfx::setComputeFactory(makeSdlCompute);
    std::string error;
    const bool present = makeSdlCompute(error) != nullptr;
    testStencil(Threads::kGpu);
    testStages(Threads::kGpu);
    const std::vector<uint16_t> gpu = drawAll(Threads::kGpu);
    gfx::setComputeFactory(nullptr);
    int differ = 0;
    int far = 0;
    for (size_t i = 0; i < software.size(); ++i) {
        const int p = software[i];
        const int q = gpu[i];
        differ += p != q;
        far += std::abs((p >> 11) - (q >> 11)) > 1 || std::abs((p >> 5 & 63) - (q >> 5 & 63)) > 1 ||
               std::abs((p & 31) - (q & 31)) > 1;
    }
    std::printf("directx6 gpu%s: %d of %zu pixels differ, %d by more than a step\n", present ? "" : " (none here)",
                differ, software.size(), far);
    CHECK(far == 0);
}

} // namespace

static const test::Suite
    kSuite("common.unit.directx6",
           {
               {"formats", [](const std::filesystem::path &) { testFormats(); }},
               {"stencil", [](const std::filesystem::path &) { testStencil(x86::DirectX::DrawThreads::kOne); }},
               {"texture stages", [](const std::filesystem::path &) { testStages(x86::DirectX::DrawThreads::kOne); }},
               {"geometry", [](const std::filesystem::path &) { testGeometry(); }},
               {"extents", [](const std::filesystem::path &) { testExtents(); }},
               {"lights", [](const std::filesystem::path &) { testLights(); }},
               {"on the GPU", [](const std::filesystem::path &) { testOnGpu(); }},
           });
