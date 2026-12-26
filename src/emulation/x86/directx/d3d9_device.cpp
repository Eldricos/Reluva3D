// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// IDirect3DDevice9 as a recording device, from Microsoft's DirectX 9
// documentation of each method: what's made keeps its memory, what's set
// is kept to be asked for, and each frame's calls are recorded; nothing is
// drawn.

#include "emulation/x86/directx/d3d9_objects.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <utility>

namespace reluva::x86::d3d9 {

namespace {

constexpr uint32_t kPoolDefault = 0;
constexpr uint32_t kPoolManaged = 1;
constexpr uint32_t kPoolSystem = 2;
constexpr uint32_t kPoolScratch = 3;
constexpr uint32_t kTextureMemory = 256u << 20; // GetAvailableTextureMem's: a card of 2006's
constexpr uint32_t kMostSide = 4096;
constexpr uint32_t kMostVolume = 512;
constexpr uint32_t kVertexSamplers = 257; // D3DVERTEXTEXTURESAMPLER0, the first of four

uint32_t asBits(float f) {
    return std::bit_cast<uint32_t>(f);
}

// A render state's starting value; 0 for one with none written down.
uint32_t defaultRender(uint32_t state, bool depth) {
    switch (state) {
    case 7: // ZENABLE: on with a depth buffer made with the device
        return depth ? 1 : 0;
    case 8: // FILLMODE: solid
        return 3;
    case 9: // SHADEMODE: Gouraud
        return 2;
    case 14:  // ZWRITEENABLE
    case 16:  // LASTPIXEL
    case 136: // CLIPPING
    case 137: // LIGHTING
    case 141: // COLORVERTEX
    case 142: // LOCALVIEWER
    case 161: // MULTISAMPLEANTIALIAS
        return 1;
    case 19:  // SRCBLEND: one
    case 207: // SRCBLENDALPHA
        return 2;
    case 20:  // DESTBLEND: zero
    case 208: // DESTBLENDALPHA
    case 145: // DIFFUSEMATERIALSOURCE: the first colour
    case 171: // BLENDOP: add
    case 209: // BLENDOPALPHA
    case 53:  // STENCILFAIL, ZFAIL, PASS: keep
    case 54:
    case 55:
    case 186: // and the counter-clockwise ones
    case 187:
    case 188:
    case 173: // NORMALDEGREE: linear
        return 1;
    case 22:  // CULLMODE: counter-clockwise
    case 172: // POSITIONDEGREE: cubic
        return 3;
    case 23: // ZFUNC: less or equal
        return 4;
    case 25:  // ALPHAFUNC: always
    case 56:  // STENCILFUNC
    case 189: // CCW_STENCILFUNC
        return 8;
    case 146: // SPECULARMATERIALSOURCE: the second colour
        return 2;
    case 58:  // STENCILMASK
    case 59:  // STENCILWRITEMASK
    case 60:  // TEXTUREFACTOR
    case 162: // MULTISAMPLEMASK
    case 193: // BLENDFACTOR
        return 0xffffffffu;
    case 168: // COLORWRITEENABLE, and of the other three targets
    case 190:
    case 191:
    case 192:
        return 0xf;
    case 37:  // FOGEND
    case 38:  // FOGDENSITY
    case 154: // POINTSIZE
    case 155: // POINTSIZE_MIN
    case 158: // POINTSCALE_A
    case 178: // MINTESSELLATIONLEVEL
    case 179: // MAXTESSELLATIONLEVEL
    case 182: // ADAPTIVETESS_Z
        return asBits(1.0f);
    case 166: // POINTSIZE_MAX
        return asBits(8192.0f);
    default:
        return 0;
    }
}

uint32_t defaultSampler(uint32_t type) {
    switch (type) {
    case 1: // ADDRESSU, V, W: wrap
    case 2:
    case 3:
    case 5: // MAGFILTER, MINFILTER: point
    case 6:
    case 10: // MAXANISOTROPY
        return 1;
    default:
        return 0;
    }
}

uint32_t defaultStage(uint32_t stage, uint32_t type) {
    switch (type) {
    case 1: // COLOROP: modulate on the first, off after
        return stage == 0 ? 4 : 1;
    case 4: // ALPHAOP: the first argument on the first, off after
        return stage == 0 ? 2 : 1;
    case 2: // COLORARG1, ALPHAARG1: the texture
    case 5:
        return 2;
    case 3: // COLORARG2, ALPHAARG2, COLORARG0, ALPHAARG0, RESULTARG: the current colour
    case 6:
    case 26:
    case 27:
    case 28:
        return 1;
    case 11: // TEXCOORDINDEX: the stage's own
        return stage;
    default:
        return 0;
    }
}

template<size_t N>
std::array<uint32_t, N> readWords(const Cpu &c, uint32_t at) {
    std::array<uint32_t, N> w{};
    for (uint32_t i = 0; i < N; ++i)
        w[i] = c.read32(at + 4 * i);
    return w;
}

template<size_t N>
void writeWords(Cpu &c, uint32_t at, const std::array<uint32_t, N> &w) {
    for (uint32_t i = 0; i < N; ++i)
        c.write32(at + 4 * i, w[i]);
}

std::vector<uint8_t> bytesAt(const Cpu &c, uint32_t at, uint64_t size) {
    if (!at || !size || size > (64u << 20) || !c.valid(at, size))
        return {};
    return {c.bytes() + at, c.bytes() + at + size};
}

// The vertices (or indices) a draw of so many primitives takes; nothing
// for no D3DPRIMITIVETYPE.
std::optional<uint32_t> verticesOf(uint32_t primitive, uint32_t count) {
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

// Whether a method's call is one recorded: what sets, draws or shows.
bool recorded(std::string_view m) {
    for (std::string_view prefix : {"Set", "Draw", "Clear", "Begin", "End", "Present", "LightEnable", "Multiply",
                                    "StretchRect", "ColorFill", "Update", "Reset"})
        if (m.substr(0, prefix.size()) == prefix)
            return true;
    return false;
}

// What the call's pointer arguments point to, as Direct3d9::Call keeps it.
std::vector<uint8_t> dataOf(std::string_view m, const Cpu &c) {
    if (m == "SetTransform" || m == "MultiplyTransform")
        return bytesAt(c, c.arg(2), 64);
    if (m == "SetViewport")
        return bytesAt(c, c.arg(1), 24);
    if (m == "SetMaterial")
        return bytesAt(c, c.arg(1), 68);
    if (m == "SetLight")
        return bytesAt(c, c.arg(2), 104);
    if (m == "SetClipPlane")
        return bytesAt(c, c.arg(2), 16);
    if (m == "SetScissorRect")
        return bytesAt(c, c.arg(1), 16);
    if (m == "Clear")
        return bytesAt(c, c.arg(2), uint64_t(c.arg(1)) * 16);
    if (m.substr(0, 9) == "SetVertex" || m.substr(0, 8) == "SetPixel") {
        if (m.back() == 'F' || m.back() == 'I')
            return bytesAt(c, c.arg(2), uint64_t(c.arg(3)) * 16);
        if (m.back() == 'B')
            return bytesAt(c, c.arg(2), uint64_t(c.arg(3)) * 4);
    }
    if (m == "DrawPrimitiveUP") { // (type, count, vertices, stride)
        const auto n = verticesOf(c.arg(1), c.arg(2));
        return n ? bytesAt(c, c.arg(3), uint64_t(*n) * c.arg(4)) : std::vector<uint8_t>{};
    }
    if (m == "DrawIndexedPrimitiveUP") { // (type, min, vertices, count, indices, format, vertices, stride)
        const auto n = verticesOf(c.arg(1), c.arg(4));
        if (!n)
            return {};
        std::vector<uint8_t> data = bytesAt(c, c.arg(5), uint64_t(*n) * (c.arg(6) == kFmtIndex32 ? 4 : 2));
        const std::vector<uint8_t> vertices = bytesAt(c, c.arg(7) + c.arg(2) * c.arg(8), uint64_t(c.arg(3)) * c.arg(8));
        data.insert(data.end(), vertices.begin(), vertices.end());
        return data;
    }
    return {};
}

// The object behind a pointer as T, shared; null for 0 or another kind.
template<class T>
std::shared_ptr<T> objectAt(const Direct3d9::State &s, uint32_t pointer) {
    return pointer ? s.com.shared<T>(pointer) : nullptr;
}

// A surface's memory copied onto another's of the same format.
uint32_t copySurface(Cpu &c, Surface &from, const uint32_t rect, Surface &to, const uint32_t point) {
    const std::optional<FormatInfo> f = formatInfo(from.format);
    if (!f || from.format != to.format)
        return kInvalidCall;
    const Memory &a = from.memory();
    const Memory &b = to.memory();
    uint32_t left = 0;
    uint32_t top = 0;
    uint32_t right = a.layout.width;
    uint32_t bottom = a.layout.height;
    if (rect) {
        left = c.read32(rect);
        top = c.read32(rect + 4);
        right = c.read32(rect + 8);
        bottom = c.read32(rect + 12);
    }
    const uint32_t x = point ? c.read32(point) : 0;
    const uint32_t y = point ? c.read32(point + 4) : 0;
    if (right <= left || bottom <= top || right > a.layout.width || bottom > a.layout.height ||
        x + (right - left) > b.layout.width || y + (bottom - top) > b.layout.height)
        return kInvalidCall;
    // In rows of blocks, compressed.
    const uint32_t unit = f->blockBytes ? 4 : 1;
    const uint32_t bytes = f->blockBytes ? f->blockBytes : f->bits / 8;
    uint8_t *mem = c.pixels();
    const uint32_t rows = (bottom - top + unit - 1) / unit;
    const uint32_t width = (right - left + unit - 1) / unit * bytes;
    for (uint32_t row = 0; row < rows; ++row)
        std::memmove(mem + b.address + (y / unit + row) * b.layout.pitch + x / unit * bytes,
                     mem + a.address + (top / unit + row) * a.layout.pitch + left / unit * bytes, width);
    return kOk;
}

} // namespace

void Settings::apply(const Settings &o) {
    const auto merge = [](auto &to, const auto &from) {
        for (const auto &[k, v] : from)
            to[k] = v;
    };
    merge(render, o.render);
    merge(samplers, o.samplers);
    merge(stages, o.stages);
    merge(textures, o.textures);
    merge(transforms, o.transforms);
    merge(lights, o.lights);
    merge(lightsOn, o.lightsOn);
    merge(clipPlanes, o.clipPlanes);
    merge(streams, o.streams);
    merge(frequencies, o.frequencies);
    merge(vertexFloats, o.vertexFloats);
    merge(vertexInts, o.vertexInts);
    merge(vertexBools, o.vertexBools);
    merge(pixelFloats, o.pixelFloats);
    merge(pixelInts, o.pixelInts);
    merge(pixelBools, o.pixelBools);
    const auto take = [](auto &to, const auto &from) {
        if (from)
            to = from;
    };
    take(viewport, o.viewport);
    take(material, o.material);
    take(indices, o.indices);
    take(declaration, o.declaration);
    take(fvf, o.fvf);
    take(vertexShader, o.vertexShader);
    take(pixelShader, o.pixelShader);
    take(scissor, o.scissor);
    take(nPatchMode, o.nPatchMode);
}

Settings Settings::captured(const Settings &o) const {
    Settings out;
    const auto pick = [](auto &to, const auto &keys, const auto &from) {
        for (const auto &[k, v] : keys) {
            auto it = from.find(k);
            to[k] = it == from.end() ? v : it->second;
        }
    };
    pick(out.render, o.render, render);
    pick(out.samplers, o.samplers, samplers);
    pick(out.stages, o.stages, stages);
    pick(out.textures, o.textures, textures);
    pick(out.transforms, o.transforms, transforms);
    pick(out.lights, o.lights, lights);
    pick(out.lightsOn, o.lightsOn, lightsOn);
    pick(out.clipPlanes, o.clipPlanes, clipPlanes);
    pick(out.streams, o.streams, streams);
    pick(out.frequencies, o.frequencies, frequencies);
    pick(out.vertexFloats, o.vertexFloats, vertexFloats);
    pick(out.vertexInts, o.vertexInts, vertexInts);
    pick(out.vertexBools, o.vertexBools, vertexBools);
    pick(out.pixelFloats, o.pixelFloats, pixelFloats);
    pick(out.pixelInts, o.pixelInts, pixelInts);
    pick(out.pixelBools, o.pixelBools, pixelBools);
    const auto keep = [](auto &to, const auto &asked, const auto &from) {
        if (asked)
            to = from ? from : asked;
    };
    keep(out.viewport, o.viewport, viewport);
    keep(out.material, o.material, material);
    keep(out.indices, o.indices, indices);
    keep(out.declaration, o.declaration, declaration);
    keep(out.fvf, o.fvf, fvf);
    keep(out.vertexShader, o.vertexShader, vertexShader);
    keep(out.pixelShader, o.pixelShader, pixelShader);
    keep(out.scissor, o.scissor, scissor);
    keep(out.nPatchMode, o.nPatchMode, nPatchMode);
    return out;
}

const ComInterface *Device::query(const std::string &iid) {
    return iid == s->interfaces.device.iid ? &s->interfaces.device : nullptr;
}

void Device::record(Direct3d9::Call call) {
    frame.calls.push_back(std::move(call));
}

std::shared_ptr<Surface> Device::makeSurface(uint32_t width, uint32_t height, uint32_t format, uint32_t usage,
                                             uint32_t pool) {
    const std::optional<FormatInfo> f = formatInfo(format);
    if (!f || !width || !height || width > kMostSide || height > kMostSide)
        return nullptr;
    auto surface = std::make_shared<Surface>();
    surface->s = s;
    surface->device = std::static_pointer_cast<Device>(shared_from_this());
    surface->format = format;
    surface->usage = usage;
    surface->pool = pool;
    surface->own.layout = layoutOf(*f, width, height, 1);
    if (!surface->allocate(surface->own))
        return nullptr;
    return surface;
}

uint32_t Device::makeChain(PresentParameters &p) {
    Win32Process &process = s->process;
    const uint32_t window = p.window() ? p.window() : focusWindow;
    if (p.windowed() && (!p.width() || !p.height())) {
        const auto area = process.clientArea(window);
        if (!area)
            return kInvalidCall;
        p.words[0] = p.width() ? p.width() : uint32_t(std::max((*area)[2], 1));
        p.words[1] = p.height() ? p.height() : uint32_t(std::max((*area)[3], 1));
    }
    // Windowed, an unknown format is the desktop's.
    if (p.windowed() && p.format() == kFmtUnknown)
        p.words[2] = process.screenBits == 16 ? kFmtR5G6B5 : kFmtX8R8G8B8;
    p.words[3] = std::max(p.backBuffers(), 1u);
    if (p.backBuffers() > 3 || p.words[6] < 1 || p.words[6] > 4 ||
        !supports(kUsageRenderTarget, kSurface, p.format()) ||
        (p.autoDepth() && !supports(kUsageDepthStencil, kSurface, p.depthFormat())))
        return kInvalidCall;
    auto made = std::make_shared<SwapChain>();
    made->s = s;
    made->device = std::static_pointer_cast<Device>(shared_from_this());
    made->p = p;
    for (uint32_t i = 0; i < p.backBuffers(); ++i) {
        auto back = makeSurface(p.width(), p.height(), p.format(), kUsageRenderTarget, kPoolDefault);
        if (!back)
            return kOutOfVideoMemory;
        back->multiSample = p.multiSample();
        back->multiSampleQuality = p.multiSampleQuality();
        made->back.push_back(back);
    }
    std::shared_ptr<Surface> autoDepth;
    if (p.autoDepth()) {
        autoDepth = makeSurface(p.width(), p.height(), p.depthFormat(), kUsageDepthStencil, kPoolDefault);
        if (!autoDepth)
            return kOutOfVideoMemory;
    }
    // Full screen, the display takes the back buffers' mode, and the device's
    // window covers it, as D3DCREATE_NOWINDOWCHANGES (0x800) is documented
    // to keep Direct3D from doing.
    if (!p.windowed()) {
        process.screenWidth = int(p.width());
        process.screenHeight = int(p.height());
        process.screenBits = p.format() == kFmtR5G6B5 || p.format() == kFmtX1R5G5B5 ? 16 : 32;
        if (!(behavior & kCreateNoWindowChanges) && process.window(window))
            process.moveWindow(window, 0, 0, int(p.width()), int(p.height()));
    }
    chain = made;
    depth = autoDepth;
    targets = {chain->back[0], nullptr, nullptr, nullptr};
    depthStencil = depth;
    now = Settings{};
    recording.reset();
    inScene = false;
    return kOk;
}

uint32_t Device::createTexture(Cpu &c, uint32_t type) {
    // (width, height, [depth,] levels, usage, format, pool, out, shared); a cube's one edge.
    const bool cube = type == kCubeTexture;
    const bool volume = type == kVolumeTexture;
    const int at = cube ? 0 : volume ? 2 : 1;
    const uint32_t width = c.arg(1);
    const uint32_t height = cube ? width : c.arg(2);
    const uint32_t depthOf = volume ? c.arg(3) : 1;
    uint32_t levels = c.arg(at + 2);
    const uint32_t usage = c.arg(at + 3);
    const uint32_t format = c.arg(at + 4);
    const uint32_t pool = c.arg(at + 5);
    const uint32_t out = c.arg(at + 6);
    if (!c.valid(out, 4))
        return kInvalidCall;
    c.write32(out, 0);
    const std::optional<FormatInfo> f = formatInfo(format);
    const uint32_t most = volume ? kMostVolume : kMostSide;
    if (!f || !width || !height || !depthOf || width > most || height > most || depthOf > most || pool > kPoolScratch ||
        !supports(usage & (kUsageRenderTarget | kUsageDepthStencil), type, format) ||
        ((usage & (kUsageRenderTarget | kUsageDepthStencil | kUsageDynamic)) && pool == kPoolManaged))
        return kInvalidCall;
    const uint32_t chainLevels = fullChain(width, height, depthOf);
    // One level is seen of a texture that makes its own mipmaps.
    if (usage & kUsageAutoGenMipMap)
        levels = 1;
    levels = levels == 0 || levels > chainLevels ? chainLevels : levels;
    auto t = std::make_shared<Texture>();
    t->s = s;
    t->device = std::static_pointer_cast<Device>(shared_from_this());
    t->type = type;
    t->format = format;
    t->usage = usage;
    t->pool = pool;
    t->faces.resize(cube ? 6 : 1);
    for (auto &face : t->faces)
        for (uint32_t l = 0; l < levels; ++l) {
            Memory m;
            m.layout = layoutOf(*f, width >> l, height >> l, depthOf >> l);
            if (!t->allocate(m))
                return kOutOfVideoMemory;
            face.push_back(m);
            s->totals.textureBytes += m.layout.size();
        }
    t->parts.resize(t->faces.size() * levels);
    (cube ? s->totals.cubeTextures : volume ? s->totals.volumeTextures : s->totals.textures) += 1;
    s->hand(c, t, t->iface(), out);
    return kOk;
}

uint32_t Device::createBuffer(Cpu &c, uint32_t type) {
    // (length, usage, FVF or format, pool, out, shared)
    const uint32_t length = c.arg(1);
    const uint32_t out = c.arg(5);
    if (!c.valid(out, 4))
        return kInvalidCall;
    c.write32(out, 0);
    if (!length || length > (256u << 20) || c.arg(4) > kPoolScratch ||
        (type == kIndexBuffer && c.arg(3) != kFmtIndex16 && c.arg(3) != kFmtIndex32))
        return kInvalidCall;
    auto b = std::make_shared<Buffer>();
    b->s = s;
    b->device = std::static_pointer_cast<Device>(shared_from_this());
    b->type = type;
    b->usage = c.arg(2);
    b->pool = c.arg(4);
    if (type == kVertexBuffer) {
        b->format = kFmtVertexData;
        b->fvf = c.arg(3);
    } else {
        b->format = c.arg(3);
    }
    b->memory.layout = {length, 1, 1, length, length};
    if (!b->allocate(b->memory))
        return kOutOfVideoMemory;
    (type == kVertexBuffer ? s->totals.vertexBuffers : s->totals.indexBuffers) += 1;
    s->hand(c, b, type == kVertexBuffer ? s->interfaces.vertexBuffer : s->interfaces.indexBuffer, out);
    return kOk;
}

uint32_t Device::present() {
    if (!chain)
        return kInvalidCall;
    ++s->totals.frames;
    s->last = std::move(frame);
    frame = Direct3d9::Frame{};
    if (*s->presented)
        (*s->presented)(s->last);
    return kOk;
}

std::optional<uint32_t> Device::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    std::optional<Direct3d9::Call> call;
    if (recorded(m)) {
        call.emplace();
        call->method = std::string(m);
        for (int i = 1; i <= iface.methods[size_t(index)].args; ++i)
            call->args.push_back(c.arg(i));
        call->data = dataOf(m, c);
    }
    // Present is the last of its own frame.
    if (m == "Present") {
        record(std::move(*call));
        return present();
    }
    std::optional<uint32_t> r = invokeMaking(m, c);
    if (!r)
        r = invokeStates(m, c);
    if (!r)
        r = invokeShaders(m, c);
    if (!r)
        r = invokeDrawing(m, c);
    if (r && call)
        record(std::move(*call));
    return r;
}

std::optional<uint32_t> Device::invokeMaking(std::string_view m, Cpu &c) {
    if (m == "TestCooperativeLevel" || m == "EvictManagedResources" || m == "SetDialogBoxMode")
        return kOk;
    if (m == "GetAvailableTextureMem")
        return kTextureMemory;
    if (m == "GetDirect3D") {
        if (!c.valid(c.arg(1), 4))
            return kInvalidCall;
        s->hand(c, parent, s->interfaces.direct3d, c.arg(1));
        return kOk;
    }
    if (m == "GetDeviceCaps") {
        if (!c.valid(c.arg(1), 76 * 4))
            return kInvalidCall;
        const auto all = caps(deviceType);
        for (uint32_t i = 0; i < all.size(); ++i)
            c.write32(c.arg(1) + 4 * i, all[i]);
        return kOk;
    }
    if (m == "GetDisplayMode") { // (swap chain, D3DDISPLAYMODE*)
        const uint32_t at = c.arg(2);
        if (c.arg(1) != 0 || !c.valid(at, 16))
            return kInvalidCall;
        const Win32Process &p = s->process;
        c.write32(at, uint32_t(p.screenWidth));
        c.write32(at + 4, uint32_t(p.screenHeight));
        c.write32(at + 8, 60);
        c.write32(at + 12, p.screenBits == 16 ? kFmtR5G6B5 : kFmtX8R8G8B8);
        return kOk;
    }
    if (m == "GetCreationParameters") {
        if (!c.valid(c.arg(1), 16))
            return kInvalidCall;
        writeWords<4>(c, c.arg(1), {0, deviceType, focusWindow, behavior});
        return kOk;
    }
    if (m == "SetCursorProperties" || m == "SetCursorPosition")
        return kOk;
    if (m == "ShowCursor") // the last setting, as it isn't drawn
        return 0;
    if (m == "GetSwapChain") {
        if (c.arg(1) != 0 || !c.valid(c.arg(2), 4))
            return kInvalidCall;
        s->hand(c, chain, s->interfaces.swapChain, c.arg(2));
        return kOk;
    }
    if (m == "GetNumberOfSwapChains")
        return 1;
    if (m == "Reset") {
        if (!c.valid(c.arg(1), 56))
            return kInvalidCall;
        PresentParameters p = PresentParameters::read(c, c.arg(1));
        if (const uint32_t r = makeChain(p))
            return r;
        p.write(c, c.arg(1));
        return kOk;
    }
    if (m == "GetBackBuffer") { // (swap chain, index, type, out)
        if (c.arg(1) != 0 || !chain || c.arg(2) >= chain->back.size() || !c.valid(c.arg(4), 4))
            return kInvalidCall;
        s->hand(c, chain->back[c.arg(2)], s->interfaces.surface, c.arg(4));
        return kOk;
    }
    if (m == "GetRasterStatus") { // (swap chain, D3DRASTER_STATUS*): never in the blank, at the top
        if (c.arg(1) != 0 || !c.valid(c.arg(2), 8))
            return kInvalidCall;
        writeWords<2>(c, c.arg(2), {0, 0});
        return kOk;
    }
    if (m == "SetGammaRamp") { // (swap chain, flags, D3DGAMMARAMP*)
        if (c.valid(c.arg(3), sizeof gamma))
            std::memcpy(gamma.data(), c.bytes() + c.arg(3), sizeof gamma);
        return kOk;
    }
    if (m == "GetGammaRamp") {
        if (c.valid(c.arg(2), sizeof gamma))
            std::memcpy(c.memory().data() + c.arg(2), gamma.data(), sizeof gamma);
        return kOk;
    }
    if (m == "CreateTexture")
        return createTexture(c, kTexture);
    if (m == "CreateVolumeTexture")
        return createTexture(c, kVolumeTexture);
    if (m == "CreateCubeTexture")
        return createTexture(c, kCubeTexture);
    if (m == "CreateVertexBuffer")
        return createBuffer(c, kVertexBuffer);
    if (m == "CreateIndexBuffer")
        return createBuffer(c, kIndexBuffer);
    if (m == "CreateRenderTarget" || m == "CreateDepthStencilSurface" || m == "CreateOffscreenPlainSurface") {
        // (width, height, format, multisample, quality, lockable or discard, out, shared); a plain
        // surface's (width, height, format, pool, out, shared).
        const bool plain = m == "CreateOffscreenPlainSurface";
        const uint32_t out = c.arg(plain ? 5 : 7);
        if (!c.valid(out, 4))
            return kInvalidCall;
        c.write32(out, 0);
        const uint32_t usage = plain ? 0 : m == "CreateRenderTarget" ? kUsageRenderTarget : kUsageDepthStencil;
        if (!supports(usage, kSurface, c.arg(3)))
            return kInvalidCall;
        auto surface = makeSurface(c.arg(1), c.arg(2), c.arg(3), usage, plain ? c.arg(4) : kPoolDefault);
        if (!surface)
            return kOutOfVideoMemory;
        if (!plain) {
            surface->multiSample = c.arg(4);
            surface->multiSampleQuality = c.arg(5);
        }
        ++s->totals.surfaces;
        s->hand(c, surface, s->interfaces.surface, out);
        return kOk;
    }
    if (m == "UpdateSurface") { // (from, rect, to, point)
        const auto from = objectAt<Surface>(*s, c.arg(1));
        const auto to = objectAt<Surface>(*s, c.arg(3));
        if (!from || !to || from->pool != kPoolSystem || to->pool != kPoolDefault)
            return kInvalidCall;
        return copySurface(c, *from, c.arg(2), *to, c.arg(4));
    }
    if (m == "GetRenderTargetData") { // (target, system memory surface)
        const auto from = objectAt<Surface>(*s, c.arg(1));
        const auto to = objectAt<Surface>(*s, c.arg(2));
        if (!from || !to || to->pool != kPoolSystem)
            return kInvalidCall;
        return copySurface(c, *from, 0, *to, 0);
    }
    if (m == "UpdateTexture") { // (system memory texture, texture): each level the two have, from the largest
        const auto from = objectAt<Texture>(*s, c.arg(1));
        const auto to = objectAt<Texture>(*s, c.arg(2));
        if (!from || !to || from->type != to->type || from->format != to->format || from->pool != kPoolSystem ||
            to->pool != kPoolDefault || from->faces.size() != to->faces.size())
            return kInvalidCall;
        for (size_t face = 0; face < from->faces.size(); ++face)
            for (size_t l = 0; l < std::min(from->faces[face].size(), to->faces[face].size()); ++l) {
                const Memory &a = from->faces[face][l];
                const Memory &b = to->faces[face][l];
                if (a.layout.size() == b.layout.size())
                    std::memmove(c.pixels() + b.address, c.pixels() + a.address, a.layout.size());
            }
        return kOk;
    }
    if (m == "GetFrontBufferData" || m == "StretchRect" || m == "ColorFill") // drawing, which isn't done
        return kOk;
    return std::nullopt;
}

std::optional<uint32_t> Device::invokeStates(std::string_view m, Cpu &c) {
    Settings &set = settings();
    if (m == "SetRenderTarget") { // (index, surface)
        const auto surface = objectAt<Surface>(*s, c.arg(2));
        if (c.arg(1) >= targets.size() || (c.arg(1) == 0 && !surface) ||
            (surface && !(surface->usage & kUsageRenderTarget)))
            return kInvalidCall;
        targets[c.arg(1)] = surface;
        // The first resets the viewport to the whole of it.
        if (c.arg(1) == 0)
            now.viewport = std::array<uint32_t, 6>{
                0, 0, surface->memory().layout.width, surface->memory().layout.height, 0, asBits(1.0f)};
        return kOk;
    }
    if (m == "GetRenderTarget") {
        if (c.arg(1) >= targets.size() || !c.valid(c.arg(2), 4))
            return kInvalidCall;
        if (!targets[c.arg(1)]) {
            c.write32(c.arg(2), 0);
            return kNotFound;
        }
        s->hand(c, targets[c.arg(1)], s->interfaces.surface, c.arg(2));
        return kOk;
    }
    if (m == "SetDepthStencilSurface") {
        depthStencil = objectAt<Surface>(*s, c.arg(1));
        return kOk;
    }
    if (m == "GetDepthStencilSurface") {
        if (!c.valid(c.arg(1), 4))
            return kInvalidCall;
        if (!depthStencil) {
            c.write32(c.arg(1), 0);
            return kNotFound;
        }
        s->hand(c, depthStencil, s->interfaces.surface, c.arg(1));
        return kOk;
    }
    if (m == "BeginScene" || m == "EndScene") {
        const bool begin = m == "BeginScene";
        if (inScene == begin)
            return kInvalidCall;
        inScene = begin;
        return kOk;
    }
    if (m == "SetTransform" || m == "MultiplyTransform") { // (state, D3DMATRIX*)
        if (!c.valid(c.arg(2), 64))
            return kInvalidCall;
        auto matrix = readWords<16>(c, c.arg(2));
        if (m == "MultiplyTransform") {
            std::array<float, 16> a{};
            std::array<float, 16> b{};
            const auto it = now.transforms.find(c.arg(1));
            for (size_t i = 0; i < 16; ++i) {
                a[i] = it == now.transforms.end() ? (i % 5 == 0 ? 1.0f : 0.0f) : std::bit_cast<float>(it->second[i]);
                b[i] = std::bit_cast<float>(matrix[i]);
            }
            for (size_t r = 0; r < 4; ++r)
                for (size_t col = 0; col < 4; ++col)
                    matrix[r * 4 + col] = asBits(a[r * 4] * b[col] + a[r * 4 + 1] * b[4 + col] +
                                                 a[r * 4 + 2] * b[8 + col] + a[r * 4 + 3] * b[12 + col]);
        }
        set.transforms[c.arg(1)] = matrix;
        return kOk;
    }
    if (m == "GetTransform") {
        if (!c.valid(c.arg(2), 64))
            return kInvalidCall;
        const auto it = now.transforms.find(c.arg(1));
        writeWords<16>(c, c.arg(2),
                       it != now.transforms.end() ? it->second
                                                  : std::array<uint32_t, 16>{asBits(1), 0, 0, 0, 0, asBits(1), 0, 0, 0,
                                                                             0, asBits(1), 0, 0, 0, 0, asBits(1)});
        return kOk;
    }
    if (m == "SetViewport" || m == "SetMaterial" || m == "SetScissorRect" || m == "SetClipStatus") {
        const uint32_t size = m == "SetViewport" ? 24 : m == "SetMaterial" ? 68 : m == "SetScissorRect" ? 16 : 8;
        if (!c.valid(c.arg(1), size))
            return kInvalidCall;
        if (m == "SetViewport")
            set.viewport = readWords<6>(c, c.arg(1));
        else if (m == "SetMaterial")
            set.material = readWords<17>(c, c.arg(1));
        else if (m == "SetScissorRect")
            set.scissor = readWords<4>(c, c.arg(1));
        return kOk;
    }
    if (m == "GetViewport") {
        if (!c.valid(c.arg(1), 24))
            return kInvalidCall;
        writeWords<6>(c, c.arg(1), now.viewport.value_or(std::array<uint32_t, 6>{}));
        return kOk;
    }
    if (m == "GetMaterial") {
        if (!c.valid(c.arg(1), 68))
            return kInvalidCall;
        writeWords<17>(c, c.arg(1), now.material.value_or(std::array<uint32_t, 17>{}));
        return kOk;
    }
    if (m == "GetScissorRect") {
        if (!c.valid(c.arg(1), 16))
            return kInvalidCall;
        const auto &target = targets[0] ? targets[0]->memory().layout : Layout{};
        writeWords<4>(c, c.arg(1), now.scissor.value_or(std::array<uint32_t, 4>{0, 0, target.width, target.height}));
        return kOk;
    }
    if (m == "GetClipStatus") { // D3DCLIPSTATUS9: nothing clipped, as nothing's drawn
        if (!c.valid(c.arg(1), 8))
            return kInvalidCall;
        writeWords<2>(c, c.arg(1), {0, 0});
        return kOk;
    }
    if (m == "SetLight") { // (index, D3DLIGHT9*)
        if (!c.valid(c.arg(2), 104))
            return kInvalidCall;
        set.lights[c.arg(1)] = readWords<26>(c, c.arg(2));
        return kOk;
    }
    if (m == "GetLight") {
        const auto it = now.lights.find(c.arg(1));
        if (it == now.lights.end() || !c.valid(c.arg(2), 104))
            return kInvalidCall;
        writeWords<26>(c, c.arg(2), it->second);
        return kOk;
    }
    if (m == "LightEnable") {
        // A light enabled that was never set is the default one, a white
        // directional light down Z.
        if (!now.lights.count(c.arg(1)) && !set.lights.count(c.arg(1))) {
            std::array<uint32_t, 26> light{};
            light[0] = 3;
            light[1] = light[2] = light[3] = asBits(1);
            light[18] = asBits(1);
            set.lights[c.arg(1)] = light;
        }
        set.lightsOn[c.arg(1)] = c.arg(2) ? 1 : 0;
        return kOk;
    }
    if (m == "GetLightEnable") {
        const auto it = now.lightsOn.find(c.arg(1));
        if (!now.lights.count(c.arg(1)) || !c.valid(c.arg(2), 4))
            return kInvalidCall;
        c.write32(c.arg(2), it == now.lightsOn.end() ? 0 : it->second);
        return kOk;
    }
    if (m == "SetClipPlane") {
        if (c.arg(1) >= 6 || !c.valid(c.arg(2), 16))
            return kInvalidCall;
        set.clipPlanes[c.arg(1)] = readWords<4>(c, c.arg(2));
        return kOk;
    }
    if (m == "GetClipPlane") {
        if (c.arg(1) >= 6 || !c.valid(c.arg(2), 16))
            return kInvalidCall;
        const auto it = now.clipPlanes.find(c.arg(1));
        writeWords<4>(c, c.arg(2), it == now.clipPlanes.end() ? std::array<uint32_t, 4>{} : it->second);
        return kOk;
    }
    if (m == "SetRenderState") {
        set.render[c.arg(1)] = c.arg(2);
        return kOk;
    }
    if (m == "GetRenderState") {
        if (!c.valid(c.arg(2), 4))
            return kInvalidCall;
        const auto it = now.render.find(c.arg(1));
        c.write32(c.arg(2), it == now.render.end() ? defaultRender(c.arg(1), depth != nullptr) : it->second);
        return kOk;
    }
    if (m == "SetTexture") { // (sampler, texture)
        const uint32_t sampler = c.arg(1);
        if (sampler >= 16 && (sampler < kVertexSamplers || sampler > kVertexSamplers + 3))
            return kInvalidCall;
        set.textures[sampler] = objectAt<Texture>(*s, c.arg(2));
        return kOk;
    }
    if (m == "GetTexture") {
        if (!c.valid(c.arg(2), 4))
            return kInvalidCall;
        const auto it = now.textures.find(c.arg(1));
        if (it == now.textures.end() || !it->second)
            c.write32(c.arg(2), 0);
        else
            s->hand(c, it->second, it->second->iface(), c.arg(2));
        return kOk;
    }
    if (m == "SetSamplerState" || m == "SetTextureStageState") { // (sampler or stage, type, value)
        (m == "SetSamplerState" ? set.samplers : set.stages)[c.arg(1) << 8 | (c.arg(2) & 0xff)] = c.arg(3);
        return kOk;
    }
    if (m == "GetSamplerState" || m == "GetTextureStageState") {
        if (!c.valid(c.arg(3), 4))
            return kInvalidCall;
        const bool sampler = m == "GetSamplerState";
        const auto &all = sampler ? now.samplers : now.stages;
        const auto it = all.find(c.arg(1) << 8 | (c.arg(2) & 0xff));
        c.write32(c.arg(3), it != all.end() ? it->second
                            : sampler       ? defaultSampler(c.arg(2))
                                            : defaultStage(c.arg(1), c.arg(2)));
        return kOk;
    }
    if (m == "ValidateDevice") { // one pass would draw it
        if (c.valid(c.arg(1), 4))
            c.write32(c.arg(1), 1);
        return kOk;
    }
    if (m == "SetSoftwareVertexProcessing") {
        softwareVertices = c.arg(1) != 0;
        return kOk;
    }
    if (m == "GetSoftwareVertexProcessing")
        return softwareVertices ? 1 : 0;
    if (m == "SetNPatchMode") {
        set.nPatchMode = c.arg(1);
        return kOk;
    }
    if (m == "GetNPatchMode") { // a float, on the x87 stack
        c.fpuPush(std::bit_cast<float>(now.nPatchMode.value_or(0)));
        return 0;
    }
    if (m == "BeginStateBlock") {
        if (recording)
            return kInvalidCall;
        recording = Settings{};
        return kOk;
    }
    if (m == "EndStateBlock" || m == "CreateStateBlock") { // (out); (type, out)
        const bool end = m == "EndStateBlock";
        const uint32_t out = c.arg(end ? 1 : 2);
        if (!c.valid(out, 4) || (end && !recording) || (!end && (c.arg(1) < 1 || c.arg(1) > 3)))
            return kInvalidCall;
        auto block = std::make_shared<DeviceChild>();
        block->s = s;
        block->device = std::static_pointer_cast<Device>(shared_from_this());
        block->iface = &s->interfaces.stateBlock;
        if (end) {
            block->settings = std::move(*recording);
            recording.reset();
        } else {
            // Every state as it is now, D3DSBT_ALL's; the pixel and vertex
            // kinds' parts of it aren't told apart.
            block->settings = now;
            block->settings.render.clear();
            for (uint32_t state = 7; state <= 209; ++state) {
                const auto it = now.render.find(state);
                block->settings.render[state] =
                    it == now.render.end() ? defaultRender(state, depth != nullptr) : it->second;
            }
        }
        ++s->totals.stateBlocks;
        s->hand(c, block, s->interfaces.stateBlock, out);
        return kOk;
    }
    if (m == "SetPaletteEntries" || m == "SetCurrentTexturePalette")
        return kOk;
    return std::nullopt;
}

std::optional<uint32_t> Device::invokeShaders(std::string_view m, Cpu &c) {
    Settings &set = settings();
    const auto make = [&](const ComInterface &iface, std::vector<uint32_t> words, uint32_t &count, uint32_t out) {
        auto child = std::make_shared<DeviceChild>();
        child->s = s;
        child->device = std::static_pointer_cast<Device>(shared_from_this());
        child->iface = &iface;
        child->words = std::move(words);
        ++count;
        s->hand(c, child, iface, out);
        return kOk;
    };
    if (m == "CreateVertexDeclaration") { // (D3DVERTEXELEMENT9s, out): 8 bytes each, to D3DDECL_END
        const uint32_t at = c.arg(1);
        if (!c.valid(c.arg(2), 4))
            return kInvalidCall;
        std::vector<uint32_t> words;
        for (uint32_t i = 0;; ++i) {
            if (i > 64 || !c.valid(at + 8 * i, 8))
                return kInvalidCall;
            words.push_back(c.read32(at + 8 * i));
            words.push_back(c.read32(at + 8 * i + 4));
            if ((c.read32(at + 8 * i) & 0xffff) == 0xff)
                break;
        }
        return make(s->interfaces.declaration, std::move(words), s->totals.declarations, c.arg(2));
    }
    if (m == "CreateVertexShader" || m == "CreatePixelShader") { // (tokens, out): to D3DSIO_END
        const uint32_t at = c.arg(1);
        if (!c.valid(c.arg(2), 4))
            return kInvalidCall;
        std::vector<uint32_t> words;
        for (uint32_t i = 0;; ++i) {
            if (i > 65536 || !c.valid(at + 4 * i, 4))
                return kInvalidCall;
            words.push_back(c.read32(at + 4 * i));
            if (words.back() == 0xffff)
                break;
        }
        const bool vertex = m == "CreateVertexShader";
        return make(vertex ? s->interfaces.vertexShader : s->interfaces.pixelShader, std::move(words),
                    vertex ? s->totals.vertexShaders : s->totals.pixelShaders, c.arg(2));
    }
    const auto setChild = [&](std::optional<std::shared_ptr<DeviceChild>> &slot) {
        slot = objectAt<DeviceChild>(*s, c.arg(1));
        return kOk;
    };
    const auto getChild = [&](const std::optional<std::shared_ptr<DeviceChild>> &slot) {
        if (!c.valid(c.arg(1), 4))
            return kInvalidCall;
        if (!slot || !*slot)
            c.write32(c.arg(1), 0);
        else
            s->hand(c, *slot, *(*slot)->iface, c.arg(1));
        return kOk;
    };
    if (m == "SetVertexDeclaration") {
        set.fvf = 0;
        return setChild(set.declaration);
    }
    if (m == "GetVertexDeclaration")
        return getChild(now.declaration);
    if (m == "SetVertexShader")
        return setChild(set.vertexShader);
    if (m == "GetVertexShader")
        return getChild(now.vertexShader);
    if (m == "SetPixelShader")
        return setChild(set.pixelShader);
    if (m == "GetPixelShader")
        return getChild(now.pixelShader);
    if (m == "SetFVF") {
        set.fvf = c.arg(1);
        set.declaration = nullptr;
        return kOk;
    }
    if (m == "GetFVF") {
        if (!c.valid(c.arg(1), 4))
            return kInvalidCall;
        c.write32(c.arg(1), now.fvf.value_or(0));
        return kOk;
    }
    // Set- and Get- Vertex- and PixelShaderConstantF, I and B: (first register, memory, count).
    if (m.find("ShaderConstant") != std::string_view::npos) {
        const bool get = m[0] == 'G';
        const bool vertex = m.find("Vertex") != std::string_view::npos;
        const char kind = m.back();
        const uint32_t first = c.arg(1);
        const uint32_t at = c.arg(2);
        const uint32_t count = c.arg(3);
        const uint32_t most = kind == 'F' ? (vertex ? 256 : 224) : 16;
        const uint32_t size = kind == 'B' ? 4 : 16;
        if (first + uint64_t(count) > most || !c.valid(at, uint64_t(count) * size))
            return kInvalidCall;
        Settings &where = get ? now : set;
        for (uint32_t i = 0; i < count; ++i) {
            if (kind == 'B') {
                auto &bools = vertex ? where.vertexBools : where.pixelBools;
                if (get)
                    c.write32(at + 4 * i, bools.count(first + i) ? bools[first + i] : 0);
                else
                    bools[first + i] = c.read32(at + 4 * i) ? 1 : 0;
            } else {
                auto &regs = kind == 'F' ? (vertex ? where.vertexFloats : where.pixelFloats)
                                         : (vertex ? where.vertexInts : where.pixelInts);
                if (get)
                    writeWords<4>(c, at + 16 * i, regs.count(first + i) ? regs[first + i] : std::array<uint32_t, 4>{});
                else
                    regs[first + i] = readWords<4>(c, at + 16 * i);
            }
        }
        return kOk;
    }
    if (m == "SetStreamSource") { // (stream, buffer, offset, stride)
        if (c.arg(1) >= 16)
            return kInvalidCall;
        set.streams[c.arg(1)] = {objectAt<Buffer>(*s, c.arg(2)), c.arg(3), c.arg(4)};
        return kOk;
    }
    if (m == "GetStreamSource") { // (stream, out, offset*, stride*)
        if (c.arg(1) >= 16 || !c.valid(c.arg(2), 4) || !c.valid(c.arg(3), 4) || !c.valid(c.arg(4), 4))
            return kInvalidCall;
        const auto it = now.streams.find(c.arg(1));
        const Settings::Stream stream = it == now.streams.end() ? Settings::Stream{} : it->second;
        if (stream.buffer)
            s->hand(c, stream.buffer, s->interfaces.vertexBuffer, c.arg(2));
        else
            c.write32(c.arg(2), 0);
        c.write32(c.arg(3), stream.offset);
        c.write32(c.arg(4), stream.stride);
        return kOk;
    }
    if (m == "SetStreamSourceFreq") {
        if (c.arg(1) >= 16)
            return kInvalidCall;
        set.frequencies[c.arg(1)] = c.arg(2);
        return kOk;
    }
    if (m == "GetStreamSourceFreq") {
        if (c.arg(1) >= 16 || !c.valid(c.arg(2), 4))
            return kInvalidCall;
        const auto it = now.frequencies.find(c.arg(1));
        c.write32(c.arg(2), it == now.frequencies.end() ? 1 : it->second);
        return kOk;
    }
    if (m == "SetIndices") {
        set.indices = objectAt<Buffer>(*s, c.arg(1));
        return kOk;
    }
    if (m == "GetIndices") {
        if (!c.valid(c.arg(1), 4))
            return kInvalidCall;
        if (now.indices && *now.indices)
            s->hand(c, *now.indices, s->interfaces.indexBuffer, c.arg(1));
        else
            c.write32(c.arg(1), 0);
        return kOk;
    }
    return std::nullopt;
}

std::optional<uint32_t> Device::invokeDrawing(std::string_view m, Cpu &c) {
    const auto draw = [&](uint32_t primitive, uint32_t count) {
        if (!verticesOf(primitive, count) || !count || !inScene)
            return kInvalidCall;
        ++frame.draws;
        frame.primitives += count;
        ++s->totals.draws;
        s->totals.primitives += count;
        return kOk;
    };
    if (m == "Clear") { // (count, rects, flags, colour, z, stencil)
        if (c.arg(1) && !c.valid(c.arg(2), uint64_t(c.arg(1)) * 16))
            return kInvalidCall;
        ++frame.clears;
        return kOk;
    }
    if (m == "DrawPrimitive") // (type, first, count)
        return draw(c.arg(1), c.arg(3));
    if (m == "DrawIndexedPrimitive") // (type, base, least, vertices, first index, count)
        return draw(c.arg(1), c.arg(6));
    if (m == "DrawPrimitiveUP" || m == "DrawIndexedPrimitiveUP") {
        const bool indexed = m == "DrawIndexedPrimitiveUP";
        const uint32_t r = draw(c.arg(1), c.arg(indexed ? 4 : 2));
        // Drawn from memory, stream 0 and the indices are unset after.
        now.streams.erase(0);
        if (indexed)
            now.indices = nullptr;
        return r;
    }
    if (m == "CreateQuery") { // (type, out): with no out, whether the type can be asked
        const uint32_t type = c.arg(1);
        // EVENT, OCCLUSION, TIMESTAMP, TIMESTAMPDISJOINT and TIMESTAMPFREQ.
        if (type != 8 && type != 9 && type != 10 && type != 11 && type != 12)
            return kNotAvailable;
        if (!c.arg(2))
            return kOk;
        if (!c.valid(c.arg(2), 4))
            return kInvalidCall;
        auto q = std::make_shared<DeviceChild>();
        q->s = s;
        q->device = std::static_pointer_cast<Device>(shared_from_this());
        q->iface = &s->interfaces.query;
        q->queryType = type;
        ++s->totals.queries;
        s->hand(c, q, s->interfaces.query, c.arg(2));
        return kOk;
    }
    return std::nullopt;
}

} // namespace reluva::x86::d3d9
