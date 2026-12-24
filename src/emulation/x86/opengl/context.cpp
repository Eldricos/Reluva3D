// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A context's commands and its plain state: errors, display lists, the
// matrices, and the attribute stack.

#include "emulation/x86/opengl/context.h"

#include "common/maths.h"
#include "emulation/x86/opengl/gl_words.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reluva::x86::gl {

namespace {

// What glEnable takes, which bit of glPushAttrib's saves it besides
// GL_ENABLE_BIT, and which of the kinds of state it is.
struct Capability {
    uint32_t name;
    Cap cap;
    uint32_t group;
};
constexpr Capability kCapabilities[] = {
    {kAlphaTest, Cap::kAlphaTest, kColorBufferBit},
    {kAutoNormal, Cap::kAutoNormal, kEvalBit},
    {kBlend, Cap::kBlend, kColorBufferBit},
    {kColorLogicOp, Cap::kColorLogicOp, kColorBufferBit},
    {kColorMaterial, Cap::kColorMaterial, kLightingBit},
    {kCullFace, Cap::kCullFace, kPolygonBit},
    {kDepthTest, Cap::kDepthTest, kDepthBufferBit},
    {kDither, Cap::kDither, kColorBufferBit},
    {kFog, Cap::kFog, kFogBit},
    {kIndexLogicOp, Cap::kIndexLogicOp, kColorBufferBit},
    {kLighting, Cap::kLighting, kLightingBit},
    {kLineSmooth, Cap::kLineSmooth, kLineBit},
    {kLineStipple, Cap::kLineStipple, kLineBit},
    {kNormalize, Cap::kNormalize, kTransformBit},
    {kPointSmooth, Cap::kPointSmooth, kPointBit},
    {kPolygonOffsetFill, Cap::kPolygonOffsetFill, kPolygonBit},
    {kPolygonOffsetLine, Cap::kPolygonOffsetLine, kPolygonBit},
    {kPolygonOffsetPoint, Cap::kPolygonOffsetPoint, kPolygonBit},
    {kPolygonSmooth, Cap::kPolygonSmooth, kPolygonBit},
    {kPolygonStipple, Cap::kPolygonStipple, kPolygonBit},
    {kRescaleNormal, Cap::kRescaleNormal, kTransformBit},
    {kScissorTest, Cap::kScissorTest, kScissorBit},
    {kSharedTexturePalette, Cap::kSharedPalette, kTextureBit},
    {kStencilTest, Cap::kStencilTest, kStencilBufferBit},
};
// Names that follow one another, and so do their Caps.
struct CapabilityRange {
    uint32_t first;
    uint32_t count;
    Cap cap;
    uint32_t group;
};
constexpr CapabilityRange kRanges[] = {
    {kLight0, kLights, Cap::kLight0, kLightingBit},
    {kClipPlane0, kClipPlanes, Cap::kClipPlane0, kTransformBit},
    {kMap1Color4, 9, Cap::kMap1, kEvalBit},
    {kMap2Color4, 9, Cap::kMap2, kEvalBit},
};

// Which of `enabled` a name is; none for what isn't one.
std::optional<size_t> capabilityOf(uint32_t name, int unit) {
    for (const Capability &c : kCapabilities)
        if (c.name == name)
            return size_t(c.cap);
    for (const CapabilityRange &r : kRanges)
        if (name >= r.first && name < r.first + r.count)
            return size_t(r.cap) + (name - r.first);
    const size_t first = size_t(Cap::kTexture) + size_t(6 * unit);
    if (name == kTexture1d || name == kTexture2d)
        return first + (name - kTexture1d);
    if (name >= kTextureGenS && name <= kTextureGenQ)
        return first + 2 + (name - kTextureGenS);
    return std::nullopt;
}

// The group of glPushAttrib's an `enabled` is in.
uint32_t groupOf(size_t cap) {
    for (const Capability &c : kCapabilities)
        if (size_t(c.cap) == cap)
            return c.group;
    for (const CapabilityRange &r : kRanges)
        if (cap >= size_t(r.cap) && cap < size_t(r.cap) + r.count)
            return r.group;
    return kTextureBit;
}

// Whether a command leaves what waiting triangles go through as it was.
bool keepsDrawing(Op op) {
    return op <= Op::kDisable || (op >= Op::kMatrixMode && op <= Op::kTranslate) || op == Op::kLight ||
           op == Op::kColorMaterial || op == Op::kShadeModel || op == Op::kFrontFace || op == Op::kCullFace ||
           op == Op::kActiveTexture || op == Op::kBindTexture || op == Op::kHint;
}

bool allowedInside(Op op) {
    return op <= Op::kEvalPoint2 || op == Op::kEnd || op == Op::kCallList || op == Op::kCallLists;
}

} // namespace

