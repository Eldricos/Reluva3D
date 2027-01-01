// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A Voodoo as DirectDraw's second device (DirectX::offerVoodoo), as a
// program meets it: listed past the primary display, made by its GUID,
// telling of its card and modes, and drawing with the board's pipeline.
//
//   reluva-tests common.unit.voodoo_device

#include "emulation/x86/directx/directx.h"
#include "emulation/x86/media_libraries.h"
#include "graphics/glide/pipeline.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <functional>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

constexpr int kWidth = 64;
constexpr int kHeight = 48;
const char *const kIidDirectDraw7 = "{15e65ec0-3b9c-11d2-b92f-00609797ea5b}";
const char *const kIidDirect3D7 = "{f5049e77-4861-11d2-a407-00a0c90629a8}";
const char *const kHal = "{84e63de0-46aa-11cf-816f-0000c020156e}";

uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

// A Voodoo2 of 12 MB, as the voodoo_device setting offers it.
glide::Board voodoo2() {
    glide::Board board = glide::voodoo2Board();
    board.frameBufferMemory = 4u << 20;
    board.tmuMemory = 4u << 20;
    return board;
}

struct Program : test::ComProgram {
    x86::MediaLibraries media{process, x86::MediaLibraries::Machine{}};
    uint32_t out = memory(4);
    uint32_t dd = 0;

    Program() {
        media.directX().drawThreads = x86::DirectX::DrawThreads::kOne;
        media.directX().modes = {{640, 480, 16}, {640, 480, 32}, {800, 600, 16}, {1024, 768, 16}};
    }
    // A callback of `args` arguments named `name`, answering 1 (go on).
    uint32_t callback(const std::string &name, int args, std::function<void(x86::Cpu &)> told) {
        process.provideStdcall("test", name, args, [told = std::move(told)](x86::Cpu &c) {
            told(c);
            return 1u;
        });
        return process.provided("test", name);
    }
    // The devices DirectDrawEnumerateA lists: each one's GUID (empty for
    // the primary's), description and name.
    std::vector<std::array<std::string, 3>> listed(const char *function = "DirectDrawEnumerateA") {
        std::vector<std::array<std::string, 3>> all;
        const bool wide = std::string(function).back() == 'W';
        const auto text = [&](x86::Cpu &c, uint32_t at) {
            std::string s;
            for (uint32_t i = 0;; ++i) {
                const uint32_t ch = wide ? c.read16(at + 2 * i) : c.read8(at + i);
                if (!ch)
                    return s;
                s += char(ch);
            }
        };
        const uint32_t told = callback(std::string("listed") + function, 4, [&](x86::Cpu &c) {
            all.push_back({c.arg(0) ? x86::ComHost::guid(c, c.arg(0)) : "", text(c, c.arg(1)), text(c, c.arg(2))});
        });
        uint32_t r = 1;
        const bool ex = std::string(function).find("Ex") != std::string::npos;
        std::vector<uint32_t> args{told, 0};
        if (ex)
            args.push_back(0);
        CHECK(!cpu.call(process.provided("DDRAW.dll", function), args, r) && r == 0);
        return all;
    }
    // A DirectDraw 7 made on the device of `guid`, the primary's if empty.
    void create(const std::string &guid) {
        uint32_t r = 1;
        CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreateEx"),
                        {guid.empty() ? 0 : this->guid(guid), out, this->guid(kIidDirectDraw7), 0}, r) &&
              r == 0);
        dd = cpu.read32(out);
    }
    // The device identifier's PCI vendor and device.
    std::pair<uint32_t, uint32_t> pci() {
        const uint32_t ident = memory(1072);
        CHECK(call(dd, "GetDeviceIdentifier", {ident, 0}) == 0);
        return {cpu.read32(ident + 1032), cpu.read32(ident + 1036)};
    }
    std::vector<std::array<uint32_t, 3>> modes() {
        std::vector<std::array<uint32_t, 3>> all;
        const uint32_t told = callback("mode" + std::to_string(cpu.read32(out)), 2, [&](x86::Cpu &c) {
            all.push_back({c.read32(c.arg(0) + 12), c.read32(c.arg(0) + 8), c.read32(c.arg(0) + 84)});
        });
        CHECK(call(dd, "EnumDisplayModes", {0, 0, 0, told}) == 0);
        return all;
    }
};

