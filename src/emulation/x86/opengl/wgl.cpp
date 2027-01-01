// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows' side of OpenGL: pixel formats, contexts, and the buffers of a
// window, from Microsoft's documentation of GDI's and wgl's functions.

#include "emulation/x86/directx/directx.h"
#include "emulation/x86/opengl/gl_memory.h"
#include "emulation/x86/opengl/library.h"
#include "graphics/glide/video_filter.h"

#include <algorithm>
#include <cstring>

namespace reluva::x86 {

namespace {

constexpr const char *kGdi = "GDI32.dll";

// The pixel formats, from 1: 32 bits of colour, 24 of depth and 8 of
// stencil, with a back buffer, then without.
constexpr uint32_t kFormats = 2;
constexpr uint32_t kDescriptorSize = 40;

// PIXELFORMATDESCRIPTOR's flags.
enum : uint32_t {
    kDoubleBuffer = 0x1,
    kDrawToWindow = 0x4,
    kSupportOpenGl = 0x20,
    kSwapCopy = 0x400,
    kDoubleBufferDontCare = 0x40000000,
};

// The PIXELFORMATDESCRIPTOR of a format.
std::array<uint8_t, kDescriptorSize> descriptor(uint32_t format) {
    std::array<uint8_t, kDescriptorSize> d{};
    const uint32_t flags = kDrawToWindow | kSupportOpenGl | (format == 1 ? kDoubleBuffer | kSwapCopy : 0);
    d[0] = kDescriptorSize;
    d[2] = 1; // nVersion
    for (size_t i = 0; i < 4; ++i)
        d[4 + i] = uint8_t(flags >> (8 * i));
    // From iPixelType on: RGBA, 32 bits, each colour's bits and shift, no
    // alpha, 64 bits of accumulation, 24 of depth, 8 of stencil.
    constexpr uint8_t kFields[] = {0, 32, 8, 16, 8, 8, 8, 0, 0, 0, 64, 16, 16, 16, 16, 24, 8};
    std::copy(std::begin(kFields), std::end(kFields), d.begin() + 8);
    return d;
}

} // namespace

using gl::Arguments;
using gl::Context;
using gl::Drawable;
using gl::kDll;

Context *OpenGl::State::context() {
    const auto it = current.find(process.currentThread());
    if (it == current.end())
        return nullptr;
    const auto found = contexts.find(it->second);
    return found == contexts.end() ? nullptr : found->second.context.get();
}

void OpenGl::State::add(const std::string &name, int words, Function function, bool extension) {
    const char *dll = extension ? gl::kExtensionsDll : kDll;
    process.provideStdcall(dll, name, words, [this, function = std::move(function)](Cpu &c) {
        Context *x = context();
        return x ? function(*x, Arguments(c)) : 0u;
    });
    // Called many times over each frame, and writing the program's memory
    // only as the instruction cache is told of (Cpu::setWritesTracked).
    if (const std::string *native = cpu.nativeName(process.provided(dll, name)))
        cpu.setWritesTracked(*native);
}

void OpenGl::State::alias(const std::string &extension, const std::string &core) {
    process.provideData(gl::kExtensionsDll, extension, process.provided(kDll, core));
}

uint32_t OpenGl::State::text(uint32_t name, const std::string &value) {
    uint32_t &at = strings[name];
    if (!at) {
        at = process.memory().alloc(uint32_t(value.size() + 1));
        cpu.writeString(at, value, uint32_t(value.size() + 1));
    }
    return at;
}

void OpenGl::State::show(Drawable &d, const std::shared_ptr<dx::Surface> &surface) {
    if (!surface)
        return;
    d.frontDrawn = false;
    if (d.miniGl)
        return showMiniGl(*surface);
    process.drawIntoWindow(d.window, 0, 0, d.width, d.height, surface->pixels().data());
}

// The MiniGL's picture is the Voodoo's, on the board's own output: the
// whole screen, in its 16 bits, through its video filter where the player
// turns that on.
void OpenGl::State::showMiniGl(const dx::Surface &surface) {
    const int width = surface.d.width;
    const int height = surface.d.height;
    const std::vector<uint32_t> values = surface.pixels();
    std::vector<uint32_t> rgb(values.size());
    if (miniGlFilter) {
        std::vector<uint16_t> pixels(values.begin(), values.end());
        glide::Pipeline::GammaTables identity{};
        for (auto &table : identity)
            for (size_t i = 0; i < table.size(); ++i)
                table[i] = uint8_t(i);
        Surface out;
        glide::videoFilter(pixels.data(), width, height, directX.dither ? glide::kDither4x4 : glide::kDitherDisable,
                           glide::kVideoFilterDelta, identity, out);
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                const uint8_t *c = out.row(y) + size_t(x) * 4;
                rgb[size_t(y) * size_t(width) + size_t(x)] = uint32_t(c[0]) << 16 | uint32_t(c[1]) << 8 | c[2];
            }
    } else {
        for (size_t i = 0; i < values.size(); ++i)
            rgb[i] = surface.d.format.toArgb(values[i], nullptr) & 0xffffff;
    }
    directX.showScreen(rgb.data(), width, height);
}

