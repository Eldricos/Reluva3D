// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// IDirect3D8 and IDirect3DDevice8, as the DirectX 8 SDK's headers and
// Microsoft's reference have them.

#include "emulation/x86/directx/d3d8.h"

#include "emulation/x86/time_split.h"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <string>
#include <utility>

namespace reluva::x86::dx {

namespace {

constexpr uint32_t kSFalse = 1;
constexpr uint32_t kRefresh = 60; // the display's, in Hz
constexpr uint32_t kMaxTexture = 2048;
constexpr uint32_t kMaxStride = 255;
constexpr uint32_t kPoolDefault = 0;
constexpr uint32_t kPoolSystem = 2;
constexpr uint32_t kFpuPreserve = 0x2;
constexpr uint32_t kVertexProcessing = 0x20 | 0x40 | 0x80; // software, hardware or mixed

uint32_t asBits(float f) {
    return std::bit_cast<uint32_t>(f);
}

bool isDepth(const PixelFormat &f) {
    return (f.flags & kPfZBuffer) != 0;
}

// The formats drawn into: 16 and 32 bits per pixel.
bool isTarget(uint32_t format) {
    return format == kFmtA8R8G8B8 || format == kFmtX8R8G8B8 || format == kFmtR5G6B5 || format == 24 || format == 25;
}

// Whether back buffers of the one format can be shown on a display of the
// other: the same, but for an alpha channel.
bool showsOn(uint32_t back, uint32_t display) {
    return back == display || (display == kFmtX8R8G8B8 && back == kFmtA8R8G8B8);
}

// A D3DDISPLAYMODE.
void writeMode(Cpu &c, uint32_t p, int width, int height, int bits) {
    c.write32(p, uint32_t(width));
    c.write32(p + 4, uint32_t(height));
    c.write32(p + 8, kRefresh);
    c.write32(p + 12, displayFormat(bits));
}

// Whether pixel shaders and cube render targets are offered (DirectX::direct3D8Caps).
bool pixelShadersOffered(const DirectX::State &s) {
    return s.owner.direct3D8Caps == DirectX::Direct3D8Caps::kAll;
}

// A D3DCAPS8: what's drawn, and nothing of what isn't (docs/common/x86/directx.md).
void writeCaps(Cpu &c, uint32_t p, uint32_t deviceType, DirectX::Direct3D8Caps offered) {
    const bool shaders = offered == DirectX::Direct3D8Caps::kAll;
    const uint32_t textures = offered == DirectX::Direct3D8Caps::kOneTexture ? 1 : 8;
    const uint32_t v[53] = {
        deviceType,
        0,                 // the adapter
        0x20000,           // the scan line can be read
        0x80000 | 0x20000, // draws in a window; gamma full screen
        0,
        0x80000001u, // shown at once, or at each refresh
        0,           // no cursor drawn
        // System and video memory for all; T&L vertices; DrawPrimitives2Ex;
        // transform and lighting and rasterization in hardware.
        0x10 | 0x20 | 0x40 | 0x80 | 0x100 | 0x200 | 0x400 | 0x800 | 0x1000 | 0x2000 | 0x8000 | 0x10000 | 0x80000,
        0x2 | 0x10 | 0x20 | 0x40 | 0x80 | 0x400 | 0x800, // MASKZ, culling, COLORWRITEENABLE, TSSARGTEMP, BLENDOP
        // DITHER, ZTEST, fog by vertex and by pixel, ZBIAS, by range, by W and by Z
        0x1 | 0x10 | 0x80 | 0x100 | 0x4000 | 0x10000 | 0x100000 | 0x200000,
        0xff,                           // Z compare: all
        0x1fff,                         // source and destination blends
        0x1fff,                         //
        0xff,                           // alpha compare: all
        0x8 | 0x200 | 0x4000 | 0x80000, // Gouraud colour, specular, alpha, fog
        // PERSPECTIVE, ALPHA, any size repeats, PROJECTED, CUBEMAP, MIPMAP, MIPCUBEMAP
        0x1 | 0x4 | 0x40 | 0x400 | 0x800 | 0x4000 | 0x10000,
        0x03030300, // filters: point and linear, mip too
        0x03030300, // and cube textures'
        0,          // no volume textures
        0x1f,       // addressing: wrap, mirror, clamp, border, per axis
        0,
        0x1f, // lines: textures, Z test, blends, alpha test, fog
        kMaxTexture,
        kMaxTexture,
        0,
        8192,        // texture repeat
        kMaxTexture, // aspect ratio
        1,           // anisotropy
        asBits(1e10f),
        0, // no guard band
        0,
        0,
        0,
        0,
        0xff,                                                 // stencil operations: all
        8 | 0x100000,                                         // 8 texture coordinate sets, PSIZE
        0xffff | 0x1e0000 | 0x800000 | 0x1000000 | 0x2000000, // texture operations: all but PREMODULATE and bump maps
        textures,                                             // blend stages
        textures,                                             // simultaneous textures
        0x1 | 0x2 | 0x8 | 0x10 | 0x20, // TEXGEN, MATERIALSOURCE7, directional and positional lights, LOCALVIEWER
        8,                             // active lights
        0,                             // no user clip planes
        0,                             // no vertex blending
        0,
        asBits(kMaxPointSize),
        0xfffff, // primitives
        0xfffff, // vertex index
        8,       // streams
        kMaxStride,
        0xfffe0101u, // vertex shaders: version 1.1
        VertexShader::kConstants,
        shaders ? 0xffff0104u : 0xffff0000u, // pixel shaders: version 1.4, or none (0.0)
        shaders ? asBits(PixelShader::kMostValue) : 0,
    };
    for (uint32_t i = 0; i < 53; ++i)
        c.write32(p + 4 * i, v[i]);
}

// The vertices (or indices) a draw of so many primitives takes; nothing
// for no D3DPRIMITIVETYPE.
std::optional<uint32_t> verticesOf(uint32_t primitive, uint32_t count) {
    if (count > 0xfffff)
        return std::nullopt;
    switch (primitive) {
    case 1: // points
        return count;
    case 2: // line list
        return count * 2;
    case 3: // line strip
        return count + 1;
    case 4: // triangle list
        return count * 3;
    case 5: // triangle strip
    case 6: // triangle fan
        return count + 2;
    default:
        return std::nullopt;
    }
}

// A copy with no conversion, in whole blocks if the format has them.
void copySame(const Surface &from, const Rect &r, Surface &to, int x, int y) {
    const PixelFormat &f = from.d.format;
    uint8_t *mem = from.s->cpu.pixels();
    for (int row = 0; row < f.rows(r.height()); ++row)
        std::memmove(mem + to.d.memory + f.offset(x, y, to.d.pitch) + uint32_t(row * to.d.pitch),
                     mem + from.d.memory + f.offset(r.left, r.top, from.d.pitch) + uint32_t(row * from.d.pitch),
                     f.rowBytes(r.width()));
}

const Surface *nextLevel(const Surface *at) {
    return at->attached.empty() ? nullptr : at->attached.front().get();
}

} // namespace

// Direct3D8.

const ComInterface *Direct3D8::query(const std::string &iid) {
    return iid == s->interfaces.direct3d8.iid ? &s->interfaces.direct3d8 : nullptr;
}

std::optional<uint32_t> Direct3D8::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "RegisterSoftwareDevice")
        return kDDOk;
    if (m == "GetAdapterCount")
        return 1;
    std::vector<DirectX::Mode> modes;
    for (const DirectX::Mode &mode : s->owner.modes)
        if (mode.bits == 16 || mode.bits == 32)
            modes.push_back(mode);
    if (c.arg(1) != 0)
        return m == "GetAdapterModeCount" || m == "GetAdapterMonitor" ? 0 : kD3DErrInvalidCall;
    if (m == "GetAdapterModeCount")
        return uint32_t(modes.size());
    if (m == "GetAdapterMonitor")
        return 1;                  // the one monitor
    if (m == "EnumAdapterModes") { // (adapter, index, D3DDISPLAYMODE*)
        if (c.arg(2) >= modes.size() || !c.valid(c.arg(3), 16))
            return kD3DErrInvalidCall;
        const DirectX::Mode &mode = modes[c.arg(2)];
        writeMode(c, c.arg(3), mode.width, mode.height, mode.bits);
        return kDDOk;
    }
    if (m == "GetAdapterDisplayMode") {
        if (!c.valid(c.arg(2), 16))
            return kD3DErrInvalidCall;
        writeMode(c, c.arg(2), s->process.screenWidth, s->process.screenHeight, s->process.screenBits);
        return kDDOk;
    }
    if (m == "GetAdapterIdentifier") { // (adapter, flags, D3DADAPTER_IDENTIFIER8*)
        constexpr uint32_t kSize = 1068;
        const uint32_t p = c.arg(3);
        if (!c.valid(p, kSize))
            return kD3DErrInvalidCall;
        std::memset(c.memory().data() + p, 0, kSize);
        c.writeString(p, "reluva.drv", 512);
        c.writeString(p + 512, "Reluva Direct3D", 512);
        return kDDOk;
    }
    if (c.arg(2) != 1) // only the HAL, not the reference or a software device
        return kD3DErrNotAvailable;
    if (m == "CheckDeviceType") // (adapter, type, display format, back buffer format, windowed)
        return (c.arg(3) == kFmtX8R8G8B8 || c.arg(3) == kFmtR5G6B5) && showsOn(c.arg(4), c.arg(3))
                   ? kDDOk
                   : kD3DErrNotAvailable;
    if (m == "CheckDeviceFormat") { // (adapter, type, adapter format, usage, resource type, format)
        const uint32_t usage = c.arg(4);
        const uint32_t resource = c.arg(5);
        const std::optional<PixelFormat> f = formatOf(c.arg(6));
        const bool buffer = (resource == 6 && c.arg(6) == kFmtVertexData) ||
                            (resource == 7 && (c.arg(6) == kFmtIndex16 || c.arg(6) == kFmtIndex32));
        if (buffer)
            return kDDOk;
        if (!f || (resource != 1 && resource != 3 && resource != 5))
            return kD3DErrNotAvailable;
        if ((usage & kUsageRenderTarget) && (!isTarget(c.arg(6)) || (resource == 5 && !pixelShadersOffered(*s))))
            return kD3DErrNotAvailable;
        // Depth buffers are surfaces only.
        const bool depthAsked = (usage & kUsageDepthStencil) != 0;
        return depthAsked == isDepth(*f) && (!depthAsked || resource == 1) ? kDDOk : kD3DErrNotAvailable;
    }
    if (m == "CheckDeviceMultiSampleType") // (adapter, type, format, windowed, type)
        return c.arg(5) == 0 ? kDDOk : kD3DErrNotAvailable;
    if (m == "CheckDepthStencilMatch") { // (adapter, type, adapter format, target format, depth format)
        const std::optional<PixelFormat> f = formatOf(c.arg(5));
        return isTarget(c.arg(4)) && f && isDepth(*f) ? kDDOk : kD3DErrNotAvailable;
    }
    if (m == "GetDeviceCaps") {
        if (!c.valid(c.arg(3), 212))
            return kD3DErrInvalidCall;
        writeCaps(c, c.arg(3), c.arg(2), s->owner.direct3D8Caps);
        return kDDOk;
    }
    if (m == "CreateDevice") { // (adapter, type, focus window, behaviour, D3DPRESENT_PARAMETERS*, out)
        if (!c.valid(c.arg(5), 52) || !c.valid(c.arg(6), 4))
            return kD3DErrInvalidCall;
        c.write32(c.arg(6), 0);
        PresentParameters p = PresentParameters::read(c, c.arg(5));
        uint32_t result = kDDOk;
        const std::shared_ptr<Device8> device =
            Device8::create(std::static_pointer_cast<Direct3D8>(shared_from_this()), c.arg(3), c.arg(4), p, result);
        if (!device)
            return result;
        p.write(c, c.arg(5));
        s->singlePrecision(c);
        c.write32(c.arg(6), s->com.pointer(device, s->interfaces.device8));
        return kDDOk;
    }
    return std::nullopt;
}

