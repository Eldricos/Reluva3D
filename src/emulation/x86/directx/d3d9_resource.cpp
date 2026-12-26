// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 9's resources and the small objects a device makes, from
// Microsoft's DirectX 9 documentation of each method: surfaces, volumes,
// textures, buffers, declarations, shaders, state blocks, queries and the
// swap chain.

#include "emulation/x86/directx/d3d9_objects.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cstring>

namespace reluva::x86::d3d9 {

namespace {

constexpr uint32_t kMoreData = 0x88760867u; // D3DERR_MOREDATA
constexpr const char *kIidResource = "{05eec05d-8f7d-4362-b999-d1baf357c704}";
constexpr const char *kIidBaseTexture = "{580ca87e-1d3c-4d54-991d-b7d3e3c298ce}";

// A D3DSURFACE_DESC.
void writeSurfaceDesc(Cpu &c, uint32_t at, const Resource &r, const Layout &l, uint32_t multiSample, uint32_t quality) {
    const uint32_t words[8] = {r.format, kSurface, r.usage, r.pool, multiSample, quality, l.width, l.height};
    for (uint32_t i = 0; i < 8; ++i)
        c.write32(at + 4 * i, words[i]);
}

// A D3DVOLUME_DESC.
void writeVolumeDesc(Cpu &c, uint32_t at, const Resource &r, const Layout &l) {
    const uint32_t words[7] = {r.format, kVolume, r.usage, r.pool, l.width, l.height, l.depth};
    for (uint32_t i = 0; i < 7; ++i)
        c.write32(at + 4 * i, words[i]);
}

// The byte a lock's area starts at: a RECT's (left, top) or a D3DBOX's
// (left, top, front), in blocks for a compressed format.
uint32_t lockOffset(const Cpu &c, uint32_t format, const Memory &m, uint32_t area, bool box) {
    if (!area)
        return 0;
    const std::optional<FormatInfo> f = formatInfo(format);
    const uint32_t left = c.read32(area);
    const uint32_t top = c.read32(area + 4);
    const uint32_t front = box ? c.read32(area + 16) : 0;
    if (f && f->blockBytes)
        return top / 4 * m.layout.pitch + left / 4 * f->blockBytes + front * m.layout.slicePitch;
    return top * m.layout.pitch + left * (f ? f->bits / 8 : 0) + front * m.layout.slicePitch;
}

// A D3DLOCKED_RECT, or with `box` a D3DLOCKED_BOX.
uint32_t writeLock(Cpu &c, uint32_t locked, const Memory &m, uint32_t offset, bool box) {
    if (!c.valid(locked, box ? 12 : 8))
        return kInvalidCall;
    c.write32(locked, m.layout.pitch);
    if (box)
        c.write32(locked + 4, m.layout.slicePitch);
    c.write32(locked + (box ? 8 : 4), m.address + offset);
    return kOk;
}

} // namespace

bool Resource::allocate(Memory &m) const {
    const uint32_t size = std::max(m.layout.size(), 4u);
    m.address = s->process.memory().alloc(size);
    if (!m.address)
        return false;
    std::memset(s->cpu.pixels() + m.address, 0, size);
    return true;
}

void Resource::free(Memory &m) const {
    if (m.address)
        s->process.memory().free(m.address);
    m.address = 0;
}

std::optional<uint32_t> Resource::invokeResource(std::string_view m, Cpu &c) {
    if (m == "GetDevice") {
        const std::shared_ptr<Device> d = device.lock();
        if (!d || !c.valid(c.arg(1), 4))
            return kInvalidCall;
        s->hand(c, d, s->interfaces.device, c.arg(1));
        return kOk;
    }
    if (m == "SetPrivateData") { // (guid, data, size, flags): D3DSPD_IUNKNOWN's an object, kept as its pointer
        const uint32_t size = (c.arg(4) & 1) ? 4 : c.arg(3);
        if (!c.valid(c.arg(2), size))
            return kInvalidCall;
        privateData[ComHost::guid(c, c.arg(1))] = {c.bytes() + c.arg(2), c.bytes() + c.arg(2) + size};
        return kOk;
    }
    if (m == "GetPrivateData") { // (guid, data, size*)
        const auto it = privateData.find(ComHost::guid(c, c.arg(1)));
        if (it == privateData.end())
            return kNotFound;
        if (!c.valid(c.arg(3), 4))
            return kInvalidCall;
        const uint32_t size = uint32_t(it->second.size());
        const uint32_t room = c.read32(c.arg(3));
        c.write32(c.arg(3), size);
        if (!c.arg(2) || room < size)
            return c.arg(2) ? kMoreData : kOk;
        if (!c.valid(c.arg(2), size))
            return kInvalidCall;
        std::memcpy(c.memory().data() + c.arg(2), it->second.data(), size);
        return kOk;
    }
    if (m == "FreePrivateData")
        return privateData.erase(ComHost::guid(c, c.arg(1))) ? kOk : kNotFound;
    if (m == "SetPriority") { // the last; only a managed resource keeps one
        const uint32_t was = priority;
        if (pool == 1)
            priority = c.arg(1);
        return was;
    }
    if (m == "GetPriority")
        return priority;
    if (m == "PreLoad")
        return 0;
    if (m == "GetType")
        return type;
    return std::nullopt;
}

// Surface.

Memory &Surface::memory() {
    return container ? container->faces[face][level] : own;
}

const ComInterface *Surface::query(const std::string &iid) {
    return iid == s->interfaces.surface.iid || iid == kIidResource ? &s->interfaces.surface : nullptr;
}

Surface::~Surface() {
    free(own);
}

std::optional<uint32_t> Surface::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (std::optional<uint32_t> r = invokeResource(m, c))
        return r;
    Memory &mem = memory();
    if (m == "GetContainer") { // (iid, out): the texture, or else the device
        const std::string iid = ComHost::guid(c, c.arg(1));
        if (!c.valid(c.arg(2), 4))
            return kInvalidCall;
        if (container && (iid == container->iface().iid || iid == kIidBaseTexture || iid == kIidResource)) {
            s->hand(c, container, container->iface(), c.arg(2));
            return kOk;
        }
        if (const std::shared_ptr<Device> d = device.lock(); d && iid == s->interfaces.device.iid) {
            s->hand(c, d, s->interfaces.device, c.arg(2));
            return kOk;
        }
        c.write32(c.arg(2), 0);
        return kENoInterface;
    }
    if (m == "GetDesc") {
        if (!c.valid(c.arg(1), 32))
            return kInvalidCall;
        writeSurfaceDesc(c, c.arg(1), container ? static_cast<const Resource &>(*container) : *this, mem.layout,
                         multiSample, multiSampleQuality);
        return kOk;
    }
    if (m == "LockRect") { // (D3DLOCKED_RECT*, rect, flags)
        if (mem.locks)
            return kInvalidCall;
        const uint32_t r = writeLock(c, c.arg(1), mem, lockOffset(c, format, mem, c.arg(2), false), false);
        if (r == kOk)
            ++mem.locks;
        return r;
    }
    if (m == "UnlockRect") {
        if (!mem.locks)
            return kInvalidCall;
        --mem.locks;
        return kOk;
    }
    return std::nullopt;
}

