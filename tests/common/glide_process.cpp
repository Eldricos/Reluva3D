// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Glide libraries as a hosted program finds them
// (emulation/x86/glide/voodoo.h, docs/common/graphics/glide.md): glide.dll,
// with the functions glide2x.dll dropped, and each library's picture shown.

#include "emulation/x86/directx/directx.h"
#include "emulation/x86/glide/voodoo.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::glide;

constexpr uint32_t kRed = 0xffff0000u;
constexpr uint32_t kGreen = 0xff00ff00u;
constexpr uint32_t kRed565 = 0xf800;
constexpr uint32_t kStride = 2048; // a row of the frame buffer, 1,024 pixels of 16 bits

struct GlideProgram : test::ComProgram {
    x86::MediaLibraries media;
    x86::DirectX::Frame shown;

    std::string output; // the program's output, Reluva's lines among it

    explicit GlideProgram(const Board &board = voodoo1Board(), Drawing drawing = Drawing::kProcessor)
        : media(process, [&] {
              x86::MediaLibraries::Machine machine;
              machine.voodoo = board;
              machine.voodooDrawing = drawing;
              return machine;
          }()) {
        media.directX().presented = [this](const x86::DirectX::Frame &f) { shown = f; };
        process.output = [this](const std::string &text) { output += text; };
    }
    uint32_t operator()(const std::string &dll, const std::string &name, const std::vector<uint32_t> &args = {}) {
        const std::string decorated = "_" + name + "@" + std::to_string(4 * args.size());
        const uint32_t at = process.provided(dll, decorated);
        if (!at)
            test::fail(dll + " has no " + decorated);
        uint32_t r = 0xffffffffu;
        CHECK(!cpu.call(at, args, r));
        return r;
    }
    // Of glide.dll.
    uint32_t old(const std::string &name, const std::vector<uint32_t> &args = {}) {
        return (*this)("glide.dll", name, args);
    }
    uint32_t pixel(int x, int y) const {
        return x < shown.width && y < shown.height ? shown.pixels[size_t(y) * size_t(shown.width) + size_t(x)] : 0;
    }
    uint32_t vertex(float x, float y, float r, float g, float b) {
        Glide2Vertex v;
        v.x = x, v.y = y;
        v.r = r, v.g = g, v.b = b;
        v.a = 255;
        v.oow = 1;
        const uint32_t at = memory(sizeof v);
        std::memcpy(cpu.memory().data() + at, &v, sizeof v);
        return at;
    }
    void open(uint32_t buffers = 2) {
        CHECK(old("grSstOpen", {7, 0, 0, 0, 0, buffers}) == 1);
        old("grDitherMode", {0});
    }
};

void testDrawing() {
    GlideProgram p;
    p.old("grGlideInit");
    const uint32_t version = p.memory(80);
    p.old("grGlideGetVersion", {version});
    CHECK(p.cpu.string(version) == "Glide Version 2.1");
    p.open();
    CHECK(p.old("grSstOpen", {7, 0, 0, 0, 0, 2}) == 0); // already open
    p.old("grBufferClear", {0x0000ff00u, 0, 0xffff});
    // Iterated colour (GR_COMBINE_FUNCTION_LOCAL, its local the iterated).
    p.old("grColorCombine", {1, 0, 0, 0, 0});
    p.old("grDrawTriangle",
          {p.vertex(100, 100, 255, 0, 0), p.vertex(200, 100, 255, 0, 0), p.vertex(100, 200, 255, 0, 0)});
    CHECK(p.shown.number == 0); // drawn in the back buffer
    p.old("grBufferSwap", {1});
    CHECK(p.shown.width == 640 && p.shown.height == 480 && p.shown.x == 0 && p.shown.y == 0);
    CHECK(p.pixel(120, 120) == kRed && p.pixel(50, 50) == kGreen);
    // The other card's picture on the monitor, then this one's again.
    const uint64_t frames = p.shown.number;
    p.old("grSstPassthruMode", {0});
    p.old("grBufferSwap", {1});
    CHECK(p.shown.number == frames);
    p.old("grSstPassthruMode", {1});
    p.old("grBufferSwap", {1});
    CHECK(p.shown.number == frames + 1);
}

