// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Rectangles of pixels: unpacked, transferred, drawn, read, copied and
// accumulated, by the OpenGL 1.1 specification's sections 3.6, 3.7, 4.2.4
// and 4.3.

#include "emulation/x86/opengl/context.h"
#include "emulation/x86/opengl/gl_memory.h"
#include "emulation/x86/opengl/gl_words.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace reluva::x86::gl {

using dx::ClipVertex;

namespace {

// Several components in one number: their widths, the first in its highest
// bits, or in its lowest with `reversed`.
struct PackedType {
    uint32_t type;
    uint32_t bytes;
    int components;
    std::array<uint8_t, 4> bits;
    bool reversed = false;
};
constexpr PackedType kPackedTypes[] = {
    {kUnsignedByte332, 1, 3, {3, 3, 2, 0}},
    {kUnsignedShort4444, 2, 4, {4, 4, 4, 4}},
    {kUnsignedShort5551, 2, 4, {5, 5, 5, 1}},
    {kUnsignedInt8888, 4, 4, {8, 8, 8, 8}},
    {kUnsignedInt1010102, 4, 4, {10, 10, 10, 2}},
    {kUnsignedByte233Rev, 1, 3, {3, 3, 2, 0}, true},
    {kUnsignedShort565, 2, 3, {5, 6, 5, 0}},
    {kUnsignedShort565Rev, 2, 3, {5, 6, 5, 0}, true},
    {kUnsignedShort4444Rev, 2, 4, {4, 4, 4, 4}, true},
    {kUnsignedShort1555Rev, 2, 4, {5, 5, 5, 1}, true},
    {kUnsignedInt8888Rev, 4, 4, {8, 8, 8, 8}, true},
    {kUnsignedInt2101010Rev, 4, 4, {10, 10, 10, 2}, true},
};
const PackedType *packedType(uint32_t type) {
    for (const PackedType &p : kPackedTypes)
        if (p.type == type)
            return &p;
    return nullptr;
}
// Where component `i` of one is.
uint32_t shiftOf(const PackedType &p, int i) {
    uint32_t before = 0;
    for (int k = 0; k < i; ++k)
        before += p.bits[size_t(k)];
    return p.reversed ? before : p.bytes * 8 - before - p.bits[size_t(i)];
}

int componentsOf(uint32_t format) {
    switch (format) {
    case kColorIndex:
    case kStencilIndex:
    case kDepthComponent:
    case kRed:
    case kGreen:
    case kBlue:
    case kAlpha:
    case kLuminance:
        return 1;
    case kLuminanceAlpha:
        return 2;
    case kRgb:
    case kBgr:
        return 3;
    case kRgba:
    case kBgra:
    case kAbgr:
        return 4;
    default:
        return 0;
    }
}

// Which of red, green, blue and alpha each component of a format is.
std::array<int, 4> orderOf(uint32_t format) {
    switch (format) {
    case kGreen:
        return {1, 0, 0, 0};
    case kBlue:
        return {2, 0, 0, 0};
    case kAlpha:
        return {3, 0, 0, 0};
    case kLuminanceAlpha:
        return {0, 3, 0, 0};
    case kBgr:
    case kBgra:
        return {2, 1, 0, 3};
    case kAbgr:
        return {3, 2, 1, 0};
    default:
        return {0, 1, 2, 3};
    }
}

double numberAt(uint32_t type, const uint8_t *p) {
    const auto as = [p](auto v) {
        std::memcpy(&v, p, sizeof v);
        return double(v);
    };
    switch (type) {
    case kByte:
        return as(int8_t{});
    case kUnsignedByte:
        return as(uint8_t{});
    case kShort:
        return as(int16_t{});
    case kUnsignedShort:
        return as(uint16_t{});
    case kInt:
        return as(int32_t{});
    case kUnsignedInt:
        return as(uint32_t{});
    default:
        return as(float{});
    }
}

// The other way: a number held to what the type can be.
void putNumber(uint32_t type, double value, uint8_t *p) {
    const auto put = [&](auto kind) {
        using T = decltype(kind);
        if constexpr (std::is_integral_v<T>)
            kind = T(std::clamp(std::round(value), double(std::numeric_limits<T>::min()),
                                double(std::numeric_limits<T>::max())));
        else
            kind = T(value);
        std::memcpy(p, &kind, sizeof kind);
    };
    switch (type) {
    case kByte:
        return put(int8_t{});
    case kUnsignedByte:
        return put(uint8_t{});
    case kShort:
        return put(int16_t{});
    case kUnsignedShort:
        return put(uint16_t{});
    case kInt:
        return put(int32_t{});
    case kUnsignedInt:
        return put(uint32_t{});
    default:
        return put(float{});
    }
}

// fractionOf's other way.
double wholeOf(uint32_t type, double fraction) {
    switch (type) {
    case kByte:
        return (fraction * 255 - 1) / 2;
    case kUnsignedByte:
        return fraction * 255;
    case kShort:
        return (fraction * 65535 - 1) / 2;
    case kUnsignedShort:
        return fraction * 65535;
    case kInt:
        return (fraction * 4294967295.0 - 1) / 2;
    case kUnsignedInt:
        return fraction * 4294967295.0;
    default:
        return fraction;
    }
}

const uint8_t *bytesOf(std::span<const uint32_t> pixels) {
    return reinterpret_cast<const uint8_t *>(pixels.data() + 1);
}

uint32_t argbOf(const Color &c) {
    const auto byte = [](float v) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f); };
    return byte(c.a) << 24 | byte(c.r) << 16 | byte(c.g) << 8 | byte(c.b);
}
Color colorOf(uint32_t argb) {
    const auto part = [argb](int shift) { return float(argb >> shift & 0xff) / 255; };
    return {part(16), part(8), part(0), part(24)};
}

} // namespace