// Volume.

Memory &Volume::memory() {
    return container->faces[0][level];
}

const ComInterface *Volume::query(const std::string &iid) {
    return iid == s->interfaces.volume.iid ? &s->interfaces.volume : nullptr;
}

std::optional<uint32_t> Volume::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "GetDevice" || m == "SetPrivateData" || m == "GetPrivateData" || m == "FreePrivateData")
        return invokeResource(m, c);
    Memory &mem = memory();
    if (m == "GetContainer") {
        const std::string iid = ComHost::guid(c, c.arg(1));
        if (!c.valid(c.arg(2), 4))
            return kInvalidCall;
        if (iid == container->iface().iid || iid == kIidBaseTexture || iid == kIidResource) {
            s->hand(c, container, container->iface(), c.arg(2));
            return kOk;
        }
        c.write32(c.arg(2), 0);
        return kENoInterface;
    }
    if (m == "GetDesc") {
        if (!c.valid(c.arg(1), 28))
            return kInvalidCall;
        writeVolumeDesc(c, c.arg(1), *container, mem.layout);
        return kOk;
    }
    if (m == "LockBox") { // (D3DLOCKED_BOX*, box, flags)
        if (mem.locks)
            return kInvalidCall;
        const uint32_t r = writeLock(c, c.arg(1), mem, lockOffset(c, format, mem, c.arg(2), true), true);
        if (r == kOk)
            ++mem.locks;
        return r;
    }
    if (m == "UnlockBox") {
        if (!mem.locks)
            return kInvalidCall;
        --mem.locks;
        return kOk;
    }
    return std::nullopt;
}