Matrix Matrix::operator*(const Matrix &o) const {
    Matrix r;
    for (size_t c = 0; c < 4; ++c)
        for (size_t row = 0; row < 4; ++row) {
            float sum = 0;
            for (size_t k = 0; k < 4; ++k)
                sum += m[k * 4 + row] * o.m[c * 4 + k];
            r.m[c * 4 + row] = sum;
        }
    return r;
}

Vector Matrix::operator*(const Vector &v) const {
    Vector r{};
    for (size_t row = 0; row < 4; ++row)
        r[row] = m[row] * v[0] + m[4 + row] * v[1] + m[8 + row] * v[2] + m[12 + row] * v[3];
    return r;
}

Vector Matrix::row(const Vector &v) const {
    Vector r{};
    for (size_t c = 0; c < 4; ++c)
        r[c] = m[4 * c] * v[0] + m[4 * c + 1] * v[1] + m[4 * c + 2] * v[2] + m[4 * c + 3] * v[3];
    return r;
}

Matrix Matrix::transposed() const {
    Matrix r;
    for (size_t c = 0; c < 4; ++c)
        for (size_t row = 0; row < 4; ++row)
            r.m[c * 4 + row] = m[row * 4 + c];
    return r;
}

// By elimination, taking the largest number left in each column.
Matrix Matrix::inverse() const {
    double a[4][8]{};
    for (size_t r = 0; r < 4; ++r) {
        for (size_t c = 0; c < 4; ++c)
            a[r][c] = double(m[c * 4 + r]);
        a[r][4 + r] = 1;
    }
    for (size_t c = 0; c < 4; ++c) {
        size_t best = c;
        for (size_t r = c + 1; r < 4; ++r)
            if (std::fabs(a[r][c]) > std::fabs(a[best][c]))
                best = r;
        if (a[best][c] == 0) {
            Matrix none;
            none.m.fill(0);
            return none;
        }
        std::swap(a[c], a[best]);
        const double by = a[c][c];
        for (double &v : a[c])
            v /= by;
        for (size_t r = 0; r < 4; ++r) {
            const double times = a[r][c];
            if (r != c && times != 0)
                for (size_t k = 0; k < 8; ++k)
                    a[r][k] -= times * a[c][k];
        }
    }
    Matrix r;
    for (size_t row = 0; row < 4; ++row)
        for (size_t c = 0; c < 4; ++c)
            r.m[c * 4 + row] = float(a[row][4 + c]);
    return r;
}

Context::Context(DirectX::State &s, std::shared_ptr<dx::Device> device) : _s(s), _device(std::move(device)) {
    state.enabled[size_t(Cap::kDither)] = true;
    state.stipple.fill(0xffffffff);
    // The first light alone is white.
    state.lighting.lights[0].diffuse = state.lighting.lights[0].specular = {1, 1, 1, 1};
    for (Unit &u : state.texture.units) {
        u.bound1d = _noTexture1d;
        u.bound2d = _noTexture2d;
        u.rgb.operand = {kSrcColor, kSrcColor, kSrcAlpha};
        u.alpha.operand = {kSrcAlpha, kSrcAlpha, kSrcAlpha};
        for (size_t i = 0; i < 2; ++i)
            u.generate[i].object[i] = u.generate[i].eye[i] = 1;
    }
    _noTexture1d->target = kTexture1d;
    _noTexture2d->target = kTexture2d;
    pixelMaps.fill({0});
    matrixChanged();
}

Context::~Context() {
    if (_drawable)
        flush();
}

void Context::setDrawable(const std::shared_ptr<Drawable> &drawable) {
    if (_drawable)
        flush();
    const bool first = !_drawable && drawable && state.viewport.width == 0;
    _drawable = drawable;
    _draw.reset();
    if (first) { // a context's first window gives it its viewport
        state.viewport.width = state.scissor.width = drawable->width;
        state.viewport.height = state.scissor.height = drawable->height;
        if (!drawable->doubled)
            state.color.drawBuffer = state.pixel.readBuffer = kFront;
    }
}

