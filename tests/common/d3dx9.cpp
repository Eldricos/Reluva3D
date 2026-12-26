// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// D3DX9's stand-in (docs/common/x86/d3dx9.md): the version check, the
// matrix helpers, projecting a point, and the information of texture
// files written here.
//
//   reluva-tests common.unit.d3dx9

#include "emulation/x86/directx/d3dx9.h"

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "image/dds.h"
#include "image/dxt.h"
#include "tests/support/test.h"

#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr const char *kDll = "d3dx9_27.dll";
using Matrix = std::array<float, 16>;

struct Program {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    x86::D3dx9 d3dx{process};

    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0xffffffffu;
        CHECK(!cpu.call(process.standIn(kDll, name), args, r));
        return r;
    }
    uint32_t matrix(const Matrix &m) {
        const uint32_t at = process.memory().alloc(64);
        for (uint32_t i = 0; i < 16; ++i)
            cpu.write32(at + 4 * i, std::bit_cast<uint32_t>(m[i]));
        return at;
    }
    uint32_t vector(float x, float y, float z) {
        const uint32_t at = process.memory().alloc(12);
        cpu.write32(at, std::bit_cast<uint32_t>(x));
        cpu.write32(at + 4, std::bit_cast<uint32_t>(y));
        cpu.write32(at + 8, std::bit_cast<uint32_t>(z));
        return at;
    }
    float at(uint32_t address, uint32_t i) const { return std::bit_cast<float>(cpu.read32(address + 4 * i)); }
    uint32_t bytes(const std::vector<uint8_t> &data) {
        const uint32_t at = process.memory().alloc(uint32_t(data.size()));
        for (uint32_t i = 0; i < data.size(); ++i)
            cpu.write8(at + i, data[i]);
        return at;
    }
};

uint32_t bits(float f) {
    return std::bit_cast<uint32_t>(f);
}

// Within a few of float's last places.
bool near(float a, float b) {
    const float d = a > b ? a - b : b - a;
    return d <= 1e-5f * (b > 1 || b < -1 ? (b > 0 ? b : -b) : 1);
}

void testVersion() {
    Program p;
    CHECK(p.call("D3DXCheckVersion", {32, 27}) == 1);
    CHECK(p.call("D3DXCheckVersion", {32, 26}) == 0 && p.call("D3DXCheckVersion", {31, 27}) == 0);
    CHECK(p.call("D3DXDebugMute", {1}) == 0 && p.call("D3DXDebugMute", {0}) == 1);
    x86::Cpu other{16u << 20};
    x86::Win32Process otherProcess{other};
    const x86::D3dx9 later{otherProcess, 31};
    uint32_t r = 0;
    CHECK(!other.call(otherProcess.standIn("d3dx9_31.dll", "D3DXCheckVersion"), {32, 31}, r) && r == 1);
}