PixelLayout pixelLayout(uint32_t format, uint32_t type, int width) {
    PixelLayout l;
    const int components = componentsOf(format);
    if (!components)
        return l;
    if (type == kBitmap) {
        if (format != kColorIndex && format != kStencilIndex)
            return l;
        l.components = 1;
        l.rowBytes = uint32_t(width + 7) / 8;
        return l;
    }
    if (const PackedType *p = packedType(type)) {
        if (components != p->components)
            return l;
        l.groupBytes = p->bytes;
    } else if (typeSize(type) && type != kDouble) {
        l.groupBytes = uint32_t(components) * typeSize(type);
    } else {
        return l;
    }
    l.components = components;
    l.rowBytes = l.groupBytes * uint32_t(width);
    return l;
}

std::vector<double> readComponents(std::span<const uint32_t> pixels, int width, int height, uint32_t format,
                                   uint32_t type) {
    const PixelLayout l = pixelLayout(format, type, width);
    const auto each = size_t(l.components);
    std::vector<double> out(size_t(width) * size_t(height) * each);
    if (size_t(l.rowBytes) * size_t(height) > pixels[0])
        return out;
    const uint8_t *p = bytesOf(pixels);
    const PackedType *packed = packedType(type);
    const bool index = format == kColorIndex || format == kStencilIndex;
    for (size_t i = 0; i < out.size(); ++i) {
        const size_t pixel = i / each;
        const size_t part = i % each;
        if (type == kBitmap) {
            const size_t x = pixel % size_t(width);
            out[i] = p[pixel / size_t(width) * l.rowBytes + x / 8] >> (7 - x % 8) & 1;
            continue;
        }
        const uint8_t *group = p + pixel * l.groupBytes;
        if (packed) {
            uint32_t whole = 0;
            std::memcpy(&whole, group, packed->bytes);
            const uint32_t most = (1u << packed->bits[part]) - 1;
            out[i] = double(whole >> shiftOf(*packed, int(part)) & most) / most;
            continue;
        }
        const double v = numberAt(type, group + part * typeSize(type));
        out[i] = index ? v : fractionOf(type, v);
    }
    return out;
}

