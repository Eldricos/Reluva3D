// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The OpenGL stand-in (graphics/opengl): the window's buffers, the fill
// rule, the matrices and viewport, perspective-correct values, indexed
// textures through the pixel maps, incomplete textures, the texture
// environment, fog, glDrawPixels' unpacking, the attribute stack, errors,
// clipping, lines and blending; and the x86 binding's pixel formats,
// contexts and calls.

#include "emulation/x86/opengl/opengl_x86.h"
#include "graphics/opengl/context.h"
#include "tests/support/test.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::gl;

constexpr BufferFormat kRgba8{8, 8, 8, 8, 16, true};

struct Scene {
    Framebuffer fb{kRgba8, 64, 48};
    Context g;
    Scene() {
        g.makeCurrent(&fb);
        g.ortho(0, 64, 0, 48, -1, 1);
    }
    int red(int x, int y) const { return int(fb.colour(1, x, y) & 0xff); }
    int green(int x, int y) const { return int(fb.colour(1, x, y) >> 8 & 0xff); }
    int lit() const {
        int n = 0;
        for (int y = 0; y < fb.height(); ++y)
            for (int x = 0; x < fb.width(); ++x)
                n += red(x, y) > 0;
        return n;
    }
    void quad(float x0, float y0, float x1, float y1) {
        g.begin(kQuads);
        g.texCoord(0, 0);
        g.vertex(x0, y0);
        g.texCoord(1, 0);
        g.vertex(x1, y0);
        g.texCoord(1, 1);
        g.vertex(x1, y1);
        g.texCoord(0, 1);
        g.vertex(x0, y1);
        g.end();
    }
};

void testFramebuffer() {
    // 5:6:5 keeps each component to its bits, widened back; no alpha bits
    // read as 1.
    Framebuffer fb(BufferFormat{}, 4, 2);
    fb.setColour(1, 0, 0, {0.5f, 0.5f, 0.5f, 0.2f});
    CHECK(fb.colour(1, 0, 0) == (132u | 130u << 8 | 132u << 16 | 255u << 24));
    // The back buffer drawn, then swapped to the front; shown top row first.
    fb.setColour(1, 1, 0, {1, 0, 0, 1});
    fb.swap();
    Surface out;
    fb.present(out);
    CHECK(out.w == 4 && out.h == 2);
    CHECK(out.row(1)[4] == 255 && out.row(1)[5] == 0 && out.row(0)[4] == 0);
    // The depth buffer starts at its farthest.
    CHECK(fb.depth(3, 1) == 0xffff && fb.maxDepth() == 0xffff);
}

void testFillRule() {
    // Two triangles sharing the square's diagonal: each pixel drawn once.
    Scene s;
    s.g.enable(kBlend);
    s.g.blendFunc(kOne, kOne);
    s.g.color(0.25f, 0, 0);
    s.g.begin(kTriangles);
    s.g.vertex(8, 8);
    s.g.vertex(24, 8);
    s.g.vertex(24, 24);
    s.g.vertex(8, 8);
    s.g.vertex(24, 24);
    s.g.vertex(8, 24);
    s.g.end();
    CHECK(s.lit() == 16 * 16);
    bool once = true;
    for (int y = 8; y < 24; ++y)
        for (int x = 8; x < 24; ++x)
            once = once && s.red(x, y) == 64;
    CHECK(once);
    CHECK(s.g.primitivesDrawn() == 2);
}

void testViewport() {
    Scene s;
    s.g.color(1, 1, 1);
    s.quad(0, 0, 10, 5);
    CHECK(s.lit() == 50);
    CHECK(s.red(0, 0) == 255 && s.red(9, 4) == 255 && s.red(10, 0) == 0 && s.red(0, 5) == 0);
    // A viewport of the lower left quarter halves everything.
    s.fb.clearColour(1, {0, 0, 0, 0});
    s.g.viewport(0, 0, 32, 24);
    s.quad(0, 0, 64, 48);
    CHECK(s.lit() == 32 * 24 && s.red(31, 23) == 255 && s.red(32, 0) == 0);
}