PresentParameters PresentParameters::read(Cpu &c, uint32_t p) {
    PresentParameters r;
    r.width = c.read32(p);
    r.height = c.read32(p + 4);
    r.format = c.read32(p + 8);
    r.count = c.read32(p + 12);
    r.multiSample = c.read32(p + 16);
    r.swapEffect = c.read32(p + 20);
    r.window = c.read32(p + 24);
    r.windowed = c.read32(p + 28) != 0;
    r.autoDepth = c.read32(p + 32) != 0;
    r.depthFormat = c.read32(p + 36);
    return r;
}

void PresentParameters::write(Cpu &c, uint32_t p) const {
    c.write32(p, width);
    c.write32(p + 4, height);
    c.write32(p + 8, format);
    c.write32(p + 12, count);
}

// Device8: its buffers.

uint32_t Device8::makeChain(DirectX::State &s, uint32_t focusWindow, PresentParameters &p, Chain &out) {
    const uint32_t window = p.window ? p.window : focusWindow;
    const bool copies = p.swapEffect == 3 || p.swapEffect == 4;
    p.count = std::max(p.count, 1u);
    if (p.swapEffect < 1 || p.swapEffect > 4 || p.count > 3 || (copies && p.count != 1) || p.multiSample)
        return kD3DErrInvalidCall;
    if (p.windowed && (!p.width || !p.height)) {
        const auto area = s.process.clientArea(window);
        if (!area)
            return kD3DErrInvalidCall;
        p.width = p.width ? p.width : uint32_t(std::max((*area)[2], 1));
        p.height = p.height ? p.height : uint32_t(std::max((*area)[3], 1));
    }
    const std::optional<PixelFormat> format = formatOf(p.format);
    const std::optional<PixelFormat> depthFormat = p.autoDepth ? formatOf(p.depthFormat) : std::nullopt;
    if (!format || !isTarget(p.format) || (p.autoDepth && (!depthFormat || !isDepth(*depthFormat))) ||
        std::max(p.width, p.height) > 4096)
        return kD3DErrInvalidCall;
    if (p.windowed) {
        s.restoreMode();
        if (!showsOn(p.format, displayFormat(s.process.screenBits)))
            return kD3DErrInvalidCall;
    }
    s.window = window;
    s.exclusive = !p.windowed;
    s.noWindowChanges = false;
    if (!p.windowed && !s.setMode(int(p.width), int(p.height), int(format->bits)))
        return kD3DErrInvalidCall;

    const auto make = [&](int width, int height, const PixelFormat &f, uint32_t caps) {
        return s.makeSurface(width, height, f, {caps | kCapsVideoMemory | kCapsLocalVidMem, 0, 0, 0});
    };
    Chain chain;
    chain.p = p;
    // Windowed, the front is the whole desktop, the window's part of it
    // drawn to by Present.
    chain.front = p.windowed ? make(s.process.screenWidth, s.process.screenHeight, rgbFormat(s.process.screenBits),
                                    kCapsPrimarySurface | kCapsFrontBuffer)
                             : make(int(p.width), int(p.height), *format, kCapsPrimarySurface | kCapsFrontBuffer);
    for (uint32_t i = 0; i < p.count; ++i)
        chain.back.push_back(make(int(p.width), int(p.height), *format, kCapsBackBuffer | kCaps3DDevice));
    if (depthFormat)
        chain.depth = make(int(p.width), int(p.height), *depthFormat, kCapsZBuffer);
    if (!chain.front || (depthFormat && !chain.depth) ||
        std::any_of(chain.back.begin(), chain.back.end(), [](const auto &b) { return !b; }))
        return kD3DErrOutOfVideoMemory;
    if (!p.windowed && !copies) {
        chain.front->chain.push_back(chain.front.get());
        for (const auto &b : chain.back)
            chain.front->chain.push_back(b.get());
    }
    out = std::move(chain);
    return kDDOk;
}

std::shared_ptr<Device8> Device8::create(const std::shared_ptr<Direct3D8> &parent, uint32_t focusWindow,
                                         uint32_t behavior, PresentParameters &p, uint32_t &result) {
    DirectX::State *s = parent->s;
    const uint32_t processing = behavior & kVertexProcessing;
    Chain chain;
    result = processing && !(processing & (processing - 1)) ? makeChain(*s, focusWindow, p, chain) : kD3DErrInvalidCall;
    if (result != kDDOk)
        return nullptr;
    s->fpuPreserve = (behavior & kFpuPreserve) != 0;
    auto device = std::make_shared<Device8>(s, chain.back.front());
    device->parent = parent;
    device->focusWindow = focusWindow;
    device->behavior = behavior;
    device->adopt(std::move(chain));
    return device;
}

void Device8::adopt(Chain chain) {
    const auto own = [&](Surface &of, uint32_t format, uint32_t usage) {
        of.resource = resource8(1, format, usage, kPoolDefault);
    };
    own(*chain.front, chain.p.windowed ? displayFormat(s->process.screenBits) : chain.p.format, 0);
    for (const auto &b : chain.back)
        own(*b, chain.p.format, kUsageRenderTarget);
    if (chain.depth)
        own(*chain.depth, chain.p.depthFormat, kUsageDepthStencil);
    _chain = std::move(chain);
    s->primary = _chain.front;
    target = _chain.back.front();
    depth = _chain.depth;
    setDefaults8();
}

void Device8::setDefaults8() {
    setDefaults();
    renderStates[154] = asBits(1.0f);          // POINTSIZE
    renderStates[155] = asBits(1.0f);          // POINTSIZE_MIN
    renderStates[158] = asBits(1.0f);          // POINTSCALE_A
    renderStates[161] = 1;                     // MULTISAMPLEANTIALIAS
    renderStates[162] = 0xffffffffu;           // MULTISAMPLEMASK
    renderStates[164] = asBits(1.0f);          // PATCHSEGMENTS
    renderStates[166] = asBits(kMaxPointSize); // POINTSIZE_MAX
    renderStates[168] = 0xf;                   // COLORWRITEENABLE
    renderStates[171] = 1;                     // BLENDOP: add
    for (auto &st : stageStates) {
        st[12] = 0;                   // Direct3D 7's ADDRESS
        st[18] = 0;                   // MIPFILTER: none
        st[21] = 1;                   // MAXANISOTROPY
        st[25] = 1;                   // ADDRESSW: wrap
        st[26] = st[27] = st[28] = 1; // COLORARG0, ALPHAARG0, RESULTARG: current
    }
    _vertexShader = 0;
    _vertexConstants = {};
    _pixelShader = 0;
    _pixelConstants = {};
    _streams = {};
    _indices = {};
    _recording = {};
    _kept.reset();
    recording.reset();
}

Device8::~Device8() {
    finishDraws();
    if (!_chain.p.windowed)
        s->restoreMode();
    s->exclusive = false;
}

const ComInterface *Device8::query(const std::string &iid) {
    return iid == s->interfaces.device8.iid ? &s->interfaces.device8 : nullptr;
}

std::shared_ptr<Resource8> Device8::resource8(uint32_t type, uint32_t format, uint32_t usage, uint32_t pool) {
    auto r = std::make_shared<Resource8>();
    r->type = type;
    r->format = format;
    r->usage = usage;
    r->pool = pool;
    r->device = std::static_pointer_cast<Device8>(shared_from_this());
    return r;
}

std::shared_ptr<Surface> Device8::surface8(uint32_t width, uint32_t height, uint32_t format, uint32_t usage,
                                           uint32_t pool, uint32_t caps) {
    const std::optional<PixelFormat> f = formatOf(format);
    if (!f || !width || !height || width > 4096 || height > 4096)
        return nullptr;
    caps |= pool == kPoolDefault ? uint32_t(kCapsVideoMemory | kCapsLocalVidMem) : uint32_t(kCapsSystemMemory);
    std::shared_ptr<Surface> made = s->makeSurface(int(width), int(height), *f, {caps, 0, 0, 0});
    if (made)
        made->resource = resource8(1, format, usage, pool);
    return made;
}