std::vector<uint8_t> writeComponents(const std::vector<double> &components, int width, int height, uint32_t format,
                                     uint32_t type) {
    const PixelLayout l = pixelLayout(format, type, width);
    const auto each = size_t(l.components);
    std::vector<uint8_t> out(size_t(l.rowBytes) * size_t(height));
    const PackedType *packed = packedType(type);
    const bool index = format == kColorIndex || format == kStencilIndex;
    for (size_t pixel = 0; pixel < size_t(width) * size_t(height); ++pixel) {
        const double *from = &components[pixel * each];
        if (type == kBitmap) {
            const size_t x = pixel % size_t(width);
            if (*from >= 0.5)
                out[pixel / size_t(width) * l.rowBytes + x / 8] |= uint8_t(0x80 >> x % 8);
            continue;
        }
        uint8_t *group = out.data() + pixel * l.groupBytes;
        uint32_t whole = 0;
        for (size_t i = 0; i < each; ++i) {
            if (packed)
                whole |= uint32_t(std::clamp(from[i], 0.0, 1.0) * ((1 << packed->bits[i]) - 1) + 0.5)
                         << shiftOf(*packed, int(i));
            else
                putNumber(type, index ? from[i] : wholeOf(type, from[i]), group + i * typeSize(type));
        }
        if (packed)
            std::memcpy(group, &whole, packed->bytes);
    }
    return out;
}

std::vector<double> Context::unpackSingles(std::span<const uint32_t> pixels, int width, int height,
                                           uint32_t type) const {
    std::vector<double> out(size_t(width) * size_t(height));
    const uint8_t *p = bytesOf(pixels);
    const PixelLayout l = pixelLayout(kColorIndex, type, width);
    if (size_t(l.rowBytes) * size_t(height) > pixels[0])
        return out;
    for (size_t i = 0; i < out.size(); ++i) {
        if (type != kBitmap) {
            out[i] = numberAt(type, p + i * l.groupBytes);
            continue;
        }
        const size_t x = i % size_t(width);
        out[i] = p[i / size_t(width) * l.rowBytes + x / 8] >> (7 - x % 8) & 1;
    }
    return out;
}

// Groups to colours, through glPixelTransfer's scales, biases and maps.
std::vector<Color> Context::unpackColors(std::span<const uint32_t> pixels, int width, int height, uint32_t format,
                                         uint32_t type) const {
    std::vector<Color> out(size_t(width) * size_t(height));
    const Attributes::PixelMode &t = state.pixel;
    const auto lookUp = [&](uint32_t map, double at) {
        const std::vector<float> &m = pixelMaps[map - kPixelMapIToI];
        return m.empty() ? 0.0f : m[size_t(std::clamp(at, 0.0, double(m.size() - 1)))];
    };
    if (format == kColorIndex) {
        const std::vector<double> indices = unpackSingles(pixels, width, height, type);
        for (size_t i = 0; i < out.size(); ++i) {
            const double v = std::ldexp(indices[i], t.indexShift) + t.indexOffset;
            // An index past a map's end goes round: the maps are powers of two.
            const auto round = [&](uint32_t map) {
                const size_t size = std::max(pixelMaps[map - kPixelMapIToI].size(), size_t(1));
                return lookUp(map, double(uint32_t(int64_t(v)) & (size - 1)));
            };
            out[i] = {round(kPixelMapIToR), round(kPixelMapIToG), round(kPixelMapIToB), round(kPixelMapIToA)};
        }
        return out;
    }
    const PixelLayout l = pixelLayout(format, type, width);
    if (size_t(l.rowBytes) * size_t(height) > pixels[0])
        return out;
    const PackedType *packed = packedType(type);
    const std::array<int, 4> order = orderOf(format);
    const uint32_t each = packed ? 0 : typeSize(type);
    const uint8_t *p = bytesOf(pixels);
    for (Color &color : out) {
        std::array<float, 4> c{0, 0, 0, 1};
        uint32_t whole = 0;
        if (packed)
            std::memcpy(&whole, p, packed->bytes);
        for (int i = 0; i < l.components; ++i) {
            const auto at = size_t(i);
            const uint32_t most = packed ? (1u << packed->bits[at]) - 1 : 0;
            c[size_t(order[at])] = packed ? float(whole >> shiftOf(*packed, i) & most) / float(most)
                                          : float(fractionOf(type, numberAt(type, p + at * each)));
        }
        p += l.groupBytes;
        if (format == kLuminance || format == kLuminanceAlpha)
            c[1] = c[2] = c[0];
        for (size_t i = 0; i < 4; ++i) {
            c[i] = std::clamp(c[i] * t.scale[i] + t.bias[i], 0.0f, 1.0f);
            if (t.mapColor) {
                const uint32_t map = kPixelMapRToR + uint32_t(i);
                c[i] = lookUp(map, std::round(double(c[i]) * double(pixelMaps[map - kPixelMapIToI].size() - 1)));
            }
        }
        color = {c[0], c[1], c[2], c[3]};
    }
    return out;
}

