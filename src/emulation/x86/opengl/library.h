// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What opengl32.dll's functions share: how they're given to a program, and
// how each finds the context it's for.

#pragma once

#include "emulation/x86/opengl/context.h"
#include "emulation/x86/opengl/opengl.h"
#include "emulation/x86/win32.h"

#include <bit>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>

namespace reluva::x86::gl {

/** A function's arguments: `at` counts the stack's words, of which a double takes two. */
class Arguments {
public:
    explicit Arguments(Cpu &cpu) : _cpu(cpu) {}
    uint32_t u(int at) const { return _cpu.arg(at); }
    int i(int at) const { return int32_t(_cpu.arg(at)); }
    float f(int at) const { return std::bit_cast<float>(_cpu.arg(at)); }
    float d(int at) const { return float(g(at)); }
    /** A double as it is, for GLU, which works in them. */
    double g(int at) const { return std::bit_cast<double>(uint64_t(_cpu.arg(at)) | uint64_t(_cpu.arg(at + 1)) << 32); }
    Cpu &cpu() const { return _cpu; }

private:
    Cpu &_cpu;
};

/** A rendering context a program made (an HGLRC), and what it's drawing in. */
struct ContextHandle {
    std::shared_ptr<Context> context;
    uint32_t dc = 0;
};

} // namespace reluva::x86::gl

namespace reluva::x86 {

struct OpenGl::State {
    State(Win32Process &p, DirectX &d) : process(p), cpu(p.cpu()), directX(d) {}

    Win32Process &process;
    Cpu &cpu;
    DirectX &directX;
    std::shared_ptr<dx::Device> device; // made with the first context
    std::map<uint32_t, gl::ContextHandle> contexts;
    std::map<const void *, uint32_t> current;                    // each thread's
    std::map<uint32_t, std::shared_ptr<gl::Drawable>> drawables; // by window
    std::map<uint32_t, uint32_t> pixelFormats;                   // set on windows
    std::map<uint32_t, uint32_t> strings;                        // glGetString's, in the program's memory
    static constexpr uint32_t kFirstContext = 0x20001;           // an HGLRC, unlike a window or a device context
    static constexpr uint32_t kWindowExtensions = 0;             // wglGetExtensionsStringEXT's, in `strings`
    static constexpr uint32_t kErrorStrings = 0x80000000u;       // added to an error, gluErrorString's
    static constexpr uint32_t kMiniGlStrings = 0x40000000u;      // added to a name, the MiniGL's glGetString
    uint32_t nextContext = 0;
    uint32_t swapInterval = 1;
    std::set<uint32_t> miniGlWindows;        // whose buffers are the MiniGL's
    bool miniGlFilter = false;               // its frames through the board's video filter
    std::optional<glide::Board> miniGlBoard; // whose pixel pipeline draws its triangles

    /** A context drawing in the window of `dc`; the MiniGL's with `miniGl`. 0 for none. */
    uint32_t createContext(uint32_t dc, bool miniGl);

    /** The calling thread's context; null if it has none. */
    gl::Context *context();
    using Function = std::function<uint32_t(gl::Context &, const gl::Arguments &)>;
    /**
     * Gives the program a function of OpenGL's, which does nothing without
     * a context. An extension's is only found by wglGetProcAddress.
     */
    void add(const std::string &name, int words, Function function, bool extension = false);
    using UtilityFunction = std::function<uint32_t(const gl::Arguments &)>;
    /** Gives the program a function of GLU's, called with or without a context. */
    void addUtility(const std::string &name, int words, UtilityFunction function);
    /** The names of the same function under a core one's and an extension's. */
    void alias(const std::string &extension, const std::string &core);
    /** A window's buffers, made or resized as its client area is now; null for no window. */
    std::shared_ptr<gl::Drawable> drawableOf(uint32_t window);
    /** Shows a buffer in its window, or a MiniGL one on the screen. */
    void show(gl::Drawable &drawable, const std::shared_ptr<dx::Surface> &surface);
    void showMiniGl(const dx::Surface &surface);
    /** A string that stays in the program's memory. */
    uint32_t text(uint32_t name, const std::string &value);

    void provideDrawing();     // gl_functions.cpp
    void provideState();       // gl_state_functions.cpp
    void provideExtensions();  // gl_extensions.cpp
    void provideWindows();     // wgl.cpp
    void provideUtilities();   // glu.cpp, which calls the next two
    void provideQuadrics();    // glu_quadrics.cpp
    void provideTessellator(); // glu_tessellator.cpp
};

namespace gl {

constexpr const char *kDll = "opengl32.dll";
/** Where the extensions' functions are kept, for wglGetProcAddress alone. */
constexpr const char *kExtensionsDll = "opengl32 extensions";

/** A rectangle of the program's pixels as a command holds one (Op), read as `store` says; none for a null pointer. */
void appendPixels(std::vector<uint32_t> &words, Cpu &cpu, const PixelStore &store, uint32_t format, uint32_t type,
                  int width, int height, uint32_t pointer);
/** The other way: tightly packed pixels written into the program's memory. */
void storePixels(Cpu &cpu, const PixelStore &store, uint32_t format, uint32_t type, int width, int height,
                 const std::vector<uint8_t> &pixels, uint32_t pointer);

/** How a function's parameters are given: whole numbers, floating point ones, or doubles. */
enum class Kind { kInt, kFloat, kDouble };
/** How many values a parameter's name takes, and whether they're a colour's, which are fractions as whole numbers. */
struct ParameterShape {
    uint32_t count = 1;
    bool color = false;
};
ParameterShape shapeOf(uint32_t name);
/** What glGetString(GL_EXTENSIONS) says. */
std::string extensionNames();
/** Numbers written for the program, as its kind. */
void writeNumbers(Cpu &cpu, Kind kind, uint32_t address, const std::vector<double> &values, bool color = false);

} // namespace gl

} // namespace reluva::x86
