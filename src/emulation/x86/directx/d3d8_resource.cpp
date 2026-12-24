// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 8's surfaces, textures and buffers, and the formats they come
// in, as the DirectX 8 SDK's headers and Microsoft's reference have them.

#include "emulation/x86/directx/d3d8.h"

#include <algorithm>
#include <cstring>

namespace reluva::x86::dx {

std::optional<PixelFormat> formatOf(uint32_t d3dFormat) {
    const auto make = [](uint32_t flags, uint32_t bits, uint32_t a, uint32_t r, uint32_t g, uint32_t b) {
        PixelFormat f;
        f.flags = flags | (a ? uint32_t(kPfAlphaPixels) : 0u);
        f.bits = bits;
        f.a = a;
        f.r = r;
        f.g = g;
        f.b = b;
        return f;
    };
    const auto depth = [](uint32_t bits, uint32_t z, uint32_t stencil) {
        PixelFormat f = zFormat(int(bits));
        f.g = z;
        if (stencil) {
            f.flags |= kPfStencilBuffer;
            f.r = 8;
            f.b = stencil;
        }
        return f;
    };
    switch (d3dFormat) {
    case 20: // R8G8B8
        return make(kPfRgb, 24, 0, 0xff0000, 0xff00, 0xff);
    case kFmtA8R8G8B8:
        return make(kPfRgb, 32, 0xff000000u, 0xff0000, 0xff00, 0xff);
    case kFmtX8R8G8B8:
        return make(kPfRgb, 32, 0, 0xff0000, 0xff00, 0xff);
    case kFmtR5G6B5:
        return make(kPfRgb, 16, 0, 0xf800, 0x07e0, 0x001f);
    case 24: // X1R5G5B5
        return make(kPfRgb, 16, 0, 0x7c00, 0x03e0, 0x001f);
    case 25: // A1R5G5B5
        return make(kPfRgb, 16, 0x8000, 0x7c00, 0x03e0, 0x001f);
    case 26: // A4R4G4B4
        return make(kPfRgb, 16, 0xf000, 0x0f00, 0x00f0, 0x000f);
    case 27: // R3G3B2
        return make(kPfRgb, 8, 0, 0xe0, 0x1c, 0x03);
    case 28: // A8
        return make(kPfRgb, 8, 0xff, 0, 0, 0);
    case 29: // A8R3G3B2
        return make(kPfRgb, 16, 0xff00, 0xe0, 0x1c, 0x03);
    case 30: // X4R4G4B4
        return make(kPfRgb, 16, 0, 0x0f00, 0x00f0, 0x000f);
    case 41: // P8
        return rgbFormat(8);
    case 50: // L8
        return make(kPfLuminance, 8, 0, 0xff, 0, 0);
    case 51: // A8L8
        return make(kPfLuminance, 16, 0xff00, 0xff, 0, 0);
    case 52: // A4L4
        return make(kPfLuminance, 8, 0xf0, 0x0f, 0, 0);
    case 60: // V8U8
        return make(kPfBumpDuDv, 16, 0, 0xff, 0xff00, 0);
    case 61: // L6V5U5
        return make(kPfBumpDuDv | kPfBumpLuminance, 16, 0, 0x1f, 0x03e0, 0xfc00);
    case 62: // X8L8V8U8
        return make(kPfBumpDuDv | kPfBumpLuminance, 32, 0, 0xff, 0xff00, 0xff0000);
    case 63: // Q8W8V8U8
        return make(kPfBumpDuDv, 32, 0xff000000u, 0xff, 0xff00, 0xff0000);
    case 70: // D16_LOCKABLE
    case 80: // D16
        return depth(16, 0xffff, 0);
    case 71: // D32
        return depth(32, 0xffffffffu, 0);
    case 75: // D24S8
        return depth(32, 0xffffff, 0xff000000u);
    case 77: // D24X8
        return depth(32, 0xffffff, 0);
    default:
        break;
    }
    if (d3dFormat >= kDxt1 && d3dFormat <= kDxt1 + (4u << 24) && (d3dFormat & 0xffffff) == (kDxt1 & 0xffffff)) {
        PixelFormat f;
        f.flags = kPfFourCC;
        f.fourCC = d3dFormat;
        return f;
    }
    return std::nullopt;
}

uint32_t displayFormat(int bits) {
    return bits == 16 ? uint32_t(kFmtR5G6B5) : uint32_t(kFmtX8R8G8B8);
}

namespace {

// Four colours a block of 4 x 4 pixels chooses from, by the 5:6:5 colours
// it starts with; `three` allows for DXT1's three and none.
std::array<uint32_t, 4> blockColors(uint32_t c0, uint32_t c1, bool three) {
    const auto wide = [](uint32_t c) {
        const uint32_t r = c >> 11 & 31;
        const uint32_t g = c >> 5 & 63;
        const uint32_t b = c & 31;
        return std::array<uint32_t, 3>{(r * 255 + 15) / 31, (g * 255 + 31) / 63, (b * 255 + 15) / 31};
    };
    const auto a = wide(c0);
    const auto b = wide(c1);
    const auto mix = [&](uint32_t of0, uint32_t of1) {
        const uint32_t whole = of0 + of1;
        uint32_t argb = 0xff;
        for (size_t i = 0; i < 3; ++i)
            argb = argb << 8 | (a[i] * of0 + b[i] * of1 + whole / 2) / whole;
        return argb;
    };
    if (three && c0 <= c1)
        return {mix(1, 0), mix(0, 1), mix(1, 1), 0};
    return {mix(1, 0), mix(0, 1), mix(2, 1), mix(1, 2)};
}

// DXT4 and DXT5's eight alphas a block chooses from.
std::array<uint32_t, 8> blockAlphas(uint32_t a0, uint32_t a1) {
    std::array<uint32_t, 8> a{a0, a1};
    if (a0 > a1) {
        for (uint32_t i = 1; i < 7; ++i)
            a[i + 1] = ((7 - i) * a0 + i * a1 + 3) / 7;
        return a;
    }
    for (uint32_t i = 1; i < 5; ++i)
        a[i + 1] = ((5 - i) * a0 + i * a1 + 2) / 5;
    a[6] = 0;
    a[7] = 255;
    return a;
}

} // namespace

std::vector<uint32_t> decodeBlocks(uint32_t fourCC, const uint8_t *blocks, int width, int height) {
    std::vector<uint32_t> out(size_t(width) * size_t(height));
    const uint32_t kind = (fourCC >> 24) - '0'; // DXT's number
    for (int by = 0; by < height; by += 4)
        for (int bx = 0; bx < width; bx += 4) {
            uint64_t alpha = 0;
            if (kind != 1) {
                std::memcpy(&alpha, blocks, 8);
                blocks += 8;
            }
            uint16_t ends[2];
            uint32_t chosen;
            std::memcpy(ends, blocks, 4);
            std::memcpy(&chosen, blocks + 4, 4);
            blocks += 8;
            const auto colors = blockColors(ends[0], ends[1], kind == 1);
            const auto alphas = blockAlphas(uint32_t(alpha & 0xff), uint32_t(alpha >> 8 & 0xff));
            for (int i = 0; i < 16; ++i) {
                const int x = bx + i % 4;
                const int y = by + i / 4;
                if (x >= width || y >= height)
                    continue;
                uint32_t argb = colors[chosen >> (2 * i) & 3];
                if (kind == 2 || kind == 3)
                    argb = (argb & 0xffffff) | uint32_t(alpha >> (4 * i) & 15) * 17 << 24;
                else if (kind != 1)
                    argb = (argb & 0xffffff) | alphas[alpha >> (16 + 3 * i) & 7] << 24;
                out[size_t(y) * size_t(width) + size_t(x)] = argb;
            }
        }
    return out;
}

std::optional<uint32_t> Resource8::invoke(std::string_view m, DirectX::State &s, Cpu &c) {
    if (m == "GetDevice") {
        const std::shared_ptr<Device8> d = device.lock();
        if (!d || !c.valid(c.arg(1), 4))
            return kD3DErrInvalidCall;
        c.write32(c.arg(1), s.com.hand(d, s.interfaces.device8));
        return kDDOk;
    }
    if (m == "SetPrivateData") { // (guid, data, size, flags)
        const uint32_t size = c.arg(3);
        if (!c.valid(c.arg(2), size))
            return kD3DErrInvalidCall;
        const uint8_t *at = c.memory().data() + c.arg(2);
        privateData[ComHost::guid(c, c.arg(1))].assign(at, at + size);
        return kDDOk;
    }
    if (m == "GetPrivateData") { // (guid, data, size)
        const auto found = privateData.find(ComHost::guid(c, c.arg(1)));
        if (found == privateData.end())
            return kD3DErrNotFound;
        const uint32_t size = uint32_t(found->second.size());
        const uint32_t room = c.read32(c.arg(3));
        c.write32(c.arg(3), size);
        if (!c.arg(2))
            return kDDOk;
        if (room < size)
            return kD3DErrMoreData;
        for (uint32_t i = 0; i < size; ++i)
            c.write8(c.arg(2) + i, found->second[i]);
        return kDDOk;
    }
    if (m == "FreePrivateData")
        return privateData.erase(ComHost::guid(c, c.arg(1))) ? kDDOk : kD3DErrNotFound;
    if (m == "SetPriority") {
        const uint32_t before = priority;
        priority = c.arg(1);
        return before;
    }
    if (m == "GetPriority")
        return priority;
    if (m == "PreLoad")
        return kDDOk;
    if (m == "GetType")
        return type;
    return std::nullopt;
}

namespace {

// A texture's mip level, itself the first; nullptr past the last.
std::shared_ptr<Surface> levelOf(std::shared_ptr<Surface> at, uint32_t level) {
    for (; at && level; --level)
        at = at->attached.empty() ? nullptr : at->attached.front();
    return at;
}

uint32_t levelsOf(const Surface &top) {
    uint32_t n = 1;
    for (const Surface *at = &top; !at->attached.empty(); at = at->attached.front().get())
        ++n;
    return n;
}

// A D3DSURFACE_DESC.
void writeDesc(Cpu &c, uint32_t p, const Surface &of) {
    const Resource8 &r = *of.resource;
    const uint32_t v[8] = {r.format,
                           1,
                           r.usage,
                           r.pool,
                           uint32_t(of.d.pitch * of.d.rows()),
                           0,
                           uint32_t(of.d.width),
                           uint32_t(of.d.height)};
    for (uint32_t i = 0; i < 8; ++i)
        c.write32(p + 4 * i, v[i]);
}

// LockRect: a D3DLOCKED_RECT, the pitch and the address of the rectangle's
// corner (the whole surface's without one).
uint32_t lock(Cpu &c, Surface &of, uint32_t out, uint32_t rect) {
    if (!c.valid(out, 8))
        return kD3DErrInvalidCall;
    uint32_t at = of.d.memory;
    if (rect) {
        const Rect r = Rect::read(c, rect);
        if (r.left < 0 || r.top < 0 || r.right > of.d.width || r.bottom > of.d.height || r.left > r.right ||
            r.top > r.bottom)
            return kD3DErrInvalidCall;
        const uint32_t block = of.d.format.blockBytes();
        at += block ? uint32_t(r.top / 4 * of.d.pitch) + uint32_t(r.left / 4) * block
                    : uint32_t(r.top * of.d.pitch) + uint32_t(r.left) * of.d.format.bytes();
    }
    if (of.resource->usage & (kUsageRenderTarget | kUsageDepthStencil))
        of.s->finishDrawsFor(&of, nullptr);
    c.write32(out, uint32_t(of.d.pitch));
    c.write32(out + 4, at);
    ++of.locks;
    return kDDOk;
}

uint32_t unlock(Surface &of) {
    if (!of.locks)
        return kD3DErrInvalidCall;
    --of.locks;
    of.touched();
    return kDDOk;
}

} // namespace

const ComInterface *Surface::query8(const std::string &iid) const {
    const Interfaces &i = s->interfaces;
    if (iid == i.surface8.iid)
        return &i.surface8;
    // A texture's IDirect3DResource8 and IDirect3DBaseTexture8 are the start
    // of its own interface.
    const ComInterface &own = resource->type == 5 ? i.cubeTexture8 : i.texture8;
    if (resource->isTexture() && (iid == own.iid || iid == "{1b36bb7b-09b7-410a-b445-7d1430d7b33f}" ||
                                  iid == "{b4211cfa-51b9-4a9f-ab78-db99b2bb678e}"))
        return &own;
    return nullptr;
}

std::optional<uint32_t> Surface::invoke8(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (&iface == &s->interfaces.surface8) {
        if (m == "LockRect") // (D3DLOCKED_RECT*, rect, flags)
            return lock(c, *this, c.arg(1), c.arg(2));
        if (m == "UnlockRect")
            return unlock(*this);
        if (m == "GetDesc") {
            writeDesc(c, c.arg(1), *this);
            return kDDOk;
        }
        if (m == "GetContainer") { // (iid, out): its texture, or its device
            std::shared_ptr<ComObject> owner = resource->container.lock();
            if (resource->isTexture())
                owner = shared_from_this();
            if (!owner)
                owner = resource->device.lock();
            const ComInterface *as = owner ? owner->query(ComHost::guid(c, c.arg(1))) : nullptr;
            c.write32(c.arg(2), as ? s->com.hand(owner, *as) : 0);
            return as ? kDDOk : kENoInterface;
        }
        return resource->invoke(m, *s, c);
    }
    if (m == "LockRect" || m == "UnlockRect" || m == "GetLevelDesc" || m == "GetSurfaceLevel" ||
        m == "GetCubeMapSurface") {
        auto top = std::static_pointer_cast<Surface>(shared_from_this());
        // A cube's have the face (D3DCUBEMAP_FACES) before the level.
        const int at = resource->type == 5 && m != "GetLevelDesc" ? 2 : 1;
        if (const uint32_t face = at == 2 ? c.arg(1) : 0) {
            if (face > resource->faces.size())
                return kD3DErrInvalidCall;
            top = resource->faces[face - 1];
        }
        const std::shared_ptr<Surface> level = levelOf(std::move(top), std::min(c.arg(at), 32u));
        if (!level)
            return kD3DErrInvalidCall;
        if (m == "LockRect") // (level, D3DLOCKED_RECT*, rect, flags)
            return lock(c, *level, c.arg(at + 1), c.arg(at + 2));
        if (m == "UnlockRect")
            return unlock(*level);
        if (m == "GetLevelDesc")
            writeDesc(c, c.arg(2), *level);
        else
            c.write32(c.arg(at + 1), s->com.hand(level, s->interfaces.surface8));
        return kDDOk;
    }
    if (m == "AddDirtyRect") // UpdateTexture copies the whole of it
        return kDDOk;
    if (m == "GetLevelCount")
        return levelsOf(*this);
    if (m == "GetLOD")
        return resource->lod;
    if (m == "SetLOD") {
        const uint32_t before = resource->lod;
        resource->lod = std::min(c.arg(1), levelsOf(*this) - 1);
        return before;
    }
    return resource->invoke(m, *s, c);
}

// Vertex and index buffers.

Buffer8::~Buffer8() {
    if (s && memory)
        s->process.memory().free(memory);
}

const ComInterface *Buffer8::query(const std::string &iid) {
    const ComInterface &own = resource.type == 6 ? s->interfaces.vertexBuffer8 : s->interfaces.indexBuffer8;
    return iid == own.iid || iid == "{1b36bb7b-09b7-410a-b445-7d1430d7b33f}" ? &own : nullptr;
}

std::optional<uint32_t> Buffer8::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "Lock") { // (offset, size, out, flags): its own memory, as every draw takes its vertices at once
        if (c.arg(1) > size || !c.valid(c.arg(3), 4))
            return kD3DErrInvalidCall;
        c.write32(c.arg(3), memory + c.arg(1));
        return kDDOk;
    }
    if (m == "Unlock")
        return kDDOk;
    if (m == "GetDesc") { // D3DVERTEXBUFFER_DESC, or D3DINDEXBUFFER_DESC, which has no FVF
        const uint32_t v[6] = {resource.format, resource.type, resource.usage, resource.pool, size, fvf};
        for (uint32_t i = 0; i < (resource.type == 6 ? 6u : 5u); ++i)
            c.write32(c.arg(1) + 4 * i, v[i]);
        return kDDOk;
    }
    return resource.invoke(m, *s, c);
}

} // namespace reluva::x86::dx