// Not listed unless offered; then listed second, with a GUID of its own,
// in every form of the enumeration, and only for the two boards that
// were a second device.
void testListed() {
    Program plain;
    CHECK(plain.listed().size() == 1);
    plain.media.directX().offerVoodoo(glide::voodoo3Board());
    CHECK(plain.listed().size() == 1);

    Program p;
    p.media.directX().offerVoodoo(voodoo2());
    for (const char *f :
         {"DirectDrawEnumerateA", "DirectDrawEnumerateW", "DirectDrawEnumerateExA", "DirectDrawEnumerateExW"}) {
        const auto all = p.listed(f);
        CHECK(all.size() == 2);
        CHECK(all[0][0].empty() && all[0][1] == "Primary Display Driver" && all[0][2] == "display");
        CHECK(!all[1][0].empty() && all[1][1] == "3dfx Voodoo2" && all[1][2] == "3dfxvoodoo");
    }
    Program v1;
    v1.media.directX().offerVoodoo(glide::voodoo1Board());
    CHECK(v1.listed()[1][1] == "3dfx Voodoo Graphics");
}

// Made by its GUID, it tells of the Voodoo2 and its 16-bit modes that fit
// its frame buffer; the primary's made after tells of the primary's card
// again.
void testCreated() {
    Program p;
    p.media.directX().offerVoodoo(voodoo2());
    const std::string guid = p.listed()[1][0];
    p.create("");
    const auto primary = p.pci();
    CHECK(primary.first != 0x121a);
    CHECK(p.modes().size() == 4);

    p.create(guid);
    CHECK(p.pci().first == 0x121a && p.pci().second == 0x0002);
    const uint32_t caps = p.memory(16);
    const uint32_t total = p.memory(4);
    p.cpu.write32(caps, 0x4000); // VIDEOMEMORY
    CHECK(p.call(p.dd, "GetAvailableVidMem", {caps, total, 0}) == 0 && p.cpu.read32(total) == 12u << 20);
    const auto modes = p.modes();
    CHECK(modes.size() == 2);
    for (const auto &m : modes)
        CHECK(m[2] == 16 && m[0] <= 800);
    CHECK(p.call(p.dd, "SetCooperativeLevel", {0, 0x11}) == 0);
    CHECK(p.call(p.dd, "SetDisplayMode", {640, 480, 32, 0, 0}) != 0);
    CHECK(p.call(p.dd, "SetDisplayMode", {1024, 768, 16, 0, 0}) != 0);
    CHECK(p.call(p.dd, "SetDisplayMode", {800, 600, 16, 0, 0}) == 0);

    p.create("");
    CHECK(p.pci() == primary);
    CHECK(p.modes().size() == 4);
}

// A 5:6:5 surface of `caps`, or a 16-bit Z buffer.
uint32_t surface(Program &p, uint32_t caps) {
    const uint32_t desc = p.memory(124);
    p.cpu.write32(desc, 124);
    p.cpu.write32(desc + 4, 0x1 | 0x2 | 0x4 | 0x1000); // CAPS, HEIGHT, WIDTH, PIXELFORMAT
    p.cpu.write32(desc + 8, kHeight);
    p.cpu.write32(desc + 12, kWidth);
    const bool z = caps & 0x20000;
    const uint32_t format[6] = {32, z ? 0x400u : 0x40u, 0, 16, z ? 0xffffu : 0xf800u, z ? 0u : 0x07e0u};
    for (uint32_t i = 0; i < 6; ++i)
        p.cpu.write32(desc + 72 + 4 * i, format[i]);
    if (!z)
        p.cpu.write32(desc + 96, 0x001f);
    p.cpu.write32(desc + 104, caps);
    CHECK(p.call(p.dd, "CreateSurface", {desc, p.out, 0}) == 0);
    return p.cpu.read32(p.out);
}

