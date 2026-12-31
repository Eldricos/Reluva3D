// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Textures: their images, their objects, and how they're put on, by the
// OpenGL 1.1 specification's section 3.8 and the extensions'.

#include "emulation/x86/opengl/context.h"
#include "emulation/x86/opengl/gl_words.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstring>

namespace reluva::x86::gl {

namespace {

// The base format of an internal one; 0 for none.
uint32_t baseOf(uint32_t format) {
    switch (format) {
    case kAlpha:
    case kAlpha4:
    case kAlpha8:
    case kAlpha12:
    case kAlpha16:
    case kCompressedAlpha:
        return kAlpha;
    case 1:
    case kLuminance:
    case kLuminance4:
    case kLuminance8:
    case kLuminance12:
    case kLuminance16:
    case kCompressedLuminance:
        return kLuminance;
    case 2:
    case kLuminanceAlpha:
    case kLuminance4Alpha4:
    case kLuminance6Alpha2:
    case kLuminance8Alpha8:
    case kLuminance12Alpha4:
    case kLuminance12Alpha12:
    case kLuminance16Alpha16:
    case kCompressedLuminanceAlpha:
        return kLuminanceAlpha;
    case kIntensity:
    case kIntensity4:
    case kIntensity8:
    case kIntensity12:
    case kIntensity16:
    case kCompressedIntensity:
        return kIntensity;
    case 3:
    case kRgb:
    case kR3G3B2:
    case kRgb4:
    case kRgb5:
    case kRgb8:
    case kRgb10:
    case kRgb12:
    case kRgb16:
    case kCompressedRgb:
    case kCompressedRgbS3tcDxt1:
        return kRgb;
    case 4:
    case kRgba:
    case kRgba2:
    case kRgba4:
    case kRgb5A1:
    case kRgba8:
    case kRgb10A2:
    case kRgba12:
    case kRgba16:
    case kCompressedRgba:
    case kCompressedRgbaS3tcDxt1:
    case kCompressedRgbaS3tcDxt3:
    case kCompressedRgbaS3tcDxt5:
    case kColorIndex8:
        return kRgba;
    default:
        return 0;
    }
}

// A colour as a texture of a base format has it (the specification's table
// 3.11): red is what a luminance or an intensity is taken from. What the
// format hasn't is what the environment's equations need of it: an alpha of
// 1, or no colour.
uint32_t asBase(uint32_t base, uint32_t argb) {
    const uint32_t red = argb >> 16 & 0xff;
    switch (base) {
    case kAlpha:
        return argb & 0xff000000u;
    case kLuminance:
        return 0xff000000u | red * 0x010101u;
    case kLuminanceAlpha:
        return (argb & 0xff000000u) | red * 0x010101u;
    case kIntensity:
        return red * 0x01010101u;
    case kRgb:
        return argb | 0xff000000u;
    default:
        return argb;
    }
}

bool isPalette(uint32_t internalFormat) {
    return internalFormat == kColorIndex8;
}

// The compressed formats' names as Direct3D has them; 0 for others.
uint32_t blocksOf(uint32_t format) {
    switch (format) {
    case kCompressedRgbS3tcDxt1:
    case kCompressedRgbaS3tcDxt1:
        return dx::kDxt1;
    case kCompressedRgbaS3tcDxt3:
        return dx::kDxt3;
    case kCompressedRgbaS3tcDxt5:
        return dx::kDxt5;
    default:
        return 0;
    }
}

bool sizeFits(int size, int border, int level, int largest) {
    const int inside = size - 2 * border;
    return inside >= 0 && inside <= (largest >> level) && (inside == 0 || std::has_single_bit(unsigned(inside)));
}

} // namespace

uint32_t nextTextureVersion() {
    static std::atomic<uint32_t> version = 0;
    return ++version;
}

std::shared_ptr<Texture> Context::texture(uint32_t name) {
    std::shared_ptr<Texture> &t = shared->textures[name];
    if (!t)
        t = std::make_shared<Texture>();
    return t;
}

uint32_t Context::genTexture() {
    uint32_t name = 1;
    for (const auto &[used, t] : shared->textures) {
        if (used != name)
            break;
        ++name;
    }
    shared->textures[name] = std::make_shared<Texture>();
    return name;
}

void Context::deleteTexture(uint32_t name) {
    const auto found = shared->textures.find(name);
    if (!name || found == shared->textures.end())
        return;
    flush();
    for (Unit &u : state.texture.units) { // one bound goes back to the name 0
        if (u.bound1d == found->second)
            u.bound1d = _noTexture1d, u.name1d = 0;
        if (u.bound2d == found->second)
            u.bound2d = _noTexture2d, u.name2d = 0;
    }
    shared->textures.erase(found);
}

Texture *Context::boundTexture(uint32_t target) {
    Unit &u = state.texture.units[size_t(state.texture.active)];
    if (target == kTexture1d)
        return u.bound1d.get();
    return target == kTexture2d ? u.bound2d.get() : nullptr;
}

void Context::sharedPaletteChanged() {
    flush();
    for (const auto &[name, t] : shared->textures)
        t->changed = t->changed || isPalette(t->levels[0].internalFormat);
    _noTexture2d->changed = true;
}

// Images. A proxy's only says whether it would fit, by its sizes.

TextureImage *Context::imageFor(uint32_t target, int level) {
    if (level < 0 || level >= kTextureLevels) {
        error(kInvalidValue);
        return nullptr;
    }
    if (target == kProxyTexture1d || target == kProxyTexture2d)
        return &proxies[target - kProxyTexture1d][size_t(level)];
    Texture *t = boundTexture(target);
    if (!t) {
        error(kInvalidEnum);
        return nullptr;
    }
    return &t->levels[size_t(level)];
}

// target, level, internal format, width, height, border, format, type, pixels
void Context::setImage(std::span<const uint32_t> w) {
    const uint32_t target = w[0];
    const int level = int(w[1]);
    const uint32_t internal = w[2];
    const int width = int(w[3]);
    const int height = int(w[4]);
    const int border = int(w[5]);
    const bool one = target == kTexture1d || target == kProxyTexture1d;
    const bool proxy = target == kProxyTexture1d || target == kProxyTexture2d;
    TextureImage *image = imageFor(target, level);
    if (!image)
        return;
    const uint32_t base = baseOf(internal);
    const bool fits = (border == 0 || border == 1) && sizeFits(width, border, level, largestTexture()) &&
                      (one || sizeFits(height, border, level, largestTexture()));
    if (!base || !fits) {
        if (proxy)
            *image = TextureImage{0, 0, 0, 0, 0, {}, {}, {}};
        else
            error(kInvalidValue);
        return;
    }
    if (!pixelLayout(w[6], w[7], width).components || w[6] == kStencilIndex || w[6] == kDepthComponent)
        return error(kInvalidEnum);
    TextureImage made;
    made.width = width - 2 * border;
    made.height = one ? 1 : height - 2 * border;
    made.border = border;
    made.internalFormat = internal;
    made.base = base;
    if (proxy) {
        *image = made;
        return;
    }
    // A border isn't kept: its texels are left out, and one asked for beyond
    // the edge is the edge's.
    const auto inside = [&](const auto &all, auto &into) {
        into.resize(size_t(made.width) * size_t(made.height));
        if (all.empty())
            return;
        for (int y = 0; y < made.height; ++y)
            for (int x = 0; x < made.width; ++x)
                into[size_t(y) * size_t(made.width) + size_t(x)] =
                    typename std::remove_reference_t<decltype(into)>::value_type(
                        all[size_t(y + (one ? 0 : border)) * size_t(width) + size_t(x + border)]);
    };
    const auto pixels = w.subspan(8);
    if (isPalette(internal)) {
        if (w[6] != kColorIndex)
            return error(kInvalidOperation);
        inside(pixels[0] ? unpackSingles(pixels, width, height, w[7]) : std::vector<double>(), made.indices);
    } else {
        inside(pixels[0] ? unpackArgb(pixels, width, height, w[6], w[7]) : std::vector<uint32_t>(), made.argb);
        for (uint32_t &p : made.argb)
            p = asBase(base, p);
    }
    *image = std::move(made);
    boundTexture(target)->changed = true;
}

// target, level, x, y, width, height, format, type, pixels
void Context::setSubImage(std::span<const uint32_t> w) {
    const int x = int(w[2]);
    const int y = int(w[3]);
    const int width = int(w[4]);
    const int height = int(w[5]);
    TextureImage *image = imageFor(w[0], int(w[1]));
    if (!image)
        return;
    if (x < 0 || y < 0 || width < 0 || height < 0 || x + width > image->width || y + height > image->height)
        return error(kInvalidValue);
    if (!pixelLayout(w[6], w[7], width).components)
        return error(kInvalidEnum);
    const auto pixels = w.subspan(8);
    if (!pixels[0])
        return;
    const auto place = [&](const auto &from, auto &to, auto as) {
        for (int row = 0; row < height; ++row)
            for (int col = 0; col < width; ++col)
                to[size_t(y + row) * size_t(image->width) + size_t(x + col)] =
                    as(from[size_t(row) * size_t(width) + size_t(col)]);
    };
    image->blocks.clear();
    if (isPalette(image->internalFormat))
        place(unpackSingles(pixels, width, height, w[7]), image->indices, [](double v) { return uint8_t(v); });
    else
        place(unpackArgb(pixels, width, height, w[6], w[7]), image->argb,
              [base = image->base](uint32_t v) { return asBase(base, v); });
    boundTexture(w[0])->changed = true;
}

std::vector<uint32_t> decodeCompressed(uint32_t format, int width, int height, std::span<const uint32_t> blocks) {
    const uint32_t kind = blocksOf(format);
    const uint32_t blockWords = kind == dx::kDxt1 ? 2 : 4;
    if (!kind || width <= 0 || height <= 0)
        return {};
    const size_t across = size_t(width + 3) / 4;
    const size_t count = across * (size_t(height + 3) / 4);
    if (blocks[0] != count * blockWords * 4)
        return {};
    std::vector<uint32_t> argb(size_t(width) * size_t(height));
    for (size_t b = 0; b < count; ++b) {
        uint8_t bytes[16];
        std::memcpy(bytes, &blocks[1 + b * blockWords], size_t(blockWords) * 4);
        uint32_t texels[16];
        dx::decodeBlock(kind, bytes, texels);
        for (size_t i = 0; i < 16; ++i) {
            const size_t x = b % across * 4 + i % 4;
            const size_t y = b / across * 4 + i / 4;
            if (x < size_t(width) && y < size_t(height))
                argb[y * size_t(width) + x] = texels[i];
        }
    }
    return argb;
}

// target, level, internal format, width, height, border, blocks: GL_EXT_texture_compression_s3tc's
void Context::setCompressedImage(std::span<const uint32_t> w) {
    const int width = int(w[3]);
    const int height = int(w[4]);
    TextureImage *image = imageFor(w[0], int(w[1]));
    if (!image)
        return;
    if (!blocksOf(w[2]) || w[0] != kTexture2d)
        return error(kInvalidEnum);
    TextureImage made;
    made.width = width, made.height = height;
    made.internalFormat = w[2];
    made.base = baseOf(w[2]);
    made.argb = decodeCompressed(w[2], width, height, w.subspan(6));
    if (w[5] || !sizeFits(width, 0, int(w[1]), largestTexture()) || !sizeFits(height, 0, int(w[1]), largestTexture()) ||
        made.argb.empty())
        return error(kInvalidValue);
    for (uint32_t &v : made.argb)
        v = asBase(made.base, v);
    const auto *bytes = reinterpret_cast<const uint8_t *>(&w[7]);
    made.blocks.assign(bytes, bytes + w[6]);
    *image = std::move(made);
    boundTexture(w[0])->changed = true;
}

// target, level, internal format, x, y, width, height, border
void Context::copyImage(std::span<const uint32_t> w) {
    if (!_drawable)
        return;
    const int width = int(w[5]);
    const int height = int(w[6]);
    if (width < 0 || height < 0)
        return error(kInvalidValue);
    const std::vector<uint32_t> argb = readColors(int(w[3]), int(w[4]), width, height);
    std::vector<uint32_t> words{w[0], w[1], w[2], w[5], w[6], w[7], kBgra, kUnsignedByte, uint32_t(argb.size() * 4)};
    words.insert(words.end(), argb.begin(), argb.end());
    setImage(words);
}

// target, level, x, y in the texture, x, y in the window, width, height
void Context::copySubImage(std::span<const uint32_t> w) {
    if (!_drawable)
        return;
    const int width = int(w[6]);
    const int height = int(w[7]);
    if (width < 0 || height < 0)
        return error(kInvalidValue);
    const std::vector<uint32_t> argb = readColors(int(w[4]), int(w[5]), width, height);
    std::vector<uint32_t> words{w[0], w[1], w[2], w[3], w[6], w[7], kBgra, kUnsignedByte, uint32_t(argb.size() * 4)};
    words.insert(words.end(), argb.begin(), argb.end());
    setSubImage(words);
}

// target, internal format, count, format, type, pixels
void Context::setColorTable(std::span<const uint32_t> w) {
    const bool all = w[0] == kSharedTexturePalette;
    Texture *t = all ? nullptr : boundTexture(w[0]);
    const int count = int(w[2]);
    const uint32_t base = baseOf(w[1]);
    if (!all && !t)
        return error(kInvalidEnum);
    if (!base || count < 1 || count > 256)
        return error(kInvalidValue);
    if (!pixelLayout(w[3], w[4], count).components)
        return error(kInvalidEnum);
    if (!w[5])
        return;
    std::vector<uint32_t> colors = unpackArgb(w.subspan(5), count, 1, w[3], w[4]);
    for (uint32_t &c : colors)
        c = asBase(base, c);
    if (all) {
        shared->palette = std::move(colors);
        sharedPaletteChanged();
        return;
    }
    t->palette = std::move(colors);
    t->changed = true;
}

// target, first, count, format, type, pixels
void Context::setColorSubTable(std::span<const uint32_t> w) {
    const bool all = w[0] == kSharedTexturePalette;
    Texture *t = all ? nullptr : boundTexture(w[0]);
    if (!all && !t)
        return error(kInvalidEnum);
    std::vector<uint32_t> &palette = all ? shared->palette : t->palette;
    if (w[1] + size_t(w[2]) > palette.size())
        return error(kInvalidValue);
    if (!pixelLayout(w[3], w[4], int(w[2])).components)
        return error(kInvalidEnum);
    if (!w[5])
        return;
    const std::vector<uint32_t> colors = unpackArgb(w.subspan(5), int(w[2]), 1, w[3], w[4]);
    std::copy(colors.begin(), colors.end(), palette.begin() + w[1]);
    if (all)
        sharedPaletteChanged();
    else
        t->changed = true;
}

// Parameters.

void Context::setTextureParameter(std::span<const uint32_t> w) {
    Texture *t = boundTexture(w[0]);
    if (!t)
        return error(kInvalidEnum);
    const auto f = [&](size_t i) { return asFloat(w[i]); };
    const auto name = uint32_t(f(2));
    switch (w[1]) {
    case kTextureMinFilter:
        if (name != kNearest && name != kLinear && (name < kNearestMipmapNearest || name > kLinearMipmapLinear))
            return error(kInvalidEnum);
        t->minFilter = name;
        break;
    case kTextureMagFilter:
        if (name != kNearest && name != kLinear)
            return error(kInvalidEnum);
        t->magFilter = name;
        break;
    case kTextureWrapS:
    case kTextureWrapT:
        if (name != kClamp && name != kRepeat && name != kClampToEdge)
            return error(kInvalidEnum);
        (w[1] == kTextureWrapS ? t->wrapS : t->wrapT) = name;
        break;
    case kTextureBorderColor:
        if (w.size() < 6)
            return error(kInvalidEnum);
        t->border = {f(2), f(3), f(4), f(5)};
        break;
    case kTexturePriority:
        t->priority = std::clamp(f(2), 0.0f, 1.0f);
        break;
    default:
        return error(kInvalidEnum);
    }
}

void Context::setEnvironment(std::span<const uint32_t> w) {
    if (w[0] != kTextureEnv)
        return error(kInvalidEnum);
    Unit &u = state.texture.units[size_t(state.texture.active)];
    const auto f = [&](size_t i) { return asFloat(w[i]); };
    const auto name = uint32_t(f(2));
    const uint32_t what = w[1];
    if (what == kTextureEnvMode) {
        if (name != kModulate && name != kDecal && name != kBlend && name != kReplace && name != kAdd &&
            name != kCombine)
            return error(kInvalidEnum);
        u.environment = name;
    } else if (what == kTextureEnvColor && w.size() >= 6) {
        u.color = {std::clamp(f(2), 0.0f, 1.0f), std::clamp(f(3), 0.0f, 1.0f), std::clamp(f(4), 0.0f, 1.0f),
                   std::clamp(f(5), 0.0f, 1.0f)};
    } else if (what == kCombineRgb) {
        u.rgb.mode = name;
    } else if (what == kCombineAlpha) {
        u.alpha.mode = name;
    } else if (what >= kSource0Rgb && what <= kSource2Rgb) {
        u.rgb.source[what - kSource0Rgb] = name;
    } else if (what >= kSource0Alpha && what <= kSource2Alpha) {
        u.alpha.source[what - kSource0Alpha] = name;
    } else if (what >= kOperand0Rgb && what <= kOperand2Rgb) {
        u.rgb.operand[what - kOperand0Rgb] = name;
    } else if (what >= kOperand0Alpha && what <= kOperand2Alpha) {
        u.alpha.operand[what - kOperand0Alpha] = name;
    } else if (what == kRgbScale || what == kAlphaScale) {
        if (f(2) != 1 && f(2) != 2 && f(2) != 4)
            return error(kInvalidValue);
        (what == kRgbScale ? u.rgb : u.alpha).scale = f(2);
    } else {
        error(kInvalidEnum);
    }
}

void Context::setGenerate(std::span<const uint32_t> w) {
    if (w[0] < kS || w[0] > kQ)
        return error(kInvalidEnum);
    TexGen &g = state.texture.units[size_t(state.texture.active)].generate[w[0] - kS];
    const auto f = [&](size_t i) { return asFloat(w[i]); };
    if (w[1] == kTextureGenMode) {
        const auto mode = uint32_t(f(2));
        if (mode < kEyeLinear || mode > kSphereMap || (mode == kSphereMap && w[0] > kT))
            return error(kInvalidEnum);
        g.mode = mode;
        return;
    }
    if (w.size() < 6 || (w[1] != kObjectPlane && w[1] != kEyePlane))
        return error(kInvalidEnum);
    const Vector plane{f(2), f(3), f(4), f(5)};
    if (w[1] == kObjectPlane)
        g.object = plane;
    else
        g.eye = modelview().inverse().row(plane);
}

// To the pixel code.

// A texture's levels as the pixel code takes them; null if it isn't
// complete, when it's as if there were no texture.
const dx::DecodedTexture *Context::decoded(const std::shared_ptr<Texture> &t) {
    const TextureImage &top = t->levels[0];
    if (!top.width || !top.height)
        return nullptr;
    size_t count = 1;
    if (t->minFilter >= kNearestMipmapNearest) {
        int width = top.width;
        int height = top.height;
        while (width > 1 || height > 1) {
            width = std::max(width / 2, 1);
            height = std::max(height / 2, 1);
            const TextureImage &l = t->levels[count];
            if (l.width != width || l.height != height || l.internalFormat != top.internalFormat)
                return nullptr;
            ++count;
        }
    }
    if (!t->changed && t->decoded && t->decoded->levels.size() == count)
        return t->decoded.get();
    // A draw waiting may hold the one before.
    auto made = std::make_shared<dx::DecodedTexture>();
    const std::vector<uint32_t> &palette = on(Cap::kSharedPalette) ? shared->palette : t->palette;
    for (size_t i = 0; i < count; ++i) {
        const TextureImage &l = t->levels[i];
        dx::DecodedTexture::Level level{l.width, l.height, l.argb, {}};
        if (isPalette(l.internalFormat)) {
            level.argb.resize(l.indices.size());
            for (size_t p = 0; p < l.indices.size(); ++p)
                level.argb[p] = l.indices[p] < palette.size() ? palette[l.indices[p]] : 0xff000000u;
        }
        made->levels.push_back(std::move(level));
        made->versions.push_back(nextTextureVersion());
    }
    t->decoded = std::move(made);
    t->changed = false;
    return t->decoded.get();
}

// A unit's environment as a stage: Direct3D's operations and arguments,
// where 0 is the vertex's colour, 1 what comes to the stage, 2 the texture,
// 6 the stage's own constant; 0x10 takes it from 1, 0x20 takes its alpha.
void Context::addStage(dx::Draw &d, int unit, const dx::DecodedTexture *decodedTexture, const Texture &t) {
    constexpr uint32_t kFirst = 2; // D3DTOP_SELECTARG1
    constexpr uint32_t kTimes = 4;
    constexpr uint32_t kPlus = 7;
    constexpr uint32_t kByTextureAlpha = 13;
    constexpr uint32_t kLerp = 26;
    constexpr uint32_t kCome = 1;
    constexpr uint32_t kTexel = 2;
    constexpr uint32_t kOwn = 6;
    const Unit &u = state.texture.units[size_t(unit)];
    dx::Draw::StageConfig &s = d.cfg.stage[d.stages];
    s = {};
    d.bound[d.stages++] = decodedTexture;
    s.colorArg0 = s.alphaArg0 = kCome;
    s.colorOp = s.alphaOp = kFirst;
    s.colorArg1 = s.alphaArg1 = kCome;
    s.colorArg2 = s.alphaArg2 = kCome;
    s.constant = u.color;
    s.addressU = t.wrapS == kRepeat ? 1 : 3;
    s.addressV = t.wrapT == kRepeat ? 1 : 3;
    s.magFilter = t.magFilter == kLinear ? 2 : 1;
    s.minFilter =
        t.minFilter == kNearest || t.minFilter == kNearestMipmapNearest || t.minFilter == kNearestMipmapLinear ? 1 : 2;
    s.mipFilter = t.minFilter >= kNearestMipmapNearest ? 3 : 1; // 3: the nearest level
    const uint32_t base = t.levels[0].base;
    const bool hasColor = base != kAlpha;
    const bool hasAlpha = base != kLuminance && base != kRgb;
    const auto color = [&s](uint32_t op, uint32_t a1, uint32_t a2 = 1, uint32_t a0 = 1) {
        s.colorOp = op, s.colorArg0 = a0, s.colorArg1 = a1, s.colorArg2 = a2;
    };
    const auto alpha = [&s](uint32_t op, uint32_t a1, uint32_t a2 = 1, uint32_t a0 = 1) {
        s.alphaOp = op, s.alphaArg0 = a0, s.alphaArg1 = a1, s.alphaArg2 = a2;
    };
    const auto combine = [](const Combine &c, bool forAlpha, auto set, float &scale) {
        const auto argument = [&](size_t i) {
            const uint32_t from = c.source[i] == kTexture        ? kTexel
                                  : c.source[i] == kConstant     ? kOwn
                                  : c.source[i] == kPrimaryColor ? 0
                                                                 : kCome;
            switch (c.operand[i]) {
            case kOneMinusSrcColor:
                return from | 0x10;
            case kSrcAlpha:
                return forAlpha ? from : from | 0x20;
            case kOneMinusSrcAlpha:
                return forAlpha ? from | 0x10 : from | 0x30;
            default:
                return from;
            }
        };
        scale = c.scale;
        switch (c.mode) {
        case kReplace:
            set(kFirst, argument(0), kCome, kCome);
            break;
        case kAdd:
            set(kPlus, argument(0), argument(1), kCome);
            break;
        case kAddSigned:
            set(8, argument(0), argument(1), kCome);
            break;
        case kSubtract:
            set(10, argument(0), argument(1), kCome);
            break;
        case kInterpolate: // the third says how much of the first
            set(kLerp, argument(0), argument(1), argument(2));
            break;
        default:
            set(kTimes, argument(0), argument(1), kCome);
            break;
        }
    };
    switch (u.environment) {
    case kReplace:
        if (hasColor)
            color(kFirst, kTexel);
        if (hasAlpha)
            alpha(kFirst, kTexel);
        break;
    case kDecal:
        if (base == kRgb)
            color(kFirst, kTexel);
        else if (base == kRgba)
            color(kByTextureAlpha, kTexel, kCome);
        break;
    case kBlend:
        if (hasColor)
            color(kLerp, kOwn, kCome, kTexel);
        if (base == kIntensity)
            alpha(kLerp, kOwn, kCome, kTexel);
        else if (hasAlpha)
            alpha(kTimes, kTexel, kCome);
        break;
    case kAdd:
        if (hasColor)
            color(kPlus, kTexel, kCome);
        if (hasAlpha)
            alpha(base == kIntensity ? kPlus : kTimes, kTexel, kCome);
        break;
    case kCombine:
        combine(u.rgb, false, color, s.colorScale);
        combine(u.alpha, true, alpha, s.alphaScale);
        break;
    default:
        if (hasColor)
            color(kTimes, kTexel, kCome);
        if (hasAlpha)
            alpha(kTimes, kTexel, kCome);
        break;
    }
}

} // namespace reluva::x86::gl
