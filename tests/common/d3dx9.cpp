// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// D3DX9's stand-in (docs/common/x86/d3dx9.md): the version check, the
// matrix helpers, projecting a point, the information of texture files
// written here, textures made from them, filled, filtered and saved
// through Direct3D 9's recording device, and effects read from text
// written here.
//
//   reluva-tests common.unit.d3dx9

#include "emulation/x86/directx/d3dx9.h"

#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/d3d9.h"
#include "emulation/x86/win32.h"
#include "image/dds.h"
#include "image/dxt.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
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

// A program with a Direct3D 9 device, and D3DX telling it of effects.
struct DeviceProgram : test::ComProgram {
    x86::Direct3d9 d3d{process};
    x86::D3dx9 d3dx{process, 27, &d3d};
    uint32_t device = 0;

    DeviceProgram() {
        process.screenBits = 32;
        uint32_t direct3d = 0;
        CHECK(!cpu.call(process.standIn("d3d9.dll", "Direct3DCreate9"), {32}, direct3d));
        const uint32_t params = memory(56);
        const uint32_t words[14] = {64, 64, 0, 1, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0};
        for (uint32_t i = 0; i < 14; ++i)
            cpu.write32(params + 4 * i, words[i]);
        const uint32_t made = memory(4);
        CHECK(test::ComProgram::call(direct3d, "CreateDevice", {0, 1, 0, 0x40, params, made}) == 0);
        device = cpu.read32(made);
    }
    uint32_t d3dxCall(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0xffffffffu;
        CHECK(!cpu.call(process.standIn(kDll, name), args, r));
        return r;
    }
    uint32_t bytes(const std::vector<uint8_t> &data) {
        const uint32_t at = memory(uint32_t(data.size()) + 1);
        for (uint32_t i = 0; i < data.size(); ++i)
            cpu.write8(at + i, data[i]);
        return at;
    }
    uint32_t text(const std::string &s) { return bytes(std::vector<uint8_t>(s.begin(), s.end())); }
    uint32_t read(uint32_t at) const { return cpu.read32(at); }
    // A level's texel (A8R8G8B8, X8R8G8B8), locked and unlocked; a cube's face as `face`.
    uint32_t texel(uint32_t texture, uint32_t level, uint32_t x, uint32_t y, int face = -1) {
        const uint32_t locked = memory(8);
        if (face >= 0)
            CHECK(call(texture, "LockRect", {uint32_t(face), level, locked, 0, 0x10}) == 0);
        else
            CHECK(call(texture, "LockRect", {level, locked, 0, 0x10}) == 0);
        const uint32_t v = read(read(locked + 4) + y * read(locked) + 4 * x);
        if (face >= 0)
            CHECK(call(texture, "UnlockRect", {uint32_t(face), level}) == 0);
        else
            CHECK(call(texture, "UnlockRect", {level}) == 0);
        return v;
    }
};

// A DDS file of A8R8G8B8 texels, as given.
std::vector<uint8_t> argbFile(uint32_t w, uint32_t h, const std::vector<uint32_t> &texels, uint32_t levels = 1) {
    image::dds::Texture t;
    t.width = w, t.height = h, t.levels = levels;
    t.format.flags = image::dds::PixelFormat::kRgb | image::dds::PixelFormat::kAlphaPixels;
    t.format.bits = 32, t.format.r = 0xff0000, t.format.g = 0xff00, t.format.b = 0xff, t.format.a = 0xff000000u;
    std::vector<uint8_t> pixels;
    for (uint32_t v : texels)
        for (int b = 0; b < 4; ++b)
            pixels.push_back(uint8_t(v >> (8 * b)));
    return image::dds::write(t, pixels);
}