// CreateTexture(width, height, levels, usage, format, pool, out); 0 levels
// for all there can be.
std::shared_ptr<Surface> Device8::makeLevels(uint32_t width, uint32_t height, uint32_t levels, uint32_t usage,
                                             uint32_t format, uint32_t pool) {
    std::shared_ptr<Surface> top;
    Surface *above = nullptr;
    for (uint32_t i = 0; i < levels; ++i) {
        const uint32_t caps = kCapsTexture | (levels > 1 ? kCapsMipMap | kCapsComplex : 0u);
        std::shared_ptr<Surface> level = surface8(width, height, format, usage, pool, caps);
        if (!level)
            return nullptr;
        Surface *made = level.get();
        if (above) {
            made->resource->container = top;
            above->attached.push_back(std::move(level));
        } else {
            top = std::move(level);
        }
        above = made;
        width = std::max(width / 2, 1u);
        height = std::max(height / 2, 1u);
    }
    return top;
}

// CreateTexture(width, height, levels, usage, format, pool, out), or
// CreateCubeTexture(edge, levels, usage, format, pool, out).
uint32_t Device8::createTexture(Cpu &c, bool cube) {
    const int at = cube ? 1 : 2; // where the arguments the same for both start
    const uint32_t width = c.arg(1);
    const uint32_t height = c.arg(at);
    uint32_t levels = c.arg(at + 1);
    const uint32_t usage = c.arg(at + 2);
    const uint32_t format = c.arg(at + 3);
    const uint32_t pool = c.arg(at + 4);
    const uint32_t out = c.arg(at + 5);
    const std::optional<PixelFormat> f = formatOf(format);
    if (!c.valid(out, 4))
        return kD3DErrInvalidCall;
    c.write32(out, 0);
    uint32_t most = 1;
    while (std::max(width, height) >> most)
        ++most;
    levels = levels ? levels : most;
    if (!f || isDepth(*f) || !width || !height || std::max(width, height) > kMaxTexture || levels > most ||
        (usage & kUsageDepthStencil) || ((usage & kUsageRenderTarget) && (!isTarget(format) || pool != kPoolDefault)) ||
        (cube && (usage & kUsageRenderTarget) && !pixelShadersOffered(*s)) ||
        (f->compressed() && ((width | height) & 3)))
        return kD3DErrInvalidCall;
    const std::shared_ptr<Surface> top = makeLevels(width, height, levels, usage, format, pool);
    if (!top)
        return kD3DErrOutOfVideoMemory;
    top->resource->type = cube ? 5 : 3;
    while (cube && top->resource->faces.size() < 5) {
        std::shared_ptr<Surface> face = makeLevels(width, height, levels, usage, format, pool);
        if (!face)
            return kD3DErrOutOfVideoMemory;
        for (Surface *level = face.get(); level; level = const_cast<Surface *>(nextLevel(level)))
            level->resource->container = top;
        top->resource->faces.push_back(std::move(face));
    }
    c.write32(out, s->com.pointer(top, cube ? s->interfaces.cubeTexture8 : s->interfaces.texture8));
    return kDDOk;
}

uint32_t Device8::createBuffer(Cpu &c, uint32_t type, uint32_t format, uint32_t fvf, uint32_t pool, uint32_t out) {
    if (!c.valid(out, 4))
        return kD3DErrInvalidCall;
    c.write32(out, 0);
    const uint32_t size = c.arg(1);
    if (!size || (type == 7 && format != kFmtIndex16 && format != kFmtIndex32))
        return kD3DErrInvalidCall;
    auto buffer = std::make_shared<Buffer8>();
    buffer->s = s;
    buffer->resource = *resource8(type, format, c.arg(2), pool);
    buffer->fvf = fvf;
    buffer->size = size;
    buffer->memory = s->process.memory().alloc(size, 16);
    if (!buffer->memory)
        return kD3DErrOutOfVideoMemory;
    c.write32(out, s->com.pointer(buffer, type == 6 ? s->interfaces.vertexBuffer8 : s->interfaces.indexBuffer8));
    return kDDOk;
}

// Present(source rectangle, destination rectangle, window, dirty region).
uint32_t Device8::present(Cpu &c) {
    const TimeSplit::Scope timed(s->cpu.split, TimeSplit::kPresent);
    const PresentParameters &p = _chain.p;
    const bool copies = p.swapEffect == 3 || p.swapEffect == 4;
    if (!copies && (c.arg(1) || c.arg(2)))
        return kD3DErrInvalidCall;
    Surface &front = *_chain.front;
    if (!p.windowed && !copies)
        return front.flip(c, s->interfaces.surface8);
    const Surface &back = *_chain.back.front();
    Rect to = front.bounds();
    const uint32_t shownIn = c.arg(3) ? c.arg(3) : s->window;
    if (p.windowed)
        if (const auto area = s->process.clientArea(shownIn))
            to = {(*area)[0], (*area)[1], (*area)[0] + (*area)[2], (*area)[1] + (*area)[3]};
    if (c.arg(2)) { // in the client area
        const Rect r = Rect::read(c, c.arg(2));
        to = {to.left + r.left, to.top + r.top, to.left + r.right, to.top + r.bottom};
    }
    const Rect from = c.arg(1) ? Rect::read(c, c.arg(1)) : back.bounds();
    if (presentLate(from, to, shownIn))
        return kDDOk;
    showLate(false);
    s->finishDrawsFor(&front, &back);
    const uint32_t window = std::exchange(s->window, shownIn);
    front.copy(back, from, to, false, 0, 0);
    front.touched();
    s->present();
    s->window = window;
    if (_chain.back.size() > 1) { // the buffers take turns, as they do full screen
        s->finishDraws();
        for (size_t i = 0; i + 1 < _chain.back.size(); ++i)
            std::swap(_chain.back[i]->d.memory, _chain.back[i + 1]->d.memory);
        for (const auto &b : _chain.back)
            b->touched();
    }
    return kDDOk;
}

// CopyRects(source, RECT*, count, destination, POINT*): without conversion.
uint32_t Device8::copyRects(Cpu &c) {
    const std::shared_ptr<Surface> from = s->com.shared<Surface>(c.arg(1));
    const std::shared_ptr<Surface> to = s->com.shared<Surface>(c.arg(4));
    if (!from || !to || !from->resource || !to->resource || from->resource->format != to->resource->format ||
        isDepth(from->d.format))
        return kD3DErrInvalidCall;
    s->finishDrawsFor(from.get(), to.get());
    const uint32_t rects = c.arg(2);
    const uint32_t points = c.arg(5);
    for (uint32_t i = 0; i < (rects ? c.arg(3) : 1u); ++i) {
        const Rect r = rects ? Rect::read(c, rects + 16 * i) : from->bounds();
        const int x = points ? int(c.read32(points + 8 * i)) : r.left;
        const int y = points ? int(c.read32(points + 8 * i + 4)) : r.top;
        if (r.left < 0 || r.top < 0 || r.right > from->d.width || r.bottom > from->d.height || r.width() < 0 ||
            r.height() < 0 || x < 0 || y < 0 || r.width() > to->d.width - x || r.height() > to->d.height - y)
            return kD3DErrInvalidCall;
        copySame(*from, r, *to, x, y);
    }
    to->touched();
    return kDDOk;
}

// Each level of `to` from the one of its size in `from`.
uint32_t Device8::updateTexture(const Surface *from, Surface *to) {
    if (!from || !to || !from->resource || !to->resource || !from->resource->isTexture() ||
        from->resource->type != to->resource->type || from->resource->format != to->resource->format ||
        from->resource->pool != kPoolSystem || to->resource->pool != kPoolDefault)
        return kD3DErrInvalidCall;
    for (size_t i = 0; i <= from->resource->faces.size(); ++i) {
        const Surface *source = i ? from->resource->faces[i - 1].get() : from;
        Surface *face = i ? to->resource->faces[i - 1].get() : to;
        while (source && (source->d.width != face->d.width || source->d.height != face->d.height))
            source = nextLevel(source);
        if (!source)
            return kD3DErrInvalidCall;
        for (; source && face; source = nextLevel(source), face = const_cast<Surface *>(nextLevel(face))) {
            s->finishDrawsFor(face, nullptr);
            copySame(*source, source->bounds(), *face, 0, 0);
            face->touched();
        }
    }
    return kDDOk;
}

// A windowed Present shown a Present late, as a flip is with
// DirectX::presentLate: the frame before is shown, its drawing finished by
// now, and this one is copied from the back buffer in turn with its draws,
// on the draw threads, so the program works out the next frame while they
// draw this one. Only with the draw threads and one back buffer; what
// reads the front first puts the frame there (showLate).
bool Device8::presentLate(const Rect &from, const Rect &to, uint32_t window) {
    const Surface &back = *_chain.back.front();
    const DirectX::DrawThreads mode = s->owner.drawThreads; // kGpu until a draw finds there's no GPU
    if (!s->owner.presentLate || _chain.back.size() != 1 ||
        (mode != DirectX::DrawThreads::kAuto && mode != DirectX::DrawThreads::kAlways))
        return false;
    showLate(true);
    if (!_late.frame || _late.frame->d.width != back.d.width || _late.frame->d.height != back.d.height ||
        _late.frame->d.format != back.d.format)
        _late.frame = s->makeSurface(back.d.width, back.d.height, back.d.format, {kCapsSystemMemory, 0, 0, 0});
    if (!_late.frame)
        return false;
    uint8_t *mem = s->cpu.pixels();
    const uint8_t *src = mem + back.d.memory;
    uint8_t *dst = mem + _late.frame->d.memory;
    const int height = back.d.height;
    const int pitch = back.d.pitch;
    const int latePitch = _late.frame->d.pitch;
    const size_t bytes = size_t(back.d.format.rowBytes(back.d.width));
    queueRows(
        [=](int band, int bands) {
            for (int y = 0; y < height; ++y)
                if (bands == 1 || (y >> 3) % bands == band)
                    std::memcpy(dst + uint32_t(y * latePitch), src + uint32_t(y * pitch), bytes);
        },
        double(back.d.width) * double(height));
    _late.from = from;
    _late.to = to;
    _late.window = window;
    _late.draws = drawsQueued();
    _late.pending = true;
    return true;
}