void Context::error(uint32_t code) {
    if (!_error)
        _error = code;
}

uint32_t Context::takeError() {
    return std::exchange(_error, 0);
}

bool Context::refusedInside() {
    if (_inside)
        error(kInvalidOperation);
    return _inside;
}

// Display lists.

void Context::newList(uint32_t name, uint32_t mode) {
    if (!name)
        return error(kInvalidValue);
    if (mode != kCompile && mode != kCompileAndExecute)
        return error(kInvalidEnum);
    if (_list || _inside)
        return error(kInvalidOperation);
    _list = std::make_shared<DisplayList>();
    _listName = name;
    _executing = mode == kCompileAndExecute;
}

void Context::endList() {
    if (!_list || _inside)
        return error(kInvalidOperation);
    shared->lists[_listName] = std::move(_list);
    _list.reset();
}

uint32_t Context::genLists(int count) {
    if (count < 0) {
        error(kInvalidValue);
        return 0;
    }
    if (refusedInside() || !count)
        return 0;
    // The first gap that's long enough.
    uint32_t first = 1;
    for (const auto &[name, list] : shared->lists) {
        if (name >= first + uint32_t(count))
            break;
        first = std::max(first, name + 1);
    }
    for (uint32_t i = 0; i < uint32_t(count); ++i)
        shared->lists[first + i] = std::make_shared<DisplayList>();
    return first;
}

void Context::deleteLists(uint32_t first, int count) {
    if (count < 0)
        return error(kInvalidValue);
    const auto from = shared->lists.lower_bound(first);
    auto to = from;
    while (to != shared->lists.end() && to->first - first < uint32_t(count))
        ++to;
    shared->lists.erase(from, to);
}

void Context::runList(uint32_t name) {
    const auto found = shared->lists.find(name);
    if (found == shared->lists.end() || _depth >= kListDepth)
        return;
    const std::shared_ptr<DisplayList> list = found->second; // which may delete itself
    ++_depth;
    for (size_t i = 0; i + 1 < list->words.size();) {
        const size_t count = list->words[i + 1];
        run(Op(list->words[i]), std::span(list->words).subspan(i + 2, count));
        i += 2 + count;
    }
    --_depth;
}

void Context::issue(Op op, std::span<const uint32_t> words) {
    if (_list && op != Op::kProxyTexImage) {
        _list->words.push_back(uint32_t(op));
        _list->words.push_back(uint32_t(words.size()));
        _list->words.insert(_list->words.end(), words.begin(), words.end());
        if (!_executing)
            return;
    }
    run(op, words);
}

