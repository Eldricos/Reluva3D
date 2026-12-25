// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's unit tests: the picture's size, shape and
// smoothing, and what they change in the game's libraries, made up here
// with only the code that's changed.

#include "engines/starfighter/host/picture.h"

#include "common/maths.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"
#include "engines/engine.h"
#include "tests/support/test.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using starfighter::DisplaySize;
using starfighter::Picture;

uint32_t bits(float f) {
    return std::bit_cast<uint32_t>(f);
}

DisplaySize size(int width, int height) {
    return {width, height};
}

Picture shown(int width, int height) {
    return {size(width, height)};
}

/** A process with room for a library, whose code each test writes. */
struct Library {
    x86::Cpu cpu{64u << 20};
    x86::Win32Process process{cpu};
    uint32_t base = process.memory().alloc(0x9b000, 4096);

    void write(uint32_t at, std::initializer_list<int> bytes) {
        for (const int b : bytes)
            cpu.write8(base + at++, uint8_t(b));
    }
    uint32_t called(uint32_t at) const { return base + at + 5 + cpu.read32(base + at + 1); }
    float number(uint32_t at) const { return std::bit_cast<float>(cpu.read32(at)); }
    uint32_t block(uint32_t size) { return process.memory().alloc(size); }
    uint32_t call(uint32_t at, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(at, args, result));
        return result;
    }
};

void testChosen() {
    CHECK(Picture::chosen({}).shown == DisplaySize{} && Picture::chosen({}).samples == 1);
    CHECK(Picture::chosen({{"resolution", "none such"}}).shown == DisplaySize{});
    // Every choice there is, together, is a size the game's Direct3D takes.
    const std::vector<GameOption> options = Picture::options();
    CHECK(options.size() == 3);
    for (const auto &resolution : options[0].choices)
        for (const auto &shape : options[1].choices)
            for (const auto &smooth : options[2].choices) {
                const Picture p = Picture::chosen({{options[0].key, resolution.first},
                                                   {options[1].key, shape.first},
                                                   {options[2].key, smooth.first}});
                CHECK(p.drawn().width <= 4096 && p.drawn().height <= 4096 && p.shown.width % 4 == 0);
                CHECK(p.wide() == (shape.first != "off"));
                CHECK(p.wide() ||
                      std::to_string(p.shown.width) + "x" + std::to_string(p.shown.height) == resolution.first);
            }
    const Picture p = Picture::chosen({{"resolution", "1440x1080"}, {"widescreen", "16:9"}, {"antialiasing", "on"}});
    CHECK(p.shown == size(1920, 1080) && p.menus() == size(1440, 1080));
    CHECK(p.drawn() == size(3840, 2160));
}

void testOffer() {
    Library l;
    x86::DirectX directX(l.process);
    const size_t before = directX.modes.size();
    Picture{}.offer(directX);
    CHECK(directX.modes.size() == before && !directX.fillSides);
    Picture{{852, 480}, 2}.offer(directX);
    CHECK(directX.modes.size() == before + 2 && directX.fillSides);
    CHECK(directX.modes.back().width == 1704 && directX.modes.back().height == 960);
}

void testAverage() {
    const Picture p{{2, 1}, 2};
    std::vector<uint32_t> pixels = {0xff000000, 0xff0000ff, 0xff102030, 0xff102030,
                                    0xff000000, 0xff0000ff, 0xff102030, 0xff102030};
    int width = 4;
    int height = 2;
    p.average(pixels, width, height);
    CHECK(width == 2 && height == 1 && pixels == std::vector<uint32_t>({0xff000080, 0xff102030}));
    // The menus' are as they're shown.
    p.average(pixels, width, height);
    CHECK(width == 2 && pixels.size() == 2);
}

void testWorld() {
    Library l;
    const Picture wide = shown(1280, 720);
    CHECK(!wide.adapt(l.process, "LEC3DEngine.dll", l.base)); // not the release's code
    for (const uint32_t at : {0x3e22du, 0x3e2d7u}) {
        l.write(at, {0xe8});
        l.cpu.write32(l.base + at + 1, 0x2a3b0 - (at + 5));
    }
    l.write(0x2a3b0, {0x8b, 0x44, 0x24, 0x04, 0xc3}); // mov eax, [esp + 4]; ret
    CHECK(shown(1280, 960).adapt(l.process, "LEC3DEngine.dll", l.base) && l.called(0x3e22d) == l.base + 0x2a3b0);
    CHECK(wide.adapt(l.process, "LEC3DEngine.dll", l.base) && l.called(0x3e22d) == l.called(0x3e2d7));
    const uint32_t view = l.block(0x90);
    l.cpu.write32(view + 0x78, bits(1.2f));
    l.cpu.write32(view + 0x7c, bits(0.75f));
    CHECK(l.call(l.called(0x3e22d), {view}) == view); // goes on to what was called
    CHECK(l.number(view + 0x7c) == 0.5625f);
    // As tall as it was.
    const auto half = [](float angle) { return maths::tan(double(angle) / 2); };
    CHECK(std::abs(half(l.number(view + 0x78)) * 0.5625 - half(1.2f) * 0.75) < 1e-6);
}

