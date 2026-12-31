// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A window with an OpenGL context, for the tests that draw with it.

#pragma once

#include "emulation/x86/directx/directx.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/opengl/gl_constants.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace reluva::test {

namespace gl = x86::gl;

using DrawThreads = x86::DirectX::DrawThreads;
constexpr int kGlWidth = 64;
constexpr int kGlHeight = 48;

/** A window with a context, and OpenGL's functions called by name: floats, doubles and whole numbers each as the stack has them. */
struct GlProgram : ComProgram {
    x86::MediaLibraries media;
    std::string library = "opengl32.dll"; // whose functions are called
    uint32_t window = 0;
    uint32_t dc = 0;
    uint32_t context = 0;
    std::vector<uint32_t> shown;
    bool shownLooked = false; // the last frame's DirectX::Frame::looked

    static void push(std::vector<uint32_t> &w, float v) { w.push_back(std::bit_cast<uint32_t>(v)); }
    static void push(std::vector<uint32_t> &w, double v) {
        const auto b = std::bit_cast<uint64_t>(v);
        w.push_back(uint32_t(b));
        w.push_back(uint32_t(b >> 32));
    }
    static void push(std::vector<uint32_t> &w, int v) { w.push_back(uint32_t(v)); }
    static void push(std::vector<uint32_t> &w, uint32_t v) { w.push_back(v); }

