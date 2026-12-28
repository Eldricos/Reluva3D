// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained.h"

#include "image/bmp.h"

#include <cstring>

namespace reluva::x86::rm {

namespace {

// D3DRMIMAGE's members, 60 bytes in all.
enum : uint32_t {
    kImageWidth = 0,
    kImageHeight = 4,
    kImageAspectX = 8,
    kImageAspectY = 12,
    kImageDepth = 16,
    kImageRgb = 20,
    kImageBytesPerLine = 24,
    kImageBuffer1 = 28,
    kImageRedMask = 36,
    kImageGreenMask = 40,
    kImageBlueMask = 44,
    kImageAlphaMask = 48,
    kImagePaletteSize = 52,
    kImagePalette = 56,
    kImageSize = 60
};

// A binary PPM: "P6", the width, height and greatest value as text, then
// each pixel's red, green and blue.
bool decodePpm(const std::vector<uint8_t> &bytes, image::Bitmap &out) {
    size_t at = 2;
    uint32_t header[3];
    for (uint32_t &value : header) {
        while (at < bytes.size() && (bytes[at] == '#' || std::isspace(bytes[at]))) {
            if (bytes[at] == '#')
                while (at < bytes.size() && bytes[at] != '\n')
                    ++at;
            else
                ++at;
        }
        if (at >= bytes.size() || !std::isdigit(bytes[at]))
            return false;
        value = 0;
        while (at < bytes.size() && std::isdigit(bytes[at]) && value < 65536)
            value = value * 10 + (bytes[at++] - '0');
    }
    ++at; // the one space after them
    const auto [width, height, most] = header;
    if (!width || !height || width > 4096 || height > 4096 || !most || most > 255 ||
        bytes.size() < at + size_t(width) * height * 3)
        return false;
    out.surface.create(int(width), int(height), PixelFormat::kRGBA32);
    for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t *to = out.surface.row(int(y)) + size_t(x) * 4;
            for (int k = 0; k < 3; ++k)
                to[k] = uint8_t(bytes[at++] * 255u / most);
            to[3] = 255;
        }
    return true;
}

} // namespace

uint32_t Texture::initFromImage(Cpu &c, uint32_t address) {
    if (!c.valid(address, kImageSize))
        return kRmErrBadValue;
    dx::SurfaceData d;
    d.width = int32_t(c.read32(address + kImageWidth));
    d.height = int32_t(c.read32(address + kImageHeight));
    d.pitch = int32_t(c.read32(address + kImageBytesPerLine));
    d.memory = c.read32(address + kImageBuffer1);
    d.caps = {dx::kCapsTexture | dx::kCapsSystemMemory, 0, 0, 0};
    const uint32_t depth = c.read32(address + kImageDepth);
    const bool indexed = !c.read32(address + kImageRgb);
    if (indexed) {
        d.format.flags = dx::kPfRgb | dx::kPfPaletteIndexed8;
    } else {
        d.format.r = c.read32(address + kImageRedMask);
        d.format.g = c.read32(address + kImageGreenMask);
        d.format.b = c.read32(address + kImageBlueMask);
        d.format.a = c.read32(address + kImageAlphaMask);
        d.format.flags = dx::kPfRgb | (d.format.a ? uint32_t(dx::kPfAlphaPixels) : 0u);
    }
    d.format.bits = depth;
    const bool known = indexed ? depth == 8 : depth == 8 || depth == 16 || depth == 24 || depth == 32;
    if (!known || d.width <= 0 || d.height <= 0 || d.width > 4096 || d.height > 4096 ||
        d.pitch < int(d.format.rowBytes(d.width)) || d.pitch > 65536 || !c.valid(d.memory, d.size()))
        return kRmErrBadValue;
    surface = std::make_shared<dx::Surface>();
    surface->s = &s->dx;
    surface->d = d;
    surface->ownsMemory = false;
    s->dx.surfaces.push_back(surface.get());
    image = address;
    if (indexed) {
        surface->palette = std::make_shared<dx::Palette>();
        surface->palette->s = &s->dx;
        readPalette(c);
    }
    _levels.reset();
    return kRmOk;
}

void Texture::readPalette(Cpu &c) {
    if (!image || !surface || !surface->palette)
        return;
    const uint32_t entries = c.read32(image + kImagePalette);
    const uint32_t count = std::min(c.read32(image + kImagePaletteSize), 256u);
    if (!c.valid(entries, count * 4))
        return;
    for (uint32_t i = 0; i < count; ++i)
        surface->palette->argb[i] = surface->palette->fromEntry(c.read32(entries + 4 * i));
}