// LECDirect3D.dll as far as it's changed: called with a view, a viewport
// and the device's methods; or with a frame's place, its pitch and a surface.
constexpr uint32_t kSetView = 0xe52a;
constexpr uint32_t kUnlock = 0x12d7;

void writeRenderer(Library &l) {
    l.write(0xc082, {0xc7, 0x45, 0xcc, 0x80, 0x02, 0, 0, 0xc7, 0x45, 0xd0, 0xe0, 0x01, 0, 0});
    l.write(kSetView, {0x8b, 0x74, 0x24, 0x04,            // mov esi, [esp + 4]
                       0x8b, 0x54, 0x24, 0x08,            // mov edx, [esp + 8]
                       0x8b, 0x4c, 0x24, 0x0c,            // mov ecx, [esp + 12]
                       0xff, 0x91, 0xa0, 0, 0, 0, 0xc3}); // call [ecx + 0a0h]; ret
    l.write(kUnlock, {0x55, 0x8b, 0xec,                   // push ebp; mov ebp, esp
                      0xff, 0x75, 0x08, 0xff, 0x75, 0x0c, // push [ebp + 8]; push [ebp + 12]
                      0x8b, 0x45, 0x10, 0x50,             // mov eax, [ebp + 16]; push eax
                      0x8b, 0x08, 0xff, 0x51, 0x28,       // mov ecx, [eax]; call [ecx + 28h]
                      0xc9, 0xc3});                       // leave; ret
    l.write(0x100, {0xc3});                               // ret
    l.write(0x110, {0xb8, 5, 0, 0, 0, 0xc2, 4, 0});       // mov eax, 5; ret 4
}

void testViews() {
    Library l;
    const Picture wide = shown(1280, 720);
    CHECK(!wide.adapt(l.process, "LECDirect3D.dll", l.base));
    writeRenderer(l);
    CHECK(wide.adapt(l.process, "LECDirect3D.dll", l.base));
    CHECK(l.cpu.read32(l.base + 0xc085) == 960 && l.cpu.read32(l.base + 0xc08c) == 720);
    const uint32_t methods = l.block(0xb0);
    l.cpu.write32(methods + 0xa0, l.base + 0x100);
    const uint32_t view = l.block(0x90);
    const uint32_t viewport = l.block(24);
    const auto placed = [&](float aspect) {
        l.cpu.write32(view + 0x7c, bits(aspect));
        l.call(l.base + kSetView, {view, viewport, methods});
        std::vector<uint32_t> v;
        for (uint32_t i = 0; i < 4; ++i)
            v.push_back(l.cpu.read32(viewport + 4 * i));
        return v;
    };
    CHECK(placed(0.5625f) == std::vector<uint32_t>({0, 0, 1280, 720}));
    CHECK(placed(0.75f) == std::vector<uint32_t>({160, 0, 960, 720}));
}

void testMovie() {
    Library l;
    writeRenderer(l);
    CHECK(shown(1280, 960).adapt(l.process, "LECDirect3D.dll", l.base));
    constexpr uint32_t kPitch = 1280 * 4;
    const uint32_t frame = l.block(kPitch * 960);
    // 640x240, half of a movie's usual height: its left half red, the rest blue.
    for (uint32_t y = 0; y < 960; ++y)
        for (uint32_t x = 0; x < 1280; ++x)
            l.cpu.write32(frame + y * kPitch + x * 4, y >= 240 || x >= 640 ? 0x123456 : x < 320 ? 0xff0000 : 0xff);
    const uint32_t movie = l.block(8);
    l.cpu.write32(movie, 640);
    l.cpu.write32(movie + 4, 240);
    l.cpu.write32(l.base + 0x9a39c, movie);
    const uint32_t methods = l.block(0x30);
    l.cpu.write32(methods + 0x28, l.base + 0x110);
    const uint32_t surface = l.block(4);
    l.cpu.write32(surface, methods);
    CHECK(l.call(l.base + kUnlock, {frame, kPitch, surface}) == 5);
    const auto pixel = [&](uint32_t x, uint32_t y) { return l.cpu.read32(frame + y * kPitch + x * 4) & 0xffffff; };
    CHECK(pixel(0, 0) == 0xff0000 && pixel(600, 479) == 0xff0000 && pixel(680, 0) == 0xff);
    CHECK(pixel(1279, 479) == 0xff && pixel(0, 480) == 0 && pixel(1279, 959) == 0);
    CHECK((pixel(639, 10) >> 16) > 0x80 && (pixel(639, 10) & 0xff) > 0x20); // blended between them
}

} // namespace

static const reluva::test::Suite kSuite("starfighter.unit.picture",
                                        {
                                            {"chosen", [](const std::filesystem::path &) { testChosen(); }},
                                            {"offer", [](const std::filesystem::path &) { testOffer(); }},
                                            {"average", [](const std::filesystem::path &) { testAverage(); }},
                                            {"world", [](const std::filesystem::path &) { testWorld(); }},
                                            {"views", [](const std::filesystem::path &) { testViews(); }},
                                            {"movie", [](const std::filesystem::path &) { testMovie(); }},
                                        });