uint32_t OpenGl::State::createContext(uint32_t dc, bool miniGl) {
    const uint32_t window = process.windowOf(dc);
    if (!pixelFormats.count(window))
        return 0u;
    const std::shared_ptr<Drawable> d = drawableOf(window);
    if (!d)
        return 0u;
    if (!device)
        device = std::make_shared<dx::Device>(&directX.state(), d->depth);
    const uint32_t handle = kFirstContext + nextContext++;
    auto context = std::make_shared<Context>(directX.state(), device);
    context->miniGl = miniGl;
    contexts[handle] = {std::move(context), 0};
    return handle;
}

// A window's buffers, of its client area's size now; none for no window.
std::shared_ptr<Drawable> OpenGl::State::drawableOf(uint32_t window) {
    const auto area = process.clientArea(window);
    if (!area)
        return nullptr;
    std::shared_ptr<Drawable> &d = drawables[window];
    const int width = std::clamp((*area)[2], 1, 4096);
    const int height = std::clamp((*area)[3], 1, 4096);
    if (d && d->width == width && d->height == height)
        return d;
    for (const auto &[handle, c] : contexts)
        if (d && c.context->drawable() == d)
            c.context->flush();
    if (!d)
        d = std::make_shared<Drawable>();
    d->window = window;
    d->width = width, d->height = height;
    d->doubled = pixelFormats[window] == 1;
    d->miniGl = miniGlWindows.count(window) != 0;
    if (d->glide)
        d->glide->release(cpu.memory().data());
    if (d->miniGl && miniGlBoard && !d->glide)
        d->glide = std::make_shared<dx::GlideDraws>(*miniGlBoard);
    d->front.reset();
    d->back.reset();
    d->accum.clear();
    d->depth = directX.state().makeSurface(
        width, height, d->miniGl ? dx::zFormat(16) : dx::depthFormats(DirectX::Formats::kAll).back(),
        {dx::kCapsZBuffer, 0, 0, 0});
    return d->depth ? d : nullptr;
}