void Device8::showLate(bool shown) {
    Surface &front = *_chain.front;
    if (_late.pending) {
        finishDrawsThrough(_late.draws);
        front.copy(*_late.frame, _late.from, _late.to, false, 0, 0);
        front.touched();
        _late.pending = false;
        if (!shown)
            return;
    } else if (!shown) {
        return;
    }
    // Shown in its window; with nothing waiting (the first, or one put
    // there already), the front as it is.
    const uint32_t window = std::exchange(s->window, _late.window ? _late.window : s->window);
    s->presentShown();
    s->window = window;
}

uint32_t Device8::getFrontBuffer(Surface *to) {
    const Surface &front = *_chain.front;
    if (!to || !to->resource || to->resource->format != kFmtA8R8G8B8 || to->d.width < front.d.width ||
        to->d.height < front.d.height)
        return kD3DErrInvalidCall;
    showLate(false);
    s->finishDrawsFor(&front, to);
    to->copy(front, front.bounds(), front.bounds(), false, 0, 0);
    to->touched();
    return kDDOk;
}

// SetRenderTarget(target or 0 for the same, depth buffer or 0 for none):
// the viewport becomes the whole target, whichever changed.
uint32_t Device8::setRenderTarget(Cpu &c) {
    const std::shared_ptr<Surface> color = c.arg(1) ? s->com.shared<Surface>(c.arg(1)) : target;
    const std::shared_ptr<Surface> z = c.arg(2) ? s->com.shared<Surface>(c.arg(2)) : nullptr;
    if (!color || !color->resource || !(color->resource->usage & kUsageRenderTarget) || (c.arg(2) && !z))
        return kD3DErrInvalidCall;
    if (z && (!isDepth(z->d.format) || z->d.width < color->d.width || z->d.height < color->d.height))
        return kD3DErrInvalidCall;
    target = color;
    depth = z;
    viewport = {};
    viewport.width = target->d.width;
    viewport.height = target->d.height;
    return kDDOk;
}

// Device8: its methods.

std::optional<uint32_t> Device8::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    // What isn't stood in for ends the run, saying so, as anywhere else:
    // these have methods of Direct3D 7's by their name, or none.
    if (m == "ProcessVertices" || m == "CreateAdditionalSwapChain")
        return std::nullopt;
    for (const auto part : {&Device8::invokeDraws, &Device8::invokeStates, &Device8::invokeShaders,
                            &Device8::invokePixelShaders, &Device8::invokeBlocks, &Device8::invokeResources})
        if (std::optional<uint32_t> r = (this->*part)(m, c))
            return r;
    if (m == "TestCooperativeLevel" || m == "ResourceManagerDiscardBytes" || m == "SetCursorProperties" ||
        m == "SetCursorPosition")
        return kDDOk;
    if (m == "ShowCursor")
        return std::exchange(_cursorShown, c.arg(1) != 0) ? 1 : 0;
    if (m == "GetInfo") // as DirectX's retail version does
        return kSFalse;
    if (m == "GetDirect3D") {
        c.write32(c.arg(1), s->com.hand(parent, s->interfaces.direct3d8));
        return kDDOk;
    }
    if (m == "GetDeviceCaps") {
        if (!c.valid(c.arg(1), 212))
            return kD3DErrInvalidCall;
        writeCaps(c, c.arg(1), deviceType, s->owner.direct3D8Caps);
        return kDDOk;
    }
    if (m == "GetDisplayMode") {
        writeMode(c, c.arg(1), s->process.screenWidth, s->process.screenHeight, s->process.screenBits);
        return kDDOk;
    }
    if (m == "GetCreationParameters") {
        const uint32_t v[4] = {0, deviceType, focusWindow, behavior};
        for (uint32_t i = 0; i < 4; ++i)
            c.write32(c.arg(1) + 4 * i, v[i]);
        return kDDOk;
    }
    if (m == "GetRasterStatus") { // in the vertical blank and out of it by turns, for a program waiting for either
        _inBlank = !_inBlank;
        c.write32(c.arg(1), _inBlank ? 1 : 0);
        c.write32(c.arg(1) + 4, 0);
        return kDDOk;
    }
    if (m == "SetGammaRamp" || m == "GetGammaRamp") { // (flags, D3DGAMMARAMP*), or (D3DGAMMARAMP*)
        const uint32_t ramp = c.arg(m == "SetGammaRamp" ? 2 : 1);
        if (!c.valid(ramp, 1536))
            return kD3DErrInvalidCall;
        for (size_t i = 0; i < 768; ++i) {
            if (m == "SetGammaRamp")
                s->gamma[i] = c.read16(ramp + uint32_t(2 * i));
            else
                c.write16(ramp + uint32_t(2 * i), s->gamma[i]);
        }
        return kDDOk;
    }
    if (m == "Present")
        return present(c);
    if (m == "Reset") {
        if (!c.valid(c.arg(1), 52))
            return kD3DErrInvalidCall;
        finishDraws();
        _late = {}; // the frame a late Present left isn't shown
        PresentParameters p = PresentParameters::read(c, c.arg(1));
        Chain chain;
        const uint32_t r = makeChain(*s, focusWindow, p, chain);
        if (r != kDDOk)
            return r;
        adopt(std::move(chain));
        p.write(c, c.arg(1));
        return kDDOk;
    }
    return Device::invoke(iface, index, c);
}

std::optional<uint32_t> Device8::invokeResources(std::string_view m, Cpu &c) {
    if (m == "CreateTexture")
        return createTexture(c, false);
    if (m == "CreateCubeTexture")
        return createTexture(c, true);
    if (m == "CreateVolumeTexture") { // the caps have none
        c.write32(c.arg(8), 0);
        return kD3DErrInvalidCall;
    }
    if (m == "CreateVertexBuffer") // (size, usage, FVF, pool, out)
        return createBuffer(c, 6, kFmtVertexData, c.arg(3), c.arg(4), c.arg(5));
    if (m == "CreateIndexBuffer") // (size, usage, format, pool, out)
        return createBuffer(c, 7, c.arg(3), 0, c.arg(4), c.arg(5));
    // CreateRenderTarget(width, height, format, multisampling, lockable, out),
    // CreateDepthStencilSurface(width, height, format, multisampling, out),
    // CreateImageSurface(width, height, format, out)
    if (m == "CreateRenderTarget" || m == "CreateDepthStencilSurface" || m == "CreateImageSurface") {
        const bool color = m == "CreateRenderTarget";
        const bool image = m == "CreateImageSurface";
        const uint32_t out = c.arg(color ? 6 : image ? 4 : 5);
        const uint32_t format = c.arg(3);
        if (!c.valid(out, 4))
            return kD3DErrInvalidCall;
        c.write32(out, 0);
        const std::optional<PixelFormat> f = formatOf(format);
        if (!f || (!image && c.arg(4)) || (color && !isTarget(format)) || (!color && !image && !isDepth(*f)))
            return kD3DErrInvalidCall;
        const uint32_t usage = image ? 0 : color ? kUsageRenderTarget : kUsageDepthStencil;
        const uint32_t caps = image ? kCapsOffscreenPlain : color ? kCaps3DDevice : kCapsZBuffer;
        const std::shared_ptr<Surface> made =
            surface8(c.arg(1), c.arg(2), format, usage, image ? kPoolSystem : kPoolDefault, caps);
        if (!made)
            return kD3DErrInvalidCall;
        c.write32(out, s->com.pointer(made, s->interfaces.surface8));
        return kDDOk;
    }
    if (m == "GetAvailableTextureMem")
        return s->owner.videoMemory - std::min(s->owner.videoMemory, s->videoUsed);
    if (m == "CopyRects")
        return copyRects(c);
    if (m == "UpdateTexture")
        return updateTexture(s->com.shared<Surface>(c.arg(1)).get(), s->com.shared<Surface>(c.arg(2)).get());
    if (m == "GetFrontBuffer")
        return getFrontBuffer(s->com.shared<Surface>(c.arg(1)).get());
    if (m == "SetRenderTarget")
        return setRenderTarget(c);
    // The device's own surfaces, given out: (out), but GetBackBuffer(index, type, out).
    if (m == "GetBackBuffer" || m == "GetRenderTarget" || m == "GetDepthStencilSurface") {
        const bool back = m == "GetBackBuffer";
        const uint32_t out = c.arg(back ? 3 : 1);
        if (!c.valid(out, 4))
            return kD3DErrInvalidCall;
        c.write32(out, 0);
        if (back && c.arg(1) >= _chain.back.size())
            return kD3DErrInvalidCall;
        const std::shared_ptr<Surface> &of = back ? _chain.back[c.arg(1)] : m == "GetRenderTarget" ? target : depth;
        if (!of)
            return kD3DErrNotFound;
        c.write32(out, s->com.hand(of, s->interfaces.surface8));
        return kDDOk;
    }
    return std::nullopt;
}