void testFrameBuffer() {
    GlideProgram p;
    p.open();
    p.old("grBufferClear", {0, 0, 0xffff});
    // A pointer kept from one frame to the next, as the card's address is
    // the same whichever buffer is the back one.
    const uint32_t back = p.old("grLfbGetWritePtr", {kBufferBack});
    CHECK(back != 0);
    for (int frame = 0; frame < 2; ++frame) {
        p.old("grLfbBegin");
        CHECK(p.cpu.read16(back + 5 * kStride + 2 * 9) == 0);
        p.cpu.write16(back + 5 * kStride + 2 * 9, uint16_t(kRed565));
        p.old("grLfbEnd");
        p.old("grBufferSwap", {1});
        CHECK(p.pixel(9, 5) == kRed && p.pixel(10, 5) == 0xff000000u);
        p.old("grBufferClear", {0, 0, 0xffff});
    }
    // From the bottom, in 32 bits; the read pointer always 5:6:5.
    p.old("grLfbOrigin", {1});
    p.old("grLfbWriteMode", {kLfb888});
    p.old("grLfbBegin");
    const uint32_t wide = p.old("grLfbGetWritePtr", {kBufferBack});
    p.cpu.write32(wide + 2 * kStride * 3 + 4 * 20, 0x00ff0000u);
    const uint32_t read = p.old("grLfbGetReadPtr", {kBufferBack});
    CHECK(read != 0 && p.cpu.read16(read + 3 * kStride + 2 * 20) == kRed565);
    p.old("grLfbEnd");
    p.old("grBufferSwap", {1});
    CHECK(p.pixel(20, 480 - 1 - 3) == kRed);
    // What's written to the front buffer shows without a swap.
    p.old("grLfbOrigin", {0});
    p.old("grLfbWriteMode", {kLfb565});
    p.old("grLfbBegin");
    p.cpu.write16(p.old("grLfbGetWritePtr", {kBufferFront}) + 2, uint16_t(kRed565));
    p.old("grLfbEnd");
    CHECK(p.pixel(1, 0) == kRed);
    // The auxiliary buffer, whatever the mode for colours.
    p.old("grLfbBypassMode", {1});
    p.old("grLfbBegin");
    p.cpu.write16(p.old("grLfbGetWritePtr", {kBufferAux}), 0x1234);
    p.old("grLfbEnd");
    CHECK(p.cpu.read16(p.old("grLfbGetReadPtr", {kBufferAux})) == 0x1234);
}

void testPixelPipeline() {
    // Writes go through the pixel pipeline unless it's bypassed: here its
    // clip window.
    GlideProgram p;
    p.open();
    p.old("grBufferClear", {0x0000ff00u, 0, 0xffff});
    p.old("grClipWindow", {0, 0, 50, 50});
    const uint32_t back = p.old("grLfbGetWritePtr", {kBufferBack});
    for (const uint32_t bypass : {0u, 1u}) {
        p.old("grLfbBypassMode", {bypass});
        p.old("grLfbBegin");
        p.cpu.write16(back + 2 * (60 + bypass), uint16_t(kRed565)); // outside the clip window
        p.old("grLfbEnd");
    }
    p.old("grBufferSwap", {1});
    CHECK(p.pixel(60, 0) == kGreen && p.pixel(61, 0) == kRed);
}