uint32_t Texture::initFromFile(Cpu &c, const std::vector<uint8_t> &bytes, bool inverted) {
    image::Bitmap picture;
    const bool ppm = bytes.size() > 2 && bytes[0] == 'P' && bytes[1] == '6';
    const bool bmp = bytes.size() > 2 && bytes[0] == 'B' && bytes[1] == 'M';
    if (ppm   ? !decodePpm(bytes, picture)
        : bmp ? bool(image::decodeBmp(bytes, picture))
              : bool(image::decodeDib(bytes.data(), bytes.size(), picture)))
        return kRmErrBadFile;
    const Surface &from = picture.surface;
    const uint32_t pitch = (uint32_t(from.w) * (picture.indexed() ? 1 : 4) + 3) & ~3u;
    const uint32_t colorCount = picture.indexed() ? 256 : 0;
    Win32Process &process = s->process;
    const uint32_t address = process.memory().alloc(kImageSize + colorCount * 4 + pitch * uint32_t(from.h));
    if (!address)
        return kEOutOfMemory;
    _imageMemory = std::shared_ptr<void>(nullptr, [&process, address](void *) { process.memory().free(address); });
    const uint32_t colorsAt = address + kImageSize;
    const uint32_t pixelsAt = colorsAt + colorCount * 4;
    std::memset(c.memory().data() + address, 0, kImageSize);
    c.write32(address + kImageWidth, uint32_t(from.w));
    c.write32(address + kImageHeight, uint32_t(from.h));
    c.write32(address + kImageAspectX, 1);
    c.write32(address + kImageAspectY, 1);
    c.write32(address + kImageDepth, picture.indexed() ? 8 : 32);
    c.write32(address + kImageRgb, !picture.indexed());
    c.write32(address + kImageBytesPerLine, pitch);
    c.write32(address + kImageBuffer1, pixelsAt);
    // For indices, the masks are of the palette's bits.
    c.write32(address + kImageRedMask, 0xff);
    c.write32(address + kImageGreenMask, picture.indexed() ? 0xff : 0xff00);
    c.write32(address + kImageBlueMask, picture.indexed() ? 0xff : 0xff0000);
    if (picture.indexed()) {
        c.write32(address + kImagePaletteSize, colorCount);
        c.write32(address + kImagePalette, colorsAt);
        for (uint32_t i = 0; i < colorCount; ++i) {
            uint8_t r;
            uint8_t g;
            uint8_t b;
            picture.palette.getColor(int(i), r, g, b);
            c.write32(colorsAt + 4 * i, uint32_t(r) | uint32_t(g) << 8 | uint32_t(b) << 16);
        }
    }
    for (int y = 0; y < from.h; ++y)
        std::memcpy(c.memory().data() + pixelsAt + pitch * uint32_t(inverted ? from.h - 1 - y : y), from.row(y),
                    size_t(from.w) * (picture.indexed() ? 1 : 4));
    return initFromImage(c, address);
}

uint32_t Texture::initFromName(Cpu &c, const std::string &name, bool inverted) {
    const auto bytes = s->readFile(name);
    return bytes ? initFromFile(c, *bytes, inverted) : kRmErrFileNotFound;
}

uint32_t Texture::initFromResource(Cpu &c, uint32_t handle, bool inverted) {
    const auto [address, size] = s->process.resource(handle);
    const auto bytes = s->readMemory(address, size);
    return bytes ? initFromFile(c, *bytes, inverted) : kRmErrNotFound;
}

uint32_t Texture::initFromResource(Cpu &c, uint32_t module, uint32_t resource, uint32_t type) {
    const auto [address, size] = s->process.resource(module, type, resource);
    const auto bytes = s->readMemory(address, size);
    return bytes ? initFromFile(c, *bytes, false) : kRmErrNotFound;
}