void testMatrices() {
    Program p;
    const Matrix scale = {2, 0, 0, 0, 0, 4, 0, 0, 0, 0, 8, 0, 1, 2, 3, 1};
    const Matrix turn = {0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const uint32_t a = p.matrix(scale);
    const uint32_t b = p.matrix(turn);
    // Into its own first input: a row times the columns.
    CHECK(p.call("D3DXMatrixMultiply", {a, a, b}) == a);
    CHECK(p.at(a, 0) == 0 && p.at(a, 1) == 2 && p.at(a, 4) == -4 && p.at(a, 12) == -2 && p.at(a, 13) == 1);
    const uint32_t t = p.matrix({});
    CHECK(p.call("D3DXMatrixTranspose", {t, a}) == t && p.at(t, 3) == -2 && p.at(t, 1) == -4);

    // The inverse of the scale and move, and its determinant.
    const uint32_t s = p.matrix(scale);
    const uint32_t inv = p.matrix({});
    const uint32_t det = p.process.memory().alloc(4);
    CHECK(p.call("D3DXMatrixInverse", {inv, det, s}) == inv && p.at(det, 0) == 64);
    CHECK(p.at(inv, 0) == 0.5f && p.at(inv, 5) == 0.25f && p.at(inv, 10) == 0.125f);
    CHECK(p.at(inv, 12) == -0.5f && p.at(inv, 13) == -0.5f && p.at(inv, 14) == -0.375f && p.at(inv, 15) == 1);
    CHECK(p.call("D3DXMatrixInverse", {inv, 0, p.matrix({})}) == 0); // none for a determinant of 0

    // A camera at z -5 looking at the middle, up along y.
    const uint32_t look = p.matrix({});
    CHECK(p.call("D3DXMatrixLookAtLH", {look, p.vector(0, 0, -5), p.vector(0, 0, 0), p.vector(0, 1, 0)}) == look);
    CHECK(p.at(look, 0) == 1 && p.at(look, 5) == 1 && p.at(look, 10) == 1 && p.at(look, 14) == 5);

    const uint32_t ortho = p.matrix({});
    CHECK(p.call("D3DXMatrixOrthoLH", {ortho, bits(800), bits(600), bits(1), bits(101)}) == ortho);
    CHECK(near(p.at(ortho, 0), 2.0f / 800) && near(p.at(ortho, 10), 0.01f) && near(p.at(ortho, 14), -0.01f));
    const uint32_t persp = p.matrix({});
    CHECK(p.call("D3DXMatrixPerspectiveLH", {persp, bits(2), bits(2), bits(1), bits(10)}) == persp);
    CHECK(p.at(persp, 0) == 1 && near(p.at(persp, 10), 10.0f / 9) && p.at(persp, 11) == 1 &&
          near(p.at(persp, 14), -10.0f / 9) && p.at(persp, 15) == 0);
    const uint32_t fov = p.matrix({});
    CHECK(p.call("D3DXMatrixPerspectiveFovLH", {fov, bits(1.5707964f), bits(2), bits(1), bits(10)}) == fov);
    CHECK(near(p.at(fov, 5), 1) && near(p.at(fov, 0), 0.5f) && near(p.at(fov, 14), -10.0f / 9));

    // A point projected through them onto a viewport of 640 x 480 at (10, 20).
    const uint32_t viewport = p.process.memory().alloc(24);
    const std::array<uint32_t, 6> vp = {10, 20, 640, 480, bits(0), bits(1)};
    for (uint32_t i = 0; i < 6; ++i)
        p.cpu.write32(viewport + 4 * i, vp[i]);
    const uint32_t out = p.vector(0, 0, 0);
    CHECK(p.call("D3DXVec3Project", {out, p.vector(1, 1, 2), viewport, persp, look, 0}) == out);
    // Seen from z -5: (1, 1, 7), over w = 7.
    CHECK(near(p.at(out, 0), 10 + (1 + 1.0f / 7) * 320) && near(p.at(out, 1), 20 + (1 - 1.0f / 7) * 240));
    CHECK(near(p.at(out, 2), (7 * 10.0f / 9 - 10.0f / 9) / 7));
}

void testImageInfo() {
    Program p;
    const uint32_t info = p.process.memory().alloc(28);
    auto infoOf = [&](const std::vector<uint8_t> &file) {
        return p.call("D3DXGetImageInfoFromFileInMemory", {p.bytes(file), uint32_t(file.size()), info});
    };
    auto field = [&](uint32_t i) { return p.cpu.read32(info + 4 * i); };

    image::dds::Texture t;
    t.kind = image::dds::Kind::kCube, t.width = 4, t.height = 4, t.levels = 3, t.faceMask = 0x3f;
    t.format.flags = image::dds::PixelFormat::kFourCC, t.format.fourCC = image::kDxt5;
    CHECK(infoOf(image::dds::write(t, std::vector<uint8_t>(6 * 3 * 16))) == 0);
    CHECK(field(0) == 4 && field(1) == 4 && field(2) == 1 && field(3) == 3 && field(4) == image::kDxt5);
    CHECK(field(5) == 5 && field(6) == 4); // D3DRTYPE_CUBETEXTURE, D3DXIFF_DDS

    t.kind = image::dds::Kind::kVolume, t.depth = 4, t.levels = 1, t.faceMask = 0;
    t.format.flags = image::dds::PixelFormat::kRgb | image::dds::PixelFormat::kAlphaPixels;
    t.format.bits = 32, t.format.r = 0xff0000, t.format.g = 0xff00, t.format.b = 0xff, t.format.a = 0xff000000u;
    CHECK(infoOf(image::dds::write(t, std::vector<uint8_t>(4 * 4 * 4 * 4))) == 0);
    CHECK(field(2) == 4 && field(4) == 21 && field(5) == 4); // A8R8G8B8, D3DRTYPE_VOLUMETEXTURE

    // A TGA of 32 bits with 8 of alpha, and one of 24.
    std::vector<uint8_t> tga(18 + 3 * 2 * 4, 0);
    tga[2] = 2, tga[12] = 3, tga[14] = 2, tga[16] = 32, tga[17] = 8;
    CHECK(infoOf(tga) == 0 && field(0) == 3 && field(1) == 2 && field(4) == 21 && field(5) == 3 && field(6) == 2);
    tga[16] = 24, tga[17] = 0;
    CHECK(infoOf(tga) == 0 && field(4) == 20);

    CHECK(infoOf(std::vector<uint8_t>(40, 0x55)) == 0x88760b59u); // D3DXERR_INVALIDDATA
    CHECK(p.call("D3DXGetImageInfoFromFileInMemory", {0, 10, info}) == 0x8876086cu);
}

} // namespace

static const test::Suite kSuite("common.unit.d3dx9",
                                {
                                    {"version", [](const std::filesystem::path &) { testVersion(); }},
                                    {"matrices", [](const std::filesystem::path &) { testMatrices(); }},
                                    {"image information", [](const std::filesystem::path &) { testImageInfo(); }},
                                });