void testTexturesFromFiles() {
    DeviceProgram p;
    const uint32_t out = p.memory(4);
    // 4 x 4, one level in the file: the full chain made, its smaller levels by the box filter.
    std::vector<uint32_t> texels(16, 0xff000000u);
    texels[0] = 0xff400000u, texels[1] = 0xff800000u, texels[4] = 0xffc00000u, texels[5] = 0xff000000u;
    const std::vector<uint8_t> file = argbFile(4, 4, texels);
    CHECK(p.d3dxCall("D3DXCreateTextureFromFileInMemory", {p.device, p.bytes(file), uint32_t(file.size()), out}) == 0);
    const uint32_t texture = p.read(out);
    CHECK(p.call(texture, "GetLevelCount", {}) == 3);
    CHECK(p.texel(texture, 0, 1, 0) == 0xff800000u && p.texel(texture, 0, 0, 1) == 0xffc00000u);
    CHECK(p.texel(texture, 1, 0, 0) == 0xff600000u); // (0x40 + 0x80 + 0xc0 + 0) / 4
    CHECK(p.d3dx.totals().texturesFromFiles == 1 && p.d3d.totals().textures == 1);

    // As the file has it: its levels, DXT5's blocks unchanged, and the
    // image's information (Star Trek: Legacy's call, 0x5664dd).
    image::dds::Texture dxt;
    dxt.width = 8, dxt.height = 8, dxt.levels = 2;
    dxt.format.flags = image::dds::PixelFormat::kFourCC, dxt.format.fourCC = image::kDxt5;
    std::vector<uint8_t> blocks(5 * 16);
    for (size_t i = 0; i < blocks.size(); ++i)
        blocks[i] = uint8_t(i * 7 + 1);
    const std::vector<uint8_t> dxtFile = image::dds::write(dxt, blocks);
    const uint32_t info = p.memory(28);
    CHECK(p.d3dxCall("D3DXCreateTextureFromFileInMemoryEx",
                     {p.device, p.bytes(dxtFile), uint32_t(dxtFile.size()), 0xffffffffu, 0xffffffffu, 0xfffffffdu, 0, 0,
                      1, 0xffffffffu, 0xffffffffu, 0, info, 0, out}) == 0);
    const uint32_t compressed = p.read(out);
    CHECK(p.call(compressed, "GetLevelCount", {}) == 2 && p.read(info) == 8 && p.read(info + 16) == image::kDxt5);
    const uint32_t locked = p.memory(8);
    CHECK(p.call(compressed, "LockRect", {1, locked, 0, 0}) == 0);
    CHECK(p.cpu.read8(p.read(locked + 4)) == blocks[64] && p.cpu.read8(p.read(locked + 4) + 15) == blocks[79]);
    CHECK(p.call(compressed, "UnlockRect", {1}) == 0);

    // A TGA of 3 x 2, bottom row first: rounded up to 4 x 2 by default, kept with D3DX_DEFAULT_NONPOW2.
    std::vector<uint8_t> tga(18, 0);
    tga[2] = 2, tga[12] = 3, tga[14] = 2, tga[16] = 24;
    for (int i = 0; i < 6; ++i)
        tga.insert(tga.end(), {uint8_t(i), uint8_t(0x10 * i), 0xff});
    CHECK(p.d3dxCall("D3DXCreateTextureFromFileInMemoryEx",
                     {p.device, p.bytes(tga), uint32_t(tga.size()), 0xfffffffeu, 0xfffffffeu, 1, 0, 0, 1, 0xffffffffu,
                      0xffffffffu, 0, 0, 0, out}) == 0);
    CHECK(p.texel(p.read(out), 0, 0, 0) == 0xffff3003u); // the top row, the file's second
    CHECK(p.d3dxCall("D3DXCreateTextureFromFileInMemory", {p.device, p.bytes(tga), uint32_t(tga.size()), out}) == 0);
    const uint32_t desc = p.memory(32);
    CHECK(p.call(p.read(out), "GetLevelDesc", {0, desc}) == 0 && p.read(desc + 24) == 4 && p.read(desc + 28) == 2);

    // A cube, from a file of its six faces.
    image::dds::Texture cube;
    cube.kind = image::dds::Kind::kCube, cube.width = cube.height = 2, cube.levels = 1, cube.faceMask = 0x3f;
    cube.format = image::dds::PixelFormat{image::dds::PixelFormat::kRgb | image::dds::PixelFormat::kAlphaPixels,
                                          0,
                                          32,
                                          0xff0000,
                                          0xff00,
                                          0xff,
                                          0xff000000u};
    std::vector<uint8_t> faces;
    for (uint8_t f = 0; f < 6; ++f)
        for (int i = 0; i < 4; ++i)
            faces.insert(faces.end(), {f, 0, 0, 0xff});
    const std::vector<uint8_t> cubeFile = image::dds::write(cube, faces);
    CHECK(p.d3dxCall("D3DXCreateCubeTextureFromFileInMemory",
                     {p.device, p.bytes(cubeFile), uint32_t(cubeFile.size()), out}) == 0);
    CHECK(p.texel(p.read(out), 0, 1, 1, 4) == 0xff000004u);
    // A picture isn't a cube; bytes that aren't a file aren't read.
    CHECK(p.d3dxCall("D3DXCreateCubeTextureFromFileInMemory", {p.device, p.bytes(file), uint32_t(file.size()), out}) ==
          0x88760b59u);
    CHECK(p.d3dxCall("D3DXCreateTextureFromFileInMemory", {p.device, p.bytes({1, 2, 3}), 3, out}) == 0x88760b59u);
}