std::optional<uint32_t> Device8::invokeStates(std::string_view m, Cpu &c) {
    // The states there are; Device's own methods do the rest.
    if ((m == "SetRenderState" || m == "GetRenderState") && c.arg(1) >= renderStates.size())
        return kD3DErrInvalidCall;
    if ((m == "SetTextureStageState" || m == "GetTextureStageState") && (c.arg(1) >= 8 || c.arg(2) >= 32))
        return kD3DErrInvalidCall;
    if (m == "SetViewport") {
        const uint32_t p = c.arg(1);
        const uint64_t right = uint64_t(c.read32(p)) + c.read32(p + 8);
        const uint64_t bottom = uint64_t(c.read32(p + 4)) + c.read32(p + 12);
        if (right > uint64_t(target->d.width) || bottom > uint64_t(target->d.height))
            return kD3DErrInvalidCall;
        return std::nullopt;
    }
    if (m == "SetTexture") { // (stage, texture or 0)
        const std::shared_ptr<Surface> t = c.arg(2) ? s->com.shared<Surface>(c.arg(2)) : nullptr;
        if (c.arg(1) >= 8 ||
            (c.arg(2) && (!t || !t->resource || !t->resource->isTexture() || t->resource->pool == kPoolSystem)))
            return kD3DErrInvalidCall;
        return std::nullopt;
    }
    if (m == "GetTexture") {
        if (c.arg(1) >= 8)
            return kD3DErrInvalidCall;
        const auto &t = textures[c.arg(1)];
        c.write32(c.arg(2),
                  !t ? 0
                     : s->com.hand(t, t->resource->type == 5 ? s->interfaces.cubeTexture8 : s->interfaces.texture8));
        return kDDOk;
    }
    if (m == "LightEnable" && !lights.count(c.arg(1))) // one never set: white, along Z
        lights[c.arg(1)].diffuse = {1, 1, 1, 0};
    if (m == "GetLight") { // (index, D3DLIGHT8*)
        const auto found = lights.find(c.arg(1));
        if (found == lights.end() || !c.valid(c.arg(2), 104))
            return kD3DErrInvalidCall;
        const Light &l = found->second;
        c.write32(c.arg(2), l.type);
        const float v[25] = {l.diffuse.r,    l.diffuse.g,    l.diffuse.b,    l.diffuse.a,   l.specular.r,
                             l.specular.g,   l.specular.b,   l.specular.a,   l.ambient.r,   l.ambient.g,
                             l.ambient.b,    l.ambient.a,    l.position[0],  l.position[1], l.position[2],
                             l.direction[0], l.direction[1], l.direction[2], l.range,       l.falloff,
                             l.att0,         l.att1,         l.att2,         l.theta,       l.phi};
        for (uint32_t i = 0; i < 25; ++i)
            c.write32(c.arg(2) + 4 + 4 * i, asBits(v[i]));
        return kDDOk;
    }
    if (m == "SetClipPlane" || m == "GetClipPlane") { // (index, float[4]): kept, not clipped by
        for (uint32_t i = 0; i < 4; ++i)
            if (m == "SetClipPlane")
                _clipPlanes[c.arg(1)][i] = c.read32(c.arg(2) + 4 * i);
            else
                c.write32(c.arg(2) + 4 * i, _clipPlanes[c.arg(1)][i]);
        return kDDOk;
    }
    if (m == "SetClipStatus" || m == "GetClipStatus") { // a D3DCLIPSTATUS8: what's kept is what was set
        for (uint32_t i = 0; i < 2; ++i)
            if (m == "SetClipStatus")
                clipStatus[i] = c.read32(c.arg(1) + 4 * i);
            else
                c.write32(c.arg(1) + 4 * i, clipStatus[i]);
        return kDDOk;
    }
    // The palettes, of 256 PALETTEENTRYs: (number, entries).
    if (m == "SetPaletteEntries") {
        if (!c.valid(c.arg(2), 1024))
            return kD3DErrInvalidCall;
        auto palette = std::make_shared<Palette>(); // another, so that the textures with the old are seen to change
        palette->s = s;
        for (uint32_t i = 0; i < 256; ++i) {
            const uint32_t e = c.read32(c.arg(2) + 4 * i);
            palette->argb[i] = 0xff000000u | (e & 0xff) << 16 | (e & 0xff00) | (e >> 16 & 0xff);
        }
        _palettes[c.arg(1)] = std::move(palette);
        return kDDOk;
    }
    if (m == "GetPaletteEntries") {
        const auto found = _palettes.find(c.arg(1));
        if (found == _palettes.end() || !c.valid(c.arg(2), 1024))
            return kD3DErrInvalidCall;
        for (uint32_t i = 0; i < 256; ++i) {
            const uint32_t v = found->second->argb[i];
            c.write32(c.arg(2) + 4 * i, (v >> 16 & 0xff) | (v & 0xff00) | (v & 0xff) << 16);
        }
        return kDDOk;
    }
    if (m == "SetCurrentTexturePalette") {
        if (!_palettes.count(c.arg(1)))
            return kD3DErrInvalidCall;
        _palette = c.arg(1);
        return kDDOk;
    }
    if (m == "GetCurrentTexturePalette") {
        c.write32(c.arg(1), _palette);
        return kDDOk;
    }
    return std::nullopt;
}

// Vertex layouts and shaders.

namespace {

// A declaration's tokens (D3DVSD_): the bytes of each D3DVSDT_ type.
constexpr uint32_t kTypeBytes[8] = {4, 8, 12, 16, 4, 4, 4, 8};
constexpr uint32_t kVsdEnd = 0xffffffffu;

// A register as a vertex shader has it, from memory in a D3DVSDT_ type:
// what the type hasn't got is 0, or 1 for w.
ShaderValue registerFrom(const uint8_t *at, uint32_t type) {
    ShaderValue v{0, 0, 0, 1};
    if (type < 4) { // FLOAT1 to FLOAT4
        std::memcpy(v.data(), at, kTypeBytes[type]);
    } else if (type == 4) { // D3DCOLOR, as r, g, b and a
        v = {float(at[2]) / 255, float(at[1]) / 255, float(at[0]) / 255, float(at[3]) / 255};
    } else if (type == 5) { // UBYTE4
        v = {float(at[0]), float(at[1]), float(at[2]), float(at[3])};
    } else { // SHORT2, SHORT4
        int16_t shorts[4];
        std::memcpy(shorts, at, kTypeBytes[type]);
        for (size_t i = 0; i < kTypeBytes[type] / 2; ++i)
            v[i] = float(shorts[i]);
    }
    return v;
}

// A shader's or a declaration's tokens given out, to a call's (handle,
// data, size in and out).
uint32_t giveTokens(Cpu &c, const std::vector<uint32_t> &tokens) {
    if (!c.valid(c.arg(3), 4))
        return kD3DErrInvalidCall;
    const uint32_t size = uint32_t(tokens.size()) * 4;
    const uint32_t room = c.read32(c.arg(3));
    c.write32(c.arg(3), size);
    if (!c.arg(2))
        return kDDOk;
    if (room < size)
        return kD3DErrMoreData;
    for (uint32_t i = 0; i < size / 4; ++i)
        c.write32(c.arg(2) + 4 * i, tokens[i]);
    return kDDOk;
}

} // namespace

std::optional<Device8::Layout8> Device8::readDeclaration(const Cpu &c, uint32_t at) {
    Layout8 layout;
    std::map<uint32_t, Layout8::Element> parts; // by register
    uint32_t stream = 0;
    uint32_t offset = 0;
    ShaderTokens from(c, at);
    for (std::optional<uint32_t> next = from.next(); next != kVsdEnd; next = from.next()) {
        if (!next)
            return std::nullopt;
        const uint32_t token = *next;
        const uint32_t kind = token >> 29;
        if (kind == 1 && !(token & 0x10000000)) { // a stream
            stream = token & 0xf;
            offset = 0;
        } else if (kind == 2 && (token & 0x10000000)) { // dwords skipped
            offset += (token >> 16 & 0xf) * 4;
        } else if (kind == 2) { // a register, and its type
            const uint32_t type = token >> 16 & 0xf;
            const uint32_t reg = token & 0x1f;
            if (type >= 8 || stream >= kStreams || reg >= VertexShader::kInputs)
                return std::nullopt;
            parts[reg] = {reg, type, stream, offset};
            offset += kTypeBytes[type];
        } else if (kind == 4) { // constants
            const uint32_t first = token & 0x7f;
            const uint32_t count = token >> 25 & 0xf;
            if (first + count > VertexShader::kConstants)
                return std::nullopt;
            for (uint32_t i = 0; i < count; ++i) {
                ShaderConstant constant{first + i, {}};
                for (float &v : constant.value) {
                    const std::optional<uint32_t> bits = from.next();
                    if (!bits)
                        return std::nullopt;
                    v = std::bit_cast<float>(*bits);
                }
                layout.constants.push_back(constant);
            }
        } else if (kind != 0) { // the tessellator's
            return std::nullopt;
        }
    }
    for (const auto &[reg, element] : parts)
        layout.elements.push_back(element);
    layout.tokens = from.taken();
    return layout;
}

// The registers are the D3DVSDE_ ones, each of the one type the fixed
// pipeline takes it in.
std::optional<uint32_t> Device8::fvfOf(const Layout8 &layout) {
    uint32_t fvf = 0;
    uint32_t sets = 0;
    for (const auto &[reg, type, stream, offset] : layout.elements) {
        if ((reg == 0 || reg == 3) && type == 2) // position, normal: FLOAT3
            fvf |= reg == 0 ? 0x2 : 0x10;
        else if (reg == 4 && type == 0) // PSIZE: FLOAT1
            fvf |= 0x20;
        else if ((reg == 5 || reg == 6) && type == 4) // diffuse, specular: D3DCOLOR
            fvf |= reg == 5 ? 0x40 : 0x80;
        else if (reg == 7 + sets && sets < 8 && type < 4) { // coordinates: FLOAT1 to FLOAT4
            constexpr uint32_t kSizes[4] = {3, 0, 1, 2};    // D3DFVF_TEXTUREFORMATn, by the type
            fvf |= kSizes[type] << (16 + 2 * sets);
            ++sets;
        } else {
            return std::nullopt;
        }
    }
    if (!(fvf & 0x2))
        return std::nullopt;
    return fvf | sets << 8;
}