std::vector<uint32_t> Context::unpackArgb(std::span<const uint32_t> pixels, int width, int height, uint32_t format,
                                          uint32_t type) const {
    const Attributes::PixelMode &t = state.pixel;
    const bool plain = !t.mapColor && t.scale == std::array<float, 4>{1, 1, 1, 1} && t.bias == std::array<float, 4>{};
    const PixelLayout l = pixelLayout(format, type, width);
    std::vector<uint32_t> out(size_t(width) * size_t(height));
    // Bytes, the commonest by far, as they are.
    if (plain && type == kUnsignedByte && format != kColorIndex && size_t(l.rowBytes) * size_t(height) <= pixels[0]) {
        const std::array<int, 4> order = orderOf(format);
        const bool grey = format == kLuminance || format == kLuminanceAlpha;
        constexpr int kShift[4] = {16, 8, 0, 24};
        const uint8_t *p = bytesOf(pixels);
        const uint32_t start = l.components < 4 ? 0xff000000u : 0;
        for (uint32_t &v : out) {
            v = start;
            for (int i = 0; i < l.components; ++i) {
                const int to = order[size_t(i)];
                if (to == 3)
                    v &= 0xffffffu;
                v |= uint32_t(*p++) << kShift[to];
            }
            if (grey)
                v |= (v >> 16 & 0xff) * 0x0101u;
        }
        return out;
    }
    const std::vector<Color> colors = unpackColors(pixels, width, height, format, type);
    std::transform(colors.begin(), colors.end(), out.begin(), argbOf);
    return out;
}

// Drawn.

// The raster position as a vertex on the screen.
ClipVertex Context::rasterVertex() const {
    const Attributes::Current &now = state.current;
    ClipVertex v{};
    v.x = now.raster[0] - 0.5f;
    v.y = float(_drawable->height) - now.raster[1] - 0.5f;
    v.z = now.raster[2];
    v.w = now.raster[3] != 0 ? 1 / now.raster[3] : 1;
    v.diffuse = now.rasterColor;
    v.specular.a = 1;
    if (on(Cap::kFog) && !_distanceIsW)
        v.specular.a = fogAt(now.rasterDistance);
    for (size_t i = 0; i < size_t(kUnits); ++i) {
        const Vector &t = now.rasterTex[size_t(_stageUnits[i])];
        const float q = t[3] != 0 ? t[3] : 1;
        v.tex[i][0] = t[0] / q, v.tex[i][1] = t[1] / q;
    }
    return v;
}

void Context::drawPixels(int width, int height, uint32_t format, uint32_t type, std::span<const uint32_t> pixels) {
    if (!pixelLayout(format, type, width).components)
        return error(kInvalidEnum);
    if (!_drawable || !state.current.rasterValid)
        return;
    if (_renderMode != kRender) {
        if (_renderMode == kFeedback)
            feed(float(kDrawPixelToken)), feedVertex(rasterVertex());
        return;
    }
    if (!width || !height || !pixels[0])
        return;
    if (format == kStencilIndex)
        return placeStencil(width, height, unpackSingles(pixels, width, height, type));
    if (format != kDepthComponent)
        return placePixels(width, height, unpackArgb(pixels, width, height, format, type));
    std::vector<double> depths = unpackSingles(pixels, width, height, type);
    for (double &d : depths)
        d = fractionOf(type, d);
    placeDepths(width, height, depths);
}