void Context::run(Op op, std::span<const uint32_t> w) {
    if (_inside && !allowedInside(op))
        return error(kInvalidOperation);
    if (!keepsDrawing(op))
        flush();
    const auto u = [&](size_t i) { return w[i]; };
    const auto n = [&](size_t i) { return int(w[i]); };
    const auto f = [&](size_t i) { return asFloat(w[i]); };
    const auto clamped = [&](size_t i) { return std::clamp(f(i), 0.0f, 1.0f); };
    const auto color = [&](size_t i) { return Color{f(i), f(i + 1), f(i + 2), f(i + 3)}; };
    const auto vector = [&](size_t i) { return Vector{f(i), f(i + 1), f(i + 2), f(i + 3)}; };
    const auto matrix = [&] {
        Matrix m;
        for (size_t i = 0; i < 16; ++i)
            m.m[i] = f(i);
        return m;
    };
    // Sets a state that has to be one of a run of names.
    const auto choose = [&](uint32_t &into, uint32_t value, uint32_t first, uint32_t last) {
        if (value < first || value > last)
            return error(kInvalidEnum);
        into = value;
    };
    switch (op) {
    case Op::kBegin:
        if (_inside)
            return error(kInvalidOperation);
        if (u(0) > kPolygon)
            return error(kInvalidEnum);
        _inside = true;
        _mode = u(0);
        _vertices.clear();
        break;
    case Op::kEnd: {
        if (!_inside)
            return error(kInvalidOperation);
        _inside = false;
        std::vector<uint32_t> order(_vertices.size());
        for (size_t i = 0; i < order.size(); ++i)
            order[i] = uint32_t(i);
        assemble(_mode, _vertices, order);
        break;
    }
    case Op::kVertex:
        if (_inside)
            _vertices.push_back(makeVertex(vector(0)));
        break;
    case Op::kColor:
        setColor(color(0));
        break;
    case Op::kNormal:
        state.current.normal = {f(0), f(1), f(2), 0};
        break;
    case Op::kTexCoord:
        if (u(0) < uint32_t(kUnits))
            state.current.tex[u(0)] = vector(1);
        break;
    case Op::kIndex:
        state.current.index = f(0);
        break;
    case Op::kEdgeFlag:
        state.current.edge = u(0) != 0;
        break;
    case Op::kMaterial:
        setMaterial(u(0), u(1), w.subspan(2));
        break;
    case Op::kEvalCoord1:
        evalCoord(f(0), std::nullopt);
        break;
    case Op::kEvalCoord2:
        evalCoord(f(0), f(1));
        break;
    case Op::kEvalPoint1: {
        const auto &e = state.evaluators;
        evalCoord(gridAt(n(0), e.segments1, e.domain1[0], e.domain1[1]), std::nullopt);
        break;
    }
    case Op::kEvalPoint2: {
        const auto &e = state.evaluators;
        evalCoord(gridAt(n(0), e.segments2[0], e.domain2[0], e.domain2[1]),
                  gridAt(n(1), e.segments2[1], e.domain2[2], e.domain2[3]));
        break;
    }
    case Op::kEvalMesh1:
    case Op::kEvalMesh2:
        evalMesh(w);
        break;
    case Op::kMap:
        setMap(w);
        break;
    case Op::kMapGrid1:
        if (n(0) < 1)
            return error(kInvalidValue);
        state.evaluators.segments1 = n(0);
        state.evaluators.domain1 = {f(1), f(2)};
        break;
    case Op::kMapGrid2:
        if (n(0) < 1 || n(3) < 1)
            return error(kInvalidValue);
        state.evaluators.segments2 = {n(0), n(3)};
        state.evaluators.domain2 = {f(1), f(2), f(4), f(5)};
        break;
    case Op::kRasterPos:
        rasterPosition(vector(0));
        break;
    case Op::kRect: {
        std::vector<Vertex> corners;
        for (const auto &[x, y] : {std::pair(f(0), f(1)), {f(2), f(1)}, {f(2), f(3)}, {f(0), f(3)}})
            corners.push_back(makeVertex({x, y, 0, 1}));
        assemble(kPolygon, corners, {0, 1, 2, 3});
        break;
    }
    case Op::kCallList:
        runList(u(0));
        break;
    case Op::kCallLists:
        for (const uint32_t name : w)
            runList(state.listBase + name);
        break;
    case Op::kListBase:
        state.listBase = u(0);
        break;
    case Op::kEnable:
    case Op::kDisable:
        enable(u(0), op == Op::kEnable);
        break;

    case Op::kMatrixMode:
        choose(state.transform.mode, u(0), kModelview, kTexture);
        break;
    case Op::kLoadMatrix:
        matrices().back() = matrix();
        matrixChanged();
        break;
    case Op::kMultMatrix:
        matrices().back() = matrices().back() * matrix();
        matrixChanged();
        break;
    case Op::kPushMatrix:
        if (matrices().size() >= (state.transform.mode == kModelview ? kMatrixDepth : kSmallMatrixDepth))
            return error(kStackOverflow);
        matrices().push_back(matrices().back());
        break;
    case Op::kPopMatrix:
        if (matrices().size() == 1)
            return error(kStackUnderflow);
        matrices().pop_back();
        matrixChanged();
        break;
    case Op::kRotate: {
        const float length = std::sqrt(f(1) * f(1) + f(2) * f(2) + f(3) * f(3));
        if (length == 0)
            break;
        const float x = f(1) / length;
        const float y = f(2) / length;
        const float z = f(3) / length;
        const float angle = f(0) * std::numbers::pi_v<float> / 180;
        const float c = maths::cos(angle);
        const float s = maths::sin(angle);
        const float r = 1 - c;
        Matrix m;
        m.m = {x * x * r + c,
               y * x * r + z * s,
               x * z * r - y * s,
               0,
               x * y * r - z * s,
               y * y * r + c,
               y * z * r + x * s,
               0,
               x * z * r + y * s,
               y * z * r - x * s,
               z * z * r + c,
               0,
               0,
               0,
               0,
               1};
        matrices().back() = matrices().back() * m;
        matrixChanged();
        break;
    }
    case Op::kScale: {
        Matrix m;
        m.m[0] = f(0), m.m[5] = f(1), m.m[10] = f(2);
        matrices().back() = matrices().back() * m;
        matrixChanged();
        break;
    }
    case Op::kTranslate: {
        Matrix m;
        m.m[12] = f(0), m.m[13] = f(1), m.m[14] = f(2);
        matrices().back() = matrices().back() * m;
        matrixChanged();
        break;
    }
    case Op::kViewport:
        if (n(2) < 0 || n(3) < 0)
            return error(kInvalidValue);
        state.viewport.x = n(0), state.viewport.y = n(1);
        state.viewport.width = n(2), state.viewport.height = n(3);
        break;
    case Op::kDepthRange:
        state.viewport.near = clamped(0);
        state.viewport.far = clamped(1);
        break;
    case Op::kClipPlane:
        if (u(0) - kClipPlane0 >= uint32_t(kClipPlanes))
            return error(kInvalidEnum);
        state.transform.planes[u(0) - kClipPlane0] = modelview().inverse().row(vector(1));
        break;

    case Op::kLight:
        if (u(0) - kLight0 >= uint32_t(kLights))
            return error(kInvalidEnum);
        setLight(int(u(0) - kLight0), u(1), w.subspan(2));
        break;
    case Op::kLightModel:
        switch (u(0)) {
        case kLightModelAmbient:
            if (w.size() < 5)
                return error(kInvalidEnum);
            state.lighting.ambient = color(1);
            break;
        case kLightModelLocalViewer:
            state.lighting.localViewer = f(1) != 0;
            break;
        case kLightModelTwoSide:
            state.lighting.twoSided = f(1) != 0;
            break;
        case kLightModelColorControl:
            state.lighting.separateSpecular = uint32_t(f(1)) == kSeparateSpecularColor;
            break;
        default:
            return error(kInvalidEnum);
        }
        break;
    case Op::kColorMaterial:
        if (u(0) != kFront && u(0) != kBack && u(0) != kFrontAndBack)
            return error(kInvalidEnum);
        state.lighting.colorFace = u(0);
        state.lighting.colorMode = u(1);
        if (on(Cap::kColorMaterial))
            setColor(state.current.color);
        break;
    case Op::kShadeModel:
        choose(state.lighting.shade, u(0), kFlat, kSmooth);
        break;
    case Op::kFrontFace:
        choose(state.polygon.front, u(0), kCw, kCcw);
        break;
    case Op::kCullFace:
        if (u(0) != kFront && u(0) != kBack && u(0) != kFrontAndBack)
            return error(kInvalidEnum);
        state.polygon.cull = u(0);
        break;
    case Op::kPolygonMode:
        if (u(1) < kPoint || u(1) > kFill || (u(0) != kFront && u(0) != kBack && u(0) != kFrontAndBack))
            return error(kInvalidEnum);
        if (u(0) != kBack)
            state.polygon.mode[0] = u(1);
        if (u(0) != kFront)
            state.polygon.mode[1] = u(1);
        break;
    case Op::kPolygonOffset:
        state.polygon.factor = f(0);
        state.polygon.units = f(1);
        break;
    case Op::kPolygonStipple:
        std::copy_n(w.begin(), 32, state.stipple.begin());
        break;
    case Op::kLineWidth:
        if (f(0) <= 0)
            return error(kInvalidValue);
        state.line.width = f(0);
        break;
    case Op::kLineStipple:
        state.line.factor = std::clamp(n(0), 1, 256);
        state.line.pattern = u(1) & 0xffff;
        break;
    case Op::kPointSize:
        if (f(0) <= 0)
            return error(kInvalidValue);
        state.point.size = f(0);
        break;
    case Op::kPointParameter:
        switch (u(0)) {
        case kPointSizeMin:
            state.point.least = f(1);
            break;
        case kPointSizeMax:
            state.point.most = f(1);
            break;
        case kPointFadeThresholdSize:
            state.point.fade = f(1);
            break;
        case kDistanceAttenuation:
            if (w.size() < 4)
                return error(kInvalidEnum);
            state.point.attenuation = {f(1), f(2), f(3)};
            break;
        default:
            return error(kInvalidEnum);
        }
        break;
    case Op::kFog:
        switch (u(0)) {
        case kFogMode: {
            const auto mode = uint32_t(f(1));
            if (mode != kLinear && mode != kExp && mode != kExp2)
                return error(kInvalidEnum);
            state.fog.mode = mode;
            break;
        }
        case kFogDensity:
            if (f(1) < 0)
                return error(kInvalidValue);
            state.fog.density = f(1);
            break;
        case kFogStart:
            state.fog.start = f(1);
            break;
        case kFogEnd:
            state.fog.end = f(1);
            break;
        case kFogIndex:
            state.fog.index = f(1);
            break;
        case kFogColor:
            if (w.size() < 5)
                return error(kInvalidEnum);
            state.fog.color = {clamped(1), clamped(2), clamped(3), clamped(4)};
            break;
        default:
            return error(kInvalidEnum);
        }
        break;

    case Op::kActiveTexture:
        if (u(0) - kTexture0 >= uint32_t(kUnits))
            return error(kInvalidEnum);
        state.texture.active = int(u(0) - kTexture0);
        break;
    case Op::kBindTexture: {
        if (u(0) != kTexture1d && u(0) != kTexture2d)
            return error(kInvalidEnum);
        Unit &unit = state.texture.units[size_t(state.texture.active)];
        const bool one = u(0) == kTexture1d;
        uint32_t &name = one ? unit.name1d : unit.name2d;
        std::shared_ptr<Texture> &bound = one ? unit.bound1d : unit.bound2d;
        const std::shared_ptr<Texture> t = u(1) ? texture(u(1)) : nullptr;
        if (t && t->target && t->target != u(0))
            return error(kInvalidOperation);
        if (t == bound || (!t && !name))
            break;
        flush();
        name = u(1);
        if (t)
            t->target = u(0);
        bound = t ? t : one ? _noTexture1d : _noTexture2d;
        break;
    }
    case Op::kTexParameter:
        setTextureParameter(w);
        break;
    case Op::kTexEnv:
        setEnvironment(w);
        break;
    case Op::kTexGen:
        setGenerate(w);
        break;
    case Op::kTexImage:
    case Op::kProxyTexImage:
        setImage(w);
        break;
    case Op::kTexSubImage:
        setSubImage(w);
        break;
    case Op::kCompressedTexImage:
        setCompressedImage(w);
        break;
    case Op::kColorTable:
        setColorTable(w);
        break;
    case Op::kColorSubTable:
        setColorSubTable(w);
        break;
    case Op::kCopyTexImage:
        copyImage(w);
        break;
    case Op::kCopyTexSubImage:
        copySubImage(w);
        break;
    case Op::kPrioritizeTexture:
        if (const auto t = shared->textures.find(u(0)); t != shared->textures.end())
            t->second->priority = clamped(1);
        break;

    case Op::kAlphaFunc:
        choose(state.color.alphaFunc, u(0), kNever, kAlways);
        state.color.alphaRef = clamped(1);
        break;
    case Op::kBlendFunc: {
        const auto isFactor = [](uint32_t v) {
            return v == kZero || v == kOne || (v >= kSrcColor && v <= kSrcAlphaSaturate);
        };
        if (!isFactor(u(0)) || !isFactor(u(1)))
            return error(kInvalidEnum);
        state.color.source = u(0);
        state.color.destination = u(1);
        break;
    }
    case Op::kLogicOp:
        choose(state.color.logicOp, u(0), kClear, kSet);
        break;
    case Op::kColorMask:
        for (size_t i = 0; i < 4; ++i)
            state.color.mask[i] = u(i) != 0;
        break;
    case Op::kIndexMask:
        state.color.indexMask = u(0);
        break;
    case Op::kDepthFunc:
        choose(state.depth.func, u(0), kNever, kAlways);
        break;
    case Op::kDepthMask:
        state.depth.mask = u(0) != 0;
        break;
    case Op::kStencilFunc:
        choose(state.stencil.func, u(0), kNever, kAlways);
        state.stencil.ref = n(1);
        state.stencil.read = u(2);
        break;
    case Op::kStencilMask:
        state.stencil.write = u(0);
        break;
    case Op::kStencilOp:
        for (size_t i = 0; i < 3; ++i)
            if (u(i) != kKeep && u(i) != kZero && u(i) != kReplace && u(i) != kIncr && u(i) != kDecr &&
                u(i) != kInvert && u(i) != kIncrWrap && u(i) != kDecrWrap)
                return error(kInvalidEnum);
        state.stencil.fail = u(0);
        state.stencil.depthFail = u(1);
        state.stencil.pass = u(2);
        break;
    case Op::kScissor:
        if (n(2) < 0 || n(3) < 0)
            return error(kInvalidValue);
        state.scissor.x = n(0), state.scissor.y = n(1);
        state.scissor.width = n(2), state.scissor.height = n(3);
        break;
    case Op::kClear:
        if (u(0) & ~(kColorBufferBit | kDepthBufferBit | kStencilBufferBit | kAccumBufferBit))
            return error(kInvalidValue);
        clear(u(0));
        break;
    case Op::kClearColor:
        state.color.clear = {clamped(0), clamped(1), clamped(2), clamped(3)};
        break;
    case Op::kClearDepth:
        state.depth.clear = clamped(0);
        break;
    case Op::kClearStencil:
        state.stencil.clear = n(0);
        break;
    case Op::kClearIndex:
        state.color.indexClear = f(0);
        break;
    case Op::kClearAccum:
        state.accumClear = color(0);
        break;
    case Op::kAccum:
        if (u(0) < gl::kAccum || u(0) > kAdd)
            return error(kInvalidEnum);
        accumulate(u(0), f(1));
        break;
    case Op::kDrawBuffer:
        if (u(0) != kNone && (u(0) < kFrontLeft || u(0) > kAux3))
            return error(kInvalidEnum);
        state.color.drawBuffer = u(0);
        break;
    case Op::kReadBuffer:
        choose(state.pixel.readBuffer, u(0), kFrontLeft, kAux3);
        break;

    case Op::kPixelZoom:
        state.pixel.zoomX = f(0);
        state.pixel.zoomY = f(1);
        break;
    case Op::kPixelTransfer: {
        auto &p = state.pixel;
        if (u(0) == gl::kMapColor)
            p.mapColor = f(1) != 0;
        else if (u(0) == gl::kMapStencil)
            p.mapStencil = f(1) != 0;
        else if (u(0) == kIndexShift)
            p.indexShift = int(f(1));
        else if (u(0) == kIndexOffset)
            p.indexOffset = int(f(1));
        else if (u(0) == kDepthScale)
            p.depthScale = f(1);
        else if (u(0) == kDepthBias)
            p.depthBias = f(1);
        else if (u(0) == kRedScale || u(0) == kRedBias)
            (u(0) == kRedScale ? p.scale : p.bias)[0] = f(1);
        else if (u(0) >= kGreenScale && u(0) <= kAlphaBias) // each one's scale, then its bias
            ((u(0) - kGreenScale) % 2 ? p.bias : p.scale)[1 + (u(0) - kGreenScale) / 2] = f(1);
        else
            return error(kInvalidEnum);
        break;
    }
    case Op::kPixelMap: {
        if (u(0) - kPixelMapIToI >= pixelMaps.size())
            return error(kInvalidEnum);
        std::vector<float> &map = pixelMaps[u(0) - kPixelMapIToI];
        map.clear();
        for (size_t i = 1; i < w.size(); ++i)
            map.push_back(f(i));
        break;
    }
    case Op::kBitmap:
        bitmap(w);
        break;
    case Op::kDrawPixels:
        if (n(0) < 0 || n(1) < 0)
            return error(kInvalidValue);
        drawPixels(n(0), n(1), u(2), u(3), w.subspan(4));
        break;
    case Op::kCopyPixels:
        if (n(2) < 0 || n(3) < 0)
            return error(kInvalidValue);
        copyPixels(n(0), n(1), n(2), n(3), u(4));
        break;

    case Op::kPushAttrib:
        pushAttributes(u(0));
        break;
    case Op::kPopAttrib:
        popAttributes();
        break;
    case Op::kHint:
        if (u(0) >= kPerspectiveCorrectionHint && u(0) <= kFogHint)
            state.hints[u(0) - kPerspectiveCorrectionHint] = u(1);
        else if (u(0) == kTextureCompressionHint)
            state.hints[5] = u(1);
        else // others (GL_WIN_phong_shading's, a driver's own) change nothing that has to be drawn
            return error(kInvalidEnum);
        break;

    case Op::kInitNames:
        if (_renderMode == kSelect) {
            endHits();
            _names.clear();
        }
        break;
    case Op::kLoadName:
        if (_renderMode != kSelect)
            break;
        if (_names.empty())
            return error(kInvalidOperation);
        endHits();
        _names.back() = u(0);
        break;
    case Op::kPushName:
        if (_renderMode != kSelect)
            break;
        if (_names.size() >= kNameDepth)
            return error(kStackOverflow);
        endHits();
        _names.push_back(u(0));
        break;
    case Op::kPopName:
        if (_renderMode != kSelect)
            break;
        if (_names.empty())
            return error(kStackUnderflow);
        endHits();
        _names.pop_back();
        break;
    case Op::kPassThrough:
        if (_renderMode == kFeedback) {
            feed(float(kPassThroughToken));
            feed(f(0));
        }
        break;
    }
}