// CreateVertexShader(declaration, function or 0, handle out, usage).
uint32_t Device8::createVertexShader(Cpu &c) {
    if (!c.valid(c.arg(3), 4))
        return kD3DErrInvalidCall;
    c.write32(c.arg(3), 0);
    std::optional<Layout8> layout = readDeclaration(c, c.arg(1));
    if (!layout)
        return kD3DErrInvalidCall;
    if (c.arg(2)) {
        std::optional<VertexShader> shader = VertexShader::read(c, c.arg(2));
        if (!shader)
            return kD3DErrInvalidCall;
        layout->shader = std::make_shared<const VertexShader>(std::move(*shader));
        const std::vector<ShaderConstant> &defined = layout->shader->defined;
        layout->constants.insert(layout->constants.end(), defined.begin(), defined.end());
    } else {
        const std::optional<uint32_t> fvf = fvfOf(*layout);
        if (!fvf)
            return kD3DErrInvalidCall;
        layout->fvf = *fvf;
    }
    const uint32_t handle = std::exchange(_nextLayout, _nextLayout + 2);
    _layouts[handle] = std::move(*layout);
    c.write32(c.arg(3), handle);
    return kDDOk;
}

void Device8::setVertexShader(uint32_t handle) {
    _vertexShader = handle;
    if (const auto found = _layouts.find(handle); found != _layouts.end())
        for (const ShaderConstant &constant : found->second.constants)
            _vertexConstants[constant.index] = constant.value;
}

uint32_t Device8::shaderConstants(Cpu &c, bool set, ShaderValue *all, uint32_t size,
                                  std::map<uint32_t, ShaderValue> &recorded) const {
    const uint32_t first = c.arg(1);
    const uint32_t count = c.arg(3);
    if (first >= size || count > size - first || !c.valid(c.arg(2), std::max(count * 16, 1u)))
        return kD3DErrInvalidCall;
    for (uint32_t i = 0; i < count; ++i) {
        ShaderValue &value = all[first + i];
        for (uint32_t k = 0; k < 4; ++k)
            if (set)
                value[k] = std::bit_cast<float>(c.read32(c.arg(2) + 16 * i + 4 * k));
            else
                c.write32(c.arg(2) + 16 * i + 4 * k, asBits(value[k]));
        if (set && _kept)
            recorded[first + i] = value;
    }
    return kDDOk;
}

// CreatePixelShader(function, handle out).
uint32_t Device8::createPixelShader(Cpu &c) {
    if (!c.valid(c.arg(2), 4))
        return kD3DErrInvalidCall;
    c.write32(c.arg(2), 0);
    if (!pixelShadersOffered(*s))
        return kD3DErrInvalidCall;
    std::optional<PixelShader> shader = PixelShader::read(c, c.arg(1));
    if (!shader)
        return kD3DErrInvalidCall;
    const uint32_t handle = _nextPixelShader++;
    _pixelShaders[handle] = std::make_shared<const PixelShader>(std::move(*shader));
    c.write32(c.arg(2), handle);
    return kDDOk;
}

void Device8::setPixelShader(uint32_t handle) {
    _pixelShader = handle;
    if (const auto found = _pixelShaders.find(handle); found != _pixelShaders.end())
        for (const ShaderConstant &constant : found->second->defined)
            _pixelConstants[constant.index] = constant.value;
}

void Device8::bindPixelShader() {
    _pixelProgram.reset();
    if (!_pixelShader)
        return;
    auto program = std::make_shared<PixelProgram>();
    program->shader = _pixelShaders.at(_pixelShader);
    program->constants = _pixelConstants;
    for (const ShaderConstant &constant : program->shader->defined)
        program->constants[constant.index] = constant.value;
    for (size_t i = 0; i < program->stages.size(); ++i) {
        const auto &states = stageStates[i];
        PixelProgram::Stage &stage = program->stages[i];
        for (size_t k = 0; k < 4; ++k)
            stage.bump[k] = std::bit_cast<float>(states[7 + k]);            // BUMPENVMAT00 on
        stage.luminanceScale = std::bit_cast<float>(states[22]);            // BUMPENVLSCALE
        stage.luminanceOffset = std::bit_cast<float>(states[23]);           // BUMPENVLOFFSET
        stage.projected = !program->shader->latest() && states[24] & 0x100; // TEXTURETRANSFORMFLAGS: PROJECTED
    }
    _pixelProgram = std::move(program);
}

std::optional<uint32_t> Device8::invokePixelShaders(std::string_view m, Cpu &c) {
    if (m == "CreatePixelShader")
        return createPixelShader(c);
    if (m == "SetPixelShader") { // a handle, or 0
        if (c.arg(1) && !_pixelShaders.count(c.arg(1)))
            return kD3DErrInvalidCall;
        setPixelShader(c.arg(1));
        if (_kept)
            _recording.pixelShader = c.arg(1);
        return kDDOk;
    }
    if (m == "GetPixelShader") {
        c.write32(c.arg(1), _pixelShader);
        return kDDOk;
    }
    if (m == "DeletePixelShader") {
        if (!_pixelShaders.erase(c.arg(1)))
            return kD3DErrInvalidCall;
        if (_pixelShader == c.arg(1))
            _pixelShader = 0;
        return kDDOk;
    }
    if (m == "GetPixelShaderFunction") {
        const auto found = _pixelShaders.find(c.arg(1));
        return found == _pixelShaders.end() ? kD3DErrInvalidCall : giveTokens(c, found->second->tokens);
    }
    if (m == "SetPixelShaderConstant" || m == "GetPixelShaderConstant")
        return shaderConstants(c, m == "SetPixelShaderConstant", _pixelConstants.data(), PixelShader::kConstants,
                               _recording.pixelConstants);
    return std::nullopt;
}

std::optional<uint32_t> Device8::invokeShaders(std::string_view m, Cpu &c) {
    if (m == "CreateVertexShader")
        return createVertexShader(c);
    if (m == "SetVertexShader") { // an FVF, or a layout's handle
        const uint32_t handle = c.arg(1);
        if (handle & 1 ? !_layouts.count(handle) : handle && !VertexLayout(handle).position)
            return kD3DErrInvalidCall;
        setVertexShader(handle);
        if (_kept)
            _recording.vertexShader = handle;
        return kDDOk;
    }
    if (m == "GetVertexShader") {
        c.write32(c.arg(1), _vertexShader);
        return kDDOk;
    }
    if (m == "DeleteVertexShader") {
        if (!_layouts.erase(c.arg(1)))
            return kD3DErrInvalidCall;
        if (_vertexShader == c.arg(1))
            _vertexShader = 0;
        return kDDOk;
    }
    if (m == "GetVertexShaderDeclaration" || m == "GetVertexShaderFunction") { // (handle, data, size in and out)
        const auto found = _layouts.find(c.arg(1));
        const bool function = m == "GetVertexShaderFunction";
        if (found == _layouts.end() || (function && !found->second.shader))
            return kD3DErrInvalidCall;
        const std::vector<uint32_t> &tokens = function ? found->second.shader->tokens : found->second.tokens;
        return giveTokens(c, tokens);
    }
    if (m == "SetVertexShaderConstant" || m == "GetVertexShaderConstant")
        return shaderConstants(c, m == "SetVertexShaderConstant", _vertexConstants.data(), VertexShader::kConstants,
                               _recording.vertexConstants);
    if (m == "SetStreamSource") { // (stream, buffer or 0, stride)
        const std::shared_ptr<Buffer8> b = c.arg(2) ? s->com.shared<Buffer8>(c.arg(2)) : nullptr;
        if (c.arg(1) >= kStreams || (c.arg(2) && (!b || b->resource.type != 6)) || c.arg(3) > kMaxStride)
            return kD3DErrInvalidCall;
        _streams[c.arg(1)] = {b, c.arg(3)};
        if (_kept)
            _recording.streams[c.arg(1)] = _streams[c.arg(1)];
        return kDDOk;
    }
    if (m == "GetStreamSource") { // (stream, buffer out, stride out)
        if (c.arg(1) >= kStreams)
            return kD3DErrInvalidCall;
        const Stream &from = _streams[c.arg(1)];
        c.write32(c.arg(2), from.buffer ? s->com.hand(from.buffer, s->interfaces.vertexBuffer8) : 0);
        c.write32(c.arg(3), from.stride);
        return kDDOk;
    }
    if (m == "SetIndices") { // (buffer or 0, base)
        const std::shared_ptr<Buffer8> b = c.arg(1) ? s->com.shared<Buffer8>(c.arg(1)) : nullptr;
        if (c.arg(1) && (!b || b->resource.type != 7))
            return kD3DErrInvalidCall;
        _indices = {b, c.arg(2)};
        if (_kept)
            _recording.indices = _indices;
        return kDDOk;
    }
    if (m == "GetIndices") { // (buffer out, base out)
        c.write32(c.arg(1), _indices.buffer ? s->com.hand(_indices.buffer, s->interfaces.indexBuffer8) : 0);
        c.write32(c.arg(2), _indices.base);
        return kDDOk;
    }
    return std::nullopt;
}

// Draws.

void Device8::bindPalettes() {
    for (const auto &t : textures) {
        if (!t || !(t->d.format.flags & kPfPaletteIndexed8))
            continue;
        const auto found = _palettes.find(_palette);
        const std::shared_ptr<Palette> now = found == _palettes.end() ? nullptr : found->second;
        if (t->palette == now)
            continue;
        t->palette = now;
        t->touched();
    }
}

std::array<Device8::Source, Device8::kStreams> Device8::sources() const {
    std::array<Source, kStreams> from;
    for (size_t i = 0; i < from.size(); ++i)
        if (const Stream &stream = _streams[i]; stream.buffer)
            from[i] = {stream.buffer->memory, stream.stride};
    return from;
}

const uint8_t *Device8::vertexPart(const Source &from, uint32_t first, uint32_t count, uint32_t offset,
                                   uint32_t size) const {
    const uint64_t start = from.memory + uint64_t(first) * from.stride + offset;
    const uint64_t bytes = uint64_t(count - 1) * from.stride + size;
    if (!from.memory || start + bytes > std::numeric_limits<uint32_t>::max() ||
        !s->cpu.valid(uint32_t(start), uint32_t(bytes)))
        return nullptr;
    return s->cpu.bytes() + start;
}