// The surface's pixels, again, with a mip chain of its own: the program's
// surface isn't given levels it didn't ask DirectDraw for.
void Texture::makeLevels() {
    if (!surface || surface->d.format.compressed())
        return;
    s->dx.finishDrawsFor(surface.get(), nullptr);
    auto top = std::make_shared<dx::Surface>();
    top->s = &s->dx;
    top->d = surface->d;
    top->ownsMemory = false;
    top->palette = surface->palette;
    top->original = surface;
    surface->duplicates.push_back(top);
    s->dx.surfaces.push_back(top.get());
    dx::PixelFormat format = dx::rgbFormat(32);
    if (surface->d.format.a) {
        format.flags |= dx::kPfAlphaPixels;
        format.a = 0xff000000;
    }
    int width = surface->d.width;
    int height = surface->d.height;
    std::vector<uint32_t> above(size_t(width) * size_t(height));
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            above[size_t(y) * size_t(width) + size_t(x)] = surface->argb(x, y);
    for (dx::Surface *last = top.get(); width > 1 || height > 1;) {
        const int w = std::max(width / 2, 1);
        const int h = std::max(height / 2, 1);
        const auto level = s->dx.makeSurface(
            w, h, format, {dx::kCapsTexture | dx::kCapsMipMap | dx::kCapsSystemMemory, dx::kCaps2MipMapSubLevel, 0, 0});
        if (!level)
            break;
        std::vector<uint32_t> pixels(size_t(w) * size_t(h));
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                uint32_t mixed = 0;
                for (uint32_t shift = 0; shift < 32; shift += 8) {
                    uint32_t sum = 2;
                    for (int k = 0; k < 4; ++k) {
                        const int fromX = std::min(x * 2 + (k & 1), width - 1);
                        const int fromY = std::min(y * 2 + (k >> 1), height - 1);
                        sum += (above[size_t(fromY) * size_t(width) + size_t(fromX)] >> shift) & 0xff;
                    }
                    mixed |= sum / 4 << shift;
                }
                pixels[size_t(y) * size_t(w) + size_t(x)] = mixed;
                level->setPixel(x, y, format.fromArgb(mixed));
            }
        last->attached.push_back(level);
        last = level.get();
        above = std::move(pixels);
        width = w;
        height = h;
    }
    _levels = top;
}

const ComInterface *Texture::query(const std::string &iid) {
    if (iid == s->interfaces.texture2.iid)
        return &s->interfaces.texture2;
    if (iid == s->interfaces.texture.iid || iid == kIidVisual || iid == kIidObject)
        return &s->interfaces.texture;
    return nullptr;
}

std::optional<uint32_t> Texture::method(std::string_view m, const ComInterface &iface, Cpu &c) {
    // The first interface's rows are bottom to top, as the documentation of the second says.
    const bool inverted = &iface == &s->interfaces.texture;
    if (m == "InitFromFile")
        return initFromName(c, c.arg(1) ? c.string(c.arg(1)) : "", inverted);
    if (m == "InitFromImage")
        return initFromImage(c, c.arg(1));
    if (m == "InitFromResource")
        return initFromResource(c, c.arg(1), inverted);
    if (m == "InitFromResource2") // (module, name, type)
        return initFromResource(c, c.arg(1), c.arg(2), c.arg(3));
    if (m == "GenerateMIPMap") { // (flags, 0)
        makeLevels();
        return kRmOk;
    }
    if (m == "InitFromSurface") {
        surface = s->dx.com.shared<dx::Surface>(c.arg(1));
        image = 0;
        _levels.reset();
        return surface ? kRmOk : kRmErrBadValue;
    }
    if (m == "Changed") { // (pixels changed, palette changed)
        if (c.arg(2))
            readPalette(c);
        if (surface)
            surface->touched();
        if (_levels)
            makeLevels();
        return kRmOk;
    }
    if (m == "SetColors" || m == "SetShades" || m == "SetDecalScale" || m == "SetDecalTransparency" ||
        m == "SetDecalTransparentColor") {
        (m == "SetColors"              ? colors
         : m == "SetShades"            ? shades
         : m == "SetDecalScale"        ? decalScale
         : m == "SetDecalTransparency" ? decalTransparency
                                       : decalTransparentColor) = c.arg(1);
        return kRmOk;
    }
    if (m == "GetColors" || m == "GetShades" || m == "GetDecalScale" || m == "GetDecalTransparency" ||
        m == "GetDecalTransparentColor")
        return m == "GetColors"              ? colors
               : m == "GetShades"            ? shades
               : m == "GetDecalScale"        ? decalScale
               : m == "GetDecalTransparency" ? decalTransparency
                                             : decalTransparentColor;
    if (m == "SetDecalSize" || m == "SetDecalOrigin") { // (width or x, height or y), D3DVALUEs or longs
        if (m == "SetDecalSize") {
            decalWidth = asFloat(c.arg(1));
            decalHeight = asFloat(c.arg(2));
        } else {
            decalOriginX = int32_t(c.arg(1));
            decalOriginY = int32_t(c.arg(2));
        }
        return kRmOk;
    }
    if (m == "GetDecalSize" || m == "GetDecalOrigin") { // (D3DVALUE* or LONG* each)
        const bool size = m == "GetDecalSize";
        if (c.valid(c.arg(1), 4))
            c.write32(c.arg(1), size ? bits(decalWidth) : uint32_t(decalOriginX));
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), size ? bits(decalHeight) : uint32_t(decalOriginY));
        return kRmOk;
    }
    if (m == "GetImage")
        return image;
    return std::nullopt;
}

} // namespace reluva::x86::rm
