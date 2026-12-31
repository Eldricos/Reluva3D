// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectDraw's surfaces, palettes and clippers, as the DirectX 7
// documentation describes them. A surface's pixels are in the process's
// memory, rows `pitch` bytes apart, in its pixel format.

#include "emulation/x86/directx/gpu_raster.h"
#include "emulation/x86/directx/device.h"
#include "emulation/x86/directx/internal.h"
#include "graphics/glide/video_filter.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <tuple>
#include <string_view>

namespace reluva::x86::dx {

namespace {

// DDSURFACEDESC(2) fields.
enum : uint32_t {
    kSdCaps = 0x1,
    kSdHeight = 0x2,
    kSdWidth = 0x4,
    kSdPitch = 0x8,
    kSdBackBufferCount = 0x20,
    kSdLpSurface = 0x800,
    kSdPixelFormat = 0x1000,
    kSdCkSrcBlt = 0x10000,
    kSdMipMapCount = 0x20000,
    kSdLinearSize = 0x80000
};
// Blt flags.
enum : uint32_t {
    kBltColorFill = 0x400,
    kBltDepthFill = 0x02000000,
    kBltKeySrc = 0x8000,
    kBltKeySrcOverride = 0x10000
};
constexpr uint32_t kPaletteCapsAlpha = 0x400; // DDPCAPS_ALPHA
constexpr uint32_t kCkeySrcBlt = 0x8;
constexpr uint32_t kCkeyDestBlt = 0x2;

int shiftOf(uint32_t mask) {
    int s = 0;
    while (mask && !(mask & 1)) {
        mask >>= 1;
        ++s;
    }
    return s;
}
int widthOf(uint32_t mask) {
    int n = 0;
    for (mask >>= shiftOf(mask); mask & 1; mask >>= 1)
        ++n;
    return n;
}
// A channel's bits scaled to 0..255.
uint32_t channel(uint32_t value, uint32_t mask) {
    if (!mask)
        return 0;
    const int width = widthOf(mask);
    const uint32_t v = (value & mask) >> shiftOf(mask);
    return width >= 8 ? v >> (width - 8) : (v * 255 + ((1u << width) - 1) / 2) / ((1u << width) - 1);
}
uint32_t unchannel(uint32_t v8, uint32_t mask) {
    if (!mask)
        return 0;
    const int width = widthOf(mask);
    const uint32_t v = width >= 8 ? v8 << (width - 8) : v8 >> (8 - width);
    return (v << shiftOf(mask)) & mask;
}

// A signed channel as -128 to 127, its top bits.
int signedChannel(uint32_t value, uint32_t mask) {
    if (!mask)
        return 0;
    const int width = widthOf(mask);
    const uint32_t v = (value & mask) >> shiftOf(mask);
    return int8_t(uint8_t(width >= 8 ? v >> (width - 8) : v << (8 - width)));
}

void writeRect(Cpu &c, uint32_t p, const Rect &r) {
    const int values[4] = {r.left, r.top, r.right, r.bottom};
    for (uint32_t i = 0; i < 4; ++i)
        c.write32(p + 4 * i, uint32_t(values[i]));
}

} // namespace

uint32_t PixelFormat::rowBytes(int width) const {
    if (compressed())
        return uint32_t((width + 3) / 4) * (fourCC == kDxt1 ? 8 : 16);
    return uint32_t(width) * bytes();
}

uint32_t PixelFormat::offset(int x, int y, int pitch) const {
    if (compressed())
        return uint32_t(y / 4 * pitch) + uint32_t(x / 4) * (fourCC == kDxt1 ? 8 : 16);
    return uint32_t(y * pitch) + uint32_t(x) * bytes();
}

PixelFormat PixelFormat::read(Cpu &c, uint32_t p) {
    PixelFormat f;
    f.flags = c.read32(p + 4);
    f.fourCC = c.read32(p + 8);
    f.bits = c.read32(p + 12);
    f.r = c.read32(p + 16);
    f.g = c.read32(p + 20);
    f.b = c.read32(p + 24);
    f.a = c.read32(p + 28);
    return f;
}

void PixelFormat::write(Cpu &c, uint32_t p) const {
    const uint32_t v[8] = {32, flags, fourCC, bits, r, g, b, a};
    for (uint32_t i = 0; i < 8; ++i)
        c.write32(p + 4 * i, v[i]);
}

uint32_t PixelFormat::toArgb(uint32_t value, const uint32_t *palette) const {
    if (flags & kPfFourCC)
        return value; // decoded as it's read
    if (flags & kPfBumpDuDv) {
        const uint32_t du = uint32_t(signedChannel(value, r) + 128);
        const uint32_t dv = uint32_t(signedChannel(value, g) + 128);
        return 0xff000000u | du << 16 | dv << 8 | ((flags & kPfBumpLuminance) ? channel(value, b) : 255);
    }
    if (flags & kPfPaletteIndexed8)
        return palette ? palette[value & 0xff] : 0xff000000u | (value & 0xff) * 0x010101u;
    if (flags & kPfLuminance) {
        const uint32_t l = channel(value, r);
        return ((flags & kPfAlphaPixels) ? channel(value, a) : 255) << 24 | l * 0x010101u;
    }
    const uint32_t alpha = (flags & kPfAlphaPixels) && a ? channel(value, a) : 255;
    return alpha << 24 | channel(value, r) << 16 | channel(value, g) << 8 | channel(value, b);
}

uint32_t PixelFormat::fromArgb(uint32_t argb) const {
    if (flags & kPfPaletteIndexed8)
        return argb & 0xff; // no search: a palettized target takes the blue as an index
    uint32_t v = unchannel(argb >> 16 & 0xff, r) | unchannel(argb >> 8 & 0xff, g) | unchannel(argb & 0xff, b);
    if ((flags & kPfAlphaPixels) && a)
        v |= unchannel(argb >> 24, a);
    return v;
}

ArgbConverter::ArgbConverter(const PixelFormat &format, const uint32_t *palette) : _format(format), _palette(palette) {
    if (format.flags & (kPfPaletteIndexed8 | kPfLuminance | kPfBumpDuDv | kPfFourCC)) {
        _general = true;
        return;
    }
    const bool alpha = (format.flags & kPfAlphaPixels) && format.a;
    if (!alpha)
        _alpha = 0xff000000u;
    const std::pair<uint32_t, uint32_t> masks[4] = {{format.r, 16}, {format.g, 8}, {format.b, 0}, {format.a, 24}};
    for (int i = 0; i < (alpha ? 4 : 3); ++i) {
        const uint32_t mask = masks[i].first;
        if (!mask)
            continue;
        Channel c;
        const int width = widthOf(mask);
        c.shift = uint32_t(shiftOf(mask));
        c.mask = mask >> c.shift;
        c.drop = width > 8 ? uint32_t(width - 8) : 0;
        c.to = masks[i].second;
        const uint32_t values = 1u << std::min(width, 8);
        for (uint32_t v = 0; v < values; ++v) // as channel() scales them
            c.table[v] = uint8_t(channel((v << c.drop) << c.shift, mask));
        _channels.push_back(c);
    }
    _direct = format.bits == 32 && format.r == 0xff0000u && format.g == 0xff00u && format.b == 0xffu &&
              (!alpha || format.a == 0xff000000u);
    if (format.bytes() != 2)
        return;
    // Built once per format: a frame or texture is converted many times.
    static std::mutex lock;
    static std::map<std::tuple<uint32_t, uint32_t, uint32_t, uint32_t, uint32_t>,
                    std::shared_ptr<const std::vector<uint32_t>>>
        tables;
    const std::lock_guard<std::mutex> hold(lock);
    auto &table = tables[{format.flags, format.r, format.g, format.b, format.a}];
    if (!table) {
        auto t = std::make_shared<std::vector<uint32_t>>(65536);
        for (uint32_t v = 0; v < 65536; ++v)
            (*t)[v] = (*this)(v);
        table = std::move(t);
    }
    _wide = table;
}

void ArgbConverter::row(const uint8_t *bytes, int count, uint32_t *out) const {
    switch (_format.bytes()) {
    case 1:
        for (int i = 0; i < count; ++i)
            out[i] = (*this)(bytes[i]);
        break;
    case 2:
        for (int i = 0; i < count; ++i)
            out[i] = (*this)(uint32_t(bytes[2 * i] | bytes[2 * i + 1] << 8));
        break;
    case 3:
        for (int i = 0; i < count; ++i)
            out[i] = (*this)(uint32_t(bytes[3 * i] | bytes[3 * i + 1] << 8 | bytes[3 * i + 2] << 16));
        break;
    default:
        if (_direct) {
            std::memcpy(out, bytes, size_t(count) * 4);
            if (_alpha)
                for (int i = 0; i < count; ++i)
                    out[i] = (out[i] & 0xffffffu) | _alpha;
            break;
        }
        for (int i = 0; i < count; ++i) {
            uint32_t v;
            std::memcpy(&v, bytes + 4 * i, 4);
            out[i] = (*this)(v);
        }
        break;
    }
}

PixelFormat rgbFormat(int bits) {
    PixelFormat f;
    f.flags = kPfRgb;
    f.bits = uint32_t(bits);
    switch (bits) {
    case 8:
        f.flags |= kPfPaletteIndexed8;
        break;
    case 16:
        f.r = 0xf800, f.g = 0x07e0, f.b = 0x001f;
        break;
    default:
        f.r = 0xff0000, f.g = 0x00ff00, f.b = 0x0000ff;
        break;
    }
    return f;
}

PixelFormat zFormat(int bits) {
    PixelFormat f;
    f.flags = kPfZBuffer;
    f.bits = uint32_t(bits);
    f.g = bits >= 32 ? 0xffffffffu : (1u << bits) - 1; // dwZBitMask
    return f;
}

Rect Rect::read(Cpu &c, uint32_t p) {
    return {int32_t(c.read32(p)), int32_t(c.read32(p + 4)), int32_t(c.read32(p + 8)), int32_t(c.read32(p + 12))};
}

// Surfaces.

uint32_t Surface::pixel(int x, int y) const {
    if (d.format.compressed()) {
        const uint32_t block = d.memory + d.format.offset(x, y, d.pitch);
        if (!s->cpu.valid(block, d.format.rowBytes(4)))
            return 0;
        uint32_t decoded[16];
        decodeBlock(d.format.fourCC, s->cpu.memory().data() + block, decoded);
        return decoded[size_t(y % 4 * 4 + x % 4)];
    }
    const uint32_t at = d.memory + uint32_t(y * d.pitch) + uint32_t(x) * d.format.bytes();
    switch (d.format.bytes()) {
    case 1:
        return s->cpu.read8(at);
    case 2:
        return s->cpu.read16(at);
    case 3:
        return s->cpu.read16(at) | uint32_t(s->cpu.read8(at + 2)) << 16;
    default:
        return s->cpu.read32(at);
    }
}

// NOLINTNEXTLINE(readability-make-member-function-const): writes the surface's pixels
void Surface::setPixel(int x, int y, uint32_t v) {
    if (d.format.compressed())
        return; // written only as whole blocks
    const uint32_t at = d.memory + uint32_t(y * d.pitch) + uint32_t(x) * d.format.bytes();
    switch (d.format.bytes()) {
    case 1:
        s->cpu.write8(at, uint8_t(v));
        break;
    case 2:
        s->cpu.write16(at, uint16_t(v));
        break;
    case 3:
        s->cpu.write16(at, uint16_t(v));
        s->cpu.write8(at + 2, uint8_t(v >> 16));
        break;
    default:
        s->cpu.write32(at, v);
        break;
    }
}

std::vector<uint32_t> Surface::pixels() const {
    std::vector<uint32_t> all(size_t(d.width) * size_t(d.height));
    const size_t width = size_t(d.width);
    if (!d.format.compressed()) {
        for (int y = 0; y < d.height; ++y)
            for (int x = 0; x < d.width; ++x)
                all[size_t(y) * width + size_t(x)] = pixel(x, y);
        return all;
    }
    // A block at a time, where pixel() decodes one for each pixel.
    for (int by = 0; by < d.height; by += 4)
        for (int bx = 0; bx < d.width; bx += 4) {
            const uint32_t block = d.memory + d.format.offset(bx, by, d.pitch);
            uint32_t decoded[16]{};
            if (s->cpu.valid(block, d.format.rowBytes(4)))
                decodeBlock(d.format.fourCC, s->cpu.memory().data() + block, decoded);
            for (int y = by; y < std::min(by + 4, d.height); ++y)
                for (int x = bx; x < std::min(bx + 4, d.width); ++x)
                    all[size_t(y) * width + size_t(x)] = decoded[size_t((y - by) * 4 + x - bx)];
        }
    return all;
}

const uint32_t *Surface::paletteArgb() const {
    return palette ? palette->argb.data() : nullptr;
}

uint32_t Surface::argb(int x, int y) const {
    return d.format.toArgb(pixel(x, y), paletteArgb());
}

const ComInterface *Surface::query(const std::string &iid) {
    if (resource)
        return query8(iid);
    Interfaces &i = s->interfaces;
    for (ComInterface *f : {&i.surface7, &i.surface4, &i.surface3, &i.surface2, &i.surface, &i.gammaControl})
        if (iid == f->iid)
            return f;
    // A texture's Direct3D 1 and 2 interfaces are the surface's own.
    if (d.caps[0] & kCapsTexture)
        for (ComInterface *f : {&i.texture, &i.texture2})
            if (iid == f->iid)
                return f;
    return nullptr;
}

namespace {

bool isDesc2(Cpu &c, uint32_t p) {
    return c.read32(p) == 124;
}

} // namespace

void writeDesc(Cpu &c, uint32_t p, const Surface &s, uint32_t surfaceAddress) {
    const uint32_t size = isDesc2(c, p) ? 124 : 108;
    std::memset(c.memory().data() + p + 4, 0, size - 4);
    c.write32(p, size);
    // A compressed surface has its size there instead of its pitch.
    const bool compressed = s.d.format.compressed();
    uint32_t flags = kSdCaps | kSdHeight | kSdWidth | (compressed ? kSdLinearSize : kSdPitch) | kSdPixelFormat;
    c.write32(p + 8, uint32_t(s.d.height));
    c.write32(p + 12, uint32_t(s.d.width));
    c.write32(p + 16, compressed ? s.d.size() : uint32_t(s.d.pitch));
    if (surfaceAddress) {
        flags |= kSdLpSurface;
        c.write32(p + 36, surfaceAddress);
    }
    if (s.hasSrcKey) {
        flags |= kSdCkSrcBlt;
        c.write32(p + 64, s.srcKeyLow);
        c.write32(p + 68, s.srcKeyHigh);
    }
    s.d.format.write(c, p + 72);
    c.write32(p + 104, s.d.caps[0]);
    if (size == 124)
        for (uint32_t i = 1; i < 4; ++i)
            c.write32(p + 104 + 4 * i, s.d.caps[i]);
    c.write32(p + 4, flags);
}

std::optional<uint32_t> Surface::invoke(const ComInterface &iface, int index, Cpu &c) {
    if (resource)
        return invoke8(iface, index, c);
    if (&iface == &s->interfaces.texture || &iface == &s->interfaces.texture2)
        return invokeTexture(iface, index, c);
    const std::string_view m = iface.methods[size_t(index)].name;
    // What reads or writes pixels (or what they're made of) waits for the
    // draws still drawing.
    if (m == "Lock" || m == "Unlock" || m == "Blt" || m == "BltFast" || m == "BltBatch" || m == "Flip" ||
        m == "GetDC" || m == "ReleaseDC" || m == "Restore" || m == "SetPalette" || m == "SetColorKey" ||
        m == "UpdateOverlay" || m == "AddAttachedSurface" || m == "DeleteAttachedSurface") {
        if (s->owner.drawThreads == DirectX::DrawThreads::kGpu && m != "Flip" && m != "Restore" &&
            m != "AddAttachedSurface" && m != "DeleteAttachedSurface") {
            // Only what's drawn into this surface (and a blt's source), on
            // the GPU; a blt there waits for nothing if the GPU copies it
            // (blt, bltFast).
            if (m != "Blt" && m != "BltFast")
                s->finishDrawsFor(this, nullptr);
        } else if ((m != "Flip" && m != "Blt") || !s->owner.presentLate || !(d.caps[0] & kCapsPrimarySurface)) {
            s->finishDraws(); // a late flip or blt waits for less (flip, blt)
        }
    }
    ComHost &com = s->com;
    // The interface this surface's own pointers are handed out as.
    auto pointerTo = [&](const std::shared_ptr<Surface> &other) { return com.pointer(other, iface); };

    // IDirectDrawGammaControl: (flags, DDGAMMARAMP*), the ramp being
    // three arrays of 256 WORDs, red, green, blue.
    if (m == "GetGammaRamp" || m == "SetGammaRamp") {
        const uint32_t ramp = c.arg(2);
        if (!c.valid(ramp, 1536))
            return kDDErrInvalidParams;
        for (size_t i = 0; i < 768; ++i) {
            if (m == "SetGammaRamp")
                s->gamma[i] = c.read16(ramp + uint32_t(2 * i));
            else
                c.write16(ramp + uint32_t(2 * i), s->gamma[i]);
        }
        return kDDOk;
    }
    if (m == "GetSurfaceDesc") {
        if (!c.valid(c.arg(1), 108))
            return kDDErrInvalidParams;
        writeDesc(c, c.arg(1), *this, 0);
        return kDDOk;
    }
    if (m == "GetPixelFormat") {
        if (!c.valid(c.arg(1), 32))
            return kDDErrInvalidParams;
        d.format.write(c, c.arg(1));
        return kDDOk;
    }
    if (m == "GetCaps") {
        const uint32_t p = c.arg(1);
        c.write32(p, d.caps[0]);
        if (&iface == &s->interfaces.surface7 || &iface == &s->interfaces.surface4)
            for (uint32_t i = 1; i < 4; ++i)
                c.write32(p + 4 * i, d.caps[i]);
        return kDDOk;
    }
    // Lock(rect, desc, flags, event): the pixels' address (at the rectangle's
    // corner) and pitch in the description.
    // GetDC(out): a device context drawing into the surface's pixels, with
    // colours matched to its format (to its palette's nearest entry if it
    // has one); one at a time, until ReleaseDC.
    if (m == "GetDC") {
        if (!c.valid(c.arg(1), 4))
            return kDDErrInvalidParams;
        if (dc)
            return kDDErrSurfaceBusy;
        Win32Process::GdiBitmap b;
        b.memory = d.memory;
        b.width = d.width;
        b.height = d.height;
        b.pitch = d.pitch;
        b.bits = int(d.format.bits);
        const PixelFormat format = d.format;
        if (const uint32_t *argb = format.flags & kPfPaletteIndexed8 ? paletteArgb() : nullptr) {
            std::array<uint32_t, 256> colors;
            std::copy(argb, argb + 256, colors.begin());
            b.pixelOf = [colors](uint32_t ref) {
                const int r = int(ref & 0xff);
                const int g = int((ref >> 8) & 0xff);
                const int bl = int((ref >> 16) & 0xff);
                uint32_t best = 0;
                int bestDistance = 1 << 30;
                for (uint32_t i = 0; i < 256; ++i) {
                    const int dr = int((colors[i] >> 16) & 0xff) - r;
                    const int dg = int((colors[i] >> 8) & 0xff) - g;
                    const int db = int(colors[i] & 0xff) - bl;
                    const int distance = dr * dr + dg * dg + db * db;
                    if (distance < bestDistance) {
                        bestDistance = distance;
                        best = i;
                    }
                }
                return best;
            };
            b.colorOf = [colors](uint32_t v) {
                const uint32_t argb = colors[v & 0xff];
                return (argb >> 16 & 0xff) | (argb & 0xff00) | (argb & 0xff) << 16;
            };
        } else {
            b.pixelOf = [format](uint32_t ref) {
                return format.fromArgb(0xff000000u | (ref & 0xff) << 16 | (ref & 0xff00) | (ref >> 16 & 0xff));
            };
            b.colorOf = [format](uint32_t v) {
                const uint32_t argb = format.toArgb(v, nullptr);
                return (argb >> 16 & 0xff) | (argb & 0xff00) | (argb & 0xff) << 16;
            };
        }
        dc = s->process.createDeviceContext(std::move(b));
        c.write32(c.arg(1), dc);
        return kDDOk;
    }
    if (m == "ReleaseDC") {
        if (!dc || c.arg(1) != dc)
            return kDDErrInvalidParams;
        s->process.deleteDeviceContext(dc);
        dc = 0;
        touched();
        return kDDOk;
    }
    if (m == "Lock") {
        const uint32_t rect = c.arg(1);
        const uint32_t desc = c.arg(2);
        if (!c.valid(desc, 108))
            return kDDErrInvalidParams;
        uint32_t at = d.memory;
        if (rect) {
            const Rect r = Rect::read(c, rect);
            if (r.left < 0 || r.top < 0 || r.right > d.width || r.bottom > d.height || r.left > r.right ||
                r.top > r.bottom)
                return kDDErrInvalidRect;
            at += d.format.offset(r.left, r.top, d.pitch);
        }
        ++locks;
        writeDesc(c, desc, *this, at);
        return kDDOk;
    }
    if (m == "Unlock") {
        if (locks > 0)
            --locks;
        touched();
        if (d.caps[0] & kCapsPrimarySurface)
            s->present();
        return kDDOk;
    }
    if (m == "IsLost" || m == "Restore" || m == "PageLock" || m == "PageUnlock")
        return kDDOk;
    if (m == "GetAttachedSurface") {
        const uint32_t caps = c.read32(c.arg(1));
        const uint32_t out = c.arg(2);
        for (const auto &a : attached)
            if ((a->d.caps[0] & caps) == caps) {
                ++a->refs;
                c.write32(out, pointerTo(a));
                return kDDOk;
            }
        c.write32(out, 0);
        return kDDErrNotFound;
    }
    if (m == "AddAttachedSurface") {
        std::shared_ptr<Surface> other = com.shared<Surface>(c.arg(1));
        if (!other)
            return kDDErrInvalidObject;
        if (std::find(attached.begin(), attached.end(), other) == attached.end()) {
            ++other->refs;
            attached.push_back(other);
        }
        return kDDOk;
    }
    if (m == "DeleteAttachedSurface") {
        auto *other = com.as<Surface>(c.arg(2));
        attached.erase(
            std::remove_if(attached.begin(), attached.end(), [&](const auto &a) { return !other || a.get() == other; }),
            attached.end());
        return kDDOk;
    }
    if (m == "SetColorKey") {
        const uint32_t flags = c.arg(1);
        const uint32_t key = c.arg(2);
        const bool on = key != 0;
        const uint32_t lo = on ? c.read32(key) : 0;
        const uint32_t hi = on ? c.read32(key + 4) : 0;
        if (flags & kCkeySrcBlt) {
            hasSrcKey = on;
            srcKeyLow = lo, srcKeyHigh = hi;
        }
        if (flags & kCkeyDestBlt) {
            hasDestKey = on;
            destKeyLow = lo, destKeyHigh = hi;
        }
        touched();
        return kDDOk;
    }
    if (m == "GetColorKey") {
        const uint32_t flags = c.arg(1);
        const uint32_t key = c.arg(2);
        if ((flags & kCkeySrcBlt) && hasSrcKey) {
            c.write32(key, srcKeyLow);
            c.write32(key + 4, srcKeyHigh);
            return kDDOk;
        }
        if ((flags & kCkeyDestBlt) && hasDestKey) {
            c.write32(key, destKeyLow);
            c.write32(key + 4, destKeyHigh);
            return kDDOk;
        }
        return kDDErrNoColorKey;
    }
    if (m == "SetPalette") {
        palette = com.shared<Palette>(c.arg(1));
        touched();
        return kDDOk;
    }
    if (m == "GetPalette") {
        if (!palette)
            return kDDErrNoPalette;
        ++palette->refs;
        c.write32(c.arg(1), com.pointer(palette, s->interfaces.palette));
        return kDDOk;
    }
    if (m == "SetClipper") {
        clipper = com.shared<Clipper>(c.arg(1));
        return kDDOk;
    }
    if (m == "GetClipper") {
        if (!clipper)
            return kDDErrNoClipperAttached;
        ++clipper->refs;
        c.write32(c.arg(1), com.pointer(clipper, s->interfaces.clipper));
        return kDDOk;
    }
    if (m == "EnumAttachedSurfaces") { // (context, callback)
        const auto now = attached;     // which the callback may change
        for (const auto &a : now)
            if (!s->tellOfSurface(a, iface, c.arg(2), c.arg(1)))
                break;
        return kDDOk;
    }
    if (m == "SetSurfaceDesc") { // (desc, flags)
        const uint32_t desc = c.arg(1);
        if (!c.valid(desc, 108) || c.arg(2))
            return kDDErrInvalidParams;
        return useMemory(c, desc);
    }
    if (m == "Initialize")
        return kDDErrAlreadyInitialized;
    if (std::optional<uint32_t> r = invokePrivateData(m, c))
        return r;
    if (std::optional<uint32_t> r = invokeOverlay(m))
        return r;
    if (m == "Flip")
        return flip(c, iface);
    if (m == "Blt")
        return blt(c);
    if (m == "BltFast")
        return bltFast(c);
    if (m == "GetBltStatus" || m == "GetFlipStatus")
        return kDDOk;
    if (m == "SetPriority") {
        priority = c.arg(1);
        return kDDOk;
    }
    if (m == "GetPriority") {
        c.write32(c.arg(1), priority);
        return kDDOk;
    }
    if (m == "SetLOD") {
        lod = c.arg(1);
        return kDDOk;
    }
    if (m == "GetLOD") {
        c.write32(c.arg(1), lod);
        return kDDOk;
    }
    if (m == "GetUniquenessValue") {
        c.write32(c.arg(1), uint32_t(d.version));
        return kDDOk;
    }
    if (m == "ChangeUniquenessValue") {
        touched();
        return kDDOk;
    }
    if (m == "GetDDInterface") {
        ++s->directDraw->refs;
        c.write32(c.arg(1), com.pointer(s->directDraw, s->interfaces.directDraw7));
        return kDDOk;
    }
    return std::nullopt;
}

// Blits and flips.

void Surface::fill(Rect r, uint32_t value) {
    r.left = std::max(r.left, 0), r.top = std::max(r.top, 0);
    r.right = std::min(r.right, d.width), r.bottom = std::min(r.bottom, d.height);
    if (r.left >= r.right || r.top >= r.bottom || d.format.compressed())
        return;
    const uint32_t bytes = d.format.bytes();
    uint8_t *mem = s->cpu.memory().data();
    for (int y = r.top; y < r.bottom; ++y) {
        uint8_t *row = mem + d.memory + uint32_t(y * d.pitch) + uint32_t(r.left) * bytes;
        for (int x = r.left; x < r.right; ++x, row += bytes)
            for (uint32_t b = 0; b < bytes; ++b)
                row[b] = uint8_t(value >> (8 * b));
    }
    touched();
}

bool Surface::canCopy(const Surface &src, const Rect &from, const Rect &to) const {
    if (!d.format.compressed())
        return true;
    return src.d.format == d.format && from.width() == to.width() && from.height() == to.height() &&
           (from.left | from.top | to.left | to.top) % 4 == 0;
}

void Surface::copy(const Surface &src, Rect from, Rect to, bool keyed, uint32_t keyLow, uint32_t keyHigh,
                   const Rect *within) {
    if (d.format.compressed()) {
        if (!canCopy(src, from, to))
            return;
        // Whole blocks, those at the right and bottom edges included.
        const int width = std::min({from.width(), d.width - to.left, src.d.width - from.left});
        const int height = std::min({from.height(), d.height - to.top, src.d.height - from.top});
        if (width <= 0 || height <= 0 || from.left < 0 || from.top < 0 || to.left < 0 || to.top < 0)
            return;
        uint8_t *mem = s->cpu.memory().data();
        for (int y = 0; y < height; y += 4)
            std::memmove(mem + d.memory + d.format.offset(to.left, to.top + y, d.pitch),
                         mem + src.d.memory + d.format.offset(from.left, from.top + y, src.d.pitch),
                         d.format.rowBytes(width));
        touched();
        return;
    }
    if (from.width() <= 0 || from.height() <= 0 || to.width() <= 0 || to.height() <= 0)
        return;
    const bool same = src.d.format == d.format && !keyed && from.width() == to.width() &&
                      from.height() == to.height() && !(d.format.flags & kPfPaletteIndexed8 && src.palette != palette);
    uint8_t *mem = s->cpu.memory().data();
    const uint32_t bytes = d.format.bytes();
    // Clipped to both surfaces, keeping the scale.
    const double sx = double(from.width()) / to.width();
    const double sy = double(from.height()) / to.height();
    int x0 = std::max(to.left, 0);
    int x1 = std::min(to.right, d.width);
    int y0 = std::max(to.top, 0);
    int y1 = std::min(to.bottom, d.height);
    if (within) {
        x0 = std::max(x0, within->left), x1 = std::min(x1, within->right);
        y0 = std::max(y0, within->top), y1 = std::min(y1, within->bottom);
    }
    if (same && sx == 1 && sy == 1) {
        const int dx = from.left - to.left;
        const int dy = from.top - to.top;
        const int cx0 = std::max(x0, -dx);
        const int cx1 = std::min(x1, src.d.width - dx);
        const int cy0 = std::max(y0, -dy);
        const int cy1 = std::min(y1, src.d.height - dy);
        if (cx0 >= cx1)
            return;
        // Rows in the order that copies a surface onto itself correctly.
        const bool down = &src != this || dy >= 0;
        for (int i = 0; i < cy1 - cy0; ++i) {
            const int y = down ? cy0 + i : cy1 - 1 - i;
            std::memmove(mem + d.memory + uint32_t(y * d.pitch) + uint32_t(cx0) * bytes,
                         mem + src.d.memory + uint32_t((y + dy) * src.d.pitch) + uint32_t(cx0 + dx) * bytes,
                         size_t(cx1 - cx0) * bytes);
        }
        touched();
        if (s->gpu)
            s->gpu->copied(*this, src, {cx0 + dx, cy0 + dy, cx1 + dx, cy1 + dy}, {cx0, cy0, cx1, cy1});
        return;
    }
    const uint32_t *pal = src.paletteArgb();
    for (int y = y0; y < y1; ++y) {
        const int syi = from.top + int((y - to.top + 0.5) * sy);
        if (syi < 0 || syi >= src.d.height)
            continue;
        for (int x = x0; x < x1; ++x) {
            const int sxi = from.left + int((x - to.left + 0.5) * sx);
            if (sxi < 0 || sxi >= src.d.width)
                continue;
            const uint32_t v = src.pixel(sxi, syi);
            if (keyed && v >= keyLow && v <= keyHigh)
                continue;
            setPixel(x, y, src.d.format == d.format ? v : d.format.fromArgb(src.d.format.toArgb(v, pal)));
        }
    }
    touched();
    if (s->gpu && sx == 1 && sy == 1 && src.d.format == d.format && x0 < x1 && y0 < y1)
        s->gpu->copied(
            *this, src,
            {x0 + from.left - to.left, y0 + from.top - to.top, x1 + from.left - to.left, y1 + from.top - to.top},
            {x0, y0, x1, y1});
}

uint32_t Surface::bltClipped(Cpu &c, const Rect &to) {
    const uint32_t flags = c.arg(4);
    const uint32_t fx = c.arg(5);
    const bool fills = (flags & (kBltColorFill | kBltDepthFill)) != 0;
    const Surface *src = fills ? nullptr : s->com.as<Surface>(c.arg(2));
    if (d.format.compressed())
        return kDDErrUnsupportedFormat;
    if ((fills || (flags & kBltKeySrcOverride)) && !c.valid(fx, 100))
        return kDDErrInvalidParams;
    if (!fills && !src)
        return kDDErrInvalidObject;
    const std::vector<Rect> rects = clipper->list; // a frame shown may change it
    for (const Rect &r : rects) {
        const Rect part{std::max(to.left, r.left), std::max(to.top, r.top), std::min(to.right, r.right),
                        std::min(to.bottom, r.bottom)};
        if (part.width() <= 0 || part.height() <= 0)
            continue;
        if (fills) {
            fill(part, c.read32(fx + 80));
            continue;
        }
        const Rect from = c.arg(3) ? Rect::read(c, c.arg(3)) : src->bounds();
        const bool over = (flags & kBltKeySrcOverride) != 0;
        copy(*src, from, to, over || ((flags & kBltKeySrc) && src->hasSrcKey),
             over ? c.read32(fx + 92) : src->srcKeyLow, over ? c.read32(fx + 96) : src->srcKeyHigh, &part);
    }
    if (d.caps[0] & kCapsPrimarySurface)
        s->present();
    return kDDOk;
}

// Blt(destRect, src, srcRect, flags, DDBLTFX*): a colour (or depth) fill,
// or a copy, stretched to fit and keyed by the source's colour key if
// asked.
uint32_t Surface::blt(Cpu &c) {
    const uint32_t destRect = c.arg(1);
    const uint32_t srcPtr = c.arg(2);
    const uint32_t srcRect = c.arg(3);
    const uint32_t flags = c.arg(4);
    const uint32_t fx = c.arg(5);
    const Rect to = destRect ? Rect::read(c, destRect) : bounds();
    // Within a clip list the program gave, a rectangle of it at a time; and
    // here, where the GPU and the draw threads know nothing of one.
    if (clipper && clipper->listed) {
        s->finishDraws();
        return bltClipped(c, to);
    }
    if (s->owner.presentLate && (d.caps[0] & kCapsPrimarySurface)) {
        if (!(flags & (kBltColorFill | kBltDepthFill)) && bltLate(s->com.as<Surface>(srcPtr), srcRect, to, flags, c))
            return kDDOk;
        s->finishDraws(); // as invoke would have
    }
    if (s->owner.drawThreads == DirectX::DrawThreads::kGpu) {
        // A fill of what the GPU keeps, done there; else, as invoke would
        // have, what's drawn into these alone first.
        if ((flags & (kBltColorFill | kBltDepthFill)) && c.valid(fx, 84) && s->gpu &&
            s->gpu->fill(*this, to, c.read32(fx + 80))) {
            touched();
            return kDDOk;
        }
        s->finishDrawsFor(this, flags & (kBltColorFill | kBltDepthFill) ? nullptr : s->com.as<Surface>(srcPtr));
    }
    if (flags & (kBltColorFill | kBltDepthFill)) {
        if (!c.valid(fx, 84))
            return kDDErrInvalidParams;
        if (d.format.compressed())
            return kDDErrUnsupportedFormat;
        fill(to, c.read32(fx + 80));
        if ((flags & kBltDepthFill) && d.format.isZ())
            s->depthFilled(*this, c.read32(fx + 80));
    } else {
        Surface *src = s->com.as<Surface>(srcPtr);
        if (!src)
            return kDDErrInvalidObject;
        const Rect from = srcRect ? Rect::read(c, srcRect) : src->bounds();
        bool keyed = false;
        uint32_t lo = 0;
        uint32_t hi = 0;
        if (flags & kBltKeySrcOverride) {
            keyed = true;
            lo = c.read32(fx + 92), hi = c.read32(fx + 96);
        } else if ((flags & kBltKeySrc) && src->hasSrcKey) {
            keyed = true;
            lo = src->srcKeyLow, hi = src->srcKeyHigh;
        }
        if (!canCopy(*src, from, to))
            return kDDErrUnsupportedFormat;
        if (bltOnGpu(*src, from, to, keyed, lo, hi))
            return kDDOk;
        copy(*src, from, to, keyed, lo, hi);
    }
    if (d.caps[0] & kCapsPrimarySurface)
        s->present();
    return kDDOk;
}

// With DirectX::presentLate, a plain copy to the primary from a surface a
// device draws to: copied in turn with its draws, on their threads (each
// row by the thread that draws it), after this frame's and before the
// next's; the frame before is shown meanwhile, so each blt still shows
// one. False, having done nothing, for any other.
bool Surface::bltLate(Surface *src, uint32_t srcRect, const Rect &to, uint32_t flags, Cpu &c) {
    if (!src || src == this || (flags & (kBltKeySrc | kBltKeySrcOverride)) || src->d.format != d.format ||
        (d.format.flags & kPfPaletteIndexed8))
        return false;
    dx::Device *drawer = nullptr;
    for (dx::Device *dev : s->devices) {
        if (dev->target.get() == this)
            return false; // drawn to itself: its own draws to keep in turn
        if (dev->target.get() == src) {
            if (drawer)
                return false;
            drawer = dev;
        }
    }
    const Rect from = srcRect ? Rect::read(c, srcRect) : src->bounds();
    if (!drawer || from.width() != to.width() || from.height() != to.height())
        return false;
    s->presentFrameBefore();
    // Clipped to both surfaces; where they are now, as the draws queued
    // draw where they were.
    const int dx = from.left - to.left;
    const int dy = from.top - to.top;
    const int x0 = std::max({to.left, 0, -dx});
    const int x1 = std::min({to.right, d.width, src->d.width - dx});
    const int y0 = std::max({to.top, 0, -dy});
    const int y1 = std::min({to.bottom, d.height, src->d.height - dy});
    if (x0 < x1 && y0 < y1) {
        uint8_t *mem = s->cpu.memory().data();
        uint8_t *dst = mem + d.memory;
        const uint8_t *from0 = mem + src->d.memory;
        const int pitch = d.pitch;
        const int srcPitch = src->d.pitch;
        const uint32_t bytes = d.format.bytes();
        auto rows = [=](int band, int bands) {
            for (int y = y0; y < y1; ++y) {
                if (bands > 1 && ((y + dy) >> 3) % bands != band) // drawn by another thread
                    continue;
                std::memcpy(dst + uint32_t(y * pitch) + uint32_t(x0) * bytes,
                            from0 + uint32_t((y + dy) * srcPitch) + uint32_t(x0 + dx) * bytes, size_t(x1 - x0) * bytes);
            }
        };
        drawer->queueRows(rows, double(x1 - x0) * double(y1 - y0));
        touched();
    }
    s->lateDraws.clear();
    for (dx::Device *dev : s->devices)
        s->lateDraws[dev] = dev->drawsQueued();
    s->latePending = true;
    return true;
}

// With DirectX::DrawThreads::kGpu, a copy onto a surface the GPU keeps,
// added there in its turn with the draws (GpuRaster::blit). Not onto the
// primary, which is shown from its memory.
bool Surface::bltOnGpu(const Surface &src, const Rect &from, const Rect &to, bool keyed, uint32_t keyLow,
                       uint32_t keyHigh) {
    if (s->owner.drawThreads != DirectX::DrawThreads::kGpu || !s->gpu || (d.caps[0] & kCapsPrimarySurface))
        return false;
    for (dx::Device *dev : s->devices)
        dev->finishQueue();
    if (!s->gpu->blit(*this, src, from, to, keyed, keyLow, keyHigh))
        return false;
    touched();
    return true;
}

// BltFast(x, y, src, srcRect, flags): an unstretched copy; flag 1 keys it
// by the source's colour key.
uint32_t Surface::bltFast(Cpu &c) {
    const int x = int32_t(c.arg(1));
    const int y = int32_t(c.arg(2));
    Surface *src = s->com.as<Surface>(c.arg(3));
    if (!src)
        return kDDErrInvalidObject;
    const Rect from = c.arg(4) ? Rect::read(c, c.arg(4)) : src->bounds();
    const bool keyed = (c.arg(5) & 1) && src->hasSrcKey;
    const Rect to{x, y, x + from.width(), y + from.height()};
    if (!canCopy(*src, from, to))
        return kDDErrUnsupportedFormat;
    if (bltOnGpu(*src, from, to, keyed, src->srcKeyLow, src->srcKeyHigh))
        return kDDOk;
    if (s->owner.drawThreads == DirectX::DrawThreads::kGpu) // as invoke would have, for these alone
        s->finishDrawsFor(this, src);
    copy(*src, from, to, keyed, src->srcKeyLow, src->srcKeyHigh);
    if (d.caps[0] & kCapsPrimarySurface)
        s->present();
    return kDDOk;
}

// Flip: each buffer of the chain takes the next one's pixels, the last
// the front's, so the back buffer drawn becomes what's shown.
uint32_t Surface::flip(Cpu &, const ComInterface &) {
    if (chain.size() < 2)
        return kDDErrNotFlippable;
    const bool late = s->owner.presentLate && (d.caps[0] & kCapsPrimarySurface);
    // Late, the frame before, on the front buffer, is shown once the draws
    // queued before its flip are done. This frame's go on meanwhile;
    // they're in the back buffer, as are the draws to come.
    if (!late)
        s->finishDraws();
    else if (s->latePending)
        s->presentFrameBefore();
    const uint32_t first = chain[0]->d.memory;
    for (size_t i = 0; i + 1 < chain.size(); ++i)
        chain[i]->d.memory = chain[i + 1]->d.memory;
    chain.back()->d.memory = first;
    for (Surface *b : chain)
        b->touched();
    if (late) {
        s->lateDraws.clear();
        for (dx::Device *dev : s->devices)
            s->lateDraws[dev] = dev->drawsQueued();
        s->latePending = true;
    } else if (d.caps[0] & kCapsPrimarySurface) {
        s->presentShown();
    }
    return kDDOk;
}

// Palettes and clippers.

const ComInterface *Palette::query(const std::string &iid) {
    return iid == s->interfaces.palette.iid ? &s->interfaces.palette : nullptr;
}

uint32_t Palette::fromEntry(uint32_t entry) const {
    const uint32_t alpha = (caps & kPaletteCapsAlpha) ? entry & 0xff000000u : 0xff000000u;
    return alpha | (entry & 0xff) << 16 | (entry & 0xff00) | (entry >> 16 & 0xff);
}

uint32_t Palette::toEntry(uint32_t color) const {
    const uint32_t alpha = (caps & kPaletteCapsAlpha) ? color & 0xff000000u : 0;
    return alpha | (color & 0xff) << 16 | (color & 0xff00) | (color >> 16 & 0xff);
}

std::optional<uint32_t> Palette::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "SetEntries")
        s->finishDraws();
    if (m == "GetCaps") {
        c.write32(c.arg(1), caps);
        return kDDOk;
    }
    // GetEntries/SetEntries(flags, start, count, PALETTEENTRY*): r, g, b, flags.
    if (m == "GetEntries" || m == "SetEntries") {
        const uint32_t start = c.arg(2);
        const uint32_t count = c.arg(3);
        const uint32_t p = c.arg(4);
        if (start + count > 256 || !c.valid(p, count * 4))
            return kDDErrInvalidParams;
        for (uint32_t i = 0; i < count; ++i) {
            if (m == "SetEntries") {
                argb[start + i] = fromEntry(c.read32(p + 4 * i));
                flags[start + i] = c.read8(p + 4 * i + 3);
            } else
                c.write32(p + 4 * i, toEntry(argb[start + i]));
        }
        if (m == "SetEntries")
            entriesSet(start, count);
        if (m == "SetEntries")
            if (auto primary = s->primary.lock(); primary && primary->palette.get() == this) {
                primary->touched();
                s->present();
            }
        return kDDOk;
    }
    if (m == "Initialize")
        return kDDErrAlreadyInitialized;
    return std::nullopt;
}