// A draw's vertices through its vertex shader: what the shading reads of
// them, of the constants and of the states, copied as the draw is given.
class Device8::ShadedVertices final : public LateVertices {
public:
    std::shared_ptr<const VertexShader> shader;
    VertexShader::Constants constants{};
    std::vector<std::pair<uint32_t, uint32_t>> elements; // each part's register and D3DVSDT_ type, in turn
    uint32_t size = 0;                                   // bytes of a vertex's parts
    std::vector<uint8_t> data;                           // each vertex's parts; those not drawn left out
    std::vector<bool> used;
    std::shared_ptr<const PixelProgram> pixels;
    std::array<uint32_t, 8> transformFlags{}; // D3DTSS_TEXTURETRANSFORMFLAGS, by stage
    Placement placement;

    uint32_t count() const override { return uint32_t(used.size()); }
    void make(uint32_t first, uint32_t end, ClipVertex *out) const override { shade(first, end, out, nullptr); }
    // Those vertices, and their sizes as points where the shader writes them.
    void shade(uint32_t first, uint32_t end, ClipVertex *out, float *pointSizes) const {
        VertexShader::Batch batch;
        // A register the declaration hasn't got is 0, 0, 0, 1.
        for (VertexShader::Lanes &input : batch.inputs)
            for (size_t c = 0; c < 4; ++c)
                input[c].fill(c == 3 ? 1.0f : 0.0f);
        std::array<uint32_t, VertexShader::kLanes> which{};
        for (uint32_t i = first; i < end;) {
            batch.count = 0;
            for (; i < end && batch.count < VertexShader::kLanes; ++i) {
                if (!used[i])
                    continue;
                const uint32_t l = batch.count++;
                which[l] = i;
                const uint8_t *at = data.data() + size_t(i) * size;
                for (const auto &[reg, type] : elements) {
                    const ShaderValue v = registerFrom(at, type);
                    for (size_t c = 0; c < 4; ++c)
                        batch.inputs[reg][c][l] = v[c];
                    at += kTypeBytes[type];
                }
            }
            shader->run(batch, constants);
            for (uint32_t l = 0; l < batch.count; ++l)
                place(batch, l, out[which[l]]);
            if (pointSizes && shader->writesPointSize)
                for (uint32_t l = 0; l < batch.count; ++l)
                    pointSizes[which[l]] = batch.pointSize[l];
        }
    }

private:
    // A vertex from what the shader made of it.
    void place(const VertexShader::Batch &batch, uint32_t l, ClipVertex &v) const {
        const auto lane = [l](const VertexShader::Lanes &r) { return ShaderValue{r[0][l], r[1][l], r[2][l], r[3][l]}; };
        v.x = batch.position[0][l], v.y = batch.position[1][l], v.z = batch.position[2][l], v.w = batch.position[3][l];
        const ShaderValue diffuse = lane(batch.colors[0]);
        const ShaderValue specular = lane(batch.colors[1]);
        v.diffuse = {diffuse[0], diffuse[1], diffuse[2], diffuse[3]};
        v.specular = {specular[0], specular[1], specular[2], batch.fog[l]};
        std::array<ShaderValue, 8> coordinates;
        for (size_t st = 0; st < 8; ++st)
            coordinates[st] = lane(batch.coordinates[st]);
        for (size_t st = 0; pixels && st < 8; ++st)
            projectLast(coordinates[st], transformFlags[st]);
        if (pixels)
            pixels->shader->pack(coordinates, specular[3], &v.tex[0][0]);
        else
            placeCoordinates(placement, coordinates, v);
    }
};

uint32_t Device8::drawShaded(uint32_t primitive, const Layout8 &layout, const std::array<Source, kStreams> &from,
                             uint32_t first, uint32_t count, const std::vector<uint32_t> *order) {
    std::vector<const uint8_t *> parts;
    for (const Layout8::Element &e : layout.elements) {
        parts.push_back(vertexPart(from[e.stream], first, count, e.offset, kTypeBytes[e.type]));
        if (!parts.back())
            return kD3DErrInvalidCall;
    }
    auto shaded = std::make_shared<ShadedVertices>();
    ShadedVertices &v = *shaded;
    v.used.assign(count, !order);
    if (order)
        for (const uint32_t i : *order)
            v.used[i] = true;
    v.shader = layout.shader;
    // The function's own constants go before the device's.
    v.constants = _vertexConstants;
    for (const ShaderConstant &constant : layout.shader->defined)
        v.constants[constant.index] = constant.value;
    beginVertices(false);
    v.pixels = _pixelProgram;
    for (size_t st = 0; st < 8; ++st)
        v.transformFlags[st] = stageStates[st][24];
    v.placement = placement();
    std::optional<TimeSplit::Scope> shading(std::in_place, s->cpu.split, TimeSplit::kVertices);
    for (const Layout8::Element &e : layout.elements) {
        v.elements.emplace_back(e.reg, e.type);
        v.size += kTypeBytes[e.type];
    }
    v.data.resize(size_t(v.size) * count);
    for (uint32_t i = 0; i < count; ++i) {
        if (!v.used[i])
            continue;
        uint8_t *to = v.data.data() + size_t(i) * v.size;
        for (size_t k = 0; k < parts.size(); ++k) {
            const uint32_t bytes = kTypeBytes[layout.elements[k].type];
            std::memcpy(to, parts[k] + size_t(i) * from[layout.elements[k].stream].stride, bytes);
            to += bytes;
        }
    }
    if (primitive >= 4 && primitive <= 6) { // triangles, shaded on the draw threads where they're drawn there
        shading.reset();
        std::vector<uint32_t> all;
        if (!order) {
            all.resize(count);
            std::iota(all.begin(), all.end(), 0u);
        }
        drawLateTriangles(primitive, std::move(shaded), order ? *order : std::move(all));
        return kDDOk;
    }
    std::vector<ClipVertex> vertices(count);
    std::vector<float> sizes(count, std::bit_cast<float>(renderStates[154])); // POINTSIZE
    v.shade(0, count, vertices.data(), sizes.data());
    shading.reset();
    drawClipVertices(primitive, std::move(vertices), order, sizes);
    return kDDOk;
}

uint32_t Device8::drawStreams(uint32_t primitive, const std::array<Source, kStreams> &from, uint32_t first,
                              uint32_t count, const std::vector<uint32_t> *order) {
    if (!_vertexShader)
        return kD3DErrInvalidCall;
    const TimeSplit::Scope timed(s->cpu.split, TimeSplit::kDrawing);
    bindPalettes();
    bindPixelShader();
    if (s->measures) [[unlikely]]
        measureDraw();
    if (!(_vertexShader & 1)) {
        const uint32_t size = uint32_t(VertexLayout(_vertexShader).size);
        const uint8_t *vertices = from[0].stride >= size ? vertexPart(from[0], first, count, 0, size) : nullptr;
        if (!vertices)
            return kD3DErrInvalidCall;
        drawVertices(primitive, _vertexShader, vertices, from[0].stride, count, order);
        return kDDOk;
    }
    const Layout8 &layout = _layouts.at(_vertexShader);
    if (layout.shader)
        return drawShaded(primitive, layout, from, first, count, order);
    // The parts gathered from their streams, as an FVF has them.
    const size_t size = size_t(VertexLayout(layout.fvf).size);
    std::vector<uint8_t> vertices(size * count);
    size_t to = 0;
    for (const Layout8::Element &e : layout.elements) {
        const Source &stream = from[e.stream];
        const uint32_t bytes = kTypeBytes[e.type];
        const uint8_t *part = vertexPart(stream, first, count, e.offset, bytes);
        if (!part)
            return kD3DErrInvalidCall;
        for (uint32_t i = 0; i < count; ++i)
            std::memcpy(vertices.data() + size * i + to, part + size_t(i) * stream.stride, bytes);
        to += bytes;
    }
    drawVertices(primitive, layout.fvf, vertices.data(), uint32_t(size), count, order);
    return kDDOk;
}

void Device8::measureDraw() {
    constexpr uint32_t kColorOp = 1;   // D3DTSS_COLOROP
    constexpr uint32_t kOpDisable = 1; // D3DTOP_DISABLE
    constexpr uint32_t kCube = 5;      // D3DRTYPE_CUBETEXTURE
    DirectX::Measures &m = *s->measures;
    ++m.draws;
    const bool shaded = (_vertexShader & 1) && _layouts.at(_vertexShader).shader;
    int stages = 0;
    if (_pixelProgram)
        stages = int(_pixelProgram->shader->stages);
    else
        while (stages < 8 && stageStates[size_t(stages)][kColorOp] != kOpDisable)
            ++stages;
    bool cube = false;
    for (int i = 0; i < stages; ++i)
        cube = cube ||
               (textures[size_t(i)] && textures[size_t(i)]->resource && textures[size_t(i)]->resource->type == kCube);
    // A cube's face is a surface of its own, whose container is the cube.
    const auto isCube = [](const Surface &surface) {
        if (!surface.resource)
            return false;
        const std::shared_ptr<Surface> container = surface.resource->container.lock();
        return container && container->resource && container->resource->type == kCube;
    };
    const bool intoCube = target && isCube(*target);
    m.pixelShaderDraws += _pixelProgram ? 1 : 0;
    m.cubeDraws += cube ? 1 : 0;
    m.cubeTargetDraws += intoCube ? 1 : 0;
    m.vertexShaderDraws += shaded ? 1 : 0;
    char vertices[48];
    if (!(_vertexShader & 1))
        std::snprintf(vertices, sizeof vertices, "FVF 0x%x", _vertexShader);
    else
        std::snprintf(vertices, sizeof vertices, "%s %u", shaded ? "vertex shader" : "declaration", _vertexShader);
    char pixels[48];
    if (_pixelShader)
        std::snprintf(pixels, sizeof pixels, "pixel shader %u", _pixelShader);
    else
        std::snprintf(pixels, sizeof pixels, "%d stage%s", stages, stages == 1 ? "" : "s");
    ++m.techniques[std::string(vertices) + ", " + pixels + (cube ? ", cube" : "") + (intoCube ? ", into a cube" : "")];
}

