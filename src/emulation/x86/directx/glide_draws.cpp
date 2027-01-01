// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/glide_draws.h"

#include "common/maths.h"
#include "emulation/x86/directx/internal.h"
#include "graphics/glide/glide_defs.h"
#include "graphics/glide/textures.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace reluva::x86::dx {

namespace {

using namespace glide;

constexpr int kMirrorFront = 0;
constexpr int kMirrorBack = 1;
constexpr int kMirrorDepth = 2;
constexpr int kBufferIds[3] = {kBufferFront, kBufferBack, kBufferAux};

// What a texture stage does to one of colour and alpha, of those a
// Voodoo's combine units have.
enum class Op { kPass, kReplace, kModulate, kDecal, kAdd, kOther };

// Direct3D's numbers, as the context makes its stages (Context::addStage).
constexpr uint32_t kSelectArg1 = 2;
constexpr uint32_t kSelectArg2 = 3;
constexpr uint32_t kModulateOp = 4;
constexpr uint32_t kAddOp = 7;
constexpr uint32_t kBlendTextureAlpha = 13;
constexpr uint32_t kDiffuse = 0;
constexpr uint32_t kCurrent = 1;
constexpr uint32_t kTexel = 2;

// At the first stage, the vertices' colour is what's current.
Op opOf(uint32_t op, uint32_t arg1, uint32_t arg2, float scale, bool first) {
    if (scale != 1)
        return Op::kOther;
    if (first) {
        arg1 = arg1 == kDiffuse ? kCurrent : arg1;
        arg2 = arg2 == kDiffuse ? kCurrent : arg2;
    }
    if (op == kSelectArg2) {
        op = kSelectArg1;
        arg1 = arg2;
    }
    const bool texelAndCurrent = (arg1 == kTexel && arg2 == kCurrent) || (arg1 == kCurrent && arg2 == kTexel);
    switch (op) {
    case kSelectArg1:
        return arg1 == kTexel ? Op::kReplace : arg1 == kCurrent ? Op::kPass : Op::kOther;
    case kModulateOp:
        return texelAndCurrent ? Op::kModulate : Op::kOther;
    case kBlendTextureAlpha:
        return arg1 == kTexel && arg2 == kCurrent ? Op::kDecal : Op::kOther;
    case kAddOp:
        return texelAndCurrent ? Op::kAdd : Op::kOther;
    default:
        return Op::kOther;
    }
}

// Direct3D's D3DCMPFUNC (1 NEVER to 8 ALWAYS) as Glide's (0 to 7).
int compareOf(uint32_t f) {
    return std::clamp(int(f) - 1, int(kCmpNever), int(kCmpAlways));
}

// A D3DBLEND as a Glide blend factor, as a source or a destination one; -1
// where Glide has none. The destination's alpha is left out: the auxiliary
// buffer holds depth, not alpha.
int blendOf(uint32_t f, bool source) {
    switch (f) {
    case 1:
        return kBlendZero;
    case 2:
        return kBlendOne;
    case 3: // SRCCOLOR
        return source ? -1 : kBlendSrcColor;
    case 4: // INVSRCCOLOR
        return source ? -1 : kBlendOneMinusSrcColor;
    case 5:
        return kBlendSrcAlpha;
    case 6:
        return kBlendOneMinusSrcAlpha;
    case 9: // DESTCOLOR: Glide's number 2 as a source factor
        return source ? kBlendSrcColor : -1;
    case 10:
        return source ? kBlendOneMinusSrcColor : -1;
    case 11:
        return source ? kBlendAlphaSaturate : -1;
    default:
        return -1;
    }
}

// An 0xAARRGGBB texel packed in a Voodoo format, each channel's top bits.
uint16_t pack(int format, uint32_t argb) {
    const uint32_t a = argb >> 24;
    const uint32_t r = argb >> 16 & 0xff;
    const uint32_t g = argb >> 8 & 0xff;
    const uint32_t b = argb & 0xff;
    switch (format) {
    case kTexRgb332:
        return uint16_t((r >> 5) << 5 | (g >> 5) << 2 | b >> 6);
    case kTexArgb8332:
        return uint16_t(a << 8 | (r >> 5) << 5 | (g >> 5) << 2 | b >> 6);
    case kTexAlphaIntensity44:
        return uint16_t((a >> 4) << 4 | r >> 4);
    case kTexAlpha8:
        return uint16_t(a);
    case kTexIntensity8:
        return uint16_t(r);
    case kTexAlphaIntensity88:
        return uint16_t(a << 8 | r);
    case kTexRgb565:
        return uint16_t((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
    case kTexArgb1555:
        return uint16_t((a >> 7) << 15 | (r >> 3) << 10 | (g >> 3) << 5 | b >> 3);
    default: // kTexArgb4444
        return uint16_t((a >> 4) << 12 | (r >> 4) << 8 | (g >> 4) << 4 | b >> 4);
    }
}

uint32_t packColor(const dx::Color &c) {
    const auto channel = [](float v) { return uint32_t(std::clamp(std::lround(v * 255.0f), 0L, 255L)); };
    return channel(c.r) << 16 | channel(c.g) << 8 | channel(c.b);
}

// The combine settings that make one stage's result of the texture
// ("other") and the vertex's colour ("local").
CombineSettings combineOf(Op op, bool alpha) {
    switch (op) {
    case Op::kReplace:
        return {kFuncScaleOther, kFactorOne, false};
    case Op::kModulate:
        return {kFuncScaleOther, alpha ? kFactorLocalAlpha : kFactorLocal, false};
    case Op::kDecal:
        return {kFuncScaleOtherMinusLocalAddLocal, kFactorTextureAlpha, false};
    case Op::kAdd:
        return {kFuncScaleOtherAddLocal, kFactorOne, false};
    default:
        return {kFuncLocal, kFactorZero, false};
    }
}

} // namespace

GlideDraws::GlideDraws(const glide::Board &board) : _pipeline(board) {
}

bool GlideDraws::open(int width, int height) {
    if (_pipeline.isOpen() && _pipeline.width() == width && _pipeline.height() == height)
        return true;
    if (!_pipeline.open(width, height, 2, 1))
        return false;
    _mirrors = {};
    for (auto &placed : _placed)
        placed.clear();
    _nextFree.fill(_pipeline.textureBase());
    for (auto &palette : _tmuPalette)
        palette.clear();
    return true;
}

void GlideDraws::mirror(int buffer, const std::shared_ptr<dx::Surface> &surface, uint8_t *memory) {
    Mirror &m = _mirrors[size_t(buffer)];
    if (m.surface.lock() == surface && m.version == surface->d.version)
        return;
    if (m.drawn)
        settle(memory);
    uint16_t *to = _pipeline.buffer(kBufferIds[buffer]);
    const int width = _pipeline.width();
    for (int y = 0; y < _pipeline.height(); ++y)
        std::memcpy(to + size_t(y) * size_t(width), memory + surface->d.memory + uint32_t(y * surface->d.pitch),
                    size_t(width) * 2);
    m.surface = surface;
    m.version = surface->d.version;
    m.drawn = false;
}

void GlideDraws::settle(uint8_t *memory) {
    if (std::none_of(_mirrors.begin(), _mirrors.end(), [](const Mirror &m) { return m.drawn; }))
        return;
    _pipeline.renderer().sync(_pipeline);
    for (size_t i = 0; i < _mirrors.size(); ++i) {
        Mirror &m = _mirrors[i];
        const std::shared_ptr<dx::Surface> surface = m.surface.lock();
        if (!m.drawn || !surface)
            continue;
        const uint16_t *from = _pipeline.buffer(kBufferIds[i]);
        const int width = _pipeline.width();
        for (int y = 0; y < _pipeline.height(); ++y)
            std::memcpy(memory + surface->d.memory + uint32_t(y * surface->d.pitch), from + size_t(y) * size_t(width),
                        size_t(width) * 2);
        surface->touched();
        m.version = surface->d.version;
        m.drawn = false;
    }
}

void GlideDraws::release(uint8_t *memory) {
    settle(memory);
    _mirrors = {};
}

const GlideDraws::Placed *GlideDraws::place(int tmu, const GlideTexture &texture, const DecodedTexture &decoded) {
    const auto same = [&decoded](const Placed &p) {
        return p.decoded == &decoded && p.versions == decoded.versions && !p.owner.owner_before(decoded.owner) &&
               !decoded.owner.owner_before(p.owner);
    };
    std::vector<Placed> &placed = _placed[size_t(tmu)];
    for (const Placed &p : placed)
        if (same(p))
            return &p;
    const dx::DecodedTexture::Level &top = decoded.levels[0];
    const int larger = std::max(top.width, top.height);
    const int smaller = std::min(top.width, top.height);
    // A Voodoo's textures: sides powers of two, up to 256, no more than 8 to 1.
    if (!std::has_single_bit(unsigned(top.width)) || !std::has_single_bit(unsigned(top.height)) || larger > 256 ||
        larger > smaller * 8)
        return nullptr;
    const int format = texture.format;
    if (format < 0 ||
        (format == kTexP8 && (!_pipeline.board().palette || !texture.palette || texture.palette->size() < 256 ||
                              !texture.indices || texture.indices->size() < decoded.levels.size())))
        return nullptr;
    Placed p;
    p.info.largeLod = std::countr_zero(unsigned(larger));
    p.info.smallLod = p.info.largeLod - int(decoded.levels.size()) + 1;
    if (p.info.smallLod < 0)
        return nullptr;
    p.info.aspect = std::countr_zero(unsigned(top.width)) - std::countr_zero(unsigned(top.height));
    p.info.format = format;
    p.sRange = top.width >= top.height ? 256.0f : 256.0f * float(top.width) / float(top.height);
    p.tRange = top.height >= top.width ? 256.0f : 256.0f * float(top.height) / float(top.width);
    const uint32_t bytes = textureBytes(p.info, kLevelsBoth);
    const uint32_t align = uint32_t(std::max(_pipeline.board().textureAlign, 1));
    uint32_t start = (_nextFree[size_t(tmu)] + align - 1) / align * align;
    if (start + bytes > _pipeline.tmuMemorySize()) {
        // Full: every texture is sent again as it's used.
        placed.clear();
        start = (_pipeline.textureBase() + align - 1) / align * align;
        if (start + bytes > _pipeline.tmuMemorySize())
            return nullptr;
    }
    p.start = start;
    p.end = start + bytes;
    _nextFree[size_t(tmu)] = p.end;
    // A texture whose memory the new one takes is gone.
    std::erase_if(placed, [&p](const Placed &o) { return o.start < p.end && p.start < o.end; });
    std::vector<uint8_t> data;
    for (size_t level = 0; level < decoded.levels.size(); ++level) {
        const dx::DecodedTexture::Level &l = decoded.levels[level];
        const size_t texels = size_t(l.width) * size_t(l.height);
        data.assign(texels * size_t(texelBytes(format)), 0);
        for (size_t i = 0; i < texels; ++i) {
            if (format == kTexP8) {
                const std::vector<uint8_t> &indices = (*texture.indices)[level];
                data[i] = i < indices.size() ? indices[i] : 0;
            } else if (texelBytes(format) == 1) {
                data[i] = uint8_t(pack(format, l.argb[i]));
            } else {
                const uint16_t v = pack(format, l.argb[i]);
                data[2 * i] = uint8_t(v);
                data[2 * i + 1] = uint8_t(v >> 8);
            }
        }
        _pipeline.downloadLevel(tmu, start, p.info, kLevelsBoth, p.info.largeLod - int(level), data.data(), 0,
                                l.height - 1);
    }
    if (format == kTexP8)
        p.palette = *texture.palette;
    p.decoded = &decoded;
    p.versions = decoded.versions;
    p.owner = decoded.owner;
    placed.push_back(std::move(p));
    return &placed.back();
}

bool GlideDraws::stagesFit(const dx::Draw &d, const std::array<GlideTexture, 2> &textures) {
    State &st = _pipeline.state();
    // A stage without a texture reads it as opaque white, as Direct3D's own
    // pixel code does, so the last stages modulating by it change nothing.
    // Its alpha alone taken from it is 1: as Direct3D's defaults give of
    // the first stage, with no texture.
    int count = d.stages;
    bool opaque = false;
    while (!d.program && count > 0 && !d.bound[count - 1]) {
        const dx::Draw::StageConfig &s = d.cfg.stage[count - 1];
        const Op c = opOf(s.colorOp, s.colorArg1, s.colorArg2, s.colorScale, count == 1);
        const Op a = opOf(s.alphaOp, s.alphaArg1, s.alphaArg2, s.alphaScale, count == 1);
        opaque = opaque || a == Op::kReplace;
        if ((c != Op::kPass && c != Op::kModulate) ||
            (a != Op::kPass && a != Op::kModulate && !(a == Op::kReplace && count == 1)))
            return false;
        --count;
    }
    if (d.program || count > 2 || count > _pipeline.board().tmus)
        return false;
    Op color[2] = {Op::kPass, Op::kPass};
    Op alpha[2] = {Op::kPass, Op::kPass};
    const Placed *placed[2] = {nullptr, nullptr};
    for (int i = 0; i < count; ++i) {
        const dx::Draw::StageConfig &s = d.cfg.stage[i];
        color[i] = opOf(s.colorOp, s.colorArg1, s.colorArg2, s.colorScale, i == 0);
        alpha[i] = opOf(s.alphaOp, s.alphaArg1, s.alphaArg2, s.alphaScale, i == 0);
        if (color[i] == Op::kOther || alpha[i] == Op::kOther || alpha[i] == Op::kDecal || alpha[i] == Op::kAdd ||
            !d.bound[i])
            return false;
        placed[i] = d.bound[i]->levels.empty() ? nullptr : place(i, textures[size_t(i)], *d.bound[i]);
        if (!placed[i])
            return false;
    }
    // Two stages: the second TMU's texel goes through the first's combine
    // unit, so only the second modulating (or passing) is the same.
    const auto chain = [&](Op &first, Op second, CombineSettings &tmu0) {
        if (count < 2 || second == Op::kPass) {
            tmu0 = {kFuncLocal, kFactorZero, false};
            return true;
        }
        if (second != Op::kModulate || (first != Op::kReplace && first != Op::kModulate && first != Op::kPass))
            return false;
        // The first stage's texture times the second's; without a first,
        // the second's alone, as what the colour combine unit takes.
        tmu0 = first == Op::kPass ? CombineSettings{kFuncScaleOther, kFactorOne, false}
                                  : CombineSettings{kFuncScaleOther, kFactorLocal, false};
        if (first == Op::kPass)
            first = Op::kModulate;
        return true;
    };
    _atMostDiffuse =
        (color[0] == Op::kPass || color[0] == Op::kModulate) && (color[1] == Op::kPass || color[1] == Op::kModulate);
    CombineSettings tmu0Rgb;
    CombineSettings tmu0Alpha;
    if (!chain(color[0], color[1], tmu0Rgb) || !chain(alpha[0], alpha[1], tmu0Alpha))
        return false;
    for (int i = 0; i < kMaxTmus; ++i)
        st.tmus[size_t(i)].hasSource = false;
    for (int i = 0; i < count; ++i) {
        TmuState &t = st.tmus[size_t(i)];
        const dx::Draw::StageConfig &s = d.cfg.stage[i];
        t.hasSource = true;
        t.start = placed[i]->start;
        t.evenOdd = kLevelsBoth;
        t.info = placed[i]->info;
        t.multibase = false;
        t.clampS = s.addressU == 3;
        t.clampT = s.addressV == 3;
        t.mirrorS = t.mirrorT = false;
        t.magFilter = s.magFilter == 2 ? kFilterBilinear : kFilterPoint;
        t.minFilter = s.minFilter == 2 ? kFilterBilinear : kFilterPoint;
        t.mipmapMode =
            s.mipFilter == 3 && placed[i]->info.smallLod < placed[i]->info.largeLod ? kMipmapNearest : kMipmapDisable;
        t.lodBlend = false;
        t.lodBias = 0;
        t.rgb = i == 0 ? tmu0Rgb : CombineSettings{kFuncLocal, kFactorZero, false};
        t.alpha = i == 0 ? tmu0Alpha : CombineSettings{kFuncLocal, kFactorZero, false};
        if (!placed[i]->palette.empty() && _tmuPalette[size_t(i)] != placed[i]->palette) {
            _pipeline.setPalette(i, 0, 255, placed[i]->palette.data());
            _tmuPalette[size_t(i)] = placed[i]->palette;
        }
    }
    st.color = {combineOf(color[0], false), kLocalIterated, count ? kOtherTexture : kOtherIterated};
    st.alpha = {combineOf(alpha[0], true), kLocalIterated, count ? kOtherTexture : kOtherIterated};
    if (count == 0)
        st.color.settings = st.alpha.settings = {kFuncLocal, kFactorZero, false};
    if (opaque) {
        st.alpha.local = kLocalConstant;
        st.constantColor = 0xff000000u;
    }
    _drawing = {placed[0], placed[1]};
    return true;
}

bool GlideDraws::draw(const dx::Draw &d, const std::array<GlideTexture, 2> &textures,
                      const std::vector<std::array<dx::ClipVertex, 3>> &triangles,
                      const std::shared_ptr<dx::Surface> &target, bool front, const std::shared_ptr<dx::Surface> &depth,
                      uint8_t *memory) {
    const dx::Draw::PixelConfig &c = d.cfg;
    const uint32_t rgb = target->d.format.r | target->d.format.g | target->d.format.b;
    const int source = c.blend ? blendOf(c.srcBlend, true) : kBlendOne;
    const int destination = c.blend ? blendOf(c.destBlend, false) : kBlendZero;
    // Specular, added after the stages, needs a second pass, over the
    // pixels the first wrote in depth, and only unblended.
    const auto anyCorner = [&](const auto &test) {
        return std::any_of(triangles.begin(), triangles.end(), [&](const std::array<dx::ClipVertex, 3> &t) {
            return std::any_of(t.begin(), t.end(), test);
        });
    };
    const bool specular = c.specular && anyCorner([](const dx::ClipVertex &v) {
                              return v.specular.r > 0 || v.specular.g > 0 || v.specular.b > 0;
                          });
    const bool declined = c.stencil || c.logicOp >= 0 || c.stipple || (specular && (c.blend || !c.zWrite)) ||
                          c.colorKey || c.beyond7 || (c.keep != 0 && c.keep != rgb) || source < 0 || destination < 0 ||
                          (c.fog && (c.fogTableMode == 0 || c.fogByZ)) || !depth || target->d.format.bytes() != 2 ||
                          depth->d.format.bytes() != 2 || target->d.width != depth->d.width ||
                          target->d.height != depth->d.height;
    if (declined || !open(target->d.width, target->d.height) || !stagesFit(d, textures)) {
        ++_declined;
        return false;
    }
    // Fogged, the board's specular is the sum of two fogged passes, where
    // Direct3D fogs the sum clamped: the same where no pixel's sum is over
    // 1. So it is where the stages' colour is at most the vertices' and no
    // corner's sum is over 1, as the colours are linear between them.
    if (specular && c.fog && (!_atMostDiffuse || anyCorner([](const dx::ClipVertex &v) {
            return v.diffuse.r + v.specular.r > 1 || v.diffuse.g + v.specular.g > 1 || v.diffuse.b + v.specular.b > 1;
        }))) {
        ++_declined;
        return false;
    }
    const int buffer = front ? kMirrorFront : kMirrorBack;
    mirror(buffer, target, memory);
    const bool depthUsed = c.zTest || c.zWrite;
    if (depthUsed)
        mirror(kMirrorDepth, depth, memory);

    State &st = _pipeline.state();
    st.clip[0] = d.viewport.x;
    st.clip[1] = d.viewport.y;
    st.clip[2] = d.viewport.x + d.viewport.width;
    st.clip[3] = d.viewport.y + d.viewport.height;
    st.renderBuffer = front ? kBufferFront : kBufferBack;
    st.originLowerLeft = false;
    st.cull = kCullDisable;
    st.depthMode = depthUsed ? kDepthZBuffer : kDepthDisable;
    st.depthFunc = c.zTest ? compareOf(c.zFunc) : kCmpAlways;
    st.depthMask = c.zWrite;
    st.depthBias = 0;
    st.colorMask = c.keep == 0;
    st.alphaMask = false;
    st.alphaTest = c.alphaTest ? compareOf(c.alphaFunc) : kCmpAlways;
    st.alphaRef = int(std::clamp(std::lround(c.alphaRef), 0L, 255L));
    st.blendRgbSrc = source;
    st.blendRgbDst = destination;
    st.blendAlphaSrc = kBlendOne;
    st.blendAlphaDst = kBlendZero;
    st.chromakey = false;
    st.chromaRange = false;
    st.alphaControlsLighting = false;
    st.dither = c.dither ? kDither4x4 : kDitherDisable;
    st.fogMode = kFogDisable;
    if (c.fog) {
        // The table, by each entry's w: OpenGL's fog of the eye's distance
        // and Direct3D's W-fog, which in a perspective view is w. Direct3D's
        // fog by depth, the board's table can't give (declined above).
        st.fogMode = kFogWithTable;
        st.fogColor = packColor(c.fogColor);
        for (int i = 0; i < 64; ++i) {
            const double w = fogTableW(i);
            double fog = 0;
            if (c.fogTableMode == 3)
                fog = c.fogEnd != c.fogStart ? (w - c.fogStart) / (double(c.fogEnd) - c.fogStart) : 1.0;
            else if (c.fogTableMode == 1)
                fog = 1 - maths::exp(-double(c.fogDensity) * w);
            else
                fog = 1 - maths::exp(-(double(c.fogDensity) * w) * (double(c.fogDensity) * w));
            st.fogTable[size_t(i)] = uint8_t(std::clamp(std::lround(fog * 255.0), 0L, 255L));
        }
    }

    // On the screen, with Direct3D's pixel centres on whole numbers and
    // Glide's at halves.
    bool ofSpecular = false; // the second pass's corners: the specular colour
    const auto vertex = [&](const dx::ClipVertex &v) {
        glide::Vertex g;
        g.x = v.x + 0.5f;
        g.y = v.y + 0.5f;
        g.ooz = std::clamp(v.z, 0.0f, 1.0f) * 65535.0f;
        g.oow = v.w;
        const dx::Color &colour = ofSpecular ? v.specular : v.diffuse;
        g.r = std::clamp(colour.r, 0.0f, 1.0f) * 255.0f;
        g.g = std::clamp(colour.g, 0.0f, 1.0f) * 255.0f;
        g.b = std::clamp(colour.b, 0.0f, 1.0f) * 255.0f;
        g.a = std::clamp(v.diffuse.a, 0.0f, 1.0f) * 255.0f;
        for (int i = 0; i < d.stages; ++i) {
            const Placed *p = _drawing[size_t(i)];
            if (!p)
                continue;
            glide::Vertex::Tmu &t = g.tmu[size_t(i)];
            t.sow = v.tex[i][0] * p->sRange * v.w;
            t.tow = v.tex[i][1] * p->tRange * v.w;
            t.oow = v.w;
        }
        return g;
    };
    for (const auto &t : triangles)
        _pipeline.triangle(vertex(t[0]), vertex(t[1]), vertex(t[2]));
    if (specular) {
        // Added to what the first pass drew where its depth is, each
        // channel saturating, as Direct3D clamps the sum; fogged to black,
        // so that it's the fog factor's share of itself, as in the sum.
        for (int i = 0; i < kMaxTmus; ++i)
            st.tmus[size_t(i)].hasSource = false;
        st.color = {{kFuncLocal, kFactorZero, false}, kLocalIterated, kOtherIterated};
        st.alpha = st.color;
        st.blendRgbSrc = kBlendOne;
        st.blendRgbDst = kBlendOne;
        st.depthFunc = kCmpEqual;
        st.depthMask = false;
        st.alphaTest = kCmpAlways;
        st.fogColor = 0;
        // Undithered: the first pass's pixels are already 5:6:5, and the
        // dither's offsets would take them down a step where nothing is
        // added.
        st.dither = kDitherDisable;
        ofSpecular = true;
        for (const auto &t : triangles)
            _pipeline.triangle(vertex(t[0]), vertex(t[1]), vertex(t[2]));
    }
    _mirrors[size_t(buffer)].drawn = true;
    if (c.zWrite)
        _mirrors[kMirrorDepth].drawn = true;
    ++_drawn;
    return true;
}

} // namespace reluva::x86::dx
