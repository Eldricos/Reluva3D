// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a program has DirectDraw keep, list and share: surfaces enumerated
// and duplicated, its own data on them and its own memory in them, and
// overlays, which this display has none of. From the DirectX 7
// documentation.

#include "emulation/x86/directx/internal.h"

#include <algorithm>
#include <cstring>
#include <string_view>
#include <vector>

namespace reluva::x86 {

// Tells the program of a surface: callback(surface, DDSURFACEDESC*,
// context). False if it wants no more.
bool DirectX::State::tellOfSurface(const std::shared_ptr<dx::Surface> &surface, const ComInterface &iface,
                                   uint32_t callback, uint32_t context) {
    const bool newer = &iface == &interfaces.surface7 || &iface == &interfaces.surface4;
    const uint32_t desc = process.memory().alloc(124);
    if (!desc)
        return false;
    cpu.write32(desc, newer ? 124 : 108);
    dx::writeDesc(cpu, desc, *surface, 0);
    if (newer) // the program's to release, from DirectX 6 on
        ++surface->refs;
    uint32_t keepGoing = 0;
    const Error e = cpu.call(callback, {com.pointer(surface, iface), desc, context}, keepGoing);
    process.memory().free(desc);
    return !e && keepGoing != 0;
}

namespace dx {

namespace {

// DDSURFACEDESC's flags.
enum : uint32_t {
    kSdCaps = 0x1,
    kSdHeight = 0x2,
    kSdWidth = 0x4,
    kSdPitch = 0x8,
    kSdLpSurface = 0x800,
    kSdPixelFormat = 0x1000,
};
constexpr uint32_t kDataIsObject = 0x1; // DDSPD_IUNKNOWNPOINTER
constexpr uint32_t kDataVolatile = 0x2; // DDSPD_VOLATILE

// Whether a surface is as a DDSURFACEDESC asks, in what its flags name.
bool matches(Cpu &c, uint32_t p, const Surface &s) {
    const uint32_t flags = c.read32(p + 4);
    if ((flags & kSdHeight) && c.read32(p + 8) != uint32_t(s.d.height))
        return false;
    if ((flags & kSdWidth) && c.read32(p + 12) != uint32_t(s.d.width))
        return false;
    if ((flags & kSdPixelFormat) && PixelFormat::read(c, p + 72) != s.d.format)
        return false;
    const uint32_t caps = c.read32(p + 104);
    return !(flags & kSdCaps) || (s.d.caps[0] & caps) == caps;
}

// Calls a method of a program's own object: AddRef 1, Release 2.
void callObject(Cpu &c, uint32_t pointer, uint32_t method) {
    if (!c.valid(pointer, 4) || !c.valid(c.read32(pointer), 12))
        return;
    uint32_t r = 0;
    (void)c.call(c.read32(c.read32(pointer) + 4 * method), {pointer}, r);
}

} // namespace

Surface::~Surface() {
    if (!s)
        return;
    if (dc) // its device context drew into it
        s->process.deleteDeviceContext(dc);
    std::erase(s->surfaces, this);
    if (!s->closing) { // the program is there to be told
        for (const auto &[guid, data] : privateData)
            dropPrivateData(data);
        for (const auto &a : attached) // AddAttachedSurface's references
            if (!a->madeAttached)
                s->com.unreference(*a);
    }
    if (!d.memory || !ownsMemory)
        return;
    s->process.memory().free(d.memory);
    if (d.caps[0] & kCapsVideoMemory)
        s->videoUsed -= std::min(s->videoUsed, d.size());
}

void Surface::touched() {
    Surface &first = original ? *original : *this;
    ++first.d.version;
    for (const std::weak_ptr<Surface> &w : first.duplicates)
        if (auto duplicate = w.lock())
            ++duplicate->d.version;
}

void Surface::dropPrivateData(const PrivateData &data) const {
    uint32_t pointer = 0;
    if ((data.flags & kDataIsObject) && data.bytes.size() == 4) {
        std::memcpy(&pointer, data.bytes.data(), 4);
        callObject(s->cpu, pointer, 2);
    }
}

// SetSurfaceDesc's and CreateSurface's lpSurface: the program's own memory
// for the pixels, in place of what was allocated.
uint32_t Surface::useMemory(Cpu &c, uint32_t desc) {
    const uint32_t flags = c.read32(desc + 4);
    if (!(flags & kSdLpSurface) || !(d.caps[0] & kCapsSystemMemory))
        return kDDErrInvalidParams;
    SurfaceData now = d;
    now.memory = c.read32(desc + 36);
    if (flags & kSdHeight)
        now.height = int(c.read32(desc + 8));
    if (flags & kSdWidth)
        now.width = int(c.read32(desc + 12));
    if (flags & kSdPixelFormat)
        now.format = PixelFormat::read(c, desc + 72);
    if (now.width <= 0 || now.height <= 0 || !now.fits())
        return kDDErrInvalidParams;
    now.pitch = (flags & kSdPitch) ? int(c.read32(desc + 16)) : int(now.format.rowBytes(now.width));
    if (now.pitch < int(now.format.rowBytes(now.width)) || !now.fits() || !c.valid(now.memory, now.size()))
        return kDDErrInvalidParams;
    if (ownsMemory)
        s->process.memory().free(d.memory);
    ownsMemory = false;
    d = now;
    touched();
    return kDDOk;
}

std::optional<uint32_t> Surface::invokePrivateData(std::string_view m, Cpu &c) {
    if (m != "SetPrivateData" && m != "GetPrivateData" && m != "FreePrivateData")
        return std::nullopt;
    if (!c.valid(c.arg(1), 16))
        return kDDErrInvalidParams;
    const std::string guid = ComHost::guid(c, c.arg(1));
    auto it = privateData.find(guid);
    if (m == "SetPrivateData") { // (guid, data, size, flags)
        const uint32_t from = c.arg(2);
        const uint32_t size = c.arg(3);
        PrivateData data;
        data.flags = c.arg(4);
        data.version = d.version;
        if (data.flags & kDataIsObject) { // `from` is the pointer to keep, with a reference to it
            if (size != 4)
                return kDDErrInvalidParams;
            data.bytes.resize(4);
            std::memcpy(data.bytes.data(), &from, 4);
            callObject(c, from, 1);
        } else if (!size || !c.valid(from, size)) {
            return kDDErrInvalidParams;
        } else {
            data.bytes.assign(c.bytes() + from, c.bytes() + from + size);
        }
        if (it != privateData.end())
            dropPrivateData(it->second);
        privateData[guid] = std::move(data);
        return kDDOk;
    }
    if (it == privateData.end())
        return kDDErrNotFound;
    if (m == "FreePrivateData") {
        dropPrivateData(it->second);
        privateData.erase(it);
        return kDDOk;
    }
    // GetPrivateData(guid, out, size): the size there when there's no room.
    if ((it->second.flags & kDataVolatile) && it->second.version != d.version)
        return kDDErrExpired;
    const uint32_t size = c.arg(3);
    if (!c.valid(size, 4))
        return kDDErrInvalidParams;
    const uint32_t room = c.read32(size);
    const uint32_t bytes = uint32_t(it->second.bytes.size());
    c.write32(size, bytes);
    if (room < bytes)
        return kDDErrMoreData;
    if (!c.valid(c.arg(2), bytes))
        return kDDErrInvalidParams;
    std::memcpy(c.memory().data() + c.arg(2), it->second.bytes.data(), bytes);
    return kDDOk;
}

// The display has no overlays (GetCaps says so): there are none to list,
// and no surface is one.
std::optional<uint32_t> Surface::invokeOverlay(std::string_view m) {
    if (m == "EnumOverlayZOrders")
        return kDDOk;
    if (m == "GetOverlayPosition" || m == "SetOverlayPosition" || m == "UpdateOverlay" || m == "UpdateOverlayZOrder")
        return kDDErrNotAnOverlay;
    // The documentation has these two, and BltBatch, as never done.
    if (m == "AddOverlayDirtyRect" || m == "UpdateOverlayDisplay" || m == "BltBatch")
        return kDDErrUnsupported;
    return std::nullopt;
}

// EnumSurfaces(flags, DDSURFACEDESC*, context, callback): those there are
// (DDENUMSURFACES_DOESEXIST) that match, don't or all; or the one asked for,
// if it can be made (CANBECREATED).
uint32_t DirectDraw::enumSurfaces(Cpu &c, const ComInterface &iface, const ComInterface &surfaceIface) {
    const uint32_t flags = c.arg(1);
    const uint32_t desc = c.arg(2);
    const uint32_t context = c.arg(3);
    const uint32_t callback = c.arg(4);
    const bool all = (flags & 0x1) != 0;
    if (!callback || (!all && !c.valid(desc, 108)))
        return kDDErrInvalidParams;
    if (flags & 0x8) { // CANBECREATED
        const uint32_t out = s->process.memory().alloc(4);
        if (!c.valid(desc, 108) || !out)
            return kDDErrInvalidParams;
        c.write32(out, 0);
        const uint32_t made = createSurface(c, iface, desc, out);
        auto surface = s->com.shared<Surface>(c.read32(out));
        s->process.memory().free(out);
        if (made == kDDOk && surface) {
            (void)s->tellOfSurface(surface, surfaceIface, callback, context);
            s->com.release(surface.get());
        }
        return kDDOk;
    }
    // A callback may make and release them, so those there are now, held.
    std::vector<std::shared_ptr<Surface>> now;
    for (Surface *surface : s->surfaces)
        if (all || matches(c, desc, *surface) != ((flags & 0x4) != 0)) // NOMATCH
            now.push_back(std::static_pointer_cast<Surface>(surface->shared_from_this()));
    for (const auto &surface : now)
        if (!s->tellOfSurface(surface, surfaceIface, callback, context))
            break;
    return kDDOk;
}

// DuplicateSurface(surface, out): another on the same pixels.
uint32_t DirectDraw::duplicateSurface(Cpu &c, const ComInterface &surfaceIface) const {
    auto from = s->com.shared<Surface>(c.arg(1));
    if (!from || !c.valid(c.arg(2), 4))
        return kDDErrInvalidParams;
    // Nor one drawn to in 3D, whose pixels may be elsewhere for a while.
    if ((from->d.caps[0] & (kCapsPrimarySurface | kCaps3DDevice)) || !from->attached.empty() || from->d.format.isZ())
        return kDDErrCantDuplicate;
    auto surface = std::make_shared<Surface>();
    surface->s = s;
    surface->d = from->d;
    surface->ownsMemory = false;
    surface->original = from->original ? from->original : from;
    surface->palette = from->palette;
    surface->original->duplicates.push_back(surface);
    s->surfaces.push_back(surface.get());
    c.write32(c.arg(2), s->com.pointer(surface, surfaceIface));
    return kDDOk;
}

std::optional<uint32_t> DirectDraw::invokeSurfaces(const ComInterface &iface, std::string_view m, Cpu &c) {
    const ComInterface &surfaceIface = &iface == &s->interfaces.directDraw7   ? s->interfaces.surface7
                                       : &iface == &s->interfaces.directDraw4 ? s->interfaces.surface4
                                                                              : s->interfaces.surface;
    if (m == "EnumSurfaces")
        return enumSurfaces(c, iface, surfaceIface);
    if (m == "DuplicateSurface")
        return duplicateSurface(c, surfaceIface);
    // GetGDISurface(out): what GDI draws to, the primary; GetSurfaceFromDC(
    // device context, out).
    if (m == "GetGDISurface" || m == "GetSurfaceFromDC") {
        std::shared_ptr<Surface> found;
        if (m == "GetGDISurface")
            found = s->primary.lock();
        else
            for (Surface *surface : s->surfaces)
                if (surface->dc && surface->dc == c.arg(1))
                    found = std::static_pointer_cast<Surface>(surface->shared_from_this());
        const uint32_t out = c.arg(m == "GetGDISurface" ? 1 : 2);
        if (!c.valid(out, 4))
            return kDDErrInvalidParams;
        if (found)
            ++found->refs;
        c.write32(out, found ? s->com.pointer(found, surfaceIface) : 0);
        return found ? kDDOk : kDDErrNotFound;
    }
    // StartModeTest(modes, count, flags) and EvaluateMode(flags, seconds
    // left): every mode listed shows, so there's nothing to test.
    if (m == "StartModeTest")
        return (c.arg(3) & 1) ? kDDErrTestFinished : kDDOk; // DDSMT_ISTESTREQUIRED
    if (m == "EvaluateMode") {
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), 0);
        return kDDErrTestFinished;
    }
    return std::nullopt;
}

} // namespace dx

} // namespace reluva::x86