// As a rectangle with the picture on it, so it goes through the rest of the
// pixels' way like anything drawn.
void Context::placePixels(int width, int height, std::vector<uint32_t> argb) {
    auto picture = std::make_shared<dx::DecodedTexture>();
    picture->levels.push_back({width, height, std::move(argb), {}});
    picture->versions.push_back(nextTextureVersion());
    dx::Draw d = makeDraw(true, picture);
    const float across = float(width) * state.pixel.zoomX;
    const float up = float(height) * state.pixel.zoomY;
    ClipVertex corner[4];
    for (size_t i = 0; i < 4; ++i) {
        const bool right = i == 1 || i == 2;
        const bool top = i >= 2;
        ClipVertex &v = corner[i] = rasterVertex();
        for (size_t u = size_t(kUnits); u > 0; --u) // the picture's stage comes first
            v.tex[u][0] = v.tex[u - 1][0], v.tex[u][1] = v.tex[u - 1][1];
        v.x += right ? across : 0;
        v.y -= top ? up : 0;
        v.tex[0][0] = right ? 1 : 0;
        v.tex[0][1] = top ? 1 : 0;
    }
    submit(d, {{corner[0], corner[1], corner[2]}, {corner[0], corner[2], corner[3]}});
}

void Context::placeDepths(int width, int height, const std::vector<double> &depths) {
    dx::Draw d = makeDraw(true);
    std::vector<std::array<ClipVertex, 3>> triangles;
    const Attributes::PixelMode &p = state.pixel;
    const ClipVertex from = rasterVertex();
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const double depth = depths[size_t(y) * size_t(width) + size_t(x)];
            ClipVertex v = from;
            v.z = std::clamp(float(depth) * p.depthScale + p.depthBias, 0.0f, 1.0f);
            v.x += float(x) * p.zoomX;
            v.y -= float(y) * p.zoomY;
            rectangle(v, p.zoomX, -p.zoomY, triangles);
        }
    submit(d, std::move(triangles));
}

// Straight into the buffer: only the scissor and the mask are asked.
void Context::placeStencil(int width, int height, const std::vector<double> &values) {
    finish();
    const dx::Viewport box = makeDraw(false).viewport;
    const uint32_t mask = state.stencil.write & 0xff;
    const Attributes::PixelMode &p = state.pixel;
    dx::Surface &depth = *_drawable->depth;
    const uint32_t field = depth.d.format.stencilMask();
    const int shift = std::countr_zero(field);
    const auto size = [](float zoom) { return std::max(int(std::ceil(std::fabs(zoom))), 1); };
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            double value = std::ldexp(values[size_t(y) * size_t(width) + size_t(x)], p.indexShift) + p.indexOffset;
            const std::vector<float> &map = pixelMaps[kPixelMapSToS - kPixelMapIToI];
            if (p.mapStencil && !map.empty())
                value = double(map[size_t(uint32_t(int64_t(value))) & (map.size() - 1)]);
            const uint32_t v = uint32_t(int64_t(value)) & 0xff;
            const int left = int(std::floor(state.current.raster[0] + float(x) * p.zoomX));
            const int low = int(std::floor(state.current.raster[1] + float(y) * p.zoomY));
            for (int dy = 0; dy < size(p.zoomY); ++dy)
                for (int dx = 0; dx < size(p.zoomX); ++dx) {
                    const int px = left + dx;
                    const int py = _drawable->height - 1 - low - dy;
                    if (px < box.x || py < box.y || px >= box.x + box.width || py >= box.y + box.height)
                        continue;
                    const uint32_t old = depth.pixel(px, py);
                    depth.setPixel(px, py, (old & ~(mask << shift)) | (v & mask) << shift);
                }
        }
    depth.touched();
}

void Context::copyPixels(int x, int y, int width, int height, uint32_t type) {
    if (type < kColor || type > kStencil)
        return error(kInvalidEnum);
    if (!_drawable || !state.current.rasterValid)
        return;
    if (_renderMode != kRender) {
        if (_renderMode == kFeedback)
            feed(float(kCopyPixelToken)), feedVertex(rasterVertex());
        return;
    }
    if (!width || !height)
        return;
    if (type == kColor) {
        std::vector<uint32_t> argb = readColors(x, y, width, height);
        std::vector<uint32_t> words{uint32_t(argb.size() * 4)};
        words.insert(words.end(), argb.begin(), argb.end());
        return placePixels(width, height, unpackArgb(words, width, height, kBgra, kUnsignedByte));
    }
    const std::vector<uint32_t> words = readDepthWords(x, y, width, height);
    const uint32_t stencil = _drawable->depth->d.format.stencilMask();
    const uint32_t depth = _drawable->depth->d.format.g;
    std::vector<double> values(words.size());
    for (size_t i = 0; i < words.size(); ++i)
        values[i] = type == kStencil ? double((words[i] & stencil) >> std::countr_zero(stencil))
                                     : double((words[i] & depth) >> std::countr_zero(depth)) /
                                           double(depth >> std::countr_zero(depth));
    if (type == kStencil)
        placeStencil(width, height, values);
    else
        placeDepths(width, height, values);
}

