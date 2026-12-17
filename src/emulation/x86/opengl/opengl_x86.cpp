// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/opengl/opengl_x86.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace reluva::gl {

using x86::Cpu;

namespace {

// HGLRC handles: this and the context's number.
constexpr uint32_t kContexts = 0x00a10000;

// PIXELFORMATDESCRIPTOR's flags.
constexpr uint32_t kPfdDoubleBuffer = 0x1;
constexpr uint32_t kPfdDrawToWindow = 0x4;
constexpr uint32_t kPfdSupportOpenGl = 0x20;
constexpr uint32_t kPfdDoubleBufferDontCare = 0x40000000;

float asFloat(uint32_t u) {
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

double asDouble(uint32_t lo, uint32_t hi) {
    const uint64_t u = uint64_t(hi) << 32 | lo;
    double d;
    std::memcpy(&d, &u, 8);
    return d;
}

// A signed byte colour component as glColor*b takes it: (2c + 1) / 255.
float byteComponent(uint32_t arg) {
    return (2.0f * float(int8_t(uint8_t(arg))) + 1.0f) / 255.0f;
}

} // namespace

OpenGLDll::OpenGLDll(x86::Win32Process &process, std::vector<BufferFormat> formats)
    : _process(process), _formats(std::move(formats)) {
    addAll();
    addPixelFormats();
    addWgl();
}

bool OpenGLDll::drawing() const {
    return std::any_of(_current.begin(), _current.end(), [](const auto &c) { return c.second.context != 0; });
}

Context *OpenGLDll::current(const Cpu &c) {
    auto it = _current.find(&c);
    if (it == _current.end() || !it->second.context)
        return nullptr;
    auto ctx = _contexts.find(it->second.context);
    return ctx == _contexts.end() ? nullptr : ctx->second.get();
}

const uint8_t *OpenGLDll::guest(Cpu &c, uint32_t address, uint32_t size) {
    return address && c.valid(address, std::max<uint32_t>(size, 1)) ? c.memory().data() + address : nullptr;
}

uint32_t OpenGLDll::windowOf(uint32_t dc) const {
    return _process.windowOfDc(dc);
}

OpenGLDll::Drawable *OpenGLDll::drawable(uint32_t dc) {
    auto it = _drawables.find(windowOf(dc));
    return it == _drawables.end() ? nullptr : &it->second;
}

void OpenGLDll::add(const std::string &dll, const std::string &name, int args, std::function<uint32_t(Cpu &)> fn) {
    _process.provideStdcall(dll, name, args, [this, name, fn = std::move(fn)](Cpu &c) {
        ++_calls[name];
        return fn(c);
    });
}

void OpenGLDll::addGl(const std::string &name, int args, std::function<void(Cpu &, Context &)> fn) {
    add("OPENGL32.dll", name, args, [this, fn = std::move(fn)](Cpu &c) {
        if (Context *ctx = current(c))
            fn(c, *ctx);
        return 0u;
    });
}

void OpenGLDll::addAll() {
    addGl("glAlphaFunc", 2, [](Cpu &c, Context &g) { g.alphaFunc(c.arg(0), asFloat(c.arg(1))); });
    addGl("glBegin", 1, [](Cpu &c, Context &g) { g.begin(c.arg(0)); });
    addGl("glBindTexture", 2, [](Cpu &c, Context &g) { g.bindTexture(c.arg(0), c.arg(1)); });
    addGl("glBlendFunc", 2, [](Cpu &c, Context &g) { g.blendFunc(c.arg(0), c.arg(1)); });
    addGl("glClear", 1, [](Cpu &c, Context &g) { g.clear(c.arg(0)); });
    addGl("glClearColor", 4, [](Cpu &c, Context &g) {
        g.clearColor(asFloat(c.arg(0)), asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3)));
    });
    addGl("glColor3b", 3, [](Cpu &c, Context &g) {
        g.color(byteComponent(c.arg(0)), byteComponent(c.arg(1)), byteComponent(c.arg(2)));
    });
    addGl("glColor4b", 4, [](Cpu &c, Context &g) {
        g.color(byteComponent(c.arg(0)), byteComponent(c.arg(1)), byteComponent(c.arg(2)), byteComponent(c.arg(3)));
    });
    addGl("glDisable", 1, [](Cpu &c, Context &g) { g.disable(c.arg(0)); });
    addGl("glEnable", 1, [](Cpu &c, Context &g) { g.enable(c.arg(0)); });
    addGl("glDrawPixels", 5, [this](Cpu &c, Context &g) {
        const int w = int(c.arg(0));
        const int h = int(c.arg(1));
        const size_t bytes = g.imageBytes(w, h, c.arg(2), c.arg(3));
        const uint8_t *pixels = guest(c, c.arg(4), uint32_t(bytes));
        g.drawPixels(w, h, c.arg(2), c.arg(3), pixels, pixels ? bytes : 0);
    });
    addGl("glEnd", 0, [](Cpu &, Context &g) { g.end(); });
    addGl("glFlush", 0, [](Cpu &, Context &g) { g.flush(); });
    addGl("glFogf", 2, [](Cpu &c, Context &g) { g.fog(c.arg(0), asFloat(c.arg(1))); });
    addGl("glFogi", 2, [](Cpu &c, Context &g) { g.fog(c.arg(0), float(int32_t(c.arg(1)))); });
    addGl("glFogfv", 2, [this](Cpu &c, Context &g) {
        const uint32_t count = c.arg(0) == kFogColor ? 4 : 1;
        if (const uint8_t *p = guest(c, c.arg(1), count * 4)) {
            float v[4] = {};
            std::memcpy(v, p, count * 4);
            g.fogv(c.arg(0), v);
        }
    });
    addGl("glLineWidth", 1, [](Cpu &c, Context &g) { g.lineWidth(asFloat(c.arg(0))); });
    addGl("glLoadIdentity", 0, [](Cpu &, Context &g) { g.loadIdentity(); });
    addGl("glMatrixMode", 1, [](Cpu &c, Context &g) { g.matrixMode(c.arg(0)); });
    addGl("glPixelMapfv", 3, [this](Cpu &c, Context &g) {
        const int size = int(c.arg(1));
        const uint8_t *p = size > 0 && size <= 4096 ? guest(c, c.arg(2), uint32_t(size) * 4) : nullptr;
        if (!p && size > 0 && size <= 4096)
            return;
        std::vector<float> v(size_t(std::max(size, 0)));
        if (p)
            std::memcpy(v.data(), p, v.size() * 4);
        g.pixelMap(c.arg(0), size, v.data());
    });
    addGl("glPixelStorei", 2, [](Cpu &c, Context &g) { g.pixelStore(c.arg(0), int(c.arg(1))); });
    addGl("glPopAttrib", 0, [](Cpu &, Context &g) { g.popAttrib(); });
    addGl("glPushAttrib", 1, [](Cpu &c, Context &g) { g.pushAttrib(c.arg(0)); });
    addGl("glRasterPos2i", 2,
          [](Cpu &c, Context &g) { g.rasterPos(float(int32_t(c.arg(0))), float(int32_t(c.arg(1)))); });
    addGl("glShadeModel", 1, [](Cpu &c, Context &g) { g.shadeModel(c.arg(0)); });
    addGl("glTexCoord2f", 2, [](Cpu &c, Context &g) { g.texCoord(asFloat(c.arg(0)), asFloat(c.arg(1))); });
    addGl("glTexEnvi", 3, [](Cpu &c, Context &g) { g.texEnv(c.arg(0), c.arg(1), float(int32_t(c.arg(2)))); });
    addGl("glTexImage2D", 9, [this](Cpu &c, Context &g) {
        const int w = int(c.arg(3));
        const int h = int(c.arg(4));
        const size_t bytes = g.imageBytes(w, h, c.arg(6), c.arg(7));
        const uint8_t *pixels = guest(c, c.arg(8), uint32_t(bytes));
        g.texImage2d(c.arg(0), int(c.arg(1)), int(c.arg(2)), w, h, int(c.arg(5)), c.arg(6), c.arg(7), pixels,
                     pixels ? bytes : 0);
    });
    addGl("glTexParameteri", 3,
          [](Cpu &c, Context &g) { g.texParameter(c.arg(0), c.arg(1), float(int32_t(c.arg(2)))); });
    addGl("glVertex2f", 2, [](Cpu &c, Context &g) { g.vertex(asFloat(c.arg(0)), asFloat(c.arg(1))); });
    addGl("glVertex4f", 4, [](Cpu &c, Context &g) {
        g.vertex(asFloat(c.arg(0)), asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3)));
    });
    addGl("glViewport", 4,
          [](Cpu &c, Context &g) { g.viewport(int(c.arg(0)), int(c.arg(1)), int(c.arg(2)), int(c.arg(3))); });
    // GLU's: glOrtho with near -1 and far 1.
    add("GLU32.dll", "gluOrtho2D", 8, [this](Cpu &c) {
        if (Context *g = current(c))
            g->ortho(asDouble(c.arg(0), c.arg(1)), asDouble(c.arg(2), c.arg(3)), asDouble(c.arg(4), c.arg(5)),
                     asDouble(c.arg(6), c.arg(7)), -1, 1);
        return 0u;
    });
}