// Texture.

const ComInterface &Texture::iface() const {
    return type == kCubeTexture     ? s->interfaces.cubeTexture
           : type == kVolumeTexture ? s->interfaces.volumeTexture
                                    : s->interfaces.texture;
}

const ComInterface *Texture::query(const std::string &iid) {
    return iid == iface().iid || iid == kIidBaseTexture || iid == kIidResource ? &iface() : nullptr;
}

Texture::~Texture() {
    for (auto &face : faces)
        for (Memory &m : face)
            free(m);
}

uint32_t Texture::handPart(Cpu &c, uint32_t faceIndex, uint32_t levelIndex, uint32_t out) {
    if (faceIndex >= faces.size() || levelIndex >= levels() || !c.valid(out, 4))
        return kInvalidCall;
    std::weak_ptr<ComObject> &slot = parts[faceIndex * levels() + levelIndex];
    std::shared_ptr<ComObject> part = slot.lock();
    const auto self = std::static_pointer_cast<Texture>(shared_from_this());
    if (!part && type == kVolumeTexture) {
        auto v = std::make_shared<Volume>();
        v->s = s;
        v->device = device;
        v->type = kVolume;
        v->format = format;
        v->usage = usage;
        v->pool = pool;
        v->container = self;
        v->level = levelIndex;
        part = v;
    } else if (!part) {
        auto surface = std::make_shared<Surface>();
        surface->s = s;
        surface->device = device;
        surface->format = format;
        surface->usage = usage;
        surface->pool = pool;
        surface->container = self;
        surface->face = faceIndex;
        surface->level = levelIndex;
        part = surface;
    }
    slot = part;
    s->hand(c, part, type == kVolumeTexture ? s->interfaces.volume : s->interfaces.surface, out);
    return kOk;
}

uint32_t Texture::lock(Cpu &c, uint32_t faceIndex, uint32_t levelIndex, uint32_t locked, uint32_t area, bool box) {
    if (faceIndex >= faces.size() || levelIndex >= levels())
        return kInvalidCall;
    Memory &mem = faces[faceIndex][levelIndex];
    if (mem.locks)
        return kInvalidCall;
    const uint32_t r = writeLock(c, locked, mem, lockOffset(c, format, mem, area, box), box);
    if (r == kOk)
        ++mem.locks;
    return r;
}

