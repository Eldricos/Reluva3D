// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// opengl32.dll and glu32.dll stood in for in Reluva's x86 interpreter
// (docs/common/graphics/opengl.md, The x86 binding), with GDI32's
// pixel-format functions, which on Windows pass a window's pixel format on
// to OpenGL: each export a native function that reads its arguments and
// what they point at from guest memory and calls the context current on
// the calling thread (graphics/opengl/context.h). A window's buffers are
// kept here, made when its pixel format is set and sized to its client
// area, and shown through onSwap when SwapBuffers is called.

#include "graphics/opengl/context.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::gl {

/** The stand-ins for OpenGL's libraries, provided to a process when made. */
class OpenGLDll {
public:
    /**
     * Provides opengl32.dll's and glu32.dll's exports, and GDI32's
     * ChoosePixelFormat, DescribePixelFormat, GetPixelFormat,
     * SetPixelFormat and SwapBuffers, to `process`, which has to outlive this.
     * @param formats The pixel formats a window can have, numbered from 1.
     */
    explicit OpenGLDll(x86::Win32Process &process, std::vector<BufferFormat> formats = {BufferFormat{}});

    /** Logs what isn't carried out, once each. */
    std::function<void(const std::string &)> log;
    /** After SwapBuffers, the window's buffers with the frame in front. */
    std::function<void(const Framebuffer &)> onSwap;

    /** Whether a context is current on some thread: a window shows OpenGL's frames. */
    bool drawing() const;
    /** The context current on the calling thread `c`, or null. */
    Context *current(const x86::Cpu &c);
    /** How many times each function was called. */
    const std::map<std::string, uint64_t> &calls() const { return _calls; }
    /** How many contexts there are. */
    size_t contexts() const { return _contexts.size(); }

private:
    struct Drawable {
        int format = 0; // 1 on
        std::unique_ptr<Framebuffer> buffers;
    };
    struct Current {
        uint32_t dc = 0;
        uint32_t context = 0;
    };
    // An export that pops `args` 32-bit arguments; with `gl` the calling
    // thread's context is passed, and the call does nothing without one,
    // as OpenGL's do with no context current.
    void add(const std::string &dll, const std::string &name, int args, std::function<uint32_t(x86::Cpu &)> fn);
    void addGl(const std::string &name, int args, std::function<void(x86::Cpu &, Context &)> fn);
    void addAll();
    void addPixelFormats();
    void addWgl();
    // The window a device context draws in; 0 if it's no window's.
    uint32_t windowOf(uint32_t dc) const;
    Drawable *drawable(uint32_t dc);
    // PIXELFORMATDESCRIPTOR (40 bytes) for format `i`, written at `address`.
    void describe(x86::Cpu &c, int i, uint32_t address) const;
    static const uint8_t *guest(x86::Cpu &c, uint32_t address, uint32_t size);

    x86::Win32Process &_process;
    std::vector<BufferFormat> _formats;
    std::map<uint32_t, Drawable> _drawables; // by window
    std::map<uint32_t, std::unique_ptr<Context>> _contexts;
    std::map<const x86::Cpu *, Current> _current; // by thread
    std::map<std::string, uint64_t> _calls;
    uint32_t _nextContext = 1;
};

} // namespace reluva::gl