    /**
     * Where a program finds dll!name: what's supplied, or else LoadLibraryA's
     * and GetProcAddress's answer for one supplied once it's asked for; 0 for
     * any other, whose GetProcAddress would give a missing function's stub.
     */
    uint32_t address(const std::string &dll, const std::string &name) {
        if (const uint32_t at = process.provided(dll, name))
            return at;
        if (!process.importable(dll, name))
            return 0;
        uint32_t module = 0;
        CHECK(!cpu.call(process.provided("KERNEL32.dll", "LoadLibraryA"), {text(dll)}, module));
        uint32_t at = 0;
        CHECK(!cpu.call(process.provided("KERNEL32.dll", "GetProcAddress"), {module, text(name)}, at));
        return at;
    }
    uint32_t function(const std::string &dll, const std::string &name, const std::vector<uint32_t> &args) {
        const uint32_t at = address(dll, name);
        if (!at)
            fail(dll + " has no " + name);
        uint32_t r = 0xffffffffu;
        CHECK(!cpu.call(at, args, r));
        return r;
    }
    template<typename... Args>
    uint32_t operator()(const std::string &name, Args... args) {
        std::vector<uint32_t> w;
        (push(w, args), ...);
        uint32_t at = address(library, name);
        if (!at)
            at = function(library, "wglGetProcAddress", {text(name)});
        if (!at)
            fail("no " + name);
        uint32_t r = 0xffffffffu;
        CHECK(!cpu.call(at, w, r));
        return r;
    }
    uint32_t text(const std::string &s) {
        const uint32_t a = memory(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    }
    uint32_t floats(const std::vector<float> &v) {
        const uint32_t a = memory(uint32_t(v.size() * 4));
        std::memcpy(cpu.memory().data() + a, v.data(), v.size() * 4);
        return a;
    }
    uint32_t bytes(const std::vector<uint8_t> &v) {
        const uint32_t a = memory(uint32_t(v.size()));
        std::memcpy(cpu.memory().data() + a, v.data(), v.size());
        return a;
    }
    uint32_t words(const std::vector<uint32_t> &v) {
        const uint32_t a = memory(uint32_t(v.size() * 4));
        std::memcpy(cpu.memory().data() + a, v.data(), v.size() * 4);
        return a;
    }

    explicit GlProgram(DrawThreads threads = DrawThreads::kOne) : GlProgram(threads, {}, "opengl32.dll") {}
    /**
     * With the PC's libraries as `machine` has them, OpenGL's under `dll`'s
     * name, its pixel format set by its own wgl functions; a DLL other than
     * opengl32.dll is loaded as the windows engine's processes load one, which
     * finds what's offered once asked for.
     */
    GlProgram(DrawThreads threads, const x86::MediaLibraries::Machine &machine, const std::string &dll)
        : media(process, machine), library(dll) {
        if (dll != "opengl32.dll")
            CHECK(process.setLoader(x86::Win32Process::ntLoader()));
        media.directX().drawThreads = threads;
        media.directX().presented = [this](const x86::DirectX::Frame &f) {
            shown = f.pixels;
            shownLooked = f.looked;
        };
        const uint32_t name = text("Scene");
        const uint32_t classes = memory(40);
        cpu.write32(classes + 4, process.provided("USER32.dll", "DefWindowProcA"));
        cpu.write32(classes + 36, name);
        CHECK(function("USER32.dll", "RegisterClassA", {classes}) != 0);
        window = function("USER32.dll", "CreateWindowExA",
                          {0, name, name, 0x90000000, 0, 0, uint32_t(kGlWidth), uint32_t(kGlHeight), 0, 0, 0, 0});
        dc = function("USER32.dll", "GetDC", {window});
        const uint32_t wanted = memory(40);
        cpu.write16(wanted, 40);
        cpu.write16(wanted + 2, 1);
        cpu.write32(wanted + 4, 0x25);
        const bool gdi = library == "opengl32.dll";
        const uint32_t format =
            function(gdi ? "GDI32.dll" : library, gdi ? "ChoosePixelFormat" : "wglChoosePixelFormat", {dc, wanted});
        CHECK(format != 0);
        CHECK(function(gdi ? "GDI32.dll" : library, gdi ? "SetPixelFormat" : "wglSetPixelFormat",
                       {dc, format, wanted}) == 1);
        context = (*this)("wglCreateContext", dc);
        CHECK(context != 0);
        CHECK((*this)("wglMakeCurrent", dc, context) == 1);
    }

    // Whole pixels, from the bottom left, z towards the viewer.
    void flat() {
        GlProgram &p = *this;
        p("glMatrixMode", gl::kProjection);
        p("glLoadIdentity");
        p("glOrtho", 0.0, double(kGlWidth), 0.0, double(kGlHeight), -1.0, 1.0);
        p("glMatrixMode", gl::kModelview);
        p("glLoadIdentity");
    }
    void clear(float r = 0, float g = 0, float b = 0) {
        (*this)("glClearColor", r, g, b, 0.0f);
        (*this)("glClear", gl::kColorBufferBit | gl::kDepthBufferBit | gl::kStencilBufferBit);
    }
    // A rectangle, its texture coordinates 0 to 1 across it.
    void quad(float x0, float y0, float x1, float y1, float z = 0) {
        GlProgram &p = *this;
        p("glBegin", gl::kQuads);
        p("glTexCoord2f", 0.0f, 0.0f), p("glVertex3f", x0, y0, z);
        p("glTexCoord2f", 1.0f, 0.0f), p("glVertex3f", x1, y0, z);
        p("glTexCoord2f", 1.0f, 1.0f), p("glVertex3f", x1, y1, z);
        p("glTexCoord2f", 0.0f, 1.0f), p("glVertex3f", x0, y1, z);
        p("glEnd");
    }
    // A pixel of the back buffer, 0xRRGGBB, from the bottom left.
    uint32_t pixel(int x, int y) {
        const uint32_t to = memory(4);
        (*this)("glReadPixels", x, y, 1, 1, gl::kRgba, gl::kUnsignedByte, to);
        const uint32_t v = cpu.read32(to);
        return (v & 0xff) << 16 | (v & 0xff00) | (v >> 16 & 0xff);
    }
    // The whole of it, its first row the bottom one.
    std::vector<uint32_t> picture() {
        const uint32_t to = memory(uint32_t(kGlWidth * kGlHeight * 4));
        (*this)("glReadPixels", 0, 0, kGlWidth, kGlHeight, gl::kBgra, gl::kUnsignedByte, to);
        std::vector<uint32_t> all(size_t(kGlWidth * kGlHeight));
        std::memcpy(all.data(), cpu.memory().data() + to, all.size() * 4);
        return all;
    }
    int integer(uint32_t name) {
        const uint32_t to = memory(64);
        (*this)("glGetIntegerv", name, to);
        return int(cpu.read32(to));
    }
    std::vector<float> numbers(uint32_t name, size_t count) {
        const uint32_t to = memory(uint32_t(4 * count));
        (*this)("glGetFloatv", name, to);
        std::vector<float> v(count);
        std::memcpy(v.data(), cpu.memory().data() + to, 4 * count);
        return v;
    }
    bool fine() { return (*this)("glGetError") == 0; }
};

/** Within a step or two of each of red, green and blue. */
inline bool near(uint32_t a, uint32_t b, int by = 2) {
    for (int shift = 0; shift < 24; shift += 8)
        if (std::abs(int(a >> shift & 0xff) - int(b >> shift & 0xff)) > by)
            return false;
    return true;
}
inline bool near(float a, float b) {
    return std::fabs(a - b) < 1e-4f;
}

} // namespace reluva::test