std::optional<uint32_t> Texture::invoke(const ComInterface &ifc, int index, Cpu &c) {
    const std::string_view m = ifc.methods[size_t(index)].name;
    if (std::optional<uint32_t> r = invokeResource(m, c))
        return r;
    const bool cube = type == kCubeTexture;
    if (m == "SetLOD") { // the last; only a managed texture keeps one
        const uint32_t was = lod;
        if (pool == 1)
            lod = std::min(c.arg(1), levels() - 1);
        return was;
    }
    if (m == "GetLOD")
        return lod;
    if (m == "GetLevelCount")
        return levels();
    if (m == "SetAutoGenFilterType") {
        autoGenFilter = c.arg(1);
        return kOk;
    }
    if (m == "GetAutoGenFilterType")
        return autoGenFilter;
    if (m == "GenerateMipSubLevels")
        return 0;
    if (m == "GetLevelDesc") { // (level, desc)
        if (c.arg(1) >= levels() || !c.valid(c.arg(2), 32))
            return kInvalidCall;
        if (type == kVolumeTexture)
            writeVolumeDesc(c, c.arg(2), *this, faces[0][c.arg(1)].layout);
        else
            writeSurfaceDesc(c, c.arg(2), *this, faces[0][c.arg(1)].layout, 0, 0);
        return kOk;
    }
    if (m == "GetSurfaceLevel" || m == "GetVolumeLevel") // (level, out)
        return handPart(c, 0, c.arg(1), c.arg(2));
    if (m == "GetCubeMapSurface") // (face, level, out)
        return handPart(c, c.arg(1), c.arg(2), c.arg(3));
    if (m == "LockRect") // (level, locked, rect, flags); a cube's (face, level, locked, rect, flags)
        return cube ? lock(c, c.arg(1), c.arg(2), c.arg(3), c.arg(4), false)
                    : lock(c, 0, c.arg(1), c.arg(2), c.arg(3), false);
    if (m == "LockBox")
        return lock(c, 0, c.arg(1), c.arg(2), c.arg(3), true);
    if (m == "UnlockRect" || m == "UnlockBox") {
        const uint32_t faceIndex = cube ? c.arg(1) : 0;
        const uint32_t levelIndex = cube ? c.arg(2) : c.arg(1);
        if (faceIndex >= faces.size() || levelIndex >= levels() || !faces[faceIndex][levelIndex].locks)
            return kInvalidCall;
        --faces[faceIndex][levelIndex].locks;
        return kOk;
    }
    if (m == "AddDirtyRect" || m == "AddDirtyBox")
        return kOk;
    return std::nullopt;
}

// Buffer.

const ComInterface *Buffer::query(const std::string &iid) {
    const ComInterface &mine = type == kVertexBuffer ? s->interfaces.vertexBuffer : s->interfaces.indexBuffer;
    return iid == mine.iid || iid == kIidResource ? &mine : nullptr;
}

Buffer::~Buffer() {
    free(memory);
}

std::optional<uint32_t> Buffer::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (std::optional<uint32_t> r = invokeResource(m, c))
        return r;
    const uint32_t size = memory.layout.pitch;
    if (m == "Lock") { // (offset, size, data*, flags): a size of 0 to the end
        const uint32_t offset = c.arg(1);
        if (offset > size || uint64_t(offset) + c.arg(2) > size || !c.valid(c.arg(3), 4))
            return kInvalidCall;
        c.write32(c.arg(3), memory.address + offset);
        ++memory.locks;
        return kOk;
    }
    if (m == "Unlock") {
        if (!memory.locks)
            return kInvalidCall;
        --memory.locks;
        return kOk;
    }
    if (m == "GetDesc") { // D3DVERTEXBUFFER_DESC, or D3DINDEXBUFFER_DESC without the FVF
        const bool vertex = type == kVertexBuffer;
        if (!c.valid(c.arg(1), vertex ? 24 : 20))
            return kInvalidCall;
        const uint32_t words[6] = {format, type, usage, pool, size, fvf};
        for (uint32_t i = 0; i < (vertex ? 6u : 5u); ++i)
            c.write32(c.arg(1) + 4 * i, words[i]);
        return kOk;
    }
    return std::nullopt;
}

// DeviceChild.

const ComInterface *DeviceChild::query(const std::string &iid) {
    return iid == iface->iid ? iface : nullptr;
}