void OpenGLDll::describe(Cpu &c, int i, uint32_t address) const {
    const BufferFormat &f = _formats[size_t(i - 1)];
    const int colourBits = f.redBits + f.greenBits + f.blueBits <= 16 ? 16 : 32;
    uint8_t d[40] = {};
    const uint16_t size = 40;
    const uint16_t version = 1;
    const uint32_t flags = kPfdDrawToWindow | kPfdSupportOpenGl | (f.doubleBuffer ? kPfdDoubleBuffer : 0);
    std::memcpy(d, &size, 2);
    std::memcpy(d + 2, &version, 2);
    std::memcpy(d + 4, &flags, 4);
    d[8] = 0; // PFD_TYPE_RGBA
    d[9] = uint8_t(colourBits);
    d[10] = uint8_t(f.redBits);
    d[11] = uint8_t(f.greenBits + f.blueBits); // each component's shift, blue lowest
    d[12] = uint8_t(f.greenBits);
    d[13] = uint8_t(f.blueBits);
    d[14] = uint8_t(f.blueBits);
    d[15] = 0;
    d[16] = uint8_t(f.alphaBits);
    d[17] = uint8_t(f.alphaBits ? f.redBits + f.greenBits + f.blueBits : 0);
    d[23] = uint8_t(f.depthBits);
    for (int k = 0; k < 40; ++k)
        c.write8(address + uint32_t(k), d[k]);
}