// What's enabled.

void Context::enable(uint32_t cap, bool wanted) {
    const auto at = capabilityOf(cap, state.texture.active);
    if (!at)
        return error(kInvalidEnum);
    bool &now = state.enabled[*at];
    if (now == wanted)
        return;
    flush();
    now = wanted;
    if (cap == kSharedTexturePalette)
        sharedPaletteChanged();
    if (cap == gl::kColorMaterial && wanted)
        setColor(state.current.color); // the material takes the colour at once
}

std::optional<bool> Context::isEnabled(uint32_t cap) const {
    switch (cap) {
    case kVertexArray:
        return client.vertex.enabled;
    case kNormalArray:
        return client.normal.enabled;
    case kColorArray:
        return client.color.enabled;
    case kIndexArray:
        return client.index.enabled;
    case kEdgeFlagArray:
        return client.edge.enabled;
    case kTextureCoordArray:
        return client.tex[size_t(client.activeTexture)].enabled;
    default:
        break;
    }
    const auto at = capabilityOf(cap, state.texture.active);
    return at ? std::optional(state.enabled[*at]) : std::nullopt;
}

// The attribute stack: all of it is kept, and what the mask says put back.

void Context::pushAttributes(uint32_t mask) {
    if (_attributeStack.size() >= kAttributeDepth)
        return error(kStackOverflow);
    _attributeStack.emplace_back(mask, state);
}