void testFillFilterSave(const std::filesystem::path &tmp) {
    DeviceProgram p;
    // The program's fill: the texel's centre as red and green, its size as blue.
    p.process.provideStdcall("test.dll", "Fill", 4, [](x86::Cpu &c) {
        const auto at = [&](uint32_t a, uint32_t i) { return std::bit_cast<float>(c.read32(a + 4 * i)); };
        c.write32(c.arg(0), std::bit_cast<uint32_t>((at(c.arg(1), 0) + 1) / 2));
        c.write32(c.arg(0) + 4, std::bit_cast<uint32_t>((at(c.arg(1), 1) + 1) / 2));
        c.write32(c.arg(0) + 8, std::bit_cast<uint32_t>(at(c.arg(2), 0)));
        c.write32(c.arg(0) + 12, c.read32(c.arg(3)));
        return 0u;
    });
    const uint32_t fill = p.process.standIn("test.dll", "Fill");
    const uint32_t alpha = p.memory(4);
    p.cpu.write32(alpha, std::bit_cast<uint32_t>(1.0f));
    const uint32_t out = p.memory(4);
    CHECK(p.call(p.device, "CreateTexture", {4, 4, 0, 0, 21, 1, out, 0}) == 0);
    const uint32_t texture = p.read(out);
    CHECK(p.d3dxCall("D3DXFillTexture", {texture, fill, alpha}) == 0);
    // (1, 2): its centre (0.375, 0.625), its size 0.25; the 1 x 1 level's centre (0.5, 0.5).
    CHECK(p.texel(texture, 0, 1, 2) == (0xffu << 24 | 175u << 16 | 207u << 8 | 64u));
    CHECK(p.texel(texture, 2, 0, 0) == (0xffu << 24 | 191u << 16 | 191u << 8 | 255u));
    CHECK(p.d3dx.totals().fills == 1);

    // A cube's texels are directions: -X's x is -1, +Y's y 1.
    CHECK(p.d3dxCall("D3DXCreateCubeTexture", {p.device, 2, 1, 0, 21, 1, out}) == 0);
    const uint32_t cube = p.read(out);
    CHECK(p.d3dxCall("D3DXFillCubeTexture", {cube, fill, alpha}) == 0);
    CHECK((p.texel(cube, 0, 0, 0, 1) >> 16 & 0xff) == 0 && (p.texel(cube, 0, 0, 0, 2) >> 8 & 0xff) == 255);
    // +Z's (s, t) across and down: (1, 0) is (0.5, 0.5, 1), (0, 1) (-0.5, -0.5, 1).
    CHECK((p.texel(cube, 0, 1, 0, 4) >> 8 & 0xffff) == 0xbfbf && (p.texel(cube, 0, 0, 1, 4) >> 8 & 0xffff) == 0x4040);
    CHECK(p.d3dxCall("D3DXFillTexture", {cube, fill, alpha}) == 0x8876086cu); // not a 2D texture

    // A volume: D3DX_DEFAULT's levels the full chain.
    CHECK(p.d3dxCall("D3DXCreateVolumeTexture", {p.device, 4, 2, 2, 0xffffffffu, 0, 21, 1, out}) == 0);
    const uint32_t volume = p.read(out);
    CHECK(p.call(volume, "GetLevelCount", {}) == 3);
    CHECK(p.d3dxCall("D3DXFillVolumeTexture", {volume, fill, alpha}) == 0);

    // Filtering puts each level below the one asked for as the box filter makes it.
    const uint32_t locked = p.memory(8);
    CHECK(p.call(texture, "LockRect", {0, locked, 0, 0}) == 0);
    for (uint32_t y = 0; y < 4; ++y)
        for (uint32_t x = 0; x < 4; ++x)
            p.cpu.write32(p.read(locked + 4) + y * p.read(locked) + 4 * x, 0xff000000u | (x * 0x40 + y));
    CHECK(p.call(texture, "UnlockRect", {0}) == 0);
    CHECK(p.d3dxCall("D3DXFilterTexture", {texture, 0, 0, 0x80004}) == 0); // BOX | DITHER, as the game asks (0x59be73)
    CHECK(p.texel(texture, 1, 1, 0) == 0xff0000a1u);                       // (0x80 + 0xc0) / 2 + (0 + 1) / 2, rounded
    CHECK(p.texel(texture, 2, 0, 0) == 0xff000062u);

    // DXT5 filled: each block's colours and alpha made by the encoder,
    // read back near what was asked.
    CHECK(p.call(p.device, "CreateTexture", {8, 8, 1, 0, image::kDxt5, 1, out, 0}) == 0);
    const uint32_t dxt = p.read(out);
    p.cpu.write32(alpha, std::bit_cast<uint32_t>(0.5f));
    CHECK(p.d3dxCall("D3DXFillTexture", {dxt, fill, alpha}) == 0);
    CHECK(p.call(dxt, "LockRect", {0, locked, 0, 0}) == 0);
    uint32_t pixels[16];
    image::decodeDxtBlock(image::kDxt5, p.cpu.memory().data() + p.read(locked + 4), pixels);
    CHECK(p.call(dxt, "UnlockRect", {0}) == 0);
    const uint32_t first = pixels[0];
    CHECK((first >> 24) >= 0x7e && (first >> 24) <= 0x81);                       // alpha 0.5
    CHECK((first >> 16 & 0xff) >= 0x84 && (first >> 16 & 0xff) <= 0x8c);         // red (0.0625 + 1) / 2
    CHECK((pixels[15] >> 8 & 0xff) >= 0xb3 && (pixels[15] >> 8 & 0xff) <= 0xbb); // green (0.4375 + 1) / 2

    // Saved as a DDS file of its levels, where the program's path leads.
    std::filesystem::create_directories(tmp);
    p.process.mapPath = [tmp](const std::string &path, bool) {
        return std::optional(tmp / path.substr(path.find_last_of('\\') + 1));
    };
    CHECK(p.d3dxCall("D3DXSaveTextureToFileA", {p.text("C:\\saved.dds"), 4, texture, 0}) == 0);
    std::ifstream in(tmp / "saved.dds", std::ios::binary);
    const std::vector<uint8_t> saved{std::istreambuf_iterator<char>(in), {}};
    image::dds::Texture read;
    CHECK(!image::dds::read(saved, read));
    CHECK(read.width == 4 && read.height == 4 && read.levels == 3 && read.format.bits == 32);
    std::vector<uint8_t> rgba;
    CHECK(!image::dds::decode(saved, read, 0, 1, rgba) && rgba.size() == 16 && rgba[4 * 1 + 2] == 0xa1);
    CHECK(p.d3dxCall("D3DXSaveTextureToFileA", {p.text("C:\\saved.bmp"), 0, texture, 0}) == 0x8876086cu);
    CHECK(p.d3dx.totals().texturesSaved == 1);
}