std::vector<uint16_t> pixels(Program &p, uint32_t from) {
    const uint32_t desc = p.memory(124);
    p.cpu.write32(desc, 124);
    CHECK(p.call(from, "Lock", {0, desc, 1, 0}) == 0);
    const uint32_t at = p.cpu.read32(desc + 36);
    const uint32_t pitch = p.cpu.read32(desc + 16);
    std::vector<uint16_t> all;
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x)
            all.push_back(p.cpu.read16(at + y * pitch + 2 * x));
    CHECK(p.call(from, "Unlock", {0}) == 0);
    return all;
}

struct Corner {
    float x;
    float y;
    float z;
    uint32_t color; // 0xAARRGGBB
};

// A triangle list of D3DFVF_XYZRHW | D3DFVF_DIFFUSE.
void triangle(Program &p, uint32_t device, const std::array<Corner, 3> &corners) {
    const uint32_t verts = p.memory(3 * 20);
    for (uint32_t i = 0; i < 3; ++i) {
        const uint32_t words[] = {bits(corners[i].x), bits(corners[i].y), bits(corners[i].z), bits(1.0f),
                                  corners[i].color};
        for (uint32_t w = 0; w < 5; ++w)
            p.cpu.write32(verts + 20 * i + 4 * w, words[w]);
    }
    CHECK(p.call(device, "DrawPrimitive", {4, 0x44, verts, 3, 0}) == 0);
}

// The pipeline drawing the same, where Direct3D's pixel centres are on
// whole numbers and Glide's at halves.
void triangle(glide::Pipeline &pipe, const std::array<Corner, 3> &corners) {
    std::array<glide::Vertex, 3> v;
    for (size_t i = 0; i < 3; ++i) {
        v[i].x = corners[i].x + 0.5f;
        v[i].y = corners[i].y + 0.5f;
        v[i].ooz = corners[i].z * 65535.0f;
        v[i].oow = 1;
        v[i].a = float(corners[i].color >> 24);
        v[i].r = float(corners[i].color >> 16 & 0xff);
        v[i].g = float(corners[i].color >> 8 & 0xff);
        v[i].b = float(corners[i].color & 0xff);
    }
    pipe.triangle(v[0], v[1], v[2]);
}