void testRegions() {
    GlideProgram p;
    p.open();
    p.old("grBufferClear", {0, 0, 0xffff});
    const uint32_t from = p.memory(64);
    for (uint32_t i = 0; i < 6; ++i)
        p.cpu.write16(from + i / 3 * 16 + i % 3 * 2, uint16_t(kRed565 | i));
    p.old("grLfbBegin");
    p.old("grLfbGetWritePtr", {kBufferBack});
    p.old("guFbWriteRegion", {30, 40, 3, 2, from, 16});
    p.old("grLfbGetReadPtr", {kBufferBack});
    const uint32_t to = p.memory(64);
    p.old("guFbReadRegion", {30, 40, 3, 2, to, 8});
    p.old("grLfbEnd");
    for (uint32_t i = 0; i < 6; ++i)
        CHECK(p.cpu.read16(to + i / 3 * 8 + i % 3 * 2) == (kRed565 | i));
    // Partly off the screen, and with nowhere to write.
    p.old("guFbWriteRegion", {639, 479, 3, 2, from, 16});
    p.old("guFbReadRegion", {0, 0, 3, 2, 0, 8});
}

void testMemory() {
    // On a 2 MB card: three buffers of 640x480, or two of 800x600, fit only
    // without a depth buffer, which grSstOpen can't be told not to make;
    // three of 800x600 don't.
    GlideProgram p;
    p.open(3);
    p.old("grLfbGetWritePtr", {kBufferBack}); // a copy of this size, then one larger
    p.old("grGlideShutdown");
    CHECK(p.old("grSstOpen", {8, 0, 0, 0, 0, 3}) == 0);
    CHECK(p.old("grSstOpen", {8, 0, 0, 0, 0, 2}) == 1);
    p.old("grLfbBegin");
    p.cpu.write16(p.old("grLfbGetWritePtr", {kBufferBack}) + 599 * kStride + 2 * 799, uint16_t(kRed565));
    p.old("grLfbEnd");
    p.old("grBufferSwap", {1});
    CHECK(p.shown.width == 800 && p.pixel(799, 599) == kRed);
    p.old("grGlideShutdown");
    CHECK(p.old("grLfbGetWritePtr", {kBufferBack}) == 0); // nothing open
    p.old("grLfbBegin");
    p.old("grLfbEnd");
}

void testLibraries() {
    // The later two show the same way, a lock of the front buffer too.
    GlideProgram p(voodoo2Board());
    CHECK(p("glide2x.dll", "grSstWinOpen", {0, 7, 0, 0, 0, 2, 1}) == 1);
    p("glide2x.dll", "grBufferClear", {0x0000ff00u, 0, 0xffff});
    p("glide2x.dll", "grBufferSwap", {1});
    CHECK(p.pixel(0, 0) == kGreen);
    const uint32_t info = p.memory(20);
    p.cpu.write32(info, 20);
    CHECK(p("glide2x.dll", "grLfbLock", {1, kBufferFront, kLfb565, 0, 0, info}) == 1);
    p.cpu.write16(p.cpu.read32(info + 4), uint16_t(kRed565));
    p("glide2x.dll", "grLfbUnlock", {1, kBufferFront});
    CHECK(p.pixel(0, 0) == kRed);
    p("glide2x.dll", "grSstWinClose");
    CHECK(p("glide3x.dll", "grSstWinOpen", {0, 8, 0, 0, 0, 2, 1}) != 0);
    p("glide3x.dll", "grBufferClear", {0x00ff0000u, 0, 0xffff});
    p("glide3x.dll", "grBufferSwap", {1});
    CHECK(p.shown.width == 800 && p.pixel(799, 599) == kRed);
    // What still does nothing, and nothing more.
    const std::vector<std::vector<std::string>> stubs = {
        {"guTexCreateColorMipMap", "grSplash", "ConvertAndDownloadRle"},
        {"guTexCreateColorMipMap", "grSplash", "ConvertAndDownloadRle"},
        {"grSplash"}};
    for (size_t i = 0; i < 3; ++i)
        CHECK(p.media.voodoo()->libraries()[i]->stubs() == stubs[i]);
    // A PC without a Voodoo has none of them.
    test::ComProgram plain;
    const x86::MediaLibraries media(plain.process, x86::MediaLibraries::Machine{});
    for (const char *dll : {"glide.dll", "glide2x.dll", "glide3x.dll"})
        CHECK(!plain.process.providesAny(dll));
}