const ComInterface *Clipper::query(const std::string &iid) {
    return iid == s->interfaces.clipper.iid ? &s->interfaces.clipper : nullptr;
}

// GetClipList(within, RGNDATA*, size): the program's rectangles, or its
// window's client area, within one of its own; with nowhere to put them,
// the size they take.
uint32_t Clipper::getList(Cpu &c) const {
    std::vector<Rect> rects;
    if (listed)
        rects = list;
    else if (auto area = window ? s->process.clientArea(window) : std::nullopt)
        rects.push_back({(*area)[0], (*area)[1], (*area)[0] + (*area)[2], (*area)[1] + (*area)[3]});
    else
        return kDDErrNoClipList;
    if (c.arg(1)) {
        const Rect in = Rect::read(c, c.arg(1));
        for (Rect &r : rects)
            r = {std::max(r.left, in.left), std::max(r.top, in.top), std::min(r.right, in.right),
                 std::min(r.bottom, in.bottom)};
        std::erase_if(rects, [](const Rect &r) { return r.width() <= 0 || r.height() <= 0; });
    }
    const uint32_t size = c.arg(3);
    const uint32_t bytes = uint32_t(32 + 16 * rects.size());
    if (!c.valid(size, 4))
        return kDDErrInvalidParams;
    const uint32_t room = c.read32(size);
    c.write32(size, bytes);
    const uint32_t p = c.arg(2);
    if (!p)
        return kDDOk;
    if (room < bytes)
        return kDDErrRegionTooSmall;
    if (!c.valid(p, bytes))
        return kDDErrInvalidParams;
    Rect bounds;
    for (size_t i = 0; i < rects.size(); ++i) {
        const Rect &r = rects[i];
        if (i == 0)
            bounds = r;
        bounds = {std::min(bounds.left, r.left), std::min(bounds.top, r.top), std::max(bounds.right, r.right),
                  std::max(bounds.bottom, r.bottom)};
        writeRect(c, p + uint32_t(32 + 16 * i), r);
    }
    c.write32(p, 32);
    c.write32(p + 4, 1); // RDH_RECTANGLES
    c.write32(p + 8, uint32_t(rects.size()));
    c.write32(p + 12, bytes - 32);
    writeRect(c, p + 16, bounds);
    return kDDOk;
}