std::optional<uint32_t> DeviceChild::invoke(const ComInterface &face, int index, Cpu &c) {
    const std::string_view m = face.methods[size_t(index)].name;
    const std::shared_ptr<Device> d = device.lock();
    if (m == "GetDevice") {
        if (!d || !c.valid(c.arg(1), 4))
            return kInvalidCall;
        s->hand(c, d, s->interfaces.device, c.arg(1));
        return kOk;
    }
    if (m == "GetDeclaration" || m == "GetFunction") {
        // (elements, count*): in D3DVERTEXELEMENT9s, D3DDECL_END's among
        // them; (tokens, size*): in bytes. With none given, only how many.
        const bool declaration = m == "GetDeclaration";
        const uint32_t count = declaration ? uint32_t(words.size() / 2) : uint32_t(words.size() * 4);
        if (!c.valid(c.arg(2), 4))
            return kInvalidCall;
        const uint32_t room = c.read32(c.arg(2));
        c.write32(c.arg(2), count);
        if (!c.arg(1))
            return kOk;
        if ((!declaration && room < count) || !c.valid(c.arg(1), uint64_t(words.size()) * 4))
            return kInvalidCall;
        for (uint32_t i = 0; i < words.size(); ++i)
            c.write32(c.arg(1) + 4 * i, words[i]);
        return kOk;
    }
    if (m == "Capture" || m == "Apply") {
        if (!d)
            return kInvalidCall;
        if (m == "Capture")
            settings = d->now.captured(settings);
        else
            d->now.apply(settings);
        return kOk;
    }
    if (m == "GetType")
        return queryType;
    if (m == "GetDataSize") // TIMESTAMP's and TIMESTAMPFREQ's are 64-bit, the rest a BOOL or a DWORD
        return queryType == 10 || queryType == 12 ? 8 : 4;
    if (m == "Issue") {
        issued = true;
        return kOk;
    }
    if (m == "GetData") { // (data, size, flags): done at once, as nothing is drawn
        const uint32_t size = queryType == 10 || queryType == 12 ? 8 : 4;
        if (!c.arg(1) || !c.arg(2))
            return kOk;
        if (c.arg(2) < size || !c.valid(c.arg(1), size))
            return kInvalidCall;
        // An event is done; no pixel was drawn; time stands still at a
        // frequency of 1 GHz.
        const uint32_t value = queryType == 8 ? 1 : queryType == 12 ? 1000000000u : 0;
        c.write32(c.arg(1), value);
        if (size == 8)
            c.write32(c.arg(1) + 4, 0);
        return kOk;
    }
    return std::nullopt;
}

// SwapChain.

const ComInterface *SwapChain::query(const std::string &iid) {
    return iid == s->interfaces.swapChain.iid ? &s->interfaces.swapChain : nullptr;
}

std::optional<uint32_t> SwapChain::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    const std::shared_ptr<Device> d = device.lock();
    if (!d)
        return kInvalidCall;
    if (m == "GetDevice") {
        if (!c.valid(c.arg(1), 4))
            return kInvalidCall;
        s->hand(c, d, s->interfaces.device, c.arg(1));
        return kOk;
    }
    if (m == "GetBackBuffer") { // (index, type, out)
        if (c.arg(1) >= back.size() || !c.valid(c.arg(3), 4))
            return kInvalidCall;
        s->hand(c, back[c.arg(1)], s->interfaces.surface, c.arg(3));
        return kOk;
    }
    if (m == "GetPresentParameters") {
        if (!c.valid(c.arg(1), 56))
            return kInvalidCall;
        p.write(c, c.arg(1));
        return kOk;
    }
    if (m == "GetDisplayMode") {
        if (!c.valid(c.arg(1), 16))
            return kInvalidCall;
        c.write32(c.arg(1), uint32_t(s->process.screenWidth));
        c.write32(c.arg(1) + 4, uint32_t(s->process.screenHeight));
        c.write32(c.arg(1) + 8, 60);
        c.write32(c.arg(1) + 12, s->process.screenBits == 16 ? kFmtR5G6B5 : kFmtX8R8G8B8);
        return kOk;
    }
    if (m == "GetRasterStatus") {
        if (!c.valid(c.arg(1), 8))
            return kInvalidCall;
        c.write32(c.arg(1), 0);
        c.write32(c.arg(1) + 4, 0);
        return kOk;
    }
    return std::nullopt;
}

} // namespace reluva::x86::d3d9