void testPerspective() {
    // As the game passes its vertices (0x4abd68): x and y times w, w its
    // own. Red 0 at w 1 on the left, 1 at w 3 on the right: a fraction t
    // across the screen, t / (3 - 2t).
    Scene s;
    s.g.begin(kQuads);
    s.g.color(0, 0, 0);
    s.g.vertex(0, 0, 0, 1);
    s.g.color(1, 0, 0);
    s.g.vertex(64 * 3, 0, 0, 3);
    s.g.vertex(64 * 3, 48 * 3, 0, 3);
    s.g.color(0, 0, 0);
    s.g.vertex(0, 48, 0, 1);
    s.g.end();
    const int mid = s.red(32, 20);
    CHECK(mid > 58 && mid < 70);
    CHECK(std::abs(s.red(2, 20) - 3) <= 1 && std::abs(s.red(62, 20) - 238) <= 1);
}

void testIndexTexture() {
    // An indexed texture through the I_TO maps; index 0 see-through by its
    // alpha, as the game's palette makes it (0x53a6c2).
    Scene s;
    const float r[4] = {0, 1, 0, 0};
    const float g[4] = {0, 0, 1, 0};
    const float b[4] = {0, 0, 0, 1};
    const float a[4] = {0, 1, 1, 1};
    s.g.pixelMap(kPixelMapIToR, 4, r);
    s.g.pixelMap(kPixelMapIToG, 4, g);
    s.g.pixelMap(kPixelMapIToB, 4, b);
    s.g.pixelMap(kPixelMapIToA, 4, a);
    s.g.bindTexture(kTexture2d, 5);
    s.g.texParameter(kTexture2d, kTextureMinFilter, kNearest);
    s.g.texParameter(kTexture2d, kTextureMagFilter, kNearest);
    const uint8_t texels[4] = {0, 1, 2, 3}; // the bottom row first
    s.g.pixelStore(kUnpackAlignment, 1);
    s.g.texImage2d(kTexture2d, 0, 4, 2, 2, 0, kColorIndex, kUnsignedByte, texels, sizeof texels);
    CHECK(s.g.getError() == kNoError);
    s.g.texEnv(kTextureEnv, kTextureEnvMode, kReplace);
    s.g.enable(kTexture2d);
    s.g.enable(kAlphaTest);
    s.g.alphaFunc(kGreater, 0);
    s.fb.clearColour(1, {0, 0, 0.5f, 1});
    s.quad(0, 0, 8, 8);
    CHECK(s.fb.colour(1, 1, 1) == s.fb.colour(1, 30, 30)); // index 0: not drawn
    CHECK(s.red(5, 1) == 255 && s.green(5, 1) == 0);
    CHECK(s.green(1, 5) == 255);
    CHECK((s.fb.colour(1, 5, 5) >> 16 & 0xff) == 255);
}

void testIncompleteTexture() {
    // The default minification filter wants mipmaps: with one level of a
    // 2 by 2 the texture isn't complete, and the quad is drawn as if untextured.
    Scene s;
    const uint8_t red[16] = {255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255};
    s.g.texImage2d(kTexture2d, 0, 4, 2, 2, 0, kRgba, kUnsignedByte, red, sizeof red);
    s.g.enable(kTexture2d);
    s.g.color(1, 1, 0);
    s.quad(0, 0, 4, 4);
    CHECK(s.red(1, 1) == 255 && s.green(1, 1) == 255);
    s.g.texParameter(kTexture2d, kTextureMinFilter, kLinear);
    s.quad(0, 0, 4, 4);
    CHECK(s.red(1, 1) == 255 && s.green(1, 1) == 0);
}

void testTexEnv() {
    Scene s;
    const uint8_t grey[3] = {128, 128, 128};
    s.g.pixelStore(kUnpackAlignment, 1);
    s.g.texImage2d(kTexture2d, 0, 3, 1, 1, 0, kRgb, kUnsignedByte, grey, sizeof grey);
    s.g.texParameter(kTexture2d, kTextureMinFilter, kNearest);
    s.g.enable(kTexture2d);
    s.g.color(1, 0.5f, 0);
    s.g.texEnv(kTextureEnv, kTextureEnvMode, kModulate);
    s.quad(0, 0, 4, 4);
    CHECK(s.red(1, 1) == 128 && s.green(1, 1) == 64);
    // Replace ignores the colour, as the game's text finds (0x4ae789).
    s.g.texEnv(kTextureEnv, kTextureEnvMode, kReplace);
    s.quad(0, 0, 4, 4);
    CHECK(s.red(1, 1) == 128 && s.green(1, 1) == 128);
}