std::optional<uint32_t> Clipper::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    // SetClipList(RGNDATA*, flags): its header (size, type 1, count, bytes,
    // bounds), then the rectangles; null for none.
    if (m == "SetClipList") {
        if (window)
            return kDDErrClipperUsesWindow;
        const uint32_t p = c.arg(1);
        if (p && (!c.valid(p, 32) || !c.valid(p + c.read32(p), 16 * std::min(c.read32(p + 8), 0x100000u))))
            return kDDErrInvalidParams;
        list.clear();
        listed = p != 0;
        if (p)
            for (uint32_t i = 0; i < c.read32(p + 8); ++i)
                list.push_back(Rect::read(c, p + c.read32(p) + 16 * i));
        return kDDOk;
    }
    if (m == "GetClipList")
        return getList(c);
    if (m == "SetHWnd") {
        window = c.arg(2);
        listed = false;
        return kDDOk;
    }
    if (m == "GetHWnd") {
        c.write32(c.arg(1), window);
        return kDDOk;
    }
    if (m == "IsClipListChanged") {
        c.write32(c.arg(1), 0);
        return kDDOk;
    }
    if (m == "Initialize")
        return kDDOk;
    return std::nullopt;
}

} // namespace reluva::x86::dx

namespace reluva::x86 {

uint32_t DirectX::State::allocate(dx::SurfaceData &d) {
    d.pitch = int(d.format.pitch(d.width));
    d.memory = process.memory().alloc(d.size(), 16);
    if (d.memory && (d.caps[0] & dx::kCapsVideoMemory))
        videoUsed += d.size();
    return d.memory;
}

std::shared_ptr<dx::Surface> DirectX::State::makeSurface(int w, int h, const dx::PixelFormat &format,
                                                         const std::array<uint32_t, 4> &caps) {
    auto surface = std::make_shared<dx::Surface>();
    surface->s = this;
    surface->d.width = w, surface->d.height = h;
    surface->d.format = format;
    surface->d.caps = caps;
    surfaces.push_back(surface.get());
    if (!allocate(surface->d))
        return nullptr;
    return surface;
}

// The frame is the primary surface; with a window (not fullscreen), the
// window's client area of it.
void DirectX::State::present() {
    finishDrawsFor(primary.lock().get(), nullptr); // on the GPU, only what's drawn there
    presentShown();
    latePending = false; // a late frame waiting is shown with it
}

void DirectX::State::presentFrameBefore() {
    for (dx::Device *dev : devices)
        if (auto it = lateDraws.find(dev); it != lateDraws.end())
            dev->finishDrawsThrough(it->second);
    presentShown();
}

void DirectX::State::takePicture(const uint32_t *pixels, int width, int height) {
    frame.width = width, frame.height = height;
    frame.x = frame.y = 0;
    frame.scene.reset();
    frame.scale = 1;
    frame.fine.clear();
    frame.drawn.clear();
    frame.gamma.clear();
    frame.looked = false;
    frame.pixels.resize(size_t(width) * size_t(height));
    for (size_t i = 0; i < frame.pixels.size(); ++i)
        frame.pixels[i] = 0xff000000u | (pixels[i] & 0xffffff);
}

void DirectX::showScreen(const uint32_t *pixels, int width, int height) {
    _s->takePicture(pixels, width, height);
    _s->frame.looked = true;
    ++_s->frame.number;
    if (presented)
        presented(_s->frame);
}

void DirectX::State::presentWindow(uint32_t window, const uint32_t *pixels, int width, int height) {
    takePicture(pixels, width, height);
    if (auto area = process.clientArea(window))
        frame.x = (*area)[0], frame.y = (*area)[1];
    applyGamma();
    ++frame.number;
    if (owner.presented)
        owner.presented(frame);
}

void DirectX::State::presentShown() {
    auto p = primary.lock();
    if (!p)
        return;
    int x0 = 0;
    int y0 = 0;
    int w = p->d.width;
    int h = p->d.height;
    if (!exclusive && window)
        if (auto area = process.clientArea(window)) {
            x0 = (*area)[0], y0 = (*area)[1];
            w = (*area)[2], h = (*area)[3];
        }
    frame.width = w, frame.height = h;
    frame.x = x0, frame.y = y0;
    frame.pixels.assign(size_t(w) * size_t(h), 0xff000000u);
    // The part of the window on the surface, a row at a time.
    const int from = std::max(0, -x0);
    const int to = std::min(w, p->d.width - x0);
    const dx::ArgbConverter convert(p->d.format, p->paletteArgb());
    const uint32_t bytes = p->d.format.bytes();
    for (int y = std::max(0, -y0); y < std::min(h, p->d.height - y0) && from < to; ++y) {
        const uint32_t at = p->d.memory + uint32_t((y0 + y) * p->d.pitch) + uint32_t(x0 + from) * bytes;
        if (!cpu.valid(at, uint32_t(to - from) * bytes))
            continue;
        convert.row(cpu.memory().data() + at, to - from, frame.pixels.data() + size_t(y) * size_t(w) + size_t(from));
    }
    frame.scale = 1;
    frame.fine.clear();
    frame.drawn.clear();
    if ((owner.presentDetail || owner.markDrawn) && gpu && !scenes.count(p->d.memory))
        fineFrame(*p, x0, y0, w, h, convert);
    if (frame.fine.empty() && !scenes.count(p->d.memory))
        filterFrame(*p, x0, y0, w, h);
    // The scene drawn into this buffer, if one was kept: shown through
    // where the buffer still has the colour it was covered with.
    frame.scene.reset();
    if (auto it = scenes.find(p->d.memory); it != scenes.end()) {
        std::shared_ptr<DirectX::Scene> scene = std::move(it->second);
        scenes.erase(it);
        bool through = owner.sceneCapture == DirectX::SceneCapture::kAlso;
        if (owner.sceneCapture == DirectX::SceneCapture::kInstead) {
            const uint32_t key = convert(dx::sceneKey(p->d.format));
            for (uint32_t &px : frame.pixels)
                if (px == key) {
                    px &= 0xffffffu;
                    through = true;
                }
        }
        if (through) {
            if (gamma != identityGamma())
                scene->gamma.assign(gamma.begin(), gamma.end());
            frame.scene = std::move(scene);
        }
    }
    // A scene under it is drawn by the host's own renderer, in 32 bits.
    frame.looked = p->d.format.bits <= 16 && !frame.scene;
    applyGamma();
    ++frame.number;
    if (owner.presented)
        owner.presented(frame);
}

// The card's video filter over the whole primary, so the dither's pattern
// is where it was drawn, then the window's part of it.
void DirectX::State::filterFrame(const dx::Surface &p, int x0, int y0, int w, int h) {
    const dx::PixelFormat &f = p.d.format;
    if (!owner.videoFilter || !owner.card || !owner.card->videoFilter || f.bits != 16 || f.r != 0xf800 ||
        f.g != 0x07e0 || f.b != 0x001f)
        return;
    const int width = p.d.width;
    const int height = p.d.height;
    if (!cpu.valid(p.d.memory, uint32_t(height - 1) * p.d.pitch + uint32_t(width) * 2))
        return;
    std::vector<uint16_t> pixels(size_t(width) * size_t(height));
    for (int y = 0; y < height; ++y)
        std::memcpy(pixels.data() + size_t(y) * size_t(width),
                    cpu.memory().data() + p.d.memory + uint32_t(y) * p.d.pitch, size_t(width) * 2);
    // The ramp is applyGamma's, after.
    glide::Pipeline::GammaTables identity{};
    for (auto &table : identity)
        for (size_t i = 0; i < table.size(); ++i)
            table[i] = uint8_t(i);
    // The dither drawn is the 4x4 one Glide's 4x4 mode is (ditherAt), and
    // only where the player let the game have it.
    Surface out;
    glide::videoFilter(pixels.data(), width, height, owner.dither ? glide::kDither4x4 : glide::kDitherDisable,
                       glide::kVideoFilterDelta, identity, out);
    for (int y = std::max(0, -y0); y < std::min(h, height - y0); ++y)
        for (int x = std::max(0, -x0); x < std::min(w, width - x0); ++x) {
            const uint8_t *c = out.row(y0 + y) + size_t(x0 + x) * 4;
            frame.pixels[size_t(y) * size_t(w) + size_t(x)] =
                0xff000000u | uint32_t(c[0]) << 16 | uint32_t(c[1]) << 8 | c[2];
        }
}

// The window's part of the primary's samples, if the GPU has any, and
// which of its pixels the GPU drew.
void DirectX::State::fineFrame(const dx::Surface &p, int x0, int y0, int w, int h, const dx::ArgbConverter &convert) {
    std::vector<uint32_t> samples;
    std::vector<uint8_t> drawn;
    const int k = gpu->picture(p, samples, owner.markDrawn ? &drawn : nullptr);
    if (owner.markDrawn) {
        // Outside the primary, the window's black: no one's.
        frame.drawn.assign(size_t(w) * size_t(h), 0);
        for (int y = std::max(0, -y0); y < std::min(h, p.d.height - y0); ++y)
            for (int x = std::max(0, -x0); x < std::min(w, p.d.width - x0); ++x)
                frame.drawn[size_t(y) * size_t(w) + size_t(x)] =
                    drawn[size_t(y0 + y) * size_t(p.d.width) + size_t(x0 + x)];
    }
    if (k == 1 || !owner.presentDetail)
        return;
    const size_t across = size_t(p.d.width) * size_t(k);
    frame.scale = k;
    frame.fine.assign(size_t(w) * size_t(h) * size_t(k * k), 0xff000000u);
    for (int y = 0; y < h * k; ++y) {
        const int sy = y0 * k + y;
        if (sy < 0 || sy >= p.d.height * k)
            continue;
        for (int x = 0; x < w * k; ++x) {
            const int sx = x0 * k + x;
            if (sx >= 0 && sx < p.d.width * k)
                frame.fine[size_t(y) * size_t(w * k) + size_t(x)] =
                    0xff000000u | (convert(samples[size_t(sy) * across + size_t(sx)]) & 0xffffffu);
        }
    }
}

void DirectX::State::applyGamma() {
    frame.gamma.clear();
    if (owner.presentDetail) {
        if (gamma != identityGamma())
            frame.gamma.assign(gamma.begin(), gamma.end());
        return;
    }
    if (gamma != identityGamma())
        for (uint32_t &px : frame.pixels)
            px = (px & 0xff000000u) | uint32_t(gamma[(px >> 16) & 0xff] >> 8) << 16 |
                 uint32_t(gamma[256 + ((px >> 8) & 0xff)] >> 8) << 8 | uint32_t(gamma[512 + (px & 0xff)] >> 8);
}

} // namespace reluva::x86
