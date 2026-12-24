// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/gpu_raster.h"

#include "common/maths.h"
#include "emulation/x86/directx/internal.h"
#include "emulation/x86/directx/shaders/dx_kernels.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>

namespace reluva::x86::dx {

namespace {

// A state record's words (shaders/rasterize.comp has the same).
enum StateWord : uint32_t {
    kSZTest = 0,
    kSZWrite = 1,
    kSZFunc = 2,
    kSZMask = 4,
    kSAlphaTest = 5,
    kSAlphaFunc = 6,
    kSAlphaRef = 7,
    kSBlend = 8,
    kSSrcBlend = 9,
    kSDestBlend = 10,
    kSFog = 11,
    kSFogTableMode = 12,
    kSFogStart = 13,
    kSFogEnd = 14,
    kSFogDensity = 15,
    kSFogByZ = 16,
    kSFogColor = 17,
    kSColorKey = 21,
    kSSpecular = 22,
    kSFlat = 23,
    kSFactor = 24,
    kSStages = 28,
    kSTarget = 29,
    kSBound = 30,
    kSStencil = 31,
    kSStencilMask = 32,
    kSStencilShift = 33,
    kSStencilFail = 34,
    kSStencilZFail = 35,
    kSStencilPass = 36,
    kSStencilFunc = 37,
    kSStencilRef = 38,
    kSStencilRead = 39,
    kSStencilWrite = 40,
    kSKeep = 41,
    kSStage = 42,
    kStageWords = 23,
    kStateWords = kSStage + 8 * kStageWords,
};
// A triangle's words.
enum PrimWord : uint32_t {
    kPState = 0,
    kPY0 = 1,
    kPRows = 2,
    kPSpans = 3,
    kPSampler = 4,
    kSamplerWords = 5,
    kPFlat = 44,
    kPPlanes = 52,
    kValues = 26,                     // z, 1/w, 8 colours, two coordinates for each of 8 stages
    kPClear = kPPlanes + 3 * kValues, // a clear: what it fills (1 the target, 2 depth)
    kPClearColor,
    kPClearDepth,
    kPKeyLow, // a blit's (kPClear 4: its pixels at kPClearColor, keyed if kPClearDepth); a depth clear's mask
    kPKeyHigh,
    kPBlitWidth,
    kPX0, // the column its planes start from, as they do from the row kPY0
    kPrimWords,
};
constexpr int kAttributes = int(kValues) - 2; // diffuse, specular, a u and v per stage
constexpr uint32_t kTarget565 = 1;
constexpr uint32_t kTarget888 = 2;
constexpr int kTile = 16;

uint32_t bitsOf(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

// The kernel's uniform block (std140: words in fours).
struct Params {
    uint32_t width;
    uint32_t height;
    uint32_t tilesX;
    uint32_t activeCount;
    uint32_t pad0;
    uint32_t depthWidth;
    uint32_t depthHeight;
    uint32_t pad1;
    uint32_t tileOffsets;
    uint32_t tileList;
    uint32_t activeTiles;
    uint32_t pad2;
};

} // namespace

std::unique_ptr<GpuRaster> GpuRaster::create(std::string &error) {
    std::unique_ptr<gfx::Compute> gpu = gfx::createCompute(error);
    if (!gpu)
        return nullptr;
    std::unique_ptr<GpuRaster> r(new GpuRaster(std::move(gpu)));
    gfx::ComputeKernelCode code;
    code.spirv = shaders::kRasterizeSpirv;
    code.spirvSize = sizeof shaders::kRasterizeSpirv;
    code.msl = shaders::kRasterizeMsl;
    code.readOnlyBuffers = 2;
    code.readWriteBuffers = 2;
    code.uniformBuffers = 1;
    code.threadsX = kTile;
    code.threadsY = kTile;
    if (Error e = r->_gpu->createKernel(code, r->_kernel)) {
        error = e.message;
        return nullptr;
    }
    return r;
}

namespace {

// The draw with texture stages in its pixel shader's place; nothing if they
// can't do what it does.
std::optional<Draw> withoutShader(const Draw &d) {
    const PixelShader &shader = *d.program->shader;
    const auto steps = shader.asStages(d.program->constants);
    if (!steps)
        return std::nullopt;
    for (uint32_t st = 0; st < shader.stages; ++st) {
        const DecodedTexture *t = d.bound[st];
        if (!t || t->levels.empty() || t->faces > 1 || d.program->stages[st].projected)
            return std::nullopt;
    }
    Draw out = d;
    out.program.reset();
    out.stages = int(std::max(steps->size(), size_t(shader.stages)));
    out.cfg.beyond7 = false;
    out.cfg.simpleStages = false;
    out.cfg.colorKey = false; // a shader's textures aren't keyed
    for (size_t st = 0; st < size_t(out.stages); ++st) {
        // A texture past the last instruction isn't used.
        const PixelShader::StageStep step =
            st < steps->size() ? (*steps)[st] : PixelShader::StageStep{2, {1, 1, 1}, {}}; // SELECTARG1: CURRENT
        Draw::StageConfig &sc = out.cfg.stage[st];
        sc.colorOp = sc.alphaOp = step.op;
        sc.colorArg0 = sc.alphaArg0 = step.args[0];
        sc.colorArg1 = sc.alphaArg1 = step.args[1];
        sc.colorArg2 = sc.alphaArg2 = step.args[2];
        sc.constant = {step.constant[0], step.constant[1], step.constant[2], step.constant[3]};
        sc.colorScale = sc.alphaScale = 1;
        sc.toTemp = false;
        if (st >= shader.stages)
            out.bound[st] = nullptr;
    }
    return out;
}

} // namespace

bool GpuRaster::canDraw(const Draw &d) {
    using Target = Draw::PixelConfig::Target;
    if (d.program && !(d.cfg.blend && d.cfg.blendOp != 1)) {
        const auto stages = withoutShader(d);
        return stages && canDraw(*stages);
    }
    if (!d.target || d.cfg.beyond7 || d.cfg.logicOp >= 0 || d.cfg.stipple ||
        (d.cfg.target != Target::kRgb565 && d.cfg.target != Target::kRgb888))
        return false;
    return (!d.cfg.zTest && !d.cfg.stencil) || d.cfg.zBytes == 2 || d.cfg.zBytes == 4;
}

bool GpuRaster::canClear(const Surface *target, const Surface *depth) {
    if (target) {
        const PixelFormat &f = target->d.format;
        const bool rgb565 = f.bits == 16 && f.r == 0xf800 && f.g == 0x07e0 && f.b == 0x001f;
        const bool rgb888 = f.bits == 32 && f.r == 0xff0000 && f.g == 0xff00 && f.b == 0xff;
        if ((f.flags & (kPfPaletteIndexed8 | kPfAlphaPixels)) || (!rgb565 && !rgb888))
            return false;
    }
    return !depth || depth->d.format.bytes() == 2 || depth->d.format.bytes() == 4;
}

GpuRaster::~GpuRaster() {
    sync(); // what was drawn here, into the surfaces still there
}

GpuRaster::Resident *GpuRaster::resident(const std::shared_ptr<Surface> &s) {
    uint8_t *at = s->s->cpu.memory().data() + s->d.memory;
    for (auto it = _resident.begin(); it != _resident.end(); ++it) {
        Resident &r = **it;
        auto alive = r.surface.lock();
        if (r.at == at && alive == s && r.width == s->d.width && r.height == s->d.height && r.pitch == s->d.pitch &&
            r.bytes == s->d.format.bytes())
            return &r;
        // Gone, its memory somewhere else now (a flip, a mode), or its
        // memory another's: forgotten, what the GPU drew there brought back
        // first if the memory is still its.
        if (!alive || alive == s || r.at == at) {
            if (&r == _target || &r == _depth)
                flush();
            if (alive)
                bringBack(r);
            if (r.buffer)
                _gpu->destroyBuffer(r.buffer);
            // A later draw into the same target takes _depth without asking.
            if (&r == _target)
                _target = nullptr;
            if (&r == _depth)
                _depth = nullptr;
            _resident.erase(it);
            return resident(s);
        }
    }
    auto r = std::make_unique<Resident>();
    r->surface = s;
    r->at = at;
    r->width = s->d.width, r->height = s->d.height, r->pitch = s->d.pitch;
    r->bytes = s->d.format.bytes();
    _resident.push_back(std::move(r));
    return _resident.back().get();
}

void GpuRaster::use(Resident *target, Resident *depth) {
    if (pending() && (target != _target || depth != _depth))
        flush();
    _target = target;
    _depth = depth;
}

// The surface's copy on the GPU made, or the rows the program changed since
// they last agreed sent to it.
Error GpuRaster::send(Resident &r) {
    const size_t words = size_t(r.width) * size_t(r.height);
    std::vector<uint32_t> now(words);
    for (int y = 0; y < r.height; ++y) {
        const uint8_t *row = r.at + uint32_t(y * r.pitch);
        uint32_t *to = now.data() + size_t(y) * size_t(r.width);
        if (r.bytes == 2)
            for (int x = 0; x < r.width; ++x)
                to[x] = uint32_t(row[2 * x]) | uint32_t(row[2 * x + 1]) << 8;
        else
            std::memcpy(to, row, size_t(r.width) * 4);
    }
    if (!r.sent) {
        if (Error e = _gpu->createBuffer(uint32_t(std::max<size_t>(words, 1) * 4), r.buffer))
            return e;
        _gpu->upload(r.buffer, 0, now.data(), uint32_t(words * 4), true);
        r.shadow = std::move(now);
        r.sent = true;
        return Error::success();
    }
    // Rows that differ, in runs.
    const size_t rowWords = size_t(r.width);
    int y = 0;
    while (y < r.height) {
        auto differs = [&](int row) {
            return std::memcmp(now.data() + size_t(row) * rowWords, r.shadow.data() + size_t(row) * rowWords,
                               rowWords * 4) != 0;
        };
        if (!differs(y)) {
            ++y;
            continue;
        }
        int end = y + 1;
        while (end < r.height && differs(end))
            ++end;
        const size_t from = size_t(y) * rowWords;
        const size_t count = size_t(end - y) * rowWords;
        _gpu->upload(r.buffer, uint32_t(from * 4), now.data() + from, uint32_t(count * 4));
        std::copy(now.begin() + std::ptrdiff_t(from), now.begin() + std::ptrdiff_t(from + count),
                  r.shadow.begin() + std::ptrdiff_t(from));
        y = end;
    }
    return Error::success();
}

// The rows the GPU drew, back into the surface's memory (if it's still the
// surface's).
Error GpuRaster::bringBack(Resident &r) {
    if (r.drawnBottom < r.drawnTop)
        return Error::success();
    const int top = r.drawnTop;
    const int rows = r.drawnBottom - r.drawnTop + 1;
    r.drawnTop = 0;
    r.drawnBottom = -1;
    const size_t rowWords = size_t(r.width);
    const size_t from = size_t(top) * rowWords;
    if (Error e = _gpu->download(r.buffer, uint32_t(from * 4), r.shadow.data() + from, uint32_t(rows * rowWords * 4)))
        return e;
    const auto s = r.surface.lock();
    if (!s || s->s->cpu.memory().data() + s->d.memory != r.at)
        return Error::success();
    for (int y = top; y < top + rows; ++y) {
        uint8_t *row = r.at + uint32_t(y * r.pitch);
        const uint32_t *w = r.shadow.data() + size_t(y) * rowWords;
        if (r.bytes == 2)
            for (int x = 0; x < r.width; ++x) {
                row[2 * x] = uint8_t(w[x]);
                row[2 * x + 1] = uint8_t(w[x] >> 8);
            }
        else
            std::memcpy(row, w, rowWords * 4);
    }
    return Error::success();
}

GpuRaster::Resident *GpuRaster::find(const Surface *s) {
    if (!s)
        return nullptr;
    const uint8_t *at = s->s->cpu.memory().data() + s->d.memory;
    for (auto &r : _resident)
        if (r->at == at && r->surface.lock().get() == s)
            return r.get();
    return nullptr;
}

Error GpuRaster::sync(const Surface *s) {
    Resident *r = find(s);
    if (!r)
        return Error::success();
    Error e = (r == _target || r == _depth) ? flush() : Error::success();
    if (Error b = bringBack(*r); b && !e)
        e = b;
    return e;
}

bool GpuRaster::fill(const Surface &s, const Rect &to, uint32_t value) {
    Resident *r = find(&s);
    if (!r)
        return false;
    // A depth buffer is filled in the batch of the target it was drawn
    // with; a target in its own, with its depth buffer.
    const bool depth = r == _depth && r != _target;
    if (depth && !_target)
        return false;
    if (depth)
        use(_target, _depth);
    else
        use(r, r == _target ? _depth : nullptr);
    const int x0 = std::max(to.left, 0);
    const int y0 = std::max(to.top, 0);
    const int x1 = std::min(to.right, std::min(r->width, _target->width)) - 1;
    const int y1 = std::min(to.bottom, std::min(r->height, _target->height)) - 1;
    if (x0 > x1 || y0 > y1)
        return true;
    std::vector<uint32_t> w(kPrimWords, 0);
    w[kPY0] = uint32_t(y0);
    w[kPRows] = uint32_t(y1 - y0 + 1);
    w[kPSpans] = uint32_t(_spans.size());
    w[kPClear] = depth ? 2 : 1;
    w[depth ? kPClearDepth : kPClearColor] = value;
    w[kPKeyLow] = 0xffffffffu;
    for (int y = y0; y <= y1; ++y)
        _spans.push_back(uint32_t(x0) | uint32_t(x1) << 16);
    _prims.insert(_prims.end(), w.begin(), w.end());
    _bounds.push_back({x0, y0, x1, y1});
    return true;
}

bool GpuRaster::blit(const Surface &dst, const Surface &src, const Rect &from, const Rect &to, bool keyed,
                     uint32_t keyLow, uint32_t keyHigh) {
    Resident *t = find(&dst);
    if (!t || &dst == &src || src.d.format != dst.d.format || from.width() != to.width() ||
        from.height() != to.height() || (dst.d.format.flags & kPfPaletteIndexed8))
        return false;
    sync(&src); // what the GPU drew there, if anything
    use(t, t == _target ? _depth : nullptr);
    // Clipped to both surfaces.
    const int dx = from.left - to.left;
    const int dy = from.top - to.top;
    const int x0 = std::max({to.left, 0, -dx});
    const int x1 = std::min({to.right, dst.d.width, src.d.width - dx}) - 1;
    const int y0 = std::max({to.top, 0, -dy});
    const int y1 = std::min({to.bottom, dst.d.height, src.d.height - dy}) - 1;
    if (x0 > x1 || y0 > y1)
        return true;
    std::vector<uint32_t> w(kPrimWords, 0);
    w[kPY0] = uint32_t(y0);
    w[kPRows] = uint32_t(y1 - y0 + 1);
    w[kPClear] = 4;
    w[kPClearDepth] = keyed;
    w[kPKeyLow] = keyLow;
    w[kPKeyHigh] = keyHigh;
    w[kPBlitWidth] = uint32_t(x1 - x0 + 1);
    w[kPSpans] = uint32_t(_spans.size());
    for (int y = y0; y <= y1; ++y)
        _spans.push_back(uint32_t(x0) | uint32_t(x1) << 16);
    w[kPClearColor] = uint32_t(_spans.size()); // its pixels, after its spans
    const uint8_t *mem = src.s->cpu.memory().data() + src.d.memory;
    const uint32_t bytes = src.d.format.bytes();
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            uint32_t v = 0;
            std::memcpy(&v, mem + uint32_t((y + dy) * src.d.pitch) + uint32_t(x + dx) * bytes, bytes);
            _spans.push_back(v);
        }
    _prims.insert(_prims.end(), w.begin(), w.end());
    _bounds.push_back({x0, y0, x1, y1});
    return true;
}

Error GpuRaster::sync() {
    Error e = flush();
    for (auto &r : _resident)
        if (Error b = bringBack(*r); b && !e)
            e = b;
    return e;
}

bool GpuRaster::clear(const std::shared_ptr<Surface> &target, const std::shared_ptr<Surface> &depth,
                      const std::vector<Rect> &areas, uint32_t color, uint32_t depthValue, uint32_t depthMask) {
    Resident *t = target ? resident(target) : nullptr;
    Resident *z = depth ? resident(depth) : nullptr;
    // A batch draws into a target: a depth buffer alone is cleared in its
    // own batch's, if it's the one waiting, else with no target drawn.
    if (!t && z == _depth && _target)
        t = _target;
    if (!t)
        return false;
    use(t, z ? z : (t == _target ? _depth : nullptr));
    for (const Rect &a : areas) {
        const int x0 = std::max(a.left, 0);
        const int y0 = std::max(a.top, 0);
        const int x1 = std::min(a.right, t->width) - 1;
        const int y1 = std::min(a.bottom, t->height) - 1;
        if (x0 > x1 || y0 > y1)
            continue;
        std::vector<uint32_t> w(kPrimWords, 0);
        w[kPY0] = uint32_t(y0);
        w[kPRows] = uint32_t(y1 - y0 + 1);
        w[kPSpans] = uint32_t(_spans.size());
        w[kPClear] = (target ? 1u : 0u) | (depth ? 2u : 0u);
        w[kPClearColor] = color;
        w[kPClearDepth] = depthValue;
        w[kPKeyLow] = depthMask;
        for (int y = y0; y <= y1; ++y)
            _spans.push_back(uint32_t(x0) | uint32_t(x1) << 16);
        _prims.insert(_prims.end(), w.begin(), w.end());
        _bounds.push_back({x0, y0, x1, y1});
    }
    return true;
}

Error GpuRaster::ensureBuffer(gfx::ComputeBuffer &buffer, uint32_t &capacity, uint32_t bytes) {
    if (buffer && bytes <= capacity)
        return Error::success();
    if (buffer)
        _gpu->destroyBuffer(buffer);
    buffer = 0;
    capacity = std::max<uint32_t>(bytes, 4096);
    capacity += capacity / 2;
    return _gpu->createBuffer(capacity, buffer);
}

const GpuRaster::TextureSlot &GpuRaster::textureSlot(const DecodedTexture &t) {
    TextureSlot &slot = _textures[&t];
    if (slot.serial == t.serial)
        return slot;
    // New, or decoded again: its levels added at the end (flush starts
    // texture memory again once it's large).
    slot.serial = t.serial;
    slot.levels.clear();
    for (const DecodedTexture::Level &l : t.levels) {
        const uint32_t base = uint32_t(_texWords.size());
        _texWords.insert(_texWords.end(), l.argb.begin(), l.argb.end());
        const uint32_t keyBase = uint32_t(_texWords.size());
        _texWords.resize(_texWords.size() + (l.argb.size() + 31) / 32, 0);
        for (size_t i = 0; i < l.keyed.size(); ++i)
            if (l.keyed[i])
                _texWords[keyBase + i / 32] |= 1u << (i % 32);
        slot.levels.push_back({base, keyBase, uint32_t(l.width), uint32_t(l.height)});
    }
    return slot;
}

uint32_t GpuRaster::stateRecord(const Draw &d) {
    const Draw::PixelConfig &c = d.cfg;
    std::vector<uint32_t> w(kStateWords, 0);
    w[kSZTest] = c.zTest;
    w[kSZWrite] = c.zWrite;
    w[kSZFunc] = c.zFunc;
    w[kSZMask] = c.zMask;
    w[kSAlphaTest] = c.alphaTest;
    w[kSAlphaFunc] = c.alphaFunc;
    w[kSAlphaRef] = bitsOf(c.alphaRef);
    w[kSBlend] = c.blend;
    w[kSSrcBlend] = c.srcBlend;
    w[kSDestBlend] = c.destBlend;
    w[kSFog] = c.fog;
    w[kSFogTableMode] = c.fogTableMode;
    w[kSFogStart] = bitsOf(c.fogStart);
    w[kSFogEnd] = bitsOf(c.fogEnd);
    w[kSFogDensity] = bitsOf(c.fogDensity);
    w[kSFogByZ] = c.fogByZ;
    const float fog[4] = {c.fogColor.r, c.fogColor.g, c.fogColor.b, c.fogColor.a};
    const float factor[4] = {c.factor.r, c.factor.g, c.factor.b, c.factor.a};
    for (int i = 0; i < 4; ++i) {
        w[kSFogColor + uint32_t(i)] = bitsOf(fog[i]);
        w[kSFactor + uint32_t(i)] = bitsOf(factor[i]);
    }
    w[kSColorKey] = c.colorKey;
    w[kSSpecular] = c.specular;
    w[kSFlat] = c.flat;
    w[kSStages] = uint32_t(d.stages);
    w[kSTarget] = c.target == Draw::PixelConfig::Target::kRgb565 ? kTarget565 : kTarget888;
    w[kSStencil] = c.stencil;
    w[kSStencilMask] = c.stencilMask;
    w[kSStencilShift] = c.stencilShift;
    w[kSStencilFail] = c.stencilFail;
    w[kSStencilZFail] = c.stencilZFail;
    w[kSStencilPass] = c.stencilPass;
    w[kSStencilFunc] = c.stencilFunc;
    w[kSStencilRef] = c.stencilRef;
    w[kSStencilRead] = c.stencilRead;
    w[kSStencilWrite] = c.stencilWrite;
    w[kSKeep] = c.keep;
    for (int st = 0; st < d.stages; ++st) {
        if (d.bound[st])
            w[kSBound] |= 1u << st;
        const Draw::StageConfig &sc = c.stage[st];
        const uint32_t words[kStageWords] = {sc.colorOp,
                                             sc.colorArg1,
                                             sc.colorArg2,
                                             sc.alphaOp,
                                             sc.alphaArg1,
                                             sc.alphaArg2,
                                             sc.addressU,
                                             sc.addressV,
                                             sc.border,
                                             bitsOf(sc.bump[0]),
                                             bitsOf(sc.bump[1]),
                                             bitsOf(sc.bump[2]),
                                             bitsOf(sc.bump[3]),
                                             bitsOf(sc.luminanceScale),
                                             bitsOf(sc.luminanceOffset),
                                             sc.colorArg0,
                                             sc.alphaArg0,
                                             bitsOf(sc.constant.r),
                                             bitsOf(sc.constant.g),
                                             bitsOf(sc.constant.b),
                                             bitsOf(sc.constant.a),
                                             bitsOf(sc.colorScale),
                                             bitsOf(sc.alphaScale)};
        std::copy(std::begin(words), std::end(words), w.begin() + kSStage + st * kStageWords);
    }
    if (!_states.empty() && w == _lastState)
        return _lastStateAt;
    _lastStateAt = uint32_t(_states.size());
    _states.insert(_states.end(), w.begin(), w.end());
    _lastState = std::move(w);
    return _lastStateAt;
}

void GpuRaster::add(const Draw &d, const std::vector<std::array<ClipVertex, 3>> &triangles) {
    if (triangles.empty())
        return;
    if (d.program) {
        const std::optional<Draw> stages = withoutShader(d);
        if (!stages)
            return; // canDraw said so
        // Its vertices' coordinates, four floats a set (PixelShader::pack),
        // as the stages take them.
        const uint32_t sets = d.program->shader->sets();
        std::vector<std::array<ClipVertex, 3>> moved = triangles;
        for (auto &t : moved)
            for (ClipVertex &v : t)
                for (uint32_t set = 1; set < sets; ++set)
                    std::copy_n(v.tex[size_t(set) * 2], 2, v.tex[set]);
        add(*stages, moved);
        return;
    }
    Resident *target = resident(d.target);
    Resident *depth = (d.cfg.zTest || d.cfg.stencil) && d.depth ? resident(d.depth) : nullptr;
    // Draws without depth go into the batch of the target's depth buffer as
    // well, rather than starting another.
    use(target, depth ? depth : (target == _target ? _depth : nullptr));
    const uint32_t state = stateRecord(d);
    for (const auto &t : triangles)
        addTriangle(d, state, t[0], t[1], t[2]);
}

// As Draw::rasterize sets a triangle up: its bounds, its edges (in
// doubles), the span of pixels inside on each row, its values' planes, and
// each stage's mip level.
void GpuRaster::addTriangle(const Draw &d, uint32_t state, const ClipVertex &a, const ClipVertex &b,
                            const ClipVertex &c) {
    const Viewport &vp = d.viewport;
    const int left = std::max(vp.x, 0);
    const int top = std::max(vp.y, 0);
    const int right = std::min(vp.x + vp.width, d.target->d.width);
    const int bottom = std::min(vp.y + vp.height, d.target->d.height);
    const int x0 = std::max(left, int(std::ceil(std::min({a.x, b.x, c.x}))));
    const int x1 = std::min(right - 1, int(std::floor(std::max({a.x, b.x, c.x}))));
    const int y0 = std::max(top, int(std::ceil(std::min({a.y, b.y, c.y}))));
    const int y1 = std::min(bottom - 1, int(std::floor(std::max({a.y, b.y, c.y}))));
    if (x0 > x1 || y0 > y1)
        return;
    double area = double(b.x - a.x) * (c.y - a.y) - double(c.x - a.x) * (b.y - a.y);
    if (area == 0)
        return;
    const ClipVertex *v[3] = {&a, &b, &c};
    const double sign = area > 0 ? 1 : -1;
    area *= sign;
    struct Edge {
        double a;
        double b;
        double c;
        bool topLeft;
    } e[3];
    for (int i = 0; i < 3; ++i) {
        const ClipVertex &p = *v[(i + 1) % 3];
        const ClipVertex &q = *v[(i + 2) % 3];
        e[i].a = sign * (p.y - q.y);
        e[i].b = sign * (q.x - p.x);
        e[i].c = sign * (double(p.x) * q.y - double(q.x) * p.y);
        e[i].topLeft = e[i].a > 0 || (e[i].a == 0 && e[i].b > 0);
    }
    // Each row's pixels inside, as the software one finds them.
    const uint32_t spansAt = uint32_t(_spans.size());
    bool any = false;
    for (int y = y0; y <= y1; ++y) {
        double from = x0;
        double to = x1;
        bool empty = false;
        for (const Edge &ed : e) {
            const double rest = ed.b * y + ed.c;
            if (ed.a > 0)
                from = std::max(from, std::floor(-rest / ed.a) - 1);
            else if (ed.a < 0)
                to = std::min(to, std::ceil(-rest / ed.a) + 1);
            else if (rest < 0 || (rest == 0 && !ed.topLeft))
                empty = true;
        }
        uint32_t span = 1; // none: from 1 to 0
        if (!empty && from <= to) {
            auto inside = [&](int x) {
                for (const Edge &ed : e) {
                    const double w = ed.a * x + ed.b * y + ed.c;
                    if (!(w > 0 || (w == 0 && ed.topLeft)))
                        return false;
                }
                return true;
            };
            int first = int(from);
            int last = int(to);
            while (first <= last && !inside(first))
                ++first;
            while (last >= first && !inside(last))
                --last;
            if (first <= last) {
                span = uint32_t(first) | uint32_t(last) << 16;
                any = true;
            }
        }
        _spans.push_back(span);
    }
    if (!any) {
        _spans.resize(spansAt);
        return;
    }
    const size_t primAt = _prims.size();
    _prims.resize(primAt + kPrimWords, 0);
    uint32_t *const w = _prims.data() + primAt;
    w[kPState] = state;
    w[kPX0] = uint32_t(x0);
    w[kPY0] = uint32_t(y0);
    w[kPRows] = uint32_t(y1 - y0 + 1);
    w[kPSpans] = spansAt;
    // Attributes divided by w, and each stage's mip level.
    const int stages = d.stages;
    const int count = 8 + 2 * stages;
    float attr[3][kAttributes];
    for (int i = 0; i < 3; ++i) {
        const ClipVertex &p = *v[i];
        const float rhw = p.w;
        const float plain[8] = {p.diffuse.r,  p.diffuse.g,  p.diffuse.b,  p.diffuse.a,
                                p.specular.r, p.specular.g, p.specular.b, p.specular.a};
        for (int k = 0; k < 8; ++k)
            attr[i][k] = plain[k] * rhw;
        for (int st = 0; st < stages; ++st)
            attr[i][8 + 2 * st] = p.tex[st][0] * rhw, attr[i][9 + 2 * st] = p.tex[st][1] * rhw;
    }
    for (int st = 0; st < stages; ++st) {
        const DecodedTexture *t = d.bound[st];
        if (!t || t->levels.empty())
            continue; // width 0: no texture
        float lod = 0;
        const double du1 = (b.tex[st][0] - a.tex[st][0]) * t->levels[0].width;
        const double dv1 = (b.tex[st][1] - a.tex[st][1]) * t->levels[0].height;
        const double du2 = (c.tex[st][0] - a.tex[st][0]) * t->levels[0].width;
        const double dv2 = (c.tex[st][1] - a.tex[st][1]) * t->levels[0].height;
        const double texels = std::fabs(du1 * dv2 - du2 * dv1);
        if (texels > 0)
            lod = float(0.5 * maths::log2(texels / area));
        const Draw::StageConfig &sc = d.cfg.stage[st];
        size_t level = 0;
        if (sc.mipFilter >= 2 && lod > 0)
            level = std::min(t->levels.size() - 1, size_t(sc.mipFilter == 3 ? std::lround(lod) : int(lod)));
        const TextureSlot &slot = textureSlot(*t);
        const auto &l = slot.levels[level];
        const uint32_t at = kPSampler + uint32_t(st) * kSamplerWords;
        w[at] = l[0];
        w[at + 1] = l[1];
        w[at + 2] = l[2];
        w[at + 3] = l[3];
        w[at + 4] = (lod > 0 ? sc.minFilter : sc.magFilter) >= 2;
    }
    for (int k = 0; k < 8; ++k)
        w[kPFlat + uint32_t(k)] = bitsOf(attr[0][k] / a.w); // the first vertex's colours
    // z, 1/w and the attributes as planes: f = fx x + fy y + f0, x and y
    // from the triangle's own corner: from the screen's, a steep plane's f0
    // is far larger than its values, and takes bits the kernel's floats need.
    double start[3];
    for (int i = 0; i < 3; ++i)
        start[i] = e[i].a * x0 + e[i].b * y0 + e[i].c;
    float values[3][2 + kAttributes];
    for (int i = 0; i < 3; ++i) {
        values[i][0] = v[i]->z;
        values[i][1] = v[i]->w;
        for (int k = 0; k < count; ++k)
            values[i][2 + k] = attr[i][k];
    }
    for (int k = 0; k < 2 + count; ++k) {
        const double fx = (e[0].a * values[0][k] + e[1].a * values[1][k] + e[2].a * values[2][k]) / area;
        const double fy = (e[0].b * values[0][k] + e[1].b * values[1][k] + e[2].b * values[2][k]) / area;
        const double f0 = (start[0] * values[0][k] + start[1] * values[1][k] + start[2] * values[2][k]) / area;
        w[kPPlanes + uint32_t(k)] = bitsOf(float(fx));
        w[kPPlanes + kValues + uint32_t(k)] = bitsOf(float(fy));
        w[kPPlanes + 2 * kValues + uint32_t(k)] = bitsOf(float(f0));
    }
    _bounds.push_back({x0, y0, x1, y1});
}

Error GpuRaster::flush() {
    if (!pending())
        return Error::success();
    Resident &target = *_target;
    const uint32_t width = uint32_t(target.width);
    const uint32_t height = uint32_t(target.height);
    const uint32_t tilesX = (width + kTile - 1) / kTile;
    const uint32_t tilesY = (height + kTile - 1) / kTile;
    // The tiles' lists, each in drawing order.
    const size_t prims = _bounds.size();
    const uint32_t tiles = tilesX * tilesY;
    std::vector<uint32_t> counts(size_t(tiles), 0);
    for (const auto &b : _bounds)
        for (int ty = b[1] / kTile; ty <= b[3] / kTile; ++ty)
            for (int tx = b[0] / kTile; tx <= b[2] / kTile; ++tx)
                ++counts[size_t(ty) * tilesX + size_t(tx)];
    // The batch: states, triangles, spans, tile offsets, tile lists, active tiles.
    const uint32_t primsBase = uint32_t(_states.size());
    const uint32_t spansBase = primsBase + uint32_t(_prims.size());
    const uint32_t offsetsBase = spansBase + uint32_t(_spans.size());
    std::vector<uint32_t> offsets(size_t(tiles) + 1, 0);
    for (uint32_t t = 0; t < tiles; ++t)
        offsets[t + 1] = offsets[t] + counts[t];
    const uint32_t listBase = offsetsBase + tiles + 1;
    const uint32_t activeBase = listBase + offsets[tiles];
    std::vector<uint32_t> active;
    for (uint32_t t = 0; t < tiles; ++t)
        if (counts[t])
            active.push_back(t);
    std::vector<uint32_t> batch;
    batch.reserve(size_t(activeBase) + active.size());
    batch.insert(batch.end(), _states.begin(), _states.end());
    batch.insert(batch.end(), _prims.begin(), _prims.end());
    for (size_t p = 0; p < prims; ++p) { // the spans' offsets (and a blit's pixels'), in the batch
        uint32_t *w = batch.data() + primsBase + p * kPrimWords;
        w[kPSpans] += spansBase;
        if (w[kPClear] & 4)
            w[kPClearColor] += spansBase;
    }
    batch.insert(batch.end(), _spans.begin(), _spans.end());
    batch.insert(batch.end(), offsets.begin(), offsets.end());
    std::vector<uint32_t> list(offsets[tiles]);
    std::vector<uint32_t> fill(offsets.begin(), offsets.end() - 1);
    int top = int(height);
    int bottom = -1;
    for (size_t p = 0; p < prims; ++p) {
        const auto &b = _bounds[p];
        top = std::min(top, b[1]);
        bottom = std::max(bottom, b[3]);
        for (int ty = b[1] / kTile; ty <= b[3] / kTile; ++ty)
            for (int tx = b[0] / kTile; tx <= b[2] / kTile; ++tx)
                list[fill[size_t(ty) * tilesX + size_t(tx)]++] = primsBase + uint32_t(p) * kPrimWords;
    }
    batch.insert(batch.end(), list.begin(), list.end());
    batch.insert(batch.end(), active.begin(), active.end());
    Resident *depth = _depth;
    _states.clear();
    _lastState.clear();
    _prims.clear();
    _spans.clear();
    _bounds.clear();

    // The surfaces' copies up to date, texture memory (at least a word, all
    // of it again in a new buffer), then the run.
    Error e = send(target);
    if (!e && depth)
        e = send(*depth);
    if (!e && !_noDepth)
        e = _gpu->createBuffer(4, _noDepth);
    if (_texWords.empty())
        _texWords.push_back(0);
    const gfx::ComputeBuffer oldTex = _texBuffer;
    if (!e)
        e = ensureBuffer(_texBuffer, _texCapacity, uint32_t(_texWords.size() * 4));
    if (_texBuffer != oldTex)
        _texUploaded = 0;
    if (!e)
        e = ensureBuffer(_batchBuffer, _batchCapacity, uint32_t(batch.size() * 4));
    if (e)
        return e;
    if (_texUploaded > _texWords.size())
        _texUploaded = 0;
    if (_texUploaded < _texWords.size()) {
        _gpu->upload(_texBuffer, _texUploaded * 4, _texWords.data() + _texUploaded,
                     uint32_t(_texWords.size() - _texUploaded) * 4);
        _texUploaded = uint32_t(_texWords.size());
    }
    _gpu->upload(_batchBuffer, 0, batch.data(), uint32_t(batch.size() * 4), true);
    Params p{};
    p.width = width, p.height = height, p.tilesX = tilesX, p.activeCount = uint32_t(active.size());
    p.depthWidth = depth ? uint32_t(depth->width) : 0;
    p.depthHeight = depth ? uint32_t(depth->height) : 0;
    p.tileOffsets = offsetsBase, p.tileList = listBase, p.activeTiles = activeBase;
    if (!active.empty())
        _gpu->dispatch(_kernel, {_batchBuffer, _texBuffer}, {target.buffer, depth ? depth->buffer : _noDepth}, &p,
                       sizeof p, uint32_t(active.size()));
    _gpu->flush();
    // What it drew, for sync to bring back.
    auto drawn = [&](Resident &r, int rowTop, int rowBottom) {
        rowBottom = std::min(rowBottom, r.height - 1);
        if (rowTop > rowBottom)
            return;
        r.drawnTop = r.drawnBottom < r.drawnTop ? rowTop : std::min(r.drawnTop, rowTop);
        r.drawnBottom = std::max(r.drawnBottom, rowBottom);
    };
    drawn(target, top, bottom);
    if (depth)
        drawn(*depth, top, bottom);
    // Texture memory starts again once it's large: what's in use is added
    // again as it's used.
    constexpr size_t kMostWords = size_t(64) << 20;
    if (_texWords.size() > kMostWords) {
        _texWords.clear();
        _texUploaded = 0;
        _textures.clear();
    }
    return Error::success();
}

} // namespace reluva::x86::dx

namespace reluva::x86 {

dx::GpuRaster *DirectX::State::gpuRaster() {
    if (!gpuTried) {
        gpuTried = true;
        std::string error;
        gpu = dx::GpuRaster::create(error);
        // Said in the program's output, so a player can tell which draws.
        if (process.output)
            process.output(gpu ? "Reluva: drawing 3D on the GPU (" + gpu->deviceName() + ")"
                               : "Reluva: no GPU to draw 3D on (" + error + "), so the processor draws it");
        if (!gpu)
            owner.drawThreads = DirectX::DrawThreads::kAuto;
    }
    return gpu.get();
}

} // namespace reluva::x86
