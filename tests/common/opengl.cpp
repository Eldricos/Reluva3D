// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// OpenGL as a program calls it (docs/common/x86/opengl.md): what the
// specification's equations give for each picture's pixels, and the same
// pictures drawn in software and on the GPU.
//
//   reluva-tests common.unit.opengl

#include "backends/graphics/sdl3/sdl_compute.h"
#include "emulation/x86/opengl/gl_constants.h"
#include "graphics/glide/pipeline.h"
#include "tests/common/gl_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
namespace gl = x86::gl;

namespace {

using Threads = test::DrawThreads;
using Program = test::GlProgram;
using test::near;
constexpr int kWidth = test::kGlWidth;
constexpr int kHeight = test::kGlHeight;

void testWindows() {
    Program p;
    const uint32_t d = p.memory(40);
    CHECK(p.function("GDI32.dll", "DescribePixelFormat", {p.dc, 1, 40, d}) == 2);
    CHECK(p.cpu.read16(d) == 40 && p.cpu.read8(d + 9) == 32 && p.cpu.read8(d + 23) == 24 && p.cpu.read8(d + 24) == 8);
    CHECK((p.cpu.read32(d + 4) & 0x25) == 0x25);
    CHECK(p.function("GDI32.dll", "GetPixelFormat", {p.dc}) == 1);
    CHECK(p.function("GDI32.dll", "SetPixelFormat", {p.dc, 2, d}) == 0);
    CHECK(p("wglGetCurrentContext") == p.context && p("wglGetCurrentDC") == p.dc);
    CHECK(p.cpu.string(p("glGetString", gl::kVersion)).rfind("1.1", 0) == 0);
    CHECK(p.cpu.string(p("glGetString", gl::kExtensions)).find("GL_ARB_multitexture ") != std::string::npos);
    CHECK(p("wglGetProcAddress", p.text("glNoSuchThingARB")) == 0);
    const uint32_t box = p.memory(16);
    p("glGetIntegerv", gl::kViewport, box);
    CHECK(p.cpu.read32(box + 8) == uint32_t(kWidth) && p.cpu.read32(box + 12) == uint32_t(kHeight));

    // Each buffer's swapped to the window.
    p.clear(1, 0.5f, 0);
    CHECK(p.shown.empty());
    CHECK(p.function("GDI32.dll", "SwapBuffers", {p.dc}) == 1);
    CHECK(p.shown.size() == size_t(kWidth * kHeight) && p.shown[0] == 0xffff8000u);
    // The front buffer, drawn in, is shown at a flush.
    p("glDrawBuffer", gl::kFront);
    p.clear(0, 0, 1);
    p("glFlush");
    CHECK(p.shown[0] == 0xff0000ffu);
    p("glDrawBuffer", gl::kBack);

    // Errors: the first is kept till it's asked for.
    CHECK(p.fine());
    p("glEnable", 0x1234);
    p("glLineWidth", 0.0f);
    CHECK(p("glGetError") == gl::kInvalidEnum && p.fine());
    p("glPopMatrix");
    CHECK(p("glGetError") == gl::kStackUnderflow);
    p("glBegin", gl::kTriangles);
    p("glClear", gl::kColorBufferBit);
    p("glEnd");
    CHECK(p("glGetError") == gl::kInvalidOperation);

    // A second context, sharing the first's textures.
    const uint32_t names = p.memory(4);
    p("glGenTextures", 1, names);
    CHECK(p("glIsTexture", p.cpu.read32(names)) == 0);
    p("glBindTexture", gl::kTexture2d, p.cpu.read32(names));
    CHECK(p("glIsTexture", p.cpu.read32(names)) == 1);
    const uint32_t other = p("wglCreateContext", p.dc);
    CHECK(p("wglShareLists", p.context, other) == 1);
    CHECK(p("wglMakeCurrent", p.dc, other) == 1);
    CHECK(p("glIsTexture", p.cpu.read32(names)) == 1);
    CHECK(p.integer(gl::kTextureBinding2d) == 0);
    CHECK(p("wglMakeCurrent", 0, 0) == 1 && p("wglGetCurrentContext") == 0);
    CHECK(p("wglDeleteContext", other) == 1 && p("wglDeleteContext", other) == 0);
    CHECK(p("wglMakeCurrent", p.dc, p.context) == 1);

    // The gamma ramp is the display's.
    const uint32_t ramp = p.memory(1536);
    CHECK(p.function("GDI32.dll", "GetDeviceGammaRamp", {p.dc, ramp}) == 1 && p.cpu.read16(ramp + 2 * 255) == 0xffff);
    for (uint32_t i = 0; i < 768; ++i)
        p.cpu.write16(ramp + 2 * i, uint16_t(0xffff - 257 * (i % 256)));
    CHECK(p.function("GDI32.dll", "SetDeviceGammaRamp", {p.dc, ramp}) == 1);
    p.clear(1, 0, 0);
    p.function("GDI32.dll", "SwapBuffers", {p.dc});
    CHECK(p.shown[0] == 0xff00ffffu);
}

// A card's own driver, loaded by its name: the same functions, GDI's among
// them; the MiniGL's own where it answers as itself, which take an address
// only once a program asks for them.
void testVoodooDriver() {
    x86::MediaLibraries::Machine voodoo;
    voodoo.voodooOpenGl = true;
    Program p(test::DrawThreads::kOne, voodoo, "3dfxvgl.dll");
    for (const char *name : {"glBegin", "glGetString", "wglCreateContext", "wglGetProcAddress", "wglSwapBuffers"})
        CHECK(p.process.provided("3dfxvgl.dll", name) &&
              p.process.provided("3dfxvgl.dll", name) == p.process.provided("opengl32", name));
    for (const char *name : {"glBegin", "glGetString", "wglMakeCurrent", "wglSwapBuffers"})
        CHECK(p.process.provided("3dfxgl.dll", name) == p.process.provided("opengl32", name));
    for (const char *name : {"wglCreateContext", "wglGetProcAddress", "wglChoosePixelFormat", "wglSetPixelFormat"}) {
        CHECK(!p.process.provided("3dfxgl.dll", name));
        const uint32_t at = p.address("3dfxgl.dll", name);
        CHECK(at && at != p.process.provided("opengl32", name) && p.process.provided("3dfxgl.dll", name) == at);
    }
    const Program plain;
    CHECK(!plain.process.providesAny("3dfxvgl.dll"));
}

x86::MediaLibraries::Machine miniGlMachine(bool filter) {
    x86::MediaLibraries::Machine m;
    m.voodooOpenGl = true;
    m.voodoo = glide::voodoo2Board();
    if (filter)
        m.voodoo->videoFilter = glide::VideoFilter::kOn;
    return m;
}

// The MiniGL as a game finds it in 3dfxgl.dll: the answers of the one
// Quake II's demo came with, and a Voodoo's 16 bits.
void testMiniGl() {
    Program p(test::DrawThreads::kOne, miniGlMachine(false), "3dfxgl.dll");
    const auto string = [&p](uint32_t name) { return p.cpu.string(p("glGetString", name)); };
    CHECK(string(gl::kVendor) == "3Dfx Interactive Inc.");
    CHECK(string(gl::kVendor + 1) == "3Dfx Interactive Voodoo(tm)");
    CHECK(string(gl::kVendor + 2) == "1.1");
    CHECK(string(gl::kVendor + 3) ==
          "3DFX_set_global_palette WGL_EXT_swap_control GL_EXT_paletted_texture GL_EXT_shared_texture_palette");
    CHECK(p.integer(gl::kMaxTextureSize) == 256);
    CHECK(p.integer(gl::kRedBits) == 5 && p.integer(gl::kGreenBits) == 6 && p.integer(gl::kDepthBits) == 16 &&
          p.integer(gl::kStencilBits) == 0);
    // Its pixel formats: none described, 1 chosen, 1 taken alone.
    const uint32_t descriptor = p.memory(40);
    CHECK(p.function("3dfxgl.dll", "wglDescribePixelFormat", {p.dc, 1, 40, descriptor}) == 0);
    CHECK(p.function("3dfxgl.dll", "wglChoosePixelFormat", {p.dc, descriptor}) == 1);
    CHECK(p.function("3dfxgl.dll", "wglSetPixelFormat", {p.dc, 2, descriptor}) == 0);
    CHECK(p.function("3dfxgl.dll", "wglGetPixelFormat", {p.dc}) == 0);

    // No texture larger than 256; GLU's mipmaps start there.
    p("glTexImage2D", gl::kTexture2d, 0, gl::kRgba, 512, 512, 0, gl::kRgba, gl::kUnsignedByte, 0u);
    CHECK(p("glGetError") == gl::kInvalidValue);
    p("glTexImage2D", gl::kTexture2d, 0, gl::kRgba, 256, 256, 0, gl::kRgba, gl::kUnsignedByte, 0u);
    CHECK(p.fine());
    const uint32_t width = p.memory(4);
    p("glTexImage2D", gl::kProxyTexture2d, 0, gl::kRgba, 512, 512, 0, gl::kRgba, gl::kUnsignedByte, 0u);
    p("glGetTexLevelParameteriv", gl::kProxyTexture2d, 0, gl::kTextureWidth, width);
    CHECK(p.cpu.read32(width) == 0);
    const uint32_t picture = p.bytes(std::vector<uint8_t>(size_t(600) * 600 * 4, 0x80));
    CHECK(p.function("glu32.dll", "gluBuild2DMipmaps",
                     {gl::kTexture2d, 4, 600, 600, gl::kRgba, gl::kUnsignedByte, picture}) == 0);
    p("glGetTexLevelParameteriv", gl::kTexture2d, 0, gl::kTextureWidth, width);
    CHECK(p.cpu.read32(width) == 256);

    // The palette every 8-bit texture shares, as 0x00RRGGBB.
    std::vector<uint32_t> colours(256);
    for (uint32_t i = 0; i < 256; ++i)
        colours[i] = i << 16 | (255 - i) << 8 | 0x40;
    p("3DFX_set_global_palette", p.words(colours));
    const uint32_t table = p.memory(256 * 4);
    p("glGetColorTableEXT", gl::kSharedTexturePalette, gl::kRgba, gl::kUnsignedByte, table);
    CHECK(p.cpu.read32(table + 4 * 7) == (0xff000000u | 0x40u << 16 | (255u - 7) << 8 | 7));
    CHECK(p.fine());

    // Drawn in 5:6:5, and shown on the screen as the board's own picture.
    p.flat();
    p.clear();
    p("glColor3f", 0.3f, 0.3f, 0.3f);
    p.quad(0, 0, float(test::kGlWidth), float(test::kGlHeight));
    const uint32_t plain = p.pixel(5, 5) & 0xffffff;
    // 0.3 of 31 steps, to the nearest: 9, widened by its top bits.
    CHECK(plain == (0x4a4d4au));
    p.function("3dfxgl.dll", "wglSwapBuffers", {p.dc});
    CHECK(p.shown.size() == size_t(test::kGlWidth * test::kGlHeight) && p.shownLooked);
    CHECK((p.shown[0] & 0xffffff) == plain);

    // Dithered by GL_DITHER, where the player lets a game dither.
    const auto levels = [&p] {
        std::set<uint32_t> seen;
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                seen.insert(p.pixel(8 + x, 8 + y) & 0xffffff);
        return seen;
    };
    CHECK(levels().size() == 1);
    p.media.directX().dither = true;
    p.quad(0, 0, float(test::kGlWidth), float(test::kGlHeight));
    const std::set<uint32_t> dithered = levels();
    // Red and blue are 9.3 steps of 31, green 18.9 of 63: each a step either way of the nearest in some places.
    CHECK(dithered.size() == 3 && dithered.count(plain) && dithered.count(0x524d52u) && dithered.count(0x4a494au));
    p("glDisable", gl::kDither);
    p.quad(0, 0, float(test::kGlWidth), float(test::kGlHeight));
    CHECK(levels().size() == 1);
    CHECK(p.fine());

    // The same dither through the board's video filter is smoothed out.
    Program q(test::DrawThreads::kOne, miniGlMachine(true), "3dfxgl.dll");
    q.media.directX().dither = true;
    q.flat();
    q("glColor3f", 0.3f, 0.3f, 0.3f);
    q.quad(0, 0, float(test::kGlWidth), float(test::kGlHeight));
    q.function("3dfxgl.dll", "wglSwapBuffers", {q.dc});
    // The dither's spread of 8 levels comes back to within 2 of 0.3's 76.5.
    CHECK(q.shownLooked);
    for (int i = 0; i < 16; ++i)
        CHECK(test::near(q.shown[size_t(8 + i / 4) * size_t(test::kGlWidth) + size_t(8 + i % 4)], 0x4d4d4du, 2));

    // opengl32.dll's context answers as Reluva's.
    Program r;
    CHECK(r.cpu.string(r("glGetString", gl::kVendor)) == "Reluva" && r.integer(gl::kMaxTextureSize) == 2048);
}

// A 5:6:5 pixel as glReadPixels gives it, each channel to the nearest of 255.
uint32_t widened(uint16_t v) {
    const auto to8 = [](uint32_t c, uint32_t most) { return (c * 255 + most / 2) / most; };
    return to8(v >> 11, 31) << 16 | to8(v >> 5 & 0x3f, 63) << 8 | to8(v & 0x1f, 31);
}

using Rgba = std::array<float, 4>;

// A pipeline on the test's board, drawing where Reluva's MiniGL does.
struct Voodoo {
    glide::Pipeline pipe{glide::voodoo2Board()};
    Voodoo() {
        CHECK(pipe.open(kWidth, kHeight, 2, 1));
        std::fill_n(pipe.buffer(glide::kBufferBack), kWidth * kHeight, uint16_t(0));
        std::fill_n(pipe.buffer(glide::kBufferAux), kWidth * kHeight, uint16_t(0xffff));
        glide::State &s = pipe.state();
        s.clip[2] = kWidth;
        s.clip[3] = kHeight;
        s.color = {{glide::kFuncLocal, glide::kFactorZero, false}, glide::kLocalIterated, glide::kOtherIterated};
        s.alpha = s.color;
        s.depthMode = glide::kDepthDisable;
        s.depthFunc = glide::kCmpAlways;
        s.alphaMask = false;
    }
    // A corner of a triangle, from OpenGL's window place: y up, depth 0 to
    // 1. Glide's pixel centres are at halves, as OpenGL's.
    static glide::Vertex at(float x, float y, float depth, Rgba c, float oow = 1) {
        glide::Vertex v;
        v.x = x;
        v.y = float(kHeight) - y;
        v.ooz = depth * 65535.0f;
        v.oow = oow;
        v.r = c[0] * 255.0f, v.g = c[1] * 255.0f, v.b = c[2] * 255.0f, v.a = c[3] * 255.0f;
        return v;
    }
    void quad(glide::Vertex a, glide::Vertex b, glide::Vertex c, glide::Vertex d) {
        pipe.triangle(a, b, c);
        pipe.triangle(a, c, d);
    }
    uint32_t pixel(int x, int y) const {
        return widened(pipe.buffer(glide::kBufferBack)[size_t(kHeight - 1 - y) * size_t(kWidth) + size_t(x)]);
    }
};

// The pixels that differ between the MiniGL's back buffer and the pipeline's.
int differences(Program &p, const Voodoo &v) {
    const std::vector<uint32_t> got = p.picture();
    int wrong = 0;
    for (int y = 0; y < kHeight; ++y)
        for (int x = 0; x < kWidth; ++x)
            if ((got[size_t(y) * size_t(kWidth) + size_t(x)] & 0xffffff) != v.pixel(x, y) && wrong++ < 4)
                std::printf("  (%d, %d): %06x, not %06x\n", x, y,
                            got[size_t(y) * size_t(kWidth) + size_t(x)] & 0xffffff, v.pixel(x, y));
    return wrong;
}

// The MiniGL's triangles drawn by the board's own pipeline: the same
// pixels, dither and all, as the pipeline gives the same triangles drawn
// as a Glide game would; and what the board can't draw left to Direct3D's
// pixel code, between them.
void testMiniGlPipeline() {
    x86::MediaLibraries::Machine machine = miniGlMachine(false);
    machine.voodooOpenGlPipeline = true;
    Program p(test::DrawThreads::kOne, machine, "3dfxgl.dll");
    p.media.directX().dither = true;
    Voodoo v;
    glide::State &s = v.pipe.state();
    p.flat();
    p.clear();

    // Shaded, and dithered to 16 bits.
    p("glBegin", gl::kTriangles);
    p("glColor3f", 1.0f, 0.0f, 0.0f), p("glVertex3f", 4.0f, 4.0f, 0.0f);
    p("glColor3f", 0.0f, 1.0f, 0.0f), p("glVertex3f", 60.0f, 6.0f, 0.0f);
    p("glColor3f", 0.0f, 0.0f, 1.0f), p("glVertex3f", 30.0f, 44.0f, 0.0f);
    p("glEnd");
    v.pipe.triangle(Voodoo::at(4, 4, 0.5f, Rgba{1, 0, 0, 1}), Voodoo::at(60, 6, 0.5f, Rgba{0, 1, 0, 1}),
                    Voodoo::at(30, 44, 0.5f, Rgba{0, 0, 1, 1}));
    CHECK(differences(p, v) == 0);

    // An 8-bit texture through the shared palette, filtered, times the
    // colour, in front by the depth buffer.
    std::vector<uint32_t> colours(256);
    for (uint32_t i = 0; i < 256; ++i)
        colours[i] = (i * 37 & 0xff) << 16 | (i * 91 & 0xff) << 8 | (255 - i);
    p("3DFX_set_global_palette", p.words(colours));
    p("glEnable", gl::kSharedTexturePalette);
    std::vector<uint8_t> indices(64);
    for (size_t i = 0; i < indices.size(); ++i)
        indices[i] = uint8_t(i * 13 + 5);
    p("glTexParameteri", gl::kTexture2d, gl::kTextureMinFilter, gl::kLinear);
    p("glTexParameteri", gl::kTexture2d, gl::kTextureMagFilter, gl::kLinear);
    p("glTexImage2D", gl::kTexture2d, 0, gl::kColorIndex8, 8, 8, 0, gl::kColorIndex, gl::kUnsignedByte,
      p.bytes(indices));
    p("glEnable", gl::kTexture2d);
    p("glEnable", gl::kDepthTest);
    p("glDepthFunc", gl::kLess);
    p("glColor3f", 0.8f, 0.6f, 1.0f);
    p.quad(10, 10, 50, 40, -0.5f);
    CHECK(p.fine());
    std::vector<uint32_t> table(256);
    for (size_t i = 0; i < 256; ++i)
        table[i] = colours[i];
    v.pipe.setPalette(0, 0, 255, table.data());
    glide::TextureInfo info{3, 3, 0, glide::kTexP8};
    const uint32_t start = v.pipe.textureBase();
    v.pipe.downloadLevel(0, start, info, glide::kLevelsBoth, 3, indices.data(), 0, 7);
    glide::TmuState &t = s.tmus[0];
    t.hasSource = true, t.start = start, t.evenOdd = glide::kLevelsBoth, t.info = info;
    t.minFilter = t.magFilter = glide::kFilterBilinear;
    t.rgb = t.alpha = {glide::kFuncLocal, glide::kFactorZero, false};
    s.color = {{glide::kFuncScaleOther, glide::kFactorLocal, false}, glide::kLocalIterated, glide::kOtherTexture};
    s.alpha = {{glide::kFuncScaleOther, glide::kFactorLocalAlpha, false}, glide::kLocalIterated, glide::kOtherTexture};
    s.depthMode = glide::kDepthZBuffer;
    s.depthFunc = glide::kCmpLess;
    s.depthMask = true;
    const auto textured = [](float x, float y, float sow, float tow) {
        glide::Vertex c = Voodoo::at(x, y, 0.75f, Rgba{0.8f, 0.6f, 1, 1});
        c.tmu[0] = {sow, tow, 1};
        return c;
    };
    v.quad(textured(10, 10, 0, 0), textured(50, 10, 256, 0), textured(50, 40, 256, 256), textured(10, 40, 0, 256));
    CHECK(differences(p, v) == 0);

    // Half see-through, and behind the texture where they cross.
    p("glDisable", gl::kTexture2d);
    p("glEnable", gl::kBlend);
    p("glBlendFunc", gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    p("glColor4f", 0.0f, 0.2f, 1.0f, 0.5f);
    p.quad(20, 5, 40, 45, -0.75f);
    t.hasSource = false;
    s.color = {{glide::kFuncLocal, glide::kFactorZero, false}, glide::kLocalIterated, glide::kOtherIterated};
    s.alpha = s.color;
    s.blendRgbSrc = glide::kBlendSrcAlpha;
    s.blendRgbDst = glide::kBlendOneMinusSrcAlpha;
    v.quad(Voodoo::at(20, 5, 0.875f, Rgba{0, 0.2f, 1, 0.5f}), Voodoo::at(40, 5, 0.875f, Rgba{0, 0.2f, 1, 0.5f}),
           Voodoo::at(40, 45, 0.875f, Rgba{0, 0.2f, 1, 0.5f}), Voodoo::at(20, 45, 0.875f, Rgba{0, 0.2f, 1, 0.5f}));
    CHECK(differences(p, v) == 0);

    // A logic op, which the board hasn't, drawn by Direct3D's pixel code on
    // what the pipeline drew, and the pipeline drawing on after it with the
    // depth it left.
    p("glDisable", gl::kBlend);
    p("glDisable", gl::kDepthTest);
    p("glEnable", gl::kColorLogicOp);
    p("glLogicOp", gl::kXor);
    p("glColor3f", 1.0f, 1.0f, 1.0f);
    p.quad(24, 20, 34, 30);
    p("glDisable", gl::kColorLogicOp);
    uint16_t *back = v.pipe.buffer(glide::kBufferBack);
    for (int y = kHeight - 30; y < kHeight - 20; ++y)
        for (int x = 24; x < 34; ++x)
            back[size_t(y) * size_t(kWidth) + size_t(x)] ^= 0xffff;
    CHECK(differences(p, v) == 0);
    p("glEnable", gl::kDepthTest);
    p("glColor3f", 0.5f, 0.5f, 0.25f);
    p.quad(0, 0, 64, 20, -0.6f);
    s.blendRgbSrc = glide::kBlendOne;
    s.blendRgbDst = glide::kBlendZero;
    v.quad(Voodoo::at(0, 0, 0.8f, Rgba{0.5f, 0.5f, 0.25f, 1}), Voodoo::at(64, 0, 0.8f, Rgba{0.5f, 0.5f, 0.25f, 1}),
           Voodoo::at(64, 20, 0.8f, Rgba{0.5f, 0.5f, 0.25f, 1}), Voodoo::at(0, 20, 0.8f, Rgba{0.5f, 0.5f, 0.25f, 1}));
    CHECK(differences(p, v) == 0);
    CHECK(p.fine());

    // Shown as drawn.
    const std::vector<uint32_t> drawn = p.picture();
    p.function("3dfxgl.dll", "wglSwapBuffers", {p.dc});
    CHECK(p.shown.size() == drawn.size());
    for (int y = 0; y < kHeight && p.shown.size() == drawn.size(); y += 7)
        CHECK((p.shown[size_t(kHeight - 1 - y) * size_t(kWidth) + 3] & 0xffffff) ==
              (drawn[size_t(y) * size_t(kWidth) + 3] & 0xffffff));
}

// The fog table, from OpenGL's linear fog of a distance that in a
// perspective view is w.
void testMiniGlFog() {
    x86::MediaLibraries::Machine machine = miniGlMachine(false);
    machine.voodooOpenGlPipeline = true;
    Program p(test::DrawThreads::kOne, machine, "3dfxgl.dll");
    p("glDisable", gl::kDither);
    p("glMatrixMode", gl::kProjection);
    p("glLoadIdentity");
    p("glFrustum", -1.0, 1.0, -1.0, 1.0, 1.0, 1000.0);
    p("glMatrixMode", gl::kModelview);
    p("glLoadIdentity");
    p.clear();
    p("glEnable", gl::kFog);
    p("glFogi", gl::kFogMode, gl::kLinear);
    p("glFogf", gl::kFogStart, 10.0f);
    p("glFogf", gl::kFogEnd, 200.0f);
    p("glFogfv", gl::kFogColor, p.floats({0.25f, 0.5f, 1.0f, 1.0f}));
    p("glColor3f", 1.0f, 0.0f, 0.0f);
    constexpr float kDistance = 60;
    p.quad(-kDistance, -kDistance, kDistance, kDistance, -kDistance);
    Voodoo v;
    glide::State &s = v.pipe.state();
    s.dither = glide::kDitherDisable;
    s.fogMode = glide::kFogWithTable;
    s.fogColor = 0x4080ff;
    for (int i = 0; i < 64; ++i)
        s.fogTable[size_t(i)] = uint8_t(std::clamp(std::lround((glide::fogTableW(i) - 10) / 190 * 255), 0L, 255L));
    v.quad(Voodoo::at(0, 0, 0, Rgba{1, 0, 0, 1}, 1 / kDistance), Voodoo::at(64, 0, 0, Rgba{1, 0, 0, 1}, 1 / kDistance),
           Voodoo::at(64, 48, 0, Rgba{1, 0, 0, 1}, 1 / kDistance),
           Voodoo::at(0, 48, 0, Rgba{1, 0, 0, 1}, 1 / kDistance));
    CHECK(differences(p, v) == 0);
    // Between the fog's colour and red, a quarter of the way at 60 of 10 to 200.
    const uint32_t middle = p.pixel(32, 24);
    CHECK((middle >> 16) > 0xa0 && (middle & 0xff) > 0x30 && (middle & 0xff) < 0x80);
}

void testMatrices() {
    Program p;
    p("glLoadIdentity");
    p("glTranslatef", 1.0f, 2.0f, 3.0f);
    p("glRotated", 90.0, 0.0, 0.0, 2.0);
    p("glScalef", 2.0f, 3.0f, 4.0f);
    // x goes to y, twice as far; y to -x, three times.
    const std::vector<float> expected = {0, 2, 0, 0, -3, 0, 0, 0, 0, 0, 4, 0, 1, 2, 3, 1};
    std::vector<float> m = p.numbers(gl::kModelviewMatrix, 16);
    for (size_t i = 0; i < 16; ++i)
        CHECK(near(m[i], expected[i]));
    p("glPushMatrix");
    p("glLoadIdentity");
    CHECK(p.integer(gl::kModelviewStackDepth) == 2);
    p("glPopMatrix");
    CHECK(near(p.numbers(gl::kModelviewMatrix, 16)[13], 2));
    p("glMatrixMode", gl::kProjection);
    p("glLoadIdentity");
    p("glFrustum", -1.0, 1.0, -0.5, 0.5, 1.0, 3.0);
    m = p.numbers(gl::kProjectionMatrix, 16);
    CHECK(near(m[0], 1) && near(m[5], 2) && near(m[10], -2) && near(m[11], -1) && near(m[14], -3) && near(m[15], 0));

    // Attributes pushed, and only those asked for put back.
    p("glPushAttrib", gl::kEnableBit | gl::kColorBufferBit);
    p("glEnable", gl::kBlend);
    p("glEnable", gl::kFog);
    p("glBlendFunc", gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    p("glDepthFunc", gl::kGreater);
    p("glPopAttrib");
    CHECK(p("glIsEnabled", gl::kBlend) == 0 && p("glIsEnabled", gl::kFog) == 0);
    CHECK(p.integer(gl::kBlendSrc) == int(gl::kOne) && p.integer(gl::kDepthFunc) == int(gl::kGreater));
    // Colours as whole numbers fill their range.
    p("glColor3f", 1.0f, 0.0f, 0.5f);
    CHECK(p.integer(gl::kCurrentColor) == 0x7fffffff);
    p("glColor3ub", 255, 0, 51);
    CHECK(near(p.numbers(gl::kCurrentColor, 4)[2], 0.2f));
    CHECK(p.fine());
}

void testPlaces(Threads threads) {
    Program p(threads);
    p.flat();
    p.clear();
    p("glColor3f", 1.0f, 0.0f, 0.0f);
    p.quad(10, 20, 14, 22);
    // Exactly the pixels whose centres are in it.
    const std::vector<uint32_t> all = p.picture();
    for (int y = 0; y < kHeight; ++y)
        for (int x = 0; x < kWidth; ++x)
            CHECK((all[size_t(y * kWidth + x)] & 0xffffff) ==
                  (x >= 10 && x < 14 && y >= 20 && y < 22 ? 0xff0000u : 0u));

    // The scissor and the colour mask hold back a clear too.
    p("glEnable", gl::kScissorTest);
    p("glScissor", 0, 0, 8, 8);
    p("glColorMask", 0, 1, 1, 1);
    p.clear(1, 1, 1);
    p("glColorMask", 1, 1, 1, 1);
    p("glDisable", gl::kScissorTest);
    CHECK(p.pixel(7, 7) == 0x00ffff && p.pixel(8, 7) == 0 && p.pixel(7, 8) == 0);

    // Depth, nearest first or last, and stencil.
    p.clear();
    p("glEnable", gl::kDepthTest);
    p("glColor3f", 0.0f, 1.0f, 0.0f);
    p.quad(0, 0, 20, 20, 0.5f);
    p("glColor3f", 0.0f, 0.0f, 1.0f);
    p.quad(10, 0, 30, 20, 0);
    CHECK(p.pixel(15, 5) == 0x00ff00 && p.pixel(25, 5) == 0x0000ff);
    p("glDisable", gl::kDepthTest);
    p("glEnable", gl::kStencilTest);
    p("glStencilFunc", gl::kAlways, 1, 0xff);
    p("glStencilOp", gl::kKeep, gl::kKeep, gl::kReplace);
    p.quad(0, 0, 10, 48);
    p("glStencilFunc", gl::kEqual, 1, 0xff);
    p("glColor3f", 1.0f, 1.0f, 0.0f);
    p.quad(0, 0, 64, 48);
    CHECK(p.pixel(9, 40) == 0xffff00 && p.pixel(10, 40) == 0);
    p("glDisable", gl::kStencilTest);

    // Culled by which way round it is, and shown by its mode.
    p.clear();
    p("glEnable", gl::kCullFace);
    p("glColor3f", 1.0f, 1.0f, 1.0f);
    p.quad(0, 0, 10, 10);
    p.quad(30, 0, 20, 10); // from right to left: the back
    CHECK(p.pixel(5, 5) == 0xffffff && p.pixel(25, 5) == 0);
    p("glCullFace", gl::kFront);
    p.quad(0, 20, 10, 30);
    p.quad(30, 20, 20, 30);
    CHECK(p.pixel(5, 25) == 0 && p.pixel(25, 25) == 0xffffff);
    p("glDisable", gl::kCullFace);
    p.clear();
    p("glPolygonMode", gl::kFrontAndBack, gl::kLine);
    p.quad(10.5f, 10.5f, 20.5f, 20.5f);
    CHECK(p.pixel(15, 15) == 0 && p.pixel(10, 15) == 0xffffff && p.pixel(20, 15) == 0xffffff);
    CHECK(p.pixel(15, 10) == 0xffffff && p.pixel(15, 20) == 0xffffff && p.pixel(9, 15) == 0);
    p("glPolygonMode", gl::kFrontAndBack, gl::kFill);

    // Points and lines: as wide as asked, and stippled.
    p.clear();
    p("glPointSize", 3.0f);
    p("glBegin", gl::kPoints);
    p("glVertex2f", 5.5f, 5.5f);
    p("glEnd");
    CHECK(p.pixel(4, 4) == 0xffffff && p.pixel(6, 6) == 0xffffff && p.pixel(3, 5) == 0 && p.pixel(7, 5) == 0);
    p("glEnable", gl::kLineStipple);
    p("glLineStipple", 2, 0x5555);
    p("glBegin", gl::kLines);
    p("glVertex2f", 10.5f, 30.5f), p("glVertex2f", 26.5f, 30.5f);
    p("glEnd");
    for (int x = 0; x < 16; ++x)
        CHECK(p.pixel(10 + x, 30) == (x / 2 % 2 ? 0u : 0xffffffu));
    p("glDisable", gl::kLineStipple);

    // A polygon stipple: every other row.
    std::vector<uint8_t> pattern(128);
    for (size_t i = 0; i < 128; ++i)
        pattern[i] = i / 4 % 2 ? 0xff : 0xf0;
    p("glPolygonStipple", p.bytes(pattern));
    p("glEnable", gl::kPolygonStipple);
    p.clear();
    p.quad(0, 0, 64, 48);
    CHECK(p.pixel(3, 0) == 0xffffff && p.pixel(4, 0) == 0 && p.pixel(4, 1) == 0xffffff && p.pixel(35, 32) == 0xffffff);
    p("glDisable", gl::kPolygonStipple);

    // Clip planes, in the eye's space as they're given.
    p.clear();
    const uint32_t plane = p.memory(32);
    p.cpu.write32(plane + 4, 0x3ff00000); // x + 0y + 0z - 32
    p.cpu.write32(plane + 28, 0xc0400000);
    p("glClipPlane", gl::kClipPlane0, plane);
    p("glEnable", gl::kClipPlane0);
    p.quad(0, 0, 64, 48);
    p("glDisable", gl::kClipPlane0);
    CHECK(p.pixel(31, 10) == 0 && p.pixel(32, 10) == 0xffffff);

    // Logic operations.
    p("glEnable", gl::kColorLogicOp);
    p("glLogicOp", gl::kXor);
    p("glColor3ub", 0xff, 0x0f, 0);
    p.quad(0, 0, 64, 48);
    p("glDisable", gl::kColorLogicOp);
    CHECK(p.pixel(10, 10) == 0xff0f00 && p.pixel(40, 10) == 0x00f0ff);
    CHECK(p.fine());
}

void testLighting(Threads threads) {
    Program p(threads);
    p.flat();
    p.clear();
    // One light straight on, one at an angle: the specification's equation.
    p("glEnable", gl::kLighting);
    p("glEnable", gl::kLight0);
    p("glLightfv", gl::kLight0, gl::kPosition, p.floats({0, 0.6f, 0.8f, 0}));
    p("glLightfv", gl::kLight0, gl::kDiffuse, p.floats({1, 0.5f, 0.25f, 1}));
    p("glLightfv", gl::kLight0, gl::kAmbient, p.floats({0.1f, 0.1f, 0.1f, 1}));
    p("glLightfv", gl::kLight0, gl::kSpecular, p.floats({0, 0, 0, 1}));
    p("glMaterialfv", gl::kFront, gl::kAmbientAndDiffuse, p.floats({0.5f, 0.5f, 0.5f, 1}));
    p("glNormal3f", 0.0f, 0.0f, 1.0f);
    p.quad(0, 0, 20, 20);
    // ambient .5 x (.2 + .1), diffuse .5 x .8 x the light's
    const auto byte = [](double v) { return uint32_t(std::lround(v * 255)); };
    CHECK(near(p.pixel(10, 10), byte(0.55) << 16 | byte(0.35) << 8 | byte(0.25)));
    // The colour as the material's.
    p("glEnable", gl::kColorMaterial);
    p("glColor3f", 1.0f, 0.0f, 0.0f);
    p.quad(20, 0, 40, 20);
    CHECK(near(p.pixel(30, 10), 0xff0000));
    p("glDisable", gl::kColorMaterial);
    // The back, lit from behind, by its own material.
    p("glLightModeli", gl::kLightModelTwoSide, 1);
    p("glMaterialfv", gl::kBack, gl::kAmbientAndDiffuse, p.floats({0, 0, 1, 1}));
    p("glNormal3f", 0.0f, 0.0f, -1.0f);
    p.quad(60, 0, 40, 20);
    CHECK(near(p.pixel(50, 10), byte(0.2 + 0.1 + 0.8 * 0.25)));
    p("glLightModeli", gl::kLightModelTwoSide, 0);
    // A spot that doesn't reach.
    p("glLightfv", gl::kLight0, gl::kPosition, p.floats({10, 10, 1, 1}));
    p("glLightf", gl::kLight0, gl::kSpotCutoff, 10.0f);
    p("glNormal3f", 0.0f, 0.0f, 1.0f);
    p("glMaterialfv", gl::kFront, gl::kAmbientAndDiffuse, p.floats({1, 1, 1, 1}));
    p.quad(40, 30, 60, 48);
    CHECK(near(p.pixel(50, 40), 0x333333));
    // Normals that have been scaled are put right if asked.
    p("glDisable", gl::kLight0);
    p("glEnable", gl::kLight1);
    p("glLightfv", gl::kLight1, gl::kDiffuse, p.floats({1, 1, 1, 1}));
    p("glScalef", 2.0f, 2.0f, 2.0f);
    p("glEnable", gl::kNormalize);
    p.quad(0, 11, 10, 20);
    CHECK(near(p.pixel(10, 30), 0xffffff));
    p("glDisable", gl::kNormalize);
    p("glMaterialfv", gl::kFront, gl::kAmbient, p.floats({0, 0, 0, 1}));
    p.quad(0, 11, 10, 20);
    CHECK(near(p.pixel(10, 30), 0x808080));
    CHECK(p.fine());
}

// 2 x 2: red, green over blue, white, as the texture has them from the bottom.
constexpr uint32_t kFour[4] = {0xffff0000u, 0xff00ff00u, 0x800000ffu, 0x40ffffffu};

void testTextures(Threads threads) {
    Program p(threads);
    p.flat();
    p.clear();
    p("glEnable", gl::kTexture2d);
    const uint32_t four = p.words({kFour, kFour + 4});
    p("glTexImage2D", gl::kTexture2d, 0, 4, 2, 2, 0, gl::kBgra, gl::kUnsignedByte, four);
    // Not complete without its smaller levels, so as if there's no texture.
    p("glColor3f", 1.0f, 1.0f, 0.0f);
    p.quad(0, 0, 8, 8);
    CHECK(p.pixel(2, 2) == 0xffff00);
    p("glTexParameteri", gl::kTexture2d, gl::kTextureMinFilter, gl::kNearest);
    p("glTexParameterf", gl::kTexture2d, gl::kTextureMagFilter, float(gl::kNearest));
    p("glColor3f", 1.0f, 1.0f, 1.0f);
    p.quad(0, 0, 8, 8);
    CHECK(p.pixel(1, 1) == 0xff0000 && p.pixel(6, 1) == 0x00ff00 && p.pixel(1, 6) == 0x0000ff &&
          p.pixel(6, 6) == 0xffffff);
    // Every environment, on the blue, whose alpha is a half (0x80).
    p("glTexEnvfv", gl::kTextureEnv, gl::kTextureEnvColor, p.floats({0, 1, 0, 1}));
    p("glColor4f", 0.5f, 0.0f, 0.5f, 1.0f);
    const std::pair<uint32_t, uint32_t> environments[] = {{gl::kModulate, 0x000080},
                                                          {gl::kReplace, 0x0000ff},
                                                          {gl::kDecal, 0x4000c0},
                                                          // half of it, and the constant by the blue
                                                          {gl::kBlend, 0x800000},
                                                          {gl::kAdd, 0x8000ff}};
    for (const auto &[mode, color] : environments) {
        p("glTexEnvi", gl::kTextureEnv, gl::kTextureEnvMode, mode);
        p.quad(0, 0, 8, 8);
        CHECK(near(p.pixel(1, 6), color));
    }
    // GL_ARB_texture_env_combine: the constant and the vertex's colour, by the texture's alpha.
    p("glTexEnvi", gl::kTextureEnv, gl::kTextureEnvMode, gl::kCombine);
    p("glTexEnvi", gl::kTextureEnv, gl::kCombineRgb, gl::kInterpolate);
    p("glTexEnvi", gl::kTextureEnv, gl::kSource0Rgb, gl::kConstant);
    p("glTexEnvi", gl::kTextureEnv, gl::kSource1Rgb, gl::kPrimaryColor);
    p("glTexEnvi", gl::kTextureEnv, gl::kSource2Rgb, gl::kTexture);
    p("glTexEnvi", gl::kTextureEnv, gl::kOperand2Rgb, gl::kSrcAlpha);
    p.quad(0, 0, 8, 8);
    CHECK(near(p.pixel(1, 6), 0x408040));
    p("glTexEnvi", gl::kTextureEnv, gl::kTextureEnvMode, gl::kReplace);

    // Its alpha blended, and tested.
    p.clear(0, 1, 0);
    p("glEnable", gl::kBlend);
    p("glBlendFunc", gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    p.quad(0, 0, 8, 8);
    CHECK(near(p.pixel(1, 6), 0x007f80));
    p("glDisable", gl::kBlend);
    p("glEnable", gl::kAlphaTest);
    p("glAlphaFunc", gl::kGreater, 0.3f);
    p.clear();
    p.quad(0, 0, 8, 8);
    CHECK(p.pixel(1, 6) == 0x0000ff && p.pixel(6, 6) == 0);
    p("glDisable", gl::kAlphaTest);

    // A part replaced, and each base format's colours.
    p("glTexSubImage2D", gl::kTexture2d, 0, 1, 0, 1, 1, gl::kRgb, gl::kUnsignedByte, p.bytes({1, 2, 3}));
    p.quad(0, 0, 8, 8);
    CHECK(p.pixel(6, 1) == 0x010203 && p.pixel(1, 1) == 0xff0000);
    const uint32_t grey = p.bytes({0x40, 0x80, 0xc0, 0xff});
    p("glPixelStorei", gl::kUnpackAlignment, 1);
    p("glTexImage2D", gl::kTexture2d, 0, gl::kLuminance, 2, 2, 0, gl::kLuminance, gl::kUnsignedByte, grey);
    p.quad(0, 0, 8, 8);
    CHECK(p.pixel(1, 1) == 0x404040 && p.pixel(6, 1) == 0x808080);
    p("glColor3f", 1.0f, 0.0f, 0.0f);
    p("glTexImage2D", gl::kTexture2d, 0, gl::kAlpha, 2, 2, 0, gl::kAlpha, gl::kUnsignedByte, grey);
    p.quad(0, 0, 8, 8);
    CHECK(p.pixel(1, 1) == 0xff0000);
    // 565, a row padded to four bytes.
    p("glPixelStorei", gl::kUnpackAlignment, 4);
    p("glTexImage2D", gl::kTexture2d, 0, gl::kRgb, 1, 2, 0, gl::kRgb, gl::kUnsignedShort565,
      p.words({0xaaaaf800u, 0xaaaa001fu}));
    p.quad(0, 0, 8, 8);
    CHECK(p.pixel(1, 1) == 0xff0000 && p.pixel(1, 6) == 0x0000ff);

    // A palette, its own.
    p("glColorTableEXT", gl::kTexture2d, gl::kRgb, 4, gl::kRgb, gl::kUnsignedByte,
      p.bytes({9, 9, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0}));
    p("glPixelStorei", gl::kUnpackAlignment, 1);
    p("glTexImage2D", gl::kTexture2d, 0, gl::kColorIndex8, 2, 1, 0, gl::kColorIndex, gl::kUnsignedByte,
      p.bytes({1, 3}));
    p.quad(0, 0, 8, 8);
    CHECK(p.pixel(1, 1) == 0x080706 && p.pixel(6, 1) == 0x020100);
    // S3TC: a block of its first colour alone.
    p("glCompressedTexImage2DARB", gl::kTexture2d, 0, gl::kCompressedRgbS3tcDxt1, 4, 4, 0, 8,
      p.words({0x0000f800u, 0}));
    p.quad(0, 0, 8, 8);
    CHECK(p.pixel(3, 3) == 0xff0000);
    CHECK(p.fine());

    // The level for its size: each of its own colour.
    p("glTexParameteri", gl::kTexture2d, gl::kTextureMinFilter, gl::kNearestMipmapNearest);
    const uint32_t colors[4] = {0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xffffffffu};
    for (int level = 0; level < 4; ++level)
        p("glTexImage2D", gl::kTexture2d, level, gl::kRgb, 8 >> level, 8 >> level, 0, gl::kBgra, gl::kUnsignedByte,
          p.words(std::vector<uint32_t>(64, colors[level])));
    for (int level = 0; level < 4; ++level) {
        p.quad(0, 0, float(8 >> level), float(8 >> level));
        CHECK(p.pixel(0, 0) == (colors[level] & 0xffffff));
    }
    // The player's say (DirectX::TextureDetail), smoothed: at half its
    // size, the level moved one on, then blended halfway to it.
    p("glTexParameteri", gl::kTexture2d, gl::kTextureMinFilter, gl::kLinearMipmapNearest);
    p.media.directX().textureDetail = {1, false};
    p.quad(0, 0, 4, 4);
    CHECK(p.pixel(1, 1) == 0x0000ff);
    p.media.directX().textureDetail = {0.5f, true};
    p.quad(0, 0, 4, 4);
    CHECK(p.pixel(1, 1) == 0x007f7f);
    p.media.directX().textureDetail = {};
    // Two units, one texture times the other.
    p.clear();
    p("glTexParameteri", gl::kTexture2d, gl::kTextureMinFilter, gl::kNearest);
    p("glActiveTextureARB", gl::kTexture1);
    p("glEnable", gl::kTexture2d);
    const uint32_t name = p.words({7});
    p("glBindTexture", gl::kTexture2d, p.cpu.read32(name));
    p("glTexParameteri", gl::kTexture2d, gl::kTextureMinFilter, gl::kNearest);
    p("glTexParameteri", gl::kTexture2d, gl::kTextureMagFilter, gl::kNearest);
    p("glTexImage2D", gl::kTexture2d, 0, gl::kRgb, 1, 1, 0, gl::kBgra, gl::kUnsignedByte, p.words({0xff80ff00u}));
    p("glActiveTextureARB", gl::kTexture0);
    p("glTexEnvi", gl::kTextureEnv, gl::kTextureEnvMode, gl::kReplace);
    p("glMultiTexCoord2fARB", gl::kTexture1, 0.5f, 0.5f);
    p.quad(0, 0, 8, 8);
    CHECK(near(p.pixel(3, 3), 0x800000));
    CHECK(p.fine());
}

// Lit, textured and blended: a floor in perspective with fog, and in front
// of it a glass square.
void scene(Program &p, int way) {
    const std::vector<float> floor = {-2, -1, -1, 2, -1, -1, 2, -1, -6, -2, -1, -6};
    const std::vector<float> coordinates = {0, 0, 2, 0, 2, 4, 0, 4};
    const std::vector<float> glass = {-0.8f, -0.8f, -2, 0.8f, -0.8f, -2, 0.8f, 0.7f, -3, -0.8f, 0.7f, -3};
    p("glMatrixMode", gl::kProjection);
    p("glLoadIdentity");
    p("glFrustum", -0.5, 0.5, -0.375, 0.375, 0.5, 20.0);
    p("glMatrixMode", gl::kModelview);
    p("glLoadIdentity");
    p.clear(0.1f, 0.2f, 0.3f);
    p("glEnable", gl::kDepthTest);
    p("glEnable", gl::kLighting);
    p("glEnable", gl::kLight0);
    p("glLightfv", gl::kLight0, gl::kPosition, p.floats({0, 1, -2, 1}));
    p("glEnable", gl::kFog);
    p("glFogi", gl::kFogMode, gl::kLinear);
    p("glFogf", gl::kFogStart, 2.0f);
    p("glFogf", gl::kFogEnd, 8.0f);
    p("glFogfv", gl::kFogColor, p.floats({0.1f, 0.2f, 0.3f, 1}));
    p("glEnable", gl::kTexture2d);
    p("glTexParameteri", gl::kTexture2d, gl::kTextureMinFilter, gl::kLinear);
    p("glTexImage2D", gl::kTexture2d, 0, gl::kRgba, 2, 2, 0, gl::kBgra, gl::kUnsignedByte, p.words({kFour, kFour + 4}));
    p("glBlendFunc", gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    const auto shape = [&](const std::vector<float> &v, const std::vector<float> &normal) {
        p("glNormal3fv", p.floats(normal));
        if (way == 2) { // arrays, by numbers
            p("glEnableClientState", gl::kVertexArray);
            p("glEnableClientState", gl::kTextureCoordArray);
            p("glVertexPointer", 3, gl::kFloat, 0, p.floats(v));
            p("glTexCoordPointer", 2, gl::kFloat, 0, p.floats(coordinates));
            p("glDrawElements", gl::kTriangles, 6, gl::kUnsignedShort,
              p.words({0x00010000u, 0x00000002u, 0x00030002u}));
            return;
        }
        p("glBegin", way == 3 ? gl::kPolygon : gl::kTriangles);
        for (const size_t i : way == 3 ? std::vector<size_t>{0, 1, 2, 3} : std::vector<size_t>{0, 1, 2, 0, 2, 3}) {
            p("glTexCoord2f", coordinates[2 * i], coordinates[2 * i + 1]);
            p("glVertex3f", v[3 * i], v[3 * i + 1], v[3 * i + 2]);
        }
        p("glEnd");
    };
    if (way == 1) // kept in a list, then drawn from it
        p("glNewList", 5, gl::kCompile);
    p("glDisable", gl::kBlend);
    shape(floor, {0, 1, 0});
    p("glEnable", gl::kBlend);
    shape(glass, {0, 0, 1});
    if (way == 1) {
        p("glEndList");
        CHECK(p("glIsList", 5) == 1);
        p("glCallList", 5);
    }
    CHECK(p.fine());
}

void testScene() {
    std::vector<uint32_t> first;
    for (int way = 0; way < 4; ++way) {
        Program p;
        scene(p, way);
        const std::vector<uint32_t> all = p.picture();
        if (first.empty())
            first = all;
        CHECK(all == first);
    }
    // Something of each: the sky, the floor, the glass over both.
    const uint32_t sky = first[size_t(kWidth * 47)] & 0xffffff;
    CHECK(near(sky, 0x1a334d, 1));
    CHECK((first[size_t(kWidth * 2 + 5)] & 0xffffff) != sky);
    CHECK((first[size_t(kWidth * 28 + 32)] & 0xffffff) != sky);
}

void testPixels(Threads threads) {
    Program p(threads);
    p.flat();
    p.clear();
    p("glRasterPos2i", 10, 10);
    p("glDrawPixels", 2, 2, gl::kBgra, gl::kUnsignedByte, p.words({kFour, kFour + 4}));
    CHECK(p.pixel(10, 10) == 0xff0000 && p.pixel(11, 10) == 0x00ff00 && p.pixel(10, 11) == 0x0000ff &&
          p.pixel(11, 11) == 0xffffff && p.pixel(12, 10) == 0 && p.pixel(9, 10) == 0);
    // Zoomed, upside down, as pictures stored from the top are drawn.
    p("glPixelZoom", 2.0f, -2.0f);
    p("glRasterPos2i", 20, 20);
    p("glDrawPixels", 2, 2, gl::kBgra, gl::kUnsignedByte, p.words({kFour, kFour + 4}));
    CHECK(p.pixel(20, 19) == 0xff0000 && p.pixel(23, 18) == 0x00ff00 && p.pixel(20, 16) == 0x0000ff &&
          p.pixel(20, 20) == 0);
    p("glPixelZoom", 1.0f, 1.0f);
    p("glRasterPos2i", 40, 10);
    p("glCopyPixels", 10, 10, 2, 2, gl::kColor);
    CHECK(p.pixel(40, 10) == 0xff0000 && p.pixel(41, 11) == 0xffffff);
    // Through a scale and a bias, and an index through maps.
    p("glPixelTransferf", gl::kRedScale, 0.5f);
    p("glPixelTransferf", gl::kBlueBias, 1.0f);
    p("glDrawPixels", 1, 1, gl::kBgra, gl::kUnsignedByte, p.words({kFour[0]}));
    p("glPixelTransferf", gl::kRedScale, 1.0f); // which reading goes through too
    p("glPixelTransferf", gl::kBlueBias, 0.0f);
    CHECK(near(p.pixel(40, 10), 0x8000ff));
    p("glPixelMapfv", gl::kPixelMapIToR, 2, p.floats({0, 1}));
    p("glPixelMapfv", gl::kPixelMapIToG, 2, p.floats({1, 0}));
    p("glDrawPixels", 2, 1, gl::kColorIndex, gl::kUnsignedByte, p.bytes({0, 1}));
    CHECK(p.pixel(40, 10) == 0x00ff00 && p.pixel(41, 10) == 0xff0000);

    // A bitmap, in the colour the raster position was set with; and its move.
    p.clear();
    p("glColor3f", 1.0f, 1.0f, 0.0f);
    p("glRasterPos2i", 5, 5);
    p("glColor3f", 0.0f, 0.0f, 0.0f);
    p("glPixelStorei", gl::kUnpackAlignment, 1);
    p("glBitmap", 3, 2, 1.0f, 0.0f, 8.0f, 0.0f, p.bytes({0xa0, 0x40}));
    CHECK(p.pixel(4, 5) == 0xffff00 && p.pixel(5, 5) == 0 && p.pixel(6, 5) == 0xffff00 && p.pixel(5, 6) == 0xffff00);
    CHECK(near(p.numbers(gl::kCurrentRasterPosition, 4)[0], 13));

    // Depth, read and drawn, as fractions.
    p("glEnable", gl::kDepthTest);
    p.quad(0, 0, 10, 10, 0);
    const uint32_t depth = p.memory(4);
    p("glReadPixels", 5, 5, 1, 1, gl::kDepthComponent, gl::kFloat, depth);
    CHECK(near(std::bit_cast<float>(p.cpu.read32(depth)), 0.5f));
    p("glDepthFunc", gl::kAlways);
    p("glRasterPos2i", 30, 30);
    p("glDrawPixels", 1, 1, gl::kDepthComponent, gl::kFloat, p.floats({0.25f}));
    p("glReadPixels", 30, 30, 1, 1, gl::kDepthComponent, gl::kFloat, depth);
    CHECK(near(std::bit_cast<float>(p.cpu.read32(depth)), 0.25f));
    p("glDrawPixels", 1, 1, gl::kStencilIndex, gl::kUnsignedByte, p.bytes({77}));
    p("glReadPixels", 30, 30, 1, 1, gl::kStencilIndex, gl::kUnsignedByte, depth);
    CHECK(p.cpu.read8(depth) == 77);
    p("glDisable", gl::kDepthTest);

    // Accumulated: half of one picture and half of another.
    p.clear(1, 0, 0);
    p("glAccum", gl::kLoad, 0.5f);
    p.clear(0, 0, 1);
    p("glAccum", gl::kAccum, 0.5f);
    p("glAccum", gl::kReturn, 1.0f);
    CHECK(near(p.pixel(30, 20), 0x800080));

    // Read into a wider picture, from the second row, the bytes of each short the other way.
    p.clear(1, 0, 0);
    p("glPixelStorei", gl::kPackRowLength, 4);
    p("glPixelStorei", gl::kPackSkipRows, 1);
    p("glPixelStorei", gl::kPackSwapBytes, 1);
    const uint32_t to = p.memory(64);
    p("glReadPixels", 0, 0, 1, 1, gl::kRgb, gl::kUnsignedShort565, to);
    CHECK(p.cpu.read32(to) == 0 && p.cpu.read16(to + 8) == 0x00f8);

    p("glPixelStorei", gl::kPackRowLength, 0);
    p("glPixelStorei", gl::kPackSkipRows, 0);
    p("glPixelStorei", gl::kPackSwapBytes, 0);

    // A font's characters as lists of bitmaps.
    p.clear();
    CHECK(p("wglUseFontBitmapsA", p.dc, 65, 2, 1000) == 1);
    p("glColor3f", 1.0f, 1.0f, 1.0f);
    p("glRasterPos2i", 20, 20);
    p("glListBase", 1000 - 65);
    p("glCallLists", 2, gl::kUnsignedByte, p.text("AB"));
    const std::vector<uint32_t> all = p.picture();
    CHECK(std::count_if(all.begin(), all.end(), [](uint32_t v) { return (v & 0xffffff) != 0; }) > 20);
    CHECK(p.numbers(gl::kCurrentRasterPosition, 4)[0] > 30);
    CHECK(p.fine());
}

void testMore() {
    Program p;
    p.flat();
    p.clear();
    // A curve's middle: a quarter, a half and a quarter of its points.
    p("glEnable", gl::kMap1Vertex3);
    p("glMap1f", gl::kMap1Vertex3, 0.0f, 1.0f, 3, 3, p.floats({10, 10, 0, 20.5f, 50.5f, 0, 31, 10, 0}));
    p("glColor3f", 1.0f, 1.0f, 1.0f);
    p("glBegin", gl::kPoints);
    p("glEvalCoord1f", 0.5f);
    p("glEnd");
    CHECK(p.pixel(20, 30) == 0xffffff && p.pixel(20, 31) == 0);
    // A flat patch filled, its normal made for it.
    p("glEnable", gl::kMap2Vertex3);
    p("glEnable", gl::kAutoNormal);
    p("glMap2f", gl::kMap2Vertex3, 0.0f, 1.0f, 3, 2, 0.0f, 1.0f, 6, 2,
      p.floats({40, 0, 0, 60, 0, 0, 40, 20, 0, 60, 20, 0}));
    p("glMapGrid2f", 4, 0.0f, 1.0f, 4, 0.0f, 1.0f);
    p("glEnable", gl::kLighting);
    p("glEnable", gl::kLight0);
    p("glEvalMesh2", gl::kFill, 0, 4, 0, 4);
    CHECK(near(p.pixel(50, 10), 0xd6d6d6)); // .2 of .2, and .8
    p("glDisable", gl::kLighting);

    // Selection: what's drawn within, by the names it's drawn under.
    const uint32_t hits = p.memory(64);
    p("glSelectBuffer", 16, hits);
    CHECK(p("glRenderMode", gl::kSelect) == 0);
    p("glInitNames");
    p("glPushName", 1);
    p.quad(0, 0, 10, 10, 0);
    p("glLoadName", 2);
    p.quad(100, 0, 110, 10, 0); // outside
    p("glLoadName", 3);
    p("glPushName", 4);
    p.quad(0, 0, 10, 10, 1);
    CHECK(p("glRenderMode", gl::kRender) == 2);
    CHECK(p.cpu.read32(hits) == 1 && p.cpu.read32(hits + 12) == 1);
    CHECK(near(float(p.cpu.read32(hits + 4)) / 4294967295.0f, 0.5f));
    CHECK(p.cpu.read32(hits + 16) == 2 && p.cpu.read32(hits + 20) == 0 && p.cpu.read32(hits + 28) == 3 &&
          p.cpu.read32(hits + 32) == 4);
    // Feedback: a point's token, place and colour.
    p("glFeedbackBuffer", 16, gl::k3dColor, hits);
    p("glRenderMode", gl::kFeedback);
    p("glPassThrough", 9.0f);
    p("glBegin", gl::kPoints);
    p("glVertex2f", 3.0f, 4.0f);
    p("glEnd");
    CHECK(p("glRenderMode", gl::kRender) == 10);
    std::array<float, 10> told{};
    std::memcpy(told.data(), p.cpu.memory().data() + hits, 40);
    CHECK(told[0] == float(gl::kPassThroughToken) && told[1] == 9 && told[2] == float(gl::kPointToken));
    CHECK(near(told[3], 3) && near(told[4], 4) && near(told[5], 0.5f) && near(told[6], 1));

    // Coordinates made up: the texture's s from where a vertex is.
    p.clear();
    p("glEnable", gl::kTexture1d);
    p("glTexParameteri", gl::kTexture1d, gl::kTextureMinFilter, gl::kNearest);
    p("glTexParameteri", gl::kTexture1d, gl::kTextureMagFilter, gl::kNearest);
    p("glTexImage1D", gl::kTexture1d, 0, gl::kRgb, 2, 0, gl::kBgra, gl::kUnsignedByte,
      p.words({0xff0000ffu, 0xff00ff00u}));
    p("glEnable", gl::kTextureGenS);
    p("glTexGeni", gl::kS, gl::kTextureGenMode, gl::kObjectLinear);
    p("glTexGenfv", gl::kS, gl::kObjectPlane, p.floats({1 / 64.0f, 0, 0, 0}));
    p.quad(0, 0, 64, 48);
    CHECK(p.pixel(31, 9) == 0x0000ff && p.pixel(32, 9) == 0x00ff00);
    CHECK(p.fine());
}

std::vector<uint32_t> drawn(Threads threads) {
    Program p(threads);
    scene(p, 0);
    return p.picture();
}

// Every picture again on the GPU, or where there's none in software.
void testGpu() {
    const std::vector<uint32_t> software = drawn(Threads::kOne);
    CHECK(drawn(Threads::kAuto) == software);
    gfx::setComputeFactory(makeSdlCompute);
    std::string error;
    const bool present = makeSdlCompute(error) != nullptr;
    testPlaces(Threads::kGpu);
    testLighting(Threads::kGpu);
    testTextures(Threads::kGpu);
    testPixels(Threads::kGpu);
    const std::vector<uint32_t> gpu = drawn(Threads::kGpu);
    gfx::setComputeFactory(nullptr);
    int differ = 0;
    int far = 0;
    for (size_t i = 0; i < software.size(); ++i) {
        differ += software[i] != gpu[i];
        far += !near(software[i], gpu[i], 1);
    }
    std::printf("opengl gpu%s: %d of %zu pixels differ, %d by more than a step\n", present ? "" : " (none here)",
                differ, software.size(), far);
    CHECK(far == 0);
}

} // namespace

static const test::Suite
    kSuite("common.unit.opengl",
           {
               {"windows", [](const std::filesystem::path &) { testWindows(); }},
               {"a Voodoo's driver", [](const std::filesystem::path &) { testVoodooDriver(); }},
               {"3dfx's MiniGL", [](const std::filesystem::path &) { testMiniGl(); }},
               {"MiniGL by the Voodoo's pipeline", [](const std::filesystem::path &) { testMiniGlPipeline(); }},
               {"MiniGL's fog table", [](const std::filesystem::path &) { testMiniGlFog(); }},
               {"matrices", [](const std::filesystem::path &) { testMatrices(); }},
               {"places", [](const std::filesystem::path &) { testPlaces(Threads::kOne); }},
               {"lighting", [](const std::filesystem::path &) { testLighting(Threads::kOne); }},
               {"textures", [](const std::filesystem::path &) { testTextures(Threads::kOne); }},
               {"scene", [](const std::filesystem::path &) { testScene(); }},
               {"pixels", [](const std::filesystem::path &) { testPixels(Threads::kOne); }},
               {"evaluators, selection, feedback", [](const std::filesystem::path &) { testMore(); }},
               {"gpu", [](const std::filesystem::path &) { testGpu(); }},
           });