// width, height, origin x and y, move x and y, pixels
void Context::bitmap(std::span<const uint32_t> w) {
    const int width = int(w[0]);
    const int height = int(w[1]);
    if (width < 0 || height < 0)
        return error(kInvalidValue);
    Attributes::Current &now = state.current;
    if (!_drawable || !now.rasterValid)
        return;
    const auto pixels = w.subspan(6);
    if (_renderMode == kFeedback) {
        feed(float(kBitmapToken));
        feedVertex(rasterVertex());
    } else if (_renderMode == kRender && width && height && pixels[0]) {
        const dx::Draw d = makeDraw(true);
        const std::vector<double> bits = unpackSingles(pixels, width, height, gl::kBitmap);
        std::vector<std::array<ClipVertex, 3>> triangles;
        const ClipVertex at = rasterVertex();
        const float left = std::floor(now.raster[0] - asFloat(w[2])) - 0.5f;
        const float low = float(_drawable->height) - std::floor(now.raster[1] - asFloat(w[3])) - 0.5f;
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width;) {
                const auto set = [&](int i) { return bits[size_t(y) * size_t(width) + size_t(i)] != 0; };
                int end = x + 1;
                while (end < width && set(end) == set(x))
                    ++end;
                if (set(x)) {
                    ClipVertex v = at;
                    v.x = left + float(x);
                    v.y = low - float(y) - 1;
                    rectangle(v, float(end - x), 1, triangles);
                }
                x = end;
            }
        submit(d, std::move(triangles));
    }
    now.raster[0] += asFloat(w[4]);
    now.raster[1] += asFloat(w[5]);
}

// Read.

std::shared_ptr<dx::Surface> Context::readSurface() {
    const uint32_t b = state.pixel.readBuffer;
    return surface(b != kBack && b != kBackLeft);
}

std::vector<uint32_t> Context::readColors(int x, int y, int width, int height) {
    finish();
    std::vector<uint32_t> out(size_t(width) * size_t(height));
    const auto from = readSurface();
    if (!from)
        return out;
    for (int row = 0; row < height; ++row) {
        const int sy = from->d.height - 1 - (y + row);
        if (sy < 0 || sy >= from->d.height)
            continue;
        for (int i = std::max(0, -x); i < width && x + i < from->d.width; ++i)
            out[size_t(row) * size_t(width) + size_t(i)] = 0xff000000u | from->argb(x + i, sy);
    }
    return out;
}

std::vector<uint32_t> Context::readDepthWords(int x, int y, int width, int height) {
    finish();
    std::vector<uint32_t> out(size_t(width) * size_t(height));
    const dx::Surface &from = *_drawable->depth;
    for (int row = 0; row < height; ++row) {
        const int sy = from.d.height - 1 - (y + row);
        if (sy < 0 || sy >= from.d.height)
            continue;
        for (int i = std::max(0, -x); i < width && x + i < from.d.width; ++i)
            out[size_t(row) * size_t(width) + size_t(i)] = from.pixel(x + i, sy);
    }
    return out;
}

std::vector<uint8_t> Context::packPixels(const std::vector<uint32_t> &argb, int width, int height, uint32_t format,
                                         uint32_t type) const {
    const PixelLayout l = pixelLayout(format, type, width);
    std::vector<uint8_t> out(size_t(l.rowBytes) * size_t(height));
    const PackedType *packed = packedType(type);
    const std::array<int, 4> order = orderOf(format);
    const uint32_t each = packed ? 0 : typeSize(type);
    uint8_t *p = out.data();
    for (const uint32_t v : argb) {
        const Color color = colorOf(v);
        std::array<float, 4> c{color.r, color.g, color.b, color.a};
        if (format == kLuminance || format == kLuminanceAlpha)
            c[0] = std::min(c[0] + c[1] + c[2], 1.0f);
        uint32_t whole = 0;
        for (int i = 0; i < l.components; ++i) {
            const auto at = size_t(i);
            const double part = double(c[size_t(order[at])]);
            if (packed)
                whole |= uint32_t(part * ((1 << packed->bits[at]) - 1) + 0.5) << shiftOf(*packed, i);
            else
                putNumber(type, wholeOf(type, part), p + at * each);
        }
        if (packed)
            std::memcpy(p, &whole, packed->bytes);
        p += l.groupBytes;
    }
    return out;
}