// The effect the test reads: a parameter of each kind the game's have,
// an include, a macro given, techniques with annotations.
constexpr const char *kEffect = R"(
#include "Common.fxh"
float4x4 g_mWorld : World;
int g_iLights : LightCount = 2;
float4 g_vColours[3] : Colours;
struct Light { float3 position; float4 colour; };
Light g_lights[2];
texture g_tDiffuse : DiffuseMap <string Name = "diffuse.dds";>;
float4 Shade() : COLOR { return g_vColours[0] * SCALE; }
technique Best <int Quality = QUALITY;> {
    pass First { PixelShader = compile ps_2_b Shade(); }
    pass Second { ZEnable = false; }
}
technique TooNew { pass P0 { PixelShader = compile ps_4_0 Shade(); } }
)";

void testEffects() {
    DeviceProgram p;
    // The program's ID3DXInclude: Open and Close, without IUnknown's.
    const std::string common = "#define SCALE 2\nfloat g_fTime : Time;\n";
    const uint32_t commonText = p.text(common);
    p.process.provideStdcall("test.dll", "Open", 6, [&](x86::Cpu &c) -> uint32_t {
        if (c.string(c.arg(2)) != "Common.fxh")
            return 0x80004005u;
        c.write32(c.arg(4), commonText);
        c.write32(c.arg(5), uint32_t(common.size()));
        return 0;
    });
    uint32_t closed = 0;
    p.process.provideStdcall("test.dll", "Close", 2, [&](x86::Cpu &c) {
        closed = c.arg(1);
        return 0u;
    });
    const uint32_t vtable = p.memory(8);
    p.cpu.write32(vtable, p.process.standIn("test.dll", "Open"));
    p.cpu.write32(vtable + 4, p.process.standIn("test.dll", "Close"));
    const uint32_t include = p.memory(4);
    p.cpu.write32(include, vtable);
    const uint32_t defines = p.memory(16); // QUALITY 3, then the end
    p.cpu.write32(defines, p.text("QUALITY"));
    p.cpu.write32(defines + 4, p.text("3"));

    const uint32_t out = p.memory(4);
    const uint32_t errors = p.memory(4);
    const std::string text = kEffect;
    CHECK(p.d3dxCall("D3DXCreateEffect",
                     {p.device, p.text(text), uint32_t(text.size()), defines, include, 0, 0, out, errors}) == 0);
    CHECK(closed == commonText && p.read(errors) == 0);
    const uint32_t effect = p.read(out);
    CHECK(p.interfaceOf(effect) == "ID3DXEffect");
    const uint32_t desc = p.memory(44);
    CHECK(p.call(effect, "GetDesc", {desc}) == 0 && p.read(desc + 4) == 6 && p.read(desc + 8) == 2 &&
          p.read(desc + 12) == 1);

    // Parameters by name, semantic (ignoring case) and path, and their descriptions.
    const uint32_t world = p.call(effect, "GetParameterByName", {0, p.text("g_mWorld")});
    CHECK(world != 0 && p.call(effect, "GetParameterBySemantic", {0, p.text("WORLD")}) == world);
    CHECK(p.call(effect, "GetParameterDesc", {world, desc}) == 0);
    CHECK(p.cpu.string(p.read(desc)) == "g_mWorld" && p.cpu.string(p.read(desc + 4)) == "World");
    CHECK(p.read(desc + 8) == 3 && p.read(desc + 12) == 3 && p.read(desc + 16) == 4 && p.read(desc + 40) == 64);
    CHECK(p.call(effect, "GetParameter", {0, 0}) == p.call(effect, "GetParameterByName", {0, p.text("g_fTime")}));
    const uint32_t colour = p.call(effect, "GetParameterByName", {0, p.text("g_lights[1].colour")});
    CHECK(colour != 0 && p.call(effect, "GetParameterByName", {0, p.text("g_lights[2]")}) == 0);
    const uint32_t lights = p.call(effect, "GetParameterByName", {0, p.text("g_lights")});
    CHECK(p.call(effect, "GetParameterByName",
                 {p.call(effect, "GetParameterElement", {lights, 1}), p.text("colour")}) == colour);

    // Values: a matrix back as it went in; an int set by a float; an
    // array of vectors; the starting value; by a name in place of a handle.
    const uint32_t matrix = p.memory(64);
    for (uint32_t i = 0; i < 16; ++i)
        p.cpu.write32(matrix + 4 * i, std::bit_cast<uint32_t>(float(i) * 0.5f));
    CHECK(p.call(effect, "SetMatrix", {world, matrix}) == 0);
    const uint32_t back = p.memory(64);
    CHECK(p.call(effect, "GetMatrix", {world, back}) == 0 && std::bit_cast<float>(p.read(back + 4 * 13)) == 6.5f);
    CHECK(p.call(effect, "GetMatrixTranspose", {world, back}) == 0 &&
          std::bit_cast<float>(p.read(back + 4 * 13)) == 3.5f);
    const uint32_t value = p.memory(64);
    CHECK(p.call(effect, "GetInt", {p.text("g_iLights"), value}) == 0 && p.read(value) == 2);
    CHECK(p.call(effect, "SetFloat", {p.text("g_iLights"), std::bit_cast<uint32_t>(5.75f)}) == 0);
    CHECK(p.call(effect, "GetInt", {p.text("g_iLights"), value}) == 0 && p.read(value) == 5);
    CHECK(p.call(effect, "SetVectorArray", {p.text("g_vColours"), matrix, 3}) == 0);
    CHECK(p.call(effect, "GetVectorArray", {p.text("g_vColours"), back, 3}) == 0);
    CHECK(std::bit_cast<float>(p.read(back + 4 * 9)) == 4.5f);
    CHECK(p.call(effect, "SetVectorArray", {p.text("g_vColours"), matrix, 4}) == 0x8876086cu); // more than it has
    CHECK(p.call(effect, "SetValue", {colour, matrix, 16}) == 0 && p.call(effect, "GetValue", {colour, back, 16}) == 0);
    CHECK(p.read(back + 12) == p.read(matrix + 12));
    CHECK(p.call(effect, "GetFloat", {p.text("g_nothing"), value}) == 0x8876086cu);

    // Textures: kept, and given back with a reference added.
    CHECK(p.call(p.device, "CreateTexture", {4, 4, 1, 0, 21, 1, out, 0}) == 0);
    const uint32_t texture = p.read(out);
    CHECK(p.call(effect, "SetTexture", {p.text("g_tDiffuse"), texture}) == 0);
    CHECK(p.call(effect, "GetTexture", {p.text("g_tDiffuse"), value}) == 0 && p.read(value) == texture);
    CHECK(p.call(texture, "Release", {}) == 1);
    const uint32_t name = p.call(effect, "GetAnnotationByName", {p.text("g_tDiffuse"), p.text("Name")});
    CHECK(p.call(effect, "GetString", {name, value}) == 0 && p.cpu.string(p.read(value)) == "diffuse.dds");

    // Techniques: their annotations, which validate, and their passes begun and ended on the device.
    const uint32_t best = p.call(effect, "GetTechniqueByName", {p.text("Best")});
    const uint32_t quality = p.call(effect, "GetAnnotationByName", {best, p.text("Quality")});
    CHECK(p.call(effect, "GetInt", {quality, value}) == 0 && p.read(value) == 3);
    CHECK(p.call(effect, "GetTechniqueDesc", {best, desc}) == 0 && p.read(desc + 4) == 2 && p.read(desc + 8) == 1);
    const uint32_t tooNew = p.call(effect, "GetTechnique", {1});
    CHECK(p.call(effect, "ValidateTechnique", {best}) == 0 && p.call(effect, "ValidateTechnique", {tooNew}) != 0);
    CHECK(p.call(effect, "FindNextValidTechnique", {0, value}) == 0 && p.read(value) == best);
    CHECK(p.call(effect, "FindNextValidTechnique", {best, value}) == 0 && p.read(value) == 0);
    CHECK(p.call(effect, "GetPassDesc", {p.call(effect, "GetPass", {best, 1}), desc}) == 0);
    CHECK(p.cpu.string(p.read(desc)) == "Second");
    CHECK(p.call(effect, "Begin", {value, 0}) == 0x8876086cu); // no technique set
    CHECK(p.call(effect, "SetTechnique", {p.text("Best")}) == 0 && p.call(effect, "GetCurrentTechnique", {}) == best);
    CHECK(p.call(effect, "Begin", {value, 0}) == 0 && p.read(value) == 2);
    CHECK(p.call(effect, "BeginPass", {2}) == 0x8876086cu);
    CHECK(p.call(effect, "BeginPass", {0}) == 0 && p.call(effect, "EndPass", {}) == 0);
    CHECK(p.call(effect, "End", {}) == 0);
    std::vector<std::string> told;
    for (const x86::Direct3d9::Call &c : p.d3d.frame().calls)
        if (c.method.rfind("ID3DXEffect::", 0) == 0)
            told.push_back(c.method + " " + c.text);
    CHECK(told.size() == 4 && told[0] == "ID3DXEffect::Begin effect 1: Best");
    CHECK(told.size() == 4 && told[1] == "ID3DXEffect::BeginPass effect 1: Best.First");
    CHECK(p.d3dx.totals().effects == 1 && p.d3dx.totals().passesBegun == 1);

    // Text that isn't an effect: an error, and why in the buffer.
    const std::string bad = "float a;\nwidget b;\n";
    CHECK(p.d3dxCall("D3DXCreateEffect", {p.device, p.text(bad), uint32_t(bad.size()), 0, 0, 0, 0, out, errors}) ==
          0x80004005u);
    const uint32_t buffer = p.read(errors);
    CHECK(buffer != 0 && p.read(out) == 0);
    CHECK(p.cpu.string(p.call(buffer, "GetBufferPointer", {})).find("line 2") != std::string::npos);
    CHECK(p.call(buffer, "Release", {}) == 0 && p.d3dx.totals().effectsFailed == 1);
}

} // namespace

static const test::Suite
    kSuite("common.unit.d3dx9",
           {
               {"version", [](const std::filesystem::path &) { testVersion(); }},
               {"matrices", [](const std::filesystem::path &) { testMatrices(); }},
               {"image information", [](const std::filesystem::path &) { testImageInfo(); }},
               {"textures from files", [](const std::filesystem::path &) { testTexturesFromFiles(); }},
               {"fill, filter and save", [](const std::filesystem::path &tmp) { testFillFilterSave(tmp); }},
               {"effects", [](const std::filesystem::path &) { testEffects(); }},
           });