uint32_t Device8::drawIndexed(uint32_t primitive, uint32_t primitives, const std::array<Source, kStreams> &from,
                              uint32_t indices, bool wide, uint32_t base) {
    const std::optional<uint32_t> count = verticesOf(primitive, primitives);
    Cpu &c = s->cpu;
    if (!count || !primitives || !c.valid(indices, *count * (wide ? 4 : 2)))
        return kD3DErrInvalidCall;
    // Only the vertices used are taken, whatever range the program gives.
    std::vector<uint32_t> order(*count);
    uint32_t least = std::numeric_limits<uint32_t>::max();
    uint32_t most = 0;
    for (uint32_t i = 0; i < *count; ++i) {
        order[i] = wide ? c.read32(indices + 4 * i) : c.read16(indices + 2 * i);
        least = std::min(least, order[i]);
        most = std::max(most, order[i]);
    }
    if (most - least > 0xfffff)
        return kD3DErrInvalidCall;
    for (uint32_t &i : order)
        i -= least;
    return drawStreams(primitive, from, base + least, most - least + 1, &order);
}

std::optional<uint32_t> Device8::invokeDraws(std::string_view m, Cpu &c) {
    if (m == "DrawPrimitive") { // (type, first vertex, primitives)
        const std::optional<uint32_t> count = verticesOf(c.arg(1), c.arg(3));
        if (!count || !c.arg(3))
            return kD3DErrInvalidCall;
        return drawStreams(c.arg(1), sources(), c.arg(2), *count, nullptr);
    }
    if (m == "DrawIndexedPrimitive") { // (type, least index, vertices, first index, primitives)
        if (!_indices.buffer)
            return kD3DErrInvalidCall;
        const bool wide = _indices.buffer->resource.format == kFmtIndex32;
        return drawIndexed(c.arg(1), c.arg(5), sources(), _indices.buffer->memory + c.arg(4) * (wide ? 4 : 2), wide,
                           _indices.base);
    }
    const bool indexed = m == "DrawIndexedPrimitiveUP";
    if (m != "DrawPrimitiveUP" && !indexed)
        return std::nullopt;
    // DrawPrimitiveUP(type, primitives, vertices, stride),
    // DrawIndexedPrimitiveUP(type, least index, vertices, primitives,
    // indices, index format, vertices, stride): the program's memory as
    // stream 0, which is left with nothing after, as the indices are.
    std::array<Source, kStreams> from;
    from[0] = {c.arg(indexed ? 7 : 3), c.arg(indexed ? 8 : 4)};
    uint32_t r = kD3DErrInvalidCall;
    if (indexed)
        r = drawIndexed(c.arg(1), c.arg(4), from, c.arg(5), c.arg(6) == kFmtIndex32, 0);
    else if (const std::optional<uint32_t> count = verticesOf(c.arg(1), c.arg(2)); count && c.arg(2))
        r = drawStreams(c.arg(1), from, 0, *count, nullptr);
    _streams[0] = {};
    if (indexed)
        _indices = {};
    return r;
}

// State blocks.

namespace {

// Whether a render state is one of D3DSBT_PIXELSTATE's (2) or
// D3DSBT_VERTEXSTATE's (3), by Microsoft's lists; some are in both.
bool blockHas(uint32_t type, uint32_t state) {
    switch (state) {
    case 28:  // FOGENABLE
    case 36:  // FOGSTART
    case 37:  // FOGEND
    case 38:  // FOGDENSITY
    case 142: // LOCALVIEWER
    case 145: // the material's sources
    case 146:
    case 147:
    case 148:
        return true;
    case 22:  // CULLMODE
    case 34:  // FOGCOLOR
    case 35:  // FOGTABLEMODE
    case 48:  // RANGEFOGENABLE
    case 136: // CLIPPING
    case 137: // LIGHTING
    case 139: // AMBIENT
    case 140: // FOGVERTEXMODE
    case 141: // COLORVERTEX
    case 143: // NORMALIZENORMALS
    case 170: // TWEENFACTOR
        return type == 3;
    default:
        return (state >= 151 && state <= 167) == (type == 3);
    }
}

} // namespace

std::optional<uint32_t> Device8::invokeBlocks(std::string_view m, Cpu &c) {
    const ComInterface &own = s->interfaces.device8;
    // Device's method of the same name, for the states it has.
    const auto base = [&]() -> uint32_t {
        for (size_t i = 0; i < own.methods.size(); ++i)
            if (own.methods[i].name == m)
                return Device::invoke(own, int(i), c).value_or(kD3DErrInvalidCall);
        return kD3DErrInvalidCall;
    };
    if (m == "BeginStateBlock") {
        if (_kept)
            return kD3DErrInvalidCall;
        _recording = {};
        _kept = Kept{renderStates,  stageStates,      textures,     transforms,      viewport, material, lights,
                     _vertexShader, _vertexConstants, _pixelShader, _pixelConstants, _streams, _indices};
        return base();
    }
    if (m == "EndStateBlock") { // (handle out)
        if (!_kept || !c.valid(c.arg(1), 4))
            return kD3DErrInvalidCall;
        const uint32_t r = base();
        _blocks[c.read32(c.arg(1))] = std::exchange(_recording, {});
        renderStates = _kept->renderStates;
        stageStates = _kept->stageStates;
        textures = _kept->textures;
        transforms = _kept->transforms;
        viewport = _kept->viewport;
        material = _kept->material;
        lights = _kept->lights;
        _vertexShader = _kept->vertexShader;
        _vertexConstants = _kept->vertexConstants;
        _pixelShader = _kept->pixelShader;
        _pixelConstants = _kept->pixelConstants;
        _streams = _kept->streams;
        _indices = _kept->indices;
        _kept.reset();
        return r;
    }
    if (m == "CreateStateBlock") { // (type, handle out): the states of the type, as they are
        const uint32_t type = c.arg(1);
        if (type < 1 || type > 3 || !c.valid(c.arg(2), 4))
            return kD3DErrInvalidCall;
        const uint32_t r = base();
        const uint32_t handle = c.read32(c.arg(2));
        Block8 &mine = _blocks[handle];
        if (type != 2) {
            mine.vertexShader = _vertexShader;
            for (uint32_t i = 0; i < VertexShader::kConstants; ++i)
                mine.vertexConstants[i] = _vertexConstants[i];
        }
        if (type != 3) {
            mine.pixelShader = _pixelShader;
            for (uint32_t i = 0; i < PixelShader::kConstants; ++i)
                mine.pixelConstants[i] = _pixelConstants[i];
        }
        if (type == 1) {
            for (uint32_t i = 0; i < kStreams; ++i)
                mine.streams[i] = _streams[i];
            mine.indices = _indices;
            return r;
        }
        StateBlock &b = blocks[handle];
        std::erase_if(b.renderStates, [&](const auto &state) { return !blockHas(type, state.first); });
        // Of the texture stages', the coordinates' index and transform are
        // in both.
        if (type == 3)
            std::erase_if(b.stageStates,
                          [](const auto &state) { return state.first.second != 11 && state.first.second != 24; });
        b.textures.clear();
        b.transforms.clear();
        b.viewport.reset();
        b.material.reset();
        if (type == 2)
            b.lights.clear();
        return r;
    }
    if (m != "ApplyStateBlock" && m != "CaptureStateBlock" && m != "DeleteStateBlock")
        return std::nullopt;
    const auto found = _blocks.find(c.arg(1));
    if (found == _blocks.end())
        return kD3DErrInvalidCall;
    const uint32_t r = base();
    Block8 &b = found->second;
    if (m == "DeleteStateBlock") {
        _blocks.erase(found);
    } else if (m == "ApplyStateBlock") {
        if (b.vertexShader)
            setVertexShader(*b.vertexShader);
        for (const auto &[i, value] : b.vertexConstants)
            _vertexConstants[i] = value;
        if (b.pixelShader)
            setPixelShader(_pixelShaders.count(*b.pixelShader) ? *b.pixelShader : 0); // it may be deleted since
        for (const auto &[i, value] : b.pixelConstants)
            _pixelConstants[i] = value;
        for (const auto &[i, stream] : b.streams)
            _streams[i] = stream;
        _indices = b.indices.value_or(_indices);
        if (_vertexShader & 1 && !_layouts.count(_vertexShader)) // deleted since
            _vertexShader = 0;
    } else {
        if (b.vertexShader)
            b.vertexShader = _vertexShader;
        for (auto &[i, value] : b.vertexConstants)
            value = _vertexConstants[i];
        if (b.pixelShader)
            b.pixelShader = _pixelShader;
        for (auto &[i, value] : b.pixelConstants)
            value = _pixelConstants[i];
        for (auto &[i, stream] : b.streams)
            stream = _streams[i];
        if (b.indices)
            b.indices = _indices;
    }
    return r;
}

} // namespace reluva::x86::dx

namespace reluva::x86 {

void DirectX::provideDirect3D8() {
    State *s = _s.get();
    dx::Interfaces &i = s->interfaces;
    for (ComInterface *f :
         {&i.direct3d8, &i.device8, &i.surface8, &i.texture8, &i.cubeTexture8, &i.vertexBuffer8, &i.indexBuffer8})
        s->com.define(*f);
    // Direct3DCreate8(SDK version): any version, DirectX 8.0's or 8.1's.
    s->process.provideStdcall("D3D8.dll", "Direct3DCreate8", 1, [s](Cpu &) {
        auto d3d = std::make_shared<dx::Direct3D8>();
        d3d->s = s;
        return s->com.pointer(d3d, s->interfaces.direct3d8);
    });
}

} // namespace reluva::x86