void testPlayer() {
    // The player's overrides hold through the x86 library too.
    Board held = voodoo3Board();
    held.overrides.textureFilter = kFilterBilinear;
    held.overrides.dither = kDitherDisable;
    GlideProgram p(held);
    CHECK(p("glide3x.dll", "grSstWinOpen", {0, 8, 0, 0, 0, 2, 1}) != 0);
    p("glide3x.dll", "grTexFilterMode", {0, kFilterPoint, kFilterPoint});
    p("glide3x.dll", "grDitherMode", {kDither4x4});
    const State &s = p.media.voodoo()->libraries()[2]->core().pipeline().state();
    CHECK(s.tmus[0].minFilter == kFilterBilinear && s.tmus[0].magFilter == kFilterBilinear &&
          s.dither == kDitherDisable);
    // On the processor nothing is said; on the GPU, once, at the first
    // open of the library the program uses, which draws either way.
    CHECK(p.output.find("Reluva: Glide drawn by") == std::string::npos);
    GlideProgram gpu(voodoo2Board(), Drawing::kGpu);
    CHECK(gpu.output.empty());
    CHECK(gpu("glide2x.dll", "grSstWinOpen", {0, 7, 0, 0, 0, 2, 1}) == 1);
    const size_t said = gpu.output.find("Reluva: Glide drawn by ");
    CHECK(said != std::string::npos && gpu.output.find("Reluva: Glide drawn by ", said + 1) == std::string::npos);
    gpu("glide2x.dll", "grBufferClear", {0x0000ff00u, 0, 0xffff});
    gpu("glide2x.dll", "grBufferSwap", {1});
    CHECK(gpu.pixel(0, 0) == kGreen);
    gpu("glide2x.dll", "grSstWinClose");
    CHECK(gpu("glide2x.dll", "grSstWinOpen", {0, 7, 0, 0, 0, 2, 1}) == 1);
    CHECK(gpu.output.find("Reluva: Glide drawn by ", said + 1) == std::string::npos);
}

void testWindow() {
    // A Voodoo Rush draws in the program's window, at its size.
    GlideProgram p(voodooRushBoard());
    const uint32_t name = p.memory(8);
    p.cpu.writeString(name, "Scene", 8);
    const uint32_t classes = p.memory(40);
    p.cpu.write32(classes + 4, p.process.provided("USER32.dll", "DefWindowProcA"));
    p.cpu.write32(classes + 36, name);
    uint32_t window = 0;
    uint32_t r = 0;
    CHECK(!p.cpu.call(p.process.provided("USER32.dll", "RegisterClassA"), {classes}, r) && r != 0);
    CHECK(!p.cpu.call(p.process.provided("USER32.dll", "CreateWindowExA"),
                      {0, name, name, 0x90000000, 30, 20, 320, 200, 0, 0, 0, 0}, window) &&
          window != 0);
    CHECK(p("glide2x.dll", "grSstWinOpen", {window, 0xff, 0, 0, 0, 2, 1}) == 1);
    p("glide2x.dll", "grBufferClear", {0x0000ff00u, 0, 0xffff});
    p("glide2x.dll", "grBufferSwap", {1});
    CHECK(p.shown.width == 320 && p.shown.height == 200 && p.shown.x == 30 && p.shown.y == 20);
    CHECK(p.pixel(319, 199) == kGreen);
}

const test::Suite kSuite("common.unit.glide_process",
                         {{"drawing", [](const std::filesystem::path &) { testDrawing(); }},
                          {"player", [](const std::filesystem::path &) { testPlayer(); }},
                          {"frame buffer", [](const std::filesystem::path &) { testFrameBuffer(); }},
                          {"pixel pipeline", [](const std::filesystem::path &) { testPixelPipeline(); }},
                          {"regions", [](const std::filesystem::path &) { testRegions(); }},
                          {"memory", [](const std::filesystem::path &) { testMemory(); }},
                          {"libraries", [](const std::filesystem::path &) { testLibraries(); }},
                          {"window", [](const std::filesystem::path &) { testWindow(); }}});

} // namespace