void OpenGl::State::provideWindows() {
    // Pixel formats: GDI's functions, and opengl32.dll's that they're from.
    const auto both = [this](const std::string &name, int args, const std::function<uint32_t(Cpu &)> &function) {
        process.provideStdcall(kGdi, name, args, function);
        process.provideStdcall(kDll, "wgl" + name, args, function);
    };
    both("ChoosePixelFormat", 2, [](Cpu &c) {
        if (!c.valid(c.arg(1), kDescriptorSize))
            return 0u;
        const uint32_t flags = c.read32(c.arg(1) + 4);
        return flags & (kDoubleBuffer | kDoubleBufferDontCare) ? 1u : 2u;
    });
    // DescribePixelFormat(dc, format, size, descriptor or null): how many there are
    both("DescribePixelFormat", 4, [](Cpu &c) {
        if (!c.arg(3))
            return kFormats;
        if (c.arg(1) < 1 || c.arg(1) > kFormats)
            return 0u;
        const auto d = descriptor(c.arg(1));
        for (uint32_t i = 0; i < std::min(c.arg(2), kDescriptorSize); ++i)
            c.write8(c.arg(3) + i, d[i]);
        return kFormats;
    });
    both("GetPixelFormat", 1, [this](Cpu &c) {
        const auto it = pixelFormats.find(process.windowOf(c.arg(0)));
        return it == pixelFormats.end() ? 0u : it->second;
    });
    // A window's format is set once.
    both("SetPixelFormat", 3, [this](Cpu &c) {
        const uint32_t window = process.windowOf(c.arg(0));
        if (!window || c.arg(1) < 1 || c.arg(1) > kFormats)
            return 0u;
        return pixelFormats.emplace(window, c.arg(1)).first->second == c.arg(1) ? 1u : 0u;
    });
    const auto swap = [this](uint32_t dc) {
        const auto it = drawables.find(process.windowOf(dc));
        if (it == drawables.end())
            return 0u;
        const std::shared_ptr<Drawable> d = it->second;
        for (const auto &[handle, c] : contexts)
            if (c.context->drawable() == d)
                c.context->finish();
        show(*d, d->doubled ? d->back : d->front);
        drawableOf(d->window); // for a window that's been resized
        return 1u;
    };
    both("SwapBuffers", 1, [swap](Cpu &c) { return swap(c.arg(0)); });
    // wglSwapLayerBuffers(dc, planes): the main plane is the only one.
    process.provideStdcall(kDll, "wglSwapLayerBuffers", 2,
                           [swap](Cpu &c) { return c.arg(1) & 1 ? swap(c.arg(0)) : 0u; });

    // The display's gamma ramp: 256 WORDs each of red, green and blue.
    for (const bool set : {false, true})
        process.provideStdcall(kGdi, set ? "SetDeviceGammaRamp" : "GetDeviceGammaRamp", 2, [this, set](Cpu &c) {
            std::array<uint16_t, 768> &gamma = directX.state().gamma;
            if (!c.valid(c.arg(1), uint32_t(gamma.size() * 2)))
                return 0u;
            for (uint32_t i = 0; i < gamma.size(); ++i)
                if (set)
                    gamma[i] = c.read16(c.arg(1) + 2 * i);
                else
                    c.write16(c.arg(1) + 2 * i, gamma[i]);
            return 1u;
        });

    // Contexts.
    const auto create = [this](Cpu &c) { return createContext(c.arg(0), false); };
    process.provideStdcall(kDll, "wglCreateContext", 1, create);
    process.provideStdcall(kDll, "wglCreateLayerContext", 2,
                           [create](Cpu &c) { return c.arg(1) == 0 ? create(c) : 0u; });
    // wglMakeCurrent(dc, context): a null context leaves the thread none.
    process.provideStdcall(kDll, "wglMakeCurrent", 2, [this](Cpu &c) {
        const void *thread = process.currentThread();
        const auto wanted = contexts.find(c.arg(1));
        std::shared_ptr<Drawable> d;
        if (c.arg(1)) {
            const uint32_t window = process.windowOf(c.arg(0));
            if (wanted == contexts.end() || !pixelFormats.count(window))
                return 0u;
            for (const auto &[other, handle] : current)
                if (handle == c.arg(1) && other != thread)
                    return 0u;
            d = drawableOf(window);
            if (!d)
                return 0u;
        }
        const auto before = current.find(thread);
        if (before != current.end() && before->second != c.arg(1))
            if (const auto old = contexts.find(before->second); old != contexts.end())
                old->second.context->setDrawable(nullptr);
        if (!c.arg(1)) {
            current.erase(thread);
            return 1u;
        }
        current[thread] = c.arg(1);
        wanted->second.dc = c.arg(0);
        if (wanted->second.context->drawable() != d)
            wanted->second.context->setDrawable(d);
        return 1u;
    });
    process.provideStdcall(kDll, "wglDeleteContext", 1, [this](Cpu &c) {
        const auto it = contexts.find(c.arg(0));
        if (it == contexts.end())
            return 0u;
        for (const auto &[thread, handle] : current)
            if (handle == c.arg(0) && thread != process.currentThread())
                return 0u;
        if (const auto now = current.find(process.currentThread()); now != current.end() && now->second == c.arg(0))
            current.erase(now);
        contexts.erase(it);
        return 1u;
    });
    process.provideStdcall(kDll, "wglGetCurrentContext", 0, [this](Cpu &) {
        const auto it = current.find(process.currentThread());
        return it == current.end() ? 0u : it->second;
    });
    process.provideStdcall(kDll, "wglGetCurrentDC", 0, [this](Cpu &) {
        const auto it = current.find(process.currentThread());
        return it == current.end() ? 0u : contexts[it->second].dc;
    });
    // wglShareLists(whose, with): the second mustn't have any yet.
    process.provideStdcall(kDll, "wglShareLists", 2, [this](Cpu &c) {
        const auto from = contexts.find(c.arg(0));
        const auto to = contexts.find(c.arg(1));
        if (from == contexts.end() || to == contexts.end())
            return 0u;
        const gl::SharedObjects &its = *to->second.context->shared;
        if (!its.lists.empty() || !its.textures.empty())
            return 0u;
        to->second.context->shared = from->second.context->shared;
        return 1u;
    });
    // wglCopyContext(from, to, glPushAttrib's mask)
    process.provideStdcall(kDll, "wglCopyContext", 3, [this](Cpu &c) {
        const auto from = contexts.find(c.arg(0));
        const auto to = contexts.find(c.arg(1));
        if (from == contexts.end() || to == contexts.end())
            return 0u;
        for (const auto &[thread, handle] : current)
            if (handle == c.arg(1))
                return 0u;
        to->second.context->restoreAttributes(c.arg(2), from->second.context->state);
        return 1u;
    });
    process.provideStdcall(kDll, "wglGetProcAddress", 1, [this](Cpu &c) {
        return c.arg(0) ? process.provided(gl::kExtensionsDll, c.string(c.arg(0))) : 0u;
    });

    // wglUseFontBitmaps(dc, first character, count, first list): a list for
    // each, of its glyph as glBitmap.
    for (const char *name : {"wglUseFontBitmapsA", "wglUseFontBitmapsW"})
        process.provideStdcall(kDll, name, 4, [this](Cpu &c) {
            Context *x = context();
            if (!x || x->compiling() || x->inside())
                return 0u;
            for (uint32_t i = 0; i < std::min(c.arg(2), 0x10000u); ++i) {
                const Win32Process::Glyph g = process.glyph(c.arg(0), c.arg(1) + i);
                const auto row = size_t(g.width + 7) / 8;
                std::vector<uint8_t> bits(row * size_t(g.height));
                for (int py = 0; py < g.height; ++py) // OpenGL's rows are from the bottom
                    for (int px = 0; px < g.width; ++px)
                        if (g.set[size_t(g.height - 1 - py) * size_t(g.width) + size_t(px)])
                            bits[size_t(py) * row + size_t(px) / 8] |= uint8_t(0x80 >> px % 8);
                std::vector<uint32_t> w{uint32_t(g.width),
                                        uint32_t(g.height),
                                        0,
                                        std::bit_cast<uint32_t>(float(g.descent)),
                                        std::bit_cast<uint32_t>(float(g.width)),
                                        0,
                                        uint32_t(bits.size())};
                w.resize(7 + (bits.size() + 3) / 4);
                std::memcpy(&w[7], bits.data(), bits.size());
                x->newList(c.arg(3) + i, gl::kCompile);
                x->issue(gl::Op::kBitmap, w);
                x->endList();
            }
            return 1u;
        });
    // Outlines, and planes over and under the main one: there are none.
    for (const auto &[name, args] : {std::pair("wglUseFontOutlinesA", 8),
                                     {"wglUseFontOutlinesW", 8},
                                     {"wglDescribeLayerPlane", 5},
                                     {"wglSetLayerPaletteEntries", 5},
                                     {"wglGetLayerPaletteEntries", 5},
                                     {"wglRealizeLayerPalette", 3}})
        process.provideStdcall(kDll, name, args, [](Cpu &) { return 0u; });

    // WGL_EXT_swap_control and WGL_EXT_extensions_string. Whoever shows the
    // frames paces them.
    process.provideStdcall(gl::kExtensionsDll, "wglSwapIntervalEXT", 1, [this](Cpu &c) {
        if (int32_t(c.arg(0)) < 0)
            return 0u;
        swapInterval = c.arg(0);
        return 1u;
    });
    process.provideStdcall(gl::kExtensionsDll, "wglGetSwapIntervalEXT", 0, [this](Cpu &) { return swapInterval; });
    process.provideStdcall(gl::kExtensionsDll, "wglGetExtensionsStringEXT", 0, [this](Cpu &) {
        return text(kWindowExtensions, "WGL_EXT_extensions_string WGL_EXT_swap_control ");
    });
    // A viewport is often set for a window that's just been resized.
    add("glViewport", 4, [this](Context &x, const Arguments &a) {
        if (x.drawable())
            drawableOf(x.drawable()->window);
        x.issue(gl::Op::kViewport, {a.u(0), a.u(1), a.u(2), a.u(3)});
        return 0u;
    });
}