void testFog() {
    // Fog by the eye coordinates' |z|: none at z 0 whatever the mode,
    // which is all the game's vertices.
    Scene s;
    s.g.enable(kFog);
    s.g.color(1, 1, 1);
    s.quad(0, 0, 4, 4);
    CHECK(s.red(1, 1) == 255);
    // Linear from 0 to 10, at 5 from the eye: half fog, of black.
    Scene t;
    t.g.matrixMode(kModelview);
    t.g.loadIdentity();
    t.g.matrixMode(kProjection);
    t.g.ortho(0, 64, 0, 48, -100, 100);
    t.g.enable(kFog);
    t.g.fog(kFogMode, float(kLinearFog));
    t.g.fog(kFogStart, 0);
    t.g.fog(kFogEnd, 10);
    t.g.color(1, 1, 1);
    t.g.begin(kQuads);
    t.g.vertex(0, 0, -5);
    t.g.vertex(4, 0, -5);
    t.g.vertex(4, 4, -5);
    t.g.vertex(0, 4, -5);
    t.g.end();
    CHECK(std::abs(t.red(1, 1) - 128) <= 1);
}

void testDrawPixels() {
    Scene s;
    const float r[4] = {0, 0.2f, 0.6f, 1};
    s.g.pixelMap(kPixelMapIToR, 4, r);
    s.g.pixelMap(kPixelMapIToA, 4, r);
    // Rows of 3 bytes start at multiples of 4, the default unpack alignment.
    const uint8_t image[8] = {1, 2, 3, 99, 3, 2, 1, 99};
    s.g.rasterPos(10, 10);
    s.g.drawPixels(3, 2, kColorIndex, kUnsignedByte, image, sizeof image);
    CHECK(s.red(10, 10) == 51 && s.red(12, 10) == 255 && s.red(10, 11) == 255 && s.red(12, 11) == 51);
    CHECK(s.red(13, 10) == 0);
    // A raster position outside the clip volume draws nothing.
    s.fb.clearColour(1, {0, 0, 0, 0});
    s.g.rasterPos(-1, 10);
    s.g.drawPixels(3, 2, kColorIndex, kUnsignedByte, image, sizeof image);
    CHECK(s.lit() == 0);
    // Too few bytes of it there: not drawn.
    s.g.rasterPos(0, 0);
    s.g.drawPixels(3, 2, kColorIndex, kUnsignedByte, image, 6);
    CHECK(s.lit() == 0);
}

void testAttribStack() {
    Scene s;
    s.g.enable(kBlend);
    s.g.pushAttrib(kEnableBit);
    s.g.disable(kBlend);
    s.g.enable(kAlphaTest);
    s.g.popAttrib();
    CHECK(s.g.isEnabled(kBlend) && !s.g.isEnabled(kAlphaTest));
    // An enable saved by its own group too.
    s.g.pushAttrib(kColorBufferBit);
    s.g.disable(kBlend);
    s.g.popAttrib();
    CHECK(s.g.isEnabled(kBlend));
    s.g.pushAttrib(kFogBit);
    s.g.disable(kBlend);
    s.g.popAttrib();
    CHECK(!s.g.isEnabled(kBlend));
    s.g.popAttrib();
    CHECK(s.g.getError() == kStackUnderflow);
}

void testErrors() {
    Scene s;
    s.g.begin(kTriangles);
    s.g.begin(kTriangles);
    s.g.enable(kBlend); // not between glBegin and glEnd
    s.g.end();
    CHECK(s.g.getError() == kInvalidOperation && s.g.getError() == kNoError && !s.g.isEnabled(kBlend));
    s.g.enable(0x1234);
    CHECK(s.g.getError() == kInvalidEnum);
    const uint8_t texels[12] = {};
    s.g.texImage2d(kTexture2d, 0, 4, 3, 1, 0, kRgba, kUnsignedByte, texels, sizeof texels);
    CHECK(s.g.getError() == kInvalidValue);
    s.g.end();
    CHECK(s.g.getError() == kInvalidOperation);
}

void testClipping() {
    // A triangle reaching past the left of the view and behind the eye:
    // what's left of it after the near plane is a band from window y 1 to
    // 8, cut at the view's left.
    Framebuffer fb(kRgba8, 64, 48);
    Context g;
    g.makeCurrent(&fb);
    g.matrixMode(kProjection);
    g.frustum(-1, 1, -0.75, 0.75, 1, 100);
    g.color(1, 1, 1);
    g.begin(kTriangles);
    g.vertex(-50, -1, -2);
    g.vertex(1, -1, -2);
    g.vertex(0, 1, 5);
    g.end();
    int lit = 0;
    for (int y = 0; y < 48; ++y)
        for (int x = 0; x < 64; ++x)
            lit += (fb.colour(1, x, y) & 0xff) != 0;
    CHECK(lit > 0);
    auto at = [&](int x, int y) { return (fb.colour(1, x, y) & 0xff) != 0; };
    CHECK(at(0, 4) && at(40, 4) && !at(0, 0) && !at(0, 10) && !at(60, 4));
}