void Context::popAttributes() {
    if (_attributeStack.empty())
        return error(kStackUnderflow);
    const auto [mask, old] = std::move(_attributeStack.back());
    _attributeStack.pop_back();
    restoreAttributes(mask, old);
}

void Context::restoreAttributes(uint32_t mask, const Attributes &old) {
    for (size_t i = 0; i < state.enabled.size(); ++i)
        if (mask & (kEnableBit | groupOf(i)))
            state.enabled[i] = old.enabled[i];
    if (mask & kCurrentBit)
        state.current = old.current;
    if (mask & kPointBit)
        state.point = old.point;
    if (mask & kLineBit)
        state.line = old.line;
    if (mask & kPolygonBit)
        state.polygon = old.polygon;
    if (mask & kPolygonStippleBit)
        state.stipple = old.stipple;
    if (mask & kPixelModeBit)
        state.pixel = old.pixel;
    if (mask & kLightingBit)
        state.lighting = old.lighting;
    if (mask & kFogBit)
        state.fog = old.fog;
    if (mask & kDepthBufferBit)
        state.depth = old.depth;
    if (mask & kAccumBufferBit)
        state.accumClear = old.accumClear;
    if (mask & kStencilBufferBit)
        state.stencil = old.stencil;
    if (mask & kViewportBit)
        state.viewport = old.viewport;
    if (mask & kTransformBit)
        state.transform = old.transform;
    if (mask & kColorBufferBit)
        state.color = old.color;
    if (mask & kHintBit)
        state.hints = old.hints;
    if (mask & kEvalBit)
        state.evaluators = old.evaluators;
    if (mask & kListBit)
        state.listBase = old.listBase;
    if (mask & kTextureBit)
        state.texture = old.texture;
    if (mask & kScissorBit)
        state.scissor = old.scissor;
}

// Matrices.

std::vector<Matrix> &Context::matrices() {
    switch (state.transform.mode) {
    case kProjection:
        return _projection;
    case kTexture:
        return _textureMatrix[size_t(state.texture.active)];
    default:
        return _modelview;
    }
}

void Context::matrixChanged() {
    if (state.transform.mode == kTexture)
        return;
    const std::array<float, 16> &p = projection().m;
    _distanceIsW = p[3] == 0 && p[7] == 0 && p[11] == -1 && p[15] == 0;
    if (state.transform.mode == kModelview)
        _normalsStale = true;
    else
        flush(); // the fog, and the clip planes' places, go by the projection
}

} // namespace reluva::x86::gl