void OpenGLDll::addPixelFormats() {
    const int count = int(_formats.size());
    // The format closest to what's asked (Reluva's choice; Windows only
    // promises "the closest match"): double buffering as asked, then the
    // nearest colour bits, then the nearest depth bits.
    add("GDI32.dll", "ChoosePixelFormat", 2, [this, count](Cpu &c) {
        const uint8_t *p = guest(c, c.arg(1), 40);
        if (!p || !windowOf(c.arg(0)) || count == 0)
            return 0u;
        uint32_t flags;
        std::memcpy(&flags, p + 4, 4);
        const int colour = p[9];
        const int depth = p[23];
        int best = 0;
        int bestScore = 0;
        for (int i = 1; i <= count; ++i) {
            const BufferFormat &f = _formats[size_t(i - 1)];
            int score = 0;
            if (!(flags & kPfdDoubleBufferDontCare) && f.doubleBuffer != bool(flags & kPfdDoubleBuffer))
                score += 1000;
            score += 10 * std::abs((f.redBits + f.greenBits + f.blueBits <= 16 ? 16 : 32) - colour);
            score += std::abs(f.depthBits - depth);
            if (!best || score < bestScore) {
                best = i;
                bestScore = score;
            }
        }
        return uint32_t(best);
    });
    add("GDI32.dll", "DescribePixelFormat", 4, [this, count](Cpu &c) {
        const int i = int(c.arg(1));
        if (i < 1 || i > count || !windowOf(c.arg(0)))
            return 0u;
        if (c.arg(3) && c.arg(2) >= 40 && guest(c, c.arg(3), 40))
            describe(c, i, c.arg(3));
        return uint32_t(count);
    });
    add("GDI32.dll", "GetPixelFormat", 1, [this](Cpu &c) {
        const Drawable *d = drawable(c.arg(0));
        return d ? uint32_t(d->format) : 0u;
    });
    // A window's pixel format is set once.
    add("GDI32.dll", "SetPixelFormat", 3, [this, count](Cpu &c) {
        const uint32_t window = windowOf(c.arg(0));
        const int i = int(c.arg(1));
        if (!window || i < 1 || i > count)
            return 0u;
        auto it = _drawables.find(window);
        if (it != _drawables.end())
            return it->second.format == i ? 1u : 0u;
        const auto area = _process.clientArea(window);
        Drawable d;
        d.format = i;
        d.buffers =
            std::make_unique<Framebuffer>(_formats[size_t(i - 1)], area ? (*area)[2] : 0, area ? (*area)[3] : 0);
        _drawables[window] = std::move(d);
        return 1u;
    });
    add("GDI32.dll", "SwapBuffers", 1, [this](Cpu &c) {
        Drawable *d = drawable(c.arg(0));
        if (!d)
            return 0u;
        d->buffers->swap();
        if (onSwap)
            onSwap(*d->buffers);
        return 1u;
    });
}

void OpenGLDll::addWgl() {
    add("OPENGL32.dll", "wglCreateContext", 1, [this](Cpu &c) {
        if (!drawable(c.arg(0)))
            return 0u; // no pixel format set
        auto ctx = std::make_unique<Context>();
        ctx->log = log;
        const uint32_t handle = kContexts + _nextContext++;
        _contexts[handle] = std::move(ctx);
        return handle;
    });
    add("OPENGL32.dll", "wglMakeCurrent", 2, [this](Cpu &c) {
        Current &now = _current[&c];
        if (Context *old = current(c))
            old->makeCurrent(nullptr);
        now = {};
        if (c.arg(1) == 0)
            return 1u;
        auto ctx = _contexts.find(c.arg(1));
        Drawable *d = drawable(c.arg(0));
        if (ctx == _contexts.end() || !d)
            return 0u;
        // The buffers follow the window's size.
        if (const auto area = _process.clientArea(windowOf(c.arg(0))))
            d->buffers->resize((*area)[2], (*area)[3]);
        ctx->second->makeCurrent(d->buffers.get());
        now = {c.arg(0), c.arg(1)};
        return 1u;
    });
    // A context current on a thread stops being current as it's deleted.
    add("OPENGL32.dll", "wglDeleteContext", 1, [this](Cpu &c) {
        auto it = _contexts.find(c.arg(0));
        if (it == _contexts.end())
            return 0u;
        for (auto &[thread, cur] : _current)
            if (cur.context == c.arg(0))
                cur = {};
        _contexts.erase(it);
        return 1u;
    });
}

} // namespace reluva::gl