std::vector<uint8_t> Context::readPixels(int x, int y, int width, int height, uint32_t format, uint32_t type) {
    if (!_drawable)
        return {};
    if (format != kDepthComponent && format != kStencilIndex) {
        std::vector<uint32_t> argb = readColors(x, y, width, height);
        // Through glPixelTransfer's too, as they come.
        std::vector<uint32_t> words{uint32_t(argb.size() * 4)};
        words.insert(words.end(), argb.begin(), argb.end());
        return packPixels(unpackArgb(words, width, height, kBgra, kUnsignedByte), width, height, format, type);
    }
    const std::vector<uint32_t> values = readDepthWords(x, y, width, height);
    const PixelLayout l = pixelLayout(format, type, width);
    std::vector<uint8_t> out(size_t(l.rowBytes) * size_t(height));
    const bool stencil = format == kStencilIndex;
    const uint32_t mask = stencil ? _drawable->depth->d.format.stencilMask() : _drawable->depth->d.format.g;
    const int shift = std::countr_zero(mask);
    const Attributes::PixelMode &t = state.pixel;
    for (size_t i = 0; i < values.size(); ++i) {
        const uint32_t v = (values[i] & mask) >> shift;
        if (type == gl::kBitmap) {
            const size_t bit = i % size_t(width);
            if (v & 1)
                out[i / size_t(width) * l.rowBytes + bit / 8] |= uint8_t(0x80 >> bit % 8);
            continue;
        }
        const double depth =
            std::clamp(double(v) / double(mask >> shift) * double(t.depthScale) + double(t.depthBias), 0.0, 1.0);
        putNumber(type, stencil ? std::ldexp(double(v), t.indexShift) + t.indexOffset : wholeOf(type, depth),
                  &out[i * l.groupBytes]);
    }
    return out;
}

// The accumulation buffer, whose rows are from the top, as a surface's.
void Context::accumulate(uint32_t op, float value) {
    if (!_drawable)
        return;
    const dx::Draw d = makeDraw(false);
    const dx::Viewport &box = d.viewport;
    const int width = _drawable->width;
    std::vector<float> &accum = _drawable->accum;
    accum.resize(size_t(width) * size_t(_drawable->height) * 4);
    std::vector<uint32_t> colors;
    if (op == gl::kAccum || op == kLoad)
        colors = readColors(0, 0, width, _drawable->height);
    else
        finish();
    const auto to = op == kReturn ? targets() : std::vector<std::shared_ptr<dx::Surface>>();
    for (int y = box.y; y < box.y + box.height; ++y)
        for (int x = box.x; x < box.x + box.width; ++x) {
            float *a = &accum[(size_t(y) * size_t(width) + size_t(x)) * 4];
            if (op == kReturn) {
                const uint32_t argb = argbOf({a[0] * value, a[1] * value, a[2] * value, a[3] * value});
                for (const auto &s : to)
                    s->setPixel(x, y, (s->pixel(x, y) & d.cfg.keep) | (s->d.format.fromArgb(argb) & ~d.cfg.keep));
                continue;
            }
            Color c;
            if (!colors.empty())
                c = colorOf(colors[size_t(_drawable->height - 1 - y) * size_t(width) + size_t(x)]);
            const float in[4] = {c.r, c.g, c.b, c.a};
            for (size_t i = 0; i < 4; ++i)
                a[i] = op == gl::kAccum ? a[i] + in[i] * value
                       : op == kLoad    ? in[i] * value
                       : op == kMult    ? a[i] * value
                                        : a[i] + value;
        }
    for (const auto &s : to)
        s->touched();
}

} // namespace reluva::x86::gl