void OpenGl::provideMiniGl(const std::string &dll, bool videoFilter, const std::optional<glide::Board> &drawBy) {
    State &s = *_s;
    s.miniGlFilter = videoFilter;
    s.miniGlBoard = drawBy;
    // Its own functions take an address only once a program asks for one,
    // as most processes never load it, and every library at once has a
    // fifth of the room for natives to spare.
    std::set<std::string> own;
    const auto add = [&s, &own, &dll](const std::string &name, int args, std::function<uint32_t(Cpu &)> fn) {
        own.insert(name);
        s.process.provideWhenImported(dll, name, [fn = std::move(fn), pop = uint32_t(args) * 4](Cpu &c) {
            c.reg[Cpu::EAX] = fn(c);
            return pop;
        });
    };
    // Its pixel formats are no one's to choose: it describes none, gives 1
    // whatever is asked, and takes 1 alone (wglDescribePixelFormat 0x100022e0,
    // wglChoosePixelFormat 0x10002d00, wglSetPixelFormat 0x10002d10,
    // wglGetPixelFormat 0x10002300).
    add("wglDescribePixelFormat", 4, [](Cpu &) { return 0u; });
    add("wglChoosePixelFormat", 2, [](Cpu &) { return 1u; });
    add("wglGetPixelFormat", 1, [](Cpu &) { return 0u; });
    add("wglSetPixelFormat", 3, [&s](Cpu &c) {
        const uint32_t window = s.process.windowOf(c.arg(0));
        if (!window || c.arg(1) != 1)
            return 0u;
        s.pixelFormats[window] = 1;
        s.miniGlWindows.insert(window);
        return 1u;
    });
    add("wglCreateContext", 1, [&s](Cpu &c) {
        const uint32_t window = s.process.windowOf(c.arg(0));
        // Its window's buffers are its own kind, made again if they weren't.
        if (window && s.miniGlWindows.insert(window).second)
            s.drawables.erase(window);
        return s.createContext(c.arg(0), true);
    });
    // 3DFX_set_global_palette(256 colours, 0x00RRGGBB): the palette every
    // texture of 8-bit indices shares, as the MiniGL gives Glide's
    // grTexDownloadTable (0x10009f80); found under the extension's own name
    // (wglGetProcAddress, 0x10009fc0), and made the first time it's asked for.
    add("wglGetProcAddress", 1, [&s, extensions = dll + " extensions"](Cpu &c) {
        if (!c.arg(0))
            return 0u;
        const std::string name = c.string(c.arg(0));
        if (name != "3DFX_set_global_palette")
            return s.process.provided(gl::kExtensionsDll, name);
        if (!s.process.provides(extensions, name))
            s.process.provideStdcall(extensions, name, 1, [&s](Cpu &cpu) {
                gl::Context *x = s.context();
                if (!x || !cpu.valid(cpu.arg(0), 256 * 4))
                    return 0u;
                std::vector<uint32_t> w{gl::kSharedTexturePalette, gl::kRgb, 256, gl::kBgra, gl::kUnsignedByte};
                gl::appendPixels(w, cpu, gl::PixelStore{}, gl::kBgra, gl::kUnsignedByte, 256, 1, cpu.arg(0));
                x->issue(gl::Op::kColorTable, w);
                return 0u;
            });
        return s.process.provided(extensions, name);
    });
    s.process.provideSame(kDll, dll, own);
}

OpenGl::OpenGl(Win32Process &process, DirectX &directX) : _s(std::make_unique<State>(process, directX)) {
    _s->provideDrawing();
    _s->provideState();
    _s->provideExtensions();
    _s->provideWindows();
    _s->provideUtilities();
}

OpenGl::~OpenGl() = default;

} // namespace reluva::x86