void testLines() {
    Scene s;
    s.g.color(1, 1, 1);
    s.g.begin(kLines);
    s.g.vertex(10, 5.5f);
    s.g.vertex(20, 5.5f);
    s.g.end();
    CHECK(s.lit() == 10 && s.red(10, 5) == 255 && s.red(19, 5) == 255 && s.red(20, 5) == 0);
    s.fb.clearColour(1, {0, 0, 0, 0});
    s.g.lineWidth(3);
    s.g.begin(kLines);
    s.g.vertex(10, 5.5f);
    s.g.vertex(20, 5.5f);
    s.g.end();
    CHECK(s.lit() == 30 && s.red(10, 4) == 255 && s.red(10, 6) == 255 && s.red(10, 7) == 0);
}

void testBlend() {
    Scene s;
    s.fb.clearColour(1, {1, 1, 1, 1});
    s.g.enable(kBlend);
    s.g.blendFunc(kSrcAlpha, kOneMinusSrcAlpha);
    s.g.color(0, 0, 0, 0.5f);
    s.quad(0, 0, 4, 4);
    CHECK(std::abs(s.red(1, 1) - 128) <= 1 && s.red(10, 10) == 255);
}

void testBinding() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    OpenGLDll dll(process);
    auto fn = [&](const char *lib, const char *name) { return process.provided(lib, name); };
    auto text = [&](const std::string &str) {
        const uint32_t a = process.memory().alloc(uint32_t(str.size() + 1));
        cpu.writeString(a, str, uint32_t(str.size() + 1));
        return a;
    };
    auto bits = [](float f) {
        uint32_t u;
        std::memcpy(&u, &f, 4);
        return u;
    };
    uint32_t r = 0;
    const uint32_t proc = cpu.addNative("test!GlWndProc", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0;
        return 16u;
    });
    const uint32_t wc = process.memory().alloc(40);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 36, text("Gl"));
    CHECK(!cpu.call(fn("USER32.dll", "RegisterClassA"), {wc}, r) && r != 0);
    CHECK(!cpu.call(fn("USER32.dll", "CreateWindowExA"),
                    {0, text("Gl"), text("T"), 0x80000000u, 0, 0, 64, 48, 0, 0, 0, 0}, r) &&
          r != 0);
    const uint32_t hwnd = r;
    uint32_t dc = 0;
    CHECK(!cpu.call(fn("USER32.dll", "GetDC"), {hwnd}, dc) && dc != 0);

    // The game's descriptor (0x539c40): double-buffered, 16-bit colour and depth.
    const uint32_t pfd = process.memory().alloc(40);
    for (uint32_t i = 0; i < 40; ++i)
        cpu.write8(pfd + i, 0);
    cpu.write32(pfd, 0x10028);
    cpu.write32(pfd + 4, 0x1001);
    cpu.write8(pfd + 9, 16);
    cpu.write8(pfd + 23, 16);
    uint32_t format = 0;
    CHECK(!cpu.call(fn("GDI32.dll", "ChoosePixelFormat"), {dc, pfd}, format) && format == 1);
    CHECK(!cpu.call(fn("GDI32.dll", "GetPixelFormat"), {dc}, r) && r == 0);
    CHECK(!cpu.call(fn("OPENGL32.dll", "wglCreateContext"), {dc}, r) && r == 0); // no pixel format yet
    CHECK(!cpu.call(fn("GDI32.dll", "SetPixelFormat"), {dc, format, pfd}, r) && r == 1);
    CHECK(!cpu.call(fn("GDI32.dll", "SetPixelFormat"), {dc, 2, pfd}, r) && r == 0);
    CHECK(!cpu.call(fn("GDI32.dll", "GetPixelFormat"), {dc}, r) && r == 1);
    const uint32_t out = process.memory().alloc(40);
    CHECK(!cpu.call(fn("GDI32.dll", "DescribePixelFormat"), {dc, 1, 40, out}, r) && r == 1);
    CHECK(cpu.read32(out + 4) == 0x25 && cpu.read8(out + 9) == 16 && cpu.read8(out + 10) == 5 &&
          cpu.read8(out + 11) == 11 && cpu.read8(out + 12) == 6 && cpu.read8(out + 23) == 16);

    uint32_t rc = 0;
    CHECK(!cpu.call(fn("OPENGL32.dll", "wglCreateContext"), {dc}, rc) && rc != 0);
    CHECK(!dll.drawing() && !dll.current(cpu));
    CHECK(!cpu.call(fn("OPENGL32.dll", "wglMakeCurrent"), {dc, rc}, r) && r == 1);
    CHECK(dll.drawing() && dll.current(cpu));
    // A clear, and signed bytes for colours: 127 is 1, 255 is -1, clamped to 0.
    CHECK(!cpu.call(fn("OPENGL32.dll", "glClearColor"), {bits(1), 0, 0, 0}, r));
    CHECK(!cpu.call(fn("OPENGL32.dll", "glClear"), {kColorBufferBit}, r));
    CHECK(!cpu.call(fn("OPENGL32.dll", "glColor3b"), {0x7f, 0xff, 0x40}, r));
    // Its four doubles as eight dwords, lowest first.
    uint32_t args[8];
    const double ortho2d[4] = {0, 64, 0, 48};
    std::memcpy(args, ortho2d, sizeof args);
    CHECK(!cpu.call(fn("GLU32.dll", "gluOrtho2D"),
                    {args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]}, r));
    CHECK(!cpu.call(fn("OPENGL32.dll", "glBegin"), {kPoints}, r));
    CHECK(!cpu.call(fn("OPENGL32.dll", "glVertex2f"), {bits(3.5f), bits(2.5f)}, r));
    CHECK(!cpu.call(fn("OPENGL32.dll", "glEnd"), {}, r));
    uint32_t front = 0;
    uint32_t point = 0;
    dll.onSwap = [&](const Framebuffer &f) {
        front = f.colour(0, 10, 10);
        point = f.colour(0, 3, 2);
    };
    CHECK(!cpu.call(fn("GDI32.dll", "SwapBuffers"), {dc}, r) && r == 1);
    CHECK((front & 0xffffff) == 0xff);
    // Red 1 (5 bits), green 0, blue 0x40's (2 * 64 + 1) / 255, as 5 bits.
    CHECK((point & 0xff) == 255 && (point >> 8 & 0xff) == 0 && (point >> 16 & 0xff) == 132);
    CHECK(dll.calls().at("glClear") == 1 && dll.calls().at("SwapBuffers") == 1);

    // Released, then deleted; calls without a context do nothing.
    CHECK(!cpu.call(fn("OPENGL32.dll", "wglMakeCurrent"), {dc, 0}, r) && r == 1 && !dll.drawing());
    CHECK(!cpu.call(fn("OPENGL32.dll", "glClear"), {kColorBufferBit}, r));
    CHECK(!cpu.call(fn("OPENGL32.dll", "wglDeleteContext"), {rc}, r) && r == 1 && dll.contexts() == 0);
    CHECK(!cpu.call(fn("OPENGL32.dll", "wglDeleteContext"), {rc}, r) && r == 0);
    CHECK(!cpu.call(fn("OPENGL32.dll", "wglMakeCurrent"), {dc, rc}, r) && r == 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.opengl",
           {
               {"framebuffer", [](const std::filesystem::path &) { testFramebuffer(); }},
               {"fill rule", [](const std::filesystem::path &) { testFillRule(); }},
               {"viewport", [](const std::filesystem::path &) { testViewport(); }},
               {"perspective", [](const std::filesystem::path &) { testPerspective(); }},
               {"index texture", [](const std::filesystem::path &) { testIndexTexture(); }},
               {"incomplete texture", [](const std::filesystem::path &) { testIncompleteTexture(); }},
               {"texture environment", [](const std::filesystem::path &) { testTexEnv(); }},
               {"fog", [](const std::filesystem::path &) { testFog(); }},
               {"draw pixels", [](const std::filesystem::path &) { testDrawPixels(); }},
               {"attribute stack", [](const std::filesystem::path &) { testAttribStack(); }},
               {"errors", [](const std::filesystem::path &) { testErrors(); }},
               {"clipping", [](const std::filesystem::path &) { testClipping(); }},
               {"lines", [](const std::filesystem::path &) { testLines(); }},
               {"blend", [](const std::filesystem::path &) { testBlend(); }},
               {"x86 binding", [](const std::filesystem::path &) { testBinding(); }},
           });