// Its Direct3D's triangles drawn as the board's pipeline draws them:
// shaded, dithered and depth-tested, the same pixels, into surfaces the
// program then reads. `kept`: into a back buffer whose scenes the engine
// keeps for the GPU in place of drawing them, as LEGO Island's does; the
// Voodoo's are drawn all the same.
void testDrawn(bool kept) {
    Program p;
    x86::DirectX &dx = p.media.directX();
    dx.dither = true;
    if (kept)
        dx.sceneCapture = x86::DirectX::SceneCapture::kInstead;
    dx.offerVoodoo(voodoo2());
    p.create(p.listed()[1][0]);
    CHECK(p.call(p.dd, "SetCooperativeLevel", {0, 0x8}) == 0);  // NORMAL
    const uint32_t target = surface(p, kept ? 0x2044 : 0x2040); // OFFSCREENPLAIN, 3DDEVICE, and BACKBUFFER
    const uint32_t depth = surface(p, 0x20000);                 // ZBUFFER
    CHECK(p.call(target, "AddAttachedSurface", {depth}) == 0);
    const uint32_t d3d = [&] {
        CHECK(p.call(p.dd, "QueryInterface", {p.guid(kIidDirect3D7), p.out}) == 0);
        return p.cpu.read32(p.out);
    }();
    CHECK(p.call(d3d, "CreateDevice", {p.guid(kHal), target, p.out}) == 0);
    const uint32_t device = p.cpu.read32(p.out);
    const auto state = [&](uint32_t which, uint32_t value) {
        CHECK(p.call(device, "SetRenderState", {which, value}) == 0);
    };
    state(22, 1); // CULLMODE: none
    state(26, 1); // DITHERENABLE
    state(7, 1);  // ZENABLE
    state(23, 2); // ZFUNC: LESS
    const uint32_t rect = p.memory(16);
    p.cpu.write32(rect + 8, kWidth);
    p.cpu.write32(rect + 12, kHeight);
    CHECK(p.call(device, "Clear", {1, rect, 3, 0, bits(1.0f), 0}) == 0); // TARGET | ZBUFFER

    glide::Pipeline pipe(voodoo2());
    CHECK(pipe.open(kWidth, kHeight, 2, 1));
    std::fill_n(pipe.buffer(glide::kBufferBack), kWidth * kHeight, uint16_t(0));
    std::fill_n(pipe.buffer(glide::kBufferAux), kWidth * kHeight, uint16_t(0xffff));
    glide::State &s = pipe.state();
    s.clip[2] = kWidth;
    s.clip[3] = kHeight;
    s.color = {{glide::kFuncLocal, glide::kFactorZero, false}, glide::kLocalIterated, glide::kOtherIterated};
    s.alpha = s.color;
    s.depthMode = glide::kDepthZBuffer;
    s.depthFunc = glide::kCmpLess;
    s.depthMask = true;
    s.dither = glide::kDither4x4;
    s.alphaMask = false;

    const std::array<Corner, 3> shaded{
        {{4, 4, 0.5f, 0xffff0000u}, {60, 6, 0.5f, 0xff00ff00u}, {30, 44, 0.5f, 0xff0000ffu}}};
    const std::array<Corner, 3> behind{
        {{0, 20, 0.75f, 0xffc0c0c0u}, {63, 20, 0.75f, 0xffc0c0c0u}, {32, 47, 0.25f, 0xffc0c0c0u}}};
    for (const auto &t : {shaded, behind}) {
        triangle(p, device, t);
        triangle(pipe, t);
    }
    // One the board can't draw, ADDSIGNED, is drawn by Direct3D's own
    // code over what the pipeline drew, in the corner it covers alone.
    CHECK(p.call(device, "SetTextureStageState", {0, 1, 8}) == 0); // COLOROP: ADDSIGNED
    const std::array<Corner, 3> corner{
        {{56, 40, 0.1f, 0xffffffffu}, {64, 40, 0.1f, 0xffffffffu}, {64, 48, 0.1f, 0xffffffffu}}};
    triangle(p, device, corner);
    const std::vector<uint16_t> got = pixels(p, target);
    const uint16_t *want = pipe.buffer(glide::kBufferBack);
    CHECK(got[size_t(46 * kWidth + 62)] != 0 && want[46 * kWidth + 62] == 0);
    int wrong = 0;
    for (int i = 0; i < kWidth * kHeight; ++i)
        if (!(i % kWidth >= 56 && i / kWidth >= 40) && got[size_t(i)] != want[i] && wrong++ < 4)
            std::printf("  (%d, %d): %04x, not %04x\n", i % kWidth, i / kWidth, got[size_t(i)], want[i]);
    CHECK(wrong == 0);
    CHECK(std::any_of(got.begin(), got.end(), [](uint16_t v) { return v != 0; }));
    // What it drew in depth is in the program's Z buffer too.
    const std::vector<uint16_t> z = pixels(p, depth);
    CHECK(z[size_t(10 * kWidth + 30)] == pipe.buffer(glide::kBufferAux)[10 * kWidth + 30] &&
          z[size_t(10 * kWidth + 30)] != 0xffff);
}

const test::Suite kSuite("common.unit.voodoo_device",
                         {
                             {"listed", [](const std::filesystem::path &) { testListed(); }},
                             {"created", [](const std::filesystem::path &) { testCreated(); }},
                             {"drawn", [](const std::filesystem::path &) { testDrawn(false); }},
                             {"drawn where scenes are kept", [](const std::filesystem::path &) { testDrawn(true); }},
                         });

} // namespace
