// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Primitives put together, clipped and placed in the window, and handed to
// Direct3D's pixel code (dx::Draw), whose pixels are centred on whole
// numbers, rows from the top: half a pixel, and the other way up, from
// OpenGL's.

#include "common/maths.h"
#include "emulation/x86/opengl/context.h"
#include "emulation/x86/opengl/gl_words.h"
#include "graphics/glide/glide_defs.h"

#include <algorithm>
#include <cmath>

namespace reluva::x86::gl {

using dx::ClipVertex;
using Triangle = std::array<ClipVertex, 3>;

namespace {

// Direct3D's numbers for the same things: D3DCMPFUNC, D3DBLEND and
// D3DSTENCILOP.
uint32_t compareOf(uint32_t func) {
    return func - kNever + 1;
}
uint32_t blendOf(uint32_t factor) {
    return factor <= kOne ? factor + 1 : factor - kSrcColor + 3;
}
uint32_t stencilOf(uint32_t op) {
    switch (op) {
    case kZero:
        return 2;
    case kReplace:
        return 3;
    case kIncr:
        return 4;
    case kDecr:
        return 5;
    case kInvert:
        return 6;
    case kIncrWrap:
        return 7;
    case kDecrWrap:
        return 8;
    default:
        return 1;
    }
}

ClipVertex between(const ClipVertex &a, const ClipVertex &b, float t) {
    const auto mix = [t](float p, float q) { return p + (q - p) * t; };
    const auto color = [&](const Color &p, const Color &q) {
        return Color{mix(p.r, q.r), mix(p.g, q.g), mix(p.b, q.b), mix(p.a, q.a)};
    };
    ClipVertex v{};
    v.x = mix(a.x, b.x), v.y = mix(a.y, b.y), v.z = mix(a.z, b.z), v.w = mix(a.w, b.w);
    v.diffuse = color(a.diffuse, b.diffuse);
    v.specular = color(a.specular, b.specular);
    for (size_t i = 0; i < size_t(kUnits); ++i)
        for (size_t c = 0; c < 2; ++c)
            v.tex[i][c] = mix(a.tex[i][c], b.tex[i][c]);
    return v;
}

// The same between two placed on the screen, where the colours and
// coordinates aren't straight: they are, divided by w.
ClipVertex betweenPlaced(const ClipVertex &a, const ClipVertex &b, float t) {
    const float w = a.w + (b.w - a.w) * t;
    ClipVertex v = between(a, b, w != 0 ? t * b.w / w : t);
    v.x = a.x + (b.x - a.x) * t, v.y = a.y + (b.y - a.y) * t, v.z = a.z + (b.z - a.z) * t;
    v.w = w;
    return v;
}

} // namespace

// How much shows through the fog at a distance.
float Context::fogAt(float distance) const {
    const Attributes::Fog &f = state.fog;
    float left = 1;
    if (f.mode == kLinear)
        left = f.end != f.start ? (f.end - distance) / (f.end - f.start) : 1;
    else if (f.mode == kExp)
        left = maths::exp(-f.density * distance);
    else
        left = maths::exp(-f.density * distance * f.density * distance);
    return std::clamp(left, 0.0f, 1.0f);
}

// What the vertices become on their way to the pixels.

ClipVertex Context::clipVertex(const Vertex &v, const Vertex &flat, bool back) const {
    ClipVertex c{};
    c.x = v.clip[0], c.y = v.clip[1], c.w = v.clip[3];
    c.z = (v.clip[2] + v.clip[3]) / 2; // Direct3D's volume starts at 0
    const Vertex &shown = state.lighting.shade == kFlat ? flat : v;
    c.diffuse = back ? shown.backColor : shown.color;
    c.specular = back ? shown.backSecondary : shown.secondary;
    c.specular.a = 1;
    if (on(Cap::kFog) && !_distanceIsW)
        c.specular.a = fogAt(std::fabs(v.eyeZ));
    for (size_t i = 0; i < size_t(kUnits); ++i) {
        const Vector &t = v.tex[size_t(_stageUnits[i])];
        const float q = t[3] != 0 ? t[3] : 1;
        c.tex[i][0] = t[0] / q;
        c.tex[i][1] = t[1] / q;
    }
    return c;
}

dx::TriangleSetup Context::setup() const {
    dx::TriangleSetup s;
    const Attributes::Viewport &v = state.viewport;
    s.viewport = {v.x, _drawable->height - v.y - v.height, v.width, v.height, v.near, v.far};
    bool any = false;
    for (int i = 0; i < kClipPlanes; ++i)
        any = any || state.enabled[size_t(Cap::kClipPlane0) + size_t(i)];
    if (!any)
        return s;
    // From clip coordinates with Direct3D's z back to the eye's.
    Matrix depth;
    depth.m[10] = 2;
    depth.m[14] = -1;
    // clip z = 2 z' - w
    const Matrix toEye = projection().inverse() * depth;
    for (int i = 0; i < kClipPlanes; ++i)
        if (state.enabled[size_t(Cap::kClipPlane0) + size_t(i)])
            s.planes.push_back(toEye.row(state.transform.planes[size_t(i)]));
    return s;
}

float Context::depthOffset(const Triangle &t) const {
    const double x1 = t[1].x - t[0].x;
    const double y1 = t[1].y - t[0].y;
    const double x2 = t[2].x - t[0].x;
    const double y2 = t[2].y - t[0].y;
    const double z1 = t[1].z - t[0].z;
    const double z2 = t[2].z - t[0].z;
    const double area = x1 * y2 - x2 * y1;
    double slope = 0;
    if (area != 0)
        slope = std::max(std::fabs(z1 * y2 - z2 * y1), std::fabs(z2 * x1 - z1 * x2)) / std::fabs(area);
    constexpr double kLeast = 1.0 / 0xffffff; // a step of the depth buffer
    return float(slope * double(state.polygon.factor) + kLeast * double(state.polygon.units));
}

const dx::TriangleSetup &Context::placing() {
    return _setup ? *_setup : _setup.emplace(setup());
}

bool Context::clipLine(ClipVertex &a, ClipVertex &b) {
    std::vector<std::array<float, 4>> planes = placing().planes;
    // The view volume's: x, y and z between -w (or 0) and w.
    for (const std::array<float, 4> &p :
         {std::array<float, 4>{1, 0, 0, 1}, {-1, 0, 0, 1}, {0, 1, 0, 1}, {0, -1, 0, 1}, {0, 0, 1, 0}, {0, 0, -1, 1}})
        planes.push_back(p);
    for (const std::array<float, 4> &p : planes) {
        const auto side = [&p](const ClipVertex &v) { return p[0] * v.x + p[1] * v.y + p[2] * v.z + p[3] * v.w; };
        const float da = side(a);
        const float db = side(b);
        if (da < 0 && db < 0)
            return false;
        if (da < 0)
            a = between(a, b, da / (da - db));
        else if (db < 0)
            b = between(a, b, da / (da - db));
    }
    return a.w > 0 && b.w > 0;
}

// Primitives.

// Vertices in an order, as triangles, lines or points. A polygon's are its
// fan's triangles, and only its own edges are drawn as lines or points.
void Context::assemble(uint32_t mode, const std::vector<Vertex> &v, const std::vector<uint32_t> &order) {
    if (!_drawable)
        return;
    if (_renderMode == kRender)
        prepare();
    const size_t n = order.size();
    const auto at = [&](size_t i) -> const Vertex & { return v[order[i]]; };
    const auto edge = [&](size_t i, uint32_t bit) { return at(i).edge ? bit : 0u; };
    switch (mode) {
    case kPoints:
        for (size_t i = 0; i < n; ++i)
            point(at(i), false, 0);
        break;
    case kLines:
        for (size_t i = 0; i + 1 < n; i += 2)
            line(at(i), at(i + 1), at(i + 1), false, true, 0);
        break;
    case kLineStrip:
    case kLineLoop:
        for (size_t i = 0; i + 1 < n; ++i)
            line(at(i), at(i + 1), at(i + 1), false, i == 0, 0);
        if (mode == kLineLoop && n > 1)
            line(at(n - 1), at(0), at(0), false, false, 0);
        break;
    case kTriangles:
        for (size_t i = 0; i + 2 < n; i += 3)
            triangle(at(i), at(i + 1), at(i + 2), at(i + 2), edge(i, 1) | edge(i + 1, 2) | edge(i + 2, 4));
        break;
    case kTriangleStrip:
        for (size_t i = 0; i + 2 < n; ++i) // every other one turned round
            triangle(at(i % 2 ? i + 1 : i), at(i % 2 ? i : i + 1), at(i + 2), at(i + 2), 7);
        break;
    case kTriangleFan:
        for (size_t i = 1; i + 1 < n; ++i)
            triangle(at(0), at(i), at(i + 1), at(i + 1), 7);
        break;
    case kQuads:
        for (size_t i = 0; i + 3 < n; i += 4) {
            triangle(at(i), at(i + 1), at(i + 2), at(i + 3), edge(i, 1) | edge(i + 1, 2));
            triangle(at(i), at(i + 2), at(i + 3), at(i + 3), edge(i + 2, 2) | edge(i + 3, 4));
        }
        break;
    case kQuadStrip:
        for (size_t i = 0; i + 3 < n; i += 2) {
            triangle(at(i), at(i + 1), at(i + 3), at(i + 3), 1 | 2);
            triangle(at(i), at(i + 3), at(i + 2), at(i + 3), 2 | 4);
        }
        break;
    case kPolygon:
        for (size_t i = 1; i + 1 < n; ++i)
            triangle(at(0), at(i), at(i + 1), at(0),
                     (i == 1 ? edge(0, 1) : 0) | edge(i, 2) | (i + 2 == n ? edge(n - 1, 4) : 0));
        break;
    default:
        break;
    }
    if (_waiting.size() > 4096) // some of the way there while the program goes on
        flush();
}

void Context::triangle(const Vertex &a, const Vertex &b, const Vertex &c, const Vertex &flat, uint32_t edges) {
    // Which way round it is in the window, from the clip coordinates, so
    // before it's clipped: positive is anticlockwise.
    const Vector &p = a.clip;
    const Vector &q = b.clip;
    const Vector &r = c.clip;
    const double area = double(p[0]) * (double(q[1]) * r[3] - double(r[1]) * q[3]) -
                        double(q[0]) * (double(p[1]) * r[3] - double(r[1]) * p[3]) +
                        double(r[0]) * (double(p[1]) * q[3] - double(q[1]) * p[3]);
    const bool front = (area > 0) == (state.polygon.front == kCcw);
    if (on(Cap::kCullFace) && (state.polygon.cull == kFrontAndBack || state.polygon.cull == (front ? kFront : kBack)))
        return;
    const uint32_t mode = state.polygon.mode[front ? 0 : 1];
    if (mode != kFill) {
        const Vertex *corners[3] = {&a, &b, &c};
        uint32_t offset = 0;
        if (on(mode == kLine ? Cap::kPolygonOffsetLine : Cap::kPolygonOffsetPoint)) {
            // The offset is the whole triangle's.
            Triangle t{clipVertex(a, a, false), clipVertex(b, b, false), clipVertex(c, c, false)};
            const dx::TriangleSetup &s = placing();
            if (t[0].w > 0 && t[1].w > 0 && t[2].w > 0) {
                for (ClipVertex &v : t)
                    v = s.project(v);
                offset = wordOf(depthOffset(t));
            }
        }
        for (size_t i = 0; i < 3; ++i) {
            if (!(edges >> i & 1))
                continue;
            if (mode == kLine)
                line(*corners[i], *corners[(i + 1) % 3], flat, !front, i == 0, offset);
            else
                point(state.lighting.shade == kFlat ? flat : *corners[i], !front, offset);
        }
        return;
    }
    std::vector<Triangle> placed;
    placing().add(clipVertex(a, flat, !front), clipVertex(b, flat, !front), clipVertex(c, flat, !front), placed);
    const bool moves = on(Cap::kPolygonOffsetFill);
    for (Triangle &t : placed) {
        const float offset = moves ? depthOffset(t) : 0;
        for (ClipVertex &v : t)
            v.x -= 0.5f, v.y -= 0.5f, v.z += offset;
        if (_renderMode == kSelect) {
            for (const ClipVertex &v : t)
                hit(v.z);
        } else if (_renderMode == kFeedback) {
            feed(float(kPolygonToken));
            feed(3);
            for (const ClipVertex &v : t)
                feedVertex(v);
        } else {
            _waiting.push_back(t);
        }
    }
}

// A rectangle on the screen as two triangles, all of one vertex.
void Context::rectangle(const ClipVertex &from, float width, float height, std::vector<Triangle> &to) const {
    ClipVertex a = from;
    ClipVertex b = from;
    ClipVertex c = from;
    ClipVertex d = from;
    b.x += width;
    c.x += width, c.y += height;
    d.y += height;
    to.push_back({a, b, c});
    to.push_back({a, c, d});
}

// A line as wide as it is, up and down if it's more across than up: the
// specification's own way, each pixel along it once.
void Context::line(const Vertex &from, const Vertex &to, const Vertex &flat, bool back, bool restart, uint32_t offset) {
    if (restart)
        _stippleCount = 0;
    ClipVertex a = clipVertex(from, flat, back);
    ClipVertex b = clipVertex(to, flat, back);
    if (!clipLine(a, b))
        return;
    const dx::TriangleSetup &s = placing();
    a = s.project(a), b = s.project(b);
    for (ClipVertex *v : {&a, &b})
        v->x -= 0.5f, v->y -= 0.5f, v->z += asFloat(offset);
    if (_renderMode == kSelect) {
        hit(a.z);
        hit(b.z);
        return;
    }
    if (_renderMode == kFeedback) {
        feed(float(restart ? kLineResetToken : kLineToken));
        feedVertex(a);
        feedVertex(b);
        return;
    }
    const bool across = std::fabs(b.x - a.x) >= std::fabs(b.y - a.y);
    const float half = std::max(std::round(state.line.width), 1.0f) / 2;
    const auto draw = [&](const ClipVertex &p, const ClipVertex &q) {
        ClipVertex corner[4] = {p, q, q, p};
        for (size_t i = 0; i < 4; ++i)
            (across ? corner[i].y : corner[i].x) += i < 2 ? -half : half;
        _waiting.push_back({corner[0], corner[1], corner[2]});
        _waiting.push_back({corner[0], corner[2], corner[3]});
    };
    if (!on(Cap::kLineStipple)) {
        draw(a, b);
        return;
    }
    // In runs of pixels whose bit of the pattern is set.
    const float length = across ? std::fabs(b.x - a.x) : std::fabs(b.y - a.y);
    const int pixels = int(std::ceil(length));
    const auto shown = [&](int i) {
        return (state.line.pattern >> ((_stippleCount + i) / state.line.factor % 16) & 1) != 0;
    };
    for (int i = 0; i < pixels;) {
        int end = i + 1;
        while (end < pixels && shown(end) == shown(i))
            ++end;
        if (shown(i))
            draw(betweenPlaced(a, b, float(i) / length), betweenPlaced(a, b, std::min(float(end) / length, 1.0f)));
        i = end;
    }
    _stippleCount += pixels;
}

void Context::point(const Vertex &vertex, bool back, uint32_t offset) {
    ClipVertex a = clipVertex(vertex, vertex, back);
    ClipVertex same = a;
    if (!clipLine(a, same))
        return;
    a = placing().project(a);
    a.x -= 0.5f, a.y -= 0.5f, a.z += asFloat(offset);
    if (_renderMode == kSelect)
        return hit(a.z);
    if (_renderMode == kFeedback) {
        feed(float(kPointToken));
        return feedVertex(a);
    }
    // A square of whole pixels: round the one it's in, or the corner it's
    // nearest to if it's even.
    const int size = std::max(int(std::lround(vertex.pointSize)), 1);
    const float middle = size % 2 ? 0 : 0.5f;
    a.x = std::floor(a.x + 0.5f + middle) - middle - float(size) / 2;
    a.y = std::floor(a.y + 0.5f + middle) - middle - float(size) / 2;
    rectangle(a, float(size), float(size), _waiting);
}

// Selection and feedback.

uint32_t Context::setRenderMode(uint32_t mode) {
    if (mode < kRender || mode > kSelect) {
        error(kInvalidEnum);
        return 0;
    }
    if ((mode == kSelect && !_select.size) || (mode == kFeedback && !_feedback.size)) {
        error(kInvalidOperation);
        return 0;
    }
    flush();
    uint32_t answer = 0;
    if (_renderMode == kSelect) {
        endHits();
        answer = _select.overflowed ? 0xffffffffu : _hits;
    } else if (_renderMode == kFeedback) {
        answer = _feedback.overflowed ? 0xffffffffu : _feedback.used;
    }
    _renderMode = mode;
    _hits = 0;
    _names.clear();
    _select.used = _feedback.used = 0;
    _select.overflowed = _feedback.overflowed = false;
    return answer;
}

void Context::setSelectBuffer(uint32_t address, uint32_t words) {
    if (_renderMode == kSelect)
        return error(kInvalidOperation);
    _select = {address, words, 0, false};
}

void Context::setFeedbackBuffer(uint32_t address, uint32_t values, uint32_t type) {
    if (type < k2d || type > k4dColorTexture)
        return error(kInvalidEnum);
    if (_renderMode == kFeedback)
        return error(kInvalidOperation);
    _feedback = {address, values, 0, false};
    _feedbackType = type;
}

void Context::hit(float depth) {
    if (!_hit)
        _hitNear = 1, _hitFar = 0;
    _hit = true;
    _hitNear = std::min(_hitNear, std::clamp(depth, 0.0f, 1.0f));
    _hitFar = std::max(_hitFar, std::clamp(depth, 0.0f, 1.0f));
}

// The names there were as something was hit: how many, the nearest and
// the farthest depth, and the names.
void Context::endHits() {
    if (!_hit)
        return;
    _hit = false;
    const auto put = [&](uint32_t word) {
        if (_select.used < _select.size)
            _s.cpu.write32(_select.address + 4 * _select.used++, word);
        else
            _select.overflowed = true;
    };
    put(uint32_t(_names.size()));
    put(uint32_t(double(_hitNear) * 4294967295.0));
    put(uint32_t(double(_hitFar) * 4294967295.0));
    for (const uint32_t name : _names)
        put(name);
    ++_hits;
}

void Context::feed(float value) {
    if (_feedback.used < _feedback.size)
        _s.cpu.write32(_feedback.address + 4 * _feedback.used++, wordOf(value));
    else
        _feedback.overflowed = true;
}

void Context::feedVertex(const ClipVertex &v) {
    feed(v.x + 0.5f);
    feed(float(_drawable->height) - v.y - 0.5f);
    if (_feedbackType != k2d)
        feed(v.z);
    if (_feedbackType == k4dColorTexture)
        feed(v.w != 0 ? 1 / v.w : 0);
    if (_feedbackType >= k3dColor)
        for (const float c : {v.diffuse.r, v.diffuse.g, v.diffuse.b, v.diffuse.a})
            feed(c);
    if (_feedbackType >= k3dColorTexture)
        for (const float c : {v.tex[0][0], v.tex[0][1], 0.0f, 1.0f})
            feed(c);
}

// The pixels' way.

void Context::prepare() {
    if (!_draw)
        _draw = makeDraw(true);
}

dx::Draw Context::makeDraw(bool textured, const std::shared_ptr<const dx::DecodedTexture> &picture) {
    dx::Draw d;
    dx::Draw::PixelConfig &c = d.cfg;
    const int height = _drawable->height;
    // The scissor's box, within the window: what the pixel code calls the viewport.
    int x0 = 0;
    int y0 = 0;
    int x1 = _drawable->width;
    int y1 = height;
    if (on(Cap::kScissorTest)) {
        const Attributes::Scissor &s = state.scissor;
        x0 = std::max(x0, s.x), x1 = std::min(x1, s.x + s.width);
        y0 = std::max(y0, height - s.y - s.height), y1 = std::min(y1, height - s.y);
    }
    d.viewport = {x0, y0, std::max(x1 - x0, 0), std::max(y1 - y0, 0), 0, 1};

    c.zTest = on(Cap::kDepthTest);
    c.zWrite = c.zTest && state.depth.mask;
    c.zFunc = compareOf(state.depth.func);
    // Without a stencil buffer, as the MiniGL's, the test passes (1.1's 4.1.4).
    c.stencil = on(Cap::kStencilTest) && _drawable->depth && _drawable->depth->d.format.stencilMask();
    c.stencilFunc = compareOf(state.stencil.func);
    c.stencilRef = uint32_t(std::clamp(state.stencil.ref, 0, 255));
    c.stencilRead = state.stencil.read;
    c.stencilWrite = state.stencil.write & 0xff;
    c.stencilFail = stencilOf(state.stencil.fail);
    c.stencilZFail = stencilOf(state.stencil.depthFail);
    c.stencilPass = stencilOf(state.stencil.pass);
    c.alphaTest = on(Cap::kAlphaTest);
    c.alphaFunc = compareOf(state.color.alphaFunc);
    c.alphaRef = state.color.alphaRef * 255;
    if (on(Cap::kColorLogicOp)) // which there's no blending with
        c.logicOp = int(state.color.logicOp - gl::kClear);
    else
        c.blend = on(Cap::kBlend);
    c.srcBlend = blendOf(state.color.source);
    c.destBlend = blendOf(state.color.destination);
    if (c.srcBlend == 2 && c.destBlend == 1)
        c.blend = false;
    const std::array<bool, 4> &mask = state.color.mask;
    const dx::PixelFormat f = colorFormat();
    c.keep = (mask[0] ? 0 : f.r) | (mask[1] ? 0 : f.g) | (mask[2] ? 0 : f.b);
    if (state.color.drawBuffer == kNone)
        c.keep = f.r | f.g | f.b;
    // A Voodoo dithers each pixel it writes in 16 bits; as Direct3D's, only
    // where the player lets a game have its dither.
    c.dither = _drawable->miniGl && on(Cap::kDither) && _s.owner.dither;
    if (on(Cap::kPolygonStipple)) {
        // The pattern's rows go up from the window's bottom.
        auto rows = std::make_shared<std::array<uint32_t, 32>>();
        for (int y = 0; y < 32; ++y)
            (*rows)[size_t(y)] = state.stipple[size_t((height - 1 - y) & 31)];
        c.stipple = rows;
    }
    c.fog = on(Cap::kFog);
    if (_distanceIsW)
        c.fogTableMode = state.fog.mode == kLinear ? 3 : state.fog.mode == kExp ? 1 : 2;
    c.fogStart = state.fog.start;
    c.fogEnd = state.fog.end;
    c.fogDensity = state.fog.density;
    c.fogColor = state.fog.color;
    c.specular = on(Cap::kLighting) && state.lighting.separateSpecular;
    _stageUnits = {0, 1};
    if (picture) {
        dx::Draw::StageConfig &s = c.stage[0];
        s = {};
        s.colorOp = s.alphaOp = 2; // D3DTOP_SELECTARG1, of the texture
        s.colorArg1 = s.alphaArg1 = 2;
        s.colorArg2 = s.alphaArg2 = 1;
        s.addressU = s.addressV = 3;
        s.magFilter = s.minFilter = s.mipFilter = 1;
        d.bound[0] = picture.get();
        d.held.push_back(picture);
        d.stages = 1;
    }
    const int first = d.stages;
    if (textured)
        for (int u = 0; u < kUnits; ++u) {
            const Unit &unit = state.texture.units[size_t(u)];
            const std::shared_ptr<Texture> &t = onUnit(u, 1) ? unit.bound2d : unit.bound1d;
            if (!onUnit(u, 0) && !onUnit(u, 1))
                continue;
            if (const dx::DecodedTexture *decodedTexture = decoded(t)) {
                _stageUnits[size_t(d.stages - first)] = u;
                d.held.push_back(t->decoded);
                if (_drawable->glide)
                    keepForGlide(t);
                addStage(d, u, decodedTexture, *t);
            }
        }
    c.findQuickStages(d.stages);
    return d;
}

dx::PixelFormat Context::colorFormat() const {
    return dx::rgbFormat(_drawable && _drawable->miniGl ? 16 : 32);
}

std::shared_ptr<dx::Surface> Context::surface(bool front, bool release) {
    if (release)
        releaseGlide();
    std::shared_ptr<dx::Surface> &s = front || !_drawable->doubled ? _drawable->front : _drawable->back;
    if (!s) {
        s = _s.makeSurface(_drawable->width, _drawable->height, colorFormat(), {dx::kCapsOffscreenPlain, 0, 0, 0});
        if (s)
            s->fill(s->bounds(), 0);
        else
            error(kOutOfMemory);
    }
    return s;
}

std::vector<std::shared_ptr<dx::Surface>> Context::targets(bool release) {
    std::vector<std::shared_ptr<dx::Surface>> out;
    const uint32_t b = state.color.drawBuffer;
    const bool front = b == kFront || b == kFrontLeft || b == kFrontAndBack || b == kLeft;
    const bool back = b == kBack || b == kBackLeft || b == kFrontAndBack || b == kLeft || b == kNone;
    if (front || !_drawable->doubled) {
        out.push_back(surface(true, release));
        _drawable->frontDrawn = true;
    }
    if (back && _drawable->doubled)
        out.push_back(surface(false, release));
    std::erase(out, nullptr);
    return out;
}

// The texture a decoded one was made from, for the Voodoo's pipeline: a
// draw that waits holds its decoded textures, whose own are kept with them.
void Context::keepForGlide(const std::shared_ptr<Texture> &t) {
    const dx::DecodedTexture *decoded = t->decoded.get();
    if (_glideTextures.count(decoded) && _glideTextures[decoded].decoded.lock() == t->decoded)
        return;
    if (_glideTextures.size() > 32)
        std::erase_if(_glideTextures, [](const auto &kept) { return kept.second.decoded.expired(); });
    const TextureImage &top = t->levels[0];
    dx::GlideTexture g;
    // The Voodoo's format nearest what the program asked for, each
    // channel's top bits (docs/common/x86/opengl.md#drawn-by-the-voodoos-pipeline).
    if (top.internalFormat == kColorIndex8) {
        const std::vector<uint32_t> &palette = on(Cap::kSharedPalette) ? shared->palette : t->palette;
        const bool opaque = std::all_of(palette.begin(), palette.end(), [](uint32_t c) { return c >> 24 == 0xff; });
        g.format = opaque && palette.size() >= 256 ? glide::kTexP8 : glide::kTexArgb4444;
        if (g.format == glide::kTexP8) {
            auto indices = std::make_shared<std::vector<std::vector<uint8_t>>>();
            for (size_t i = 0; i < t->decoded->levels.size(); ++i)
                indices->push_back(t->levels[i].indices);
            g.indices = std::move(indices);
            g.palette = std::make_shared<const std::vector<uint32_t>>(palette);
        }
    } else if (top.base == kAlpha) {
        g.format = glide::kTexAlpha8;
    } else if (top.base == kLuminance) {
        g.format = glide::kTexIntensity8;
    } else if (top.base == kLuminanceAlpha || top.base == kIntensity) {
        g.format = glide::kTexAlphaIntensity88;
    } else if (top.base == kRgb) {
        g.format = glide::kTexRgb565;
    } else if (top.base == kRgba) {
        g.format = top.internalFormat == kRgb5A1 ? glide::kTexArgb1555 : glide::kTexArgb4444;
    }
    _glideTextures[decoded] = {t->decoded, std::move(g)};
}

void Context::releaseGlide() {
    if (_drawable && _drawable->glide)
        _drawable->glide->release(_s.cpu.memory().data());
}

// One buffer at a time, as the Voodoo draws: front and back both go
// Direct3D's way.
bool Context::drawByGlide(const dx::Draw &draw, const std::vector<Triangle> &triangles) {
    const auto to = targets(false);
    if (to.size() != 1)
        return false;
    std::array<dx::GlideTexture, 2> textures;
    for (int i = 0; i < std::min(draw.stages, 2); ++i)
        if (const auto kept = _glideTextures.find(draw.bound[i]); kept != _glideTextures.end())
            textures[size_t(i)] = kept->second.texture;
    // What Direct3D's pixel code has waiting goes first.
    _device->finishDraws();
    return _drawable->glide->draw(draw, textures, triangles, to[0], to[0] == _drawable->front && _drawable->doubled,
                                  _drawable->depth, _s.cpu.memory().data());
}

void Context::submit(const dx::Draw &draw, std::vector<Triangle> triangles) {
    if (_drawable->glide && drawByGlide(draw, triangles))
        return;
    const auto to = targets();
    for (size_t i = 0; i < to.size(); ++i) {
        dx::Draw d = draw;
        d.target = to[i];
        d.depth = _drawable->depth;
        d.cfg.setSurfaces(_s.cpu.memory().data(), *d.target, d.depth.get());
        _device->target = d.target;
        _device->depth = d.depth;
        _device->submit(std::move(d), i + 1 < to.size() ? triangles : std::move(triangles));
        to[i]->touched();
    }
}

void Context::flush() {
    if (!_waiting.empty() && _draw && _drawable)
        submit(*_draw, std::move(_waiting));
    _waiting.clear();
    _draw.reset();
    _setup.reset();
}

void Context::finish() {
    flush();
    _device->finishDraws();
    releaseGlide();
}

void Context::clear(uint32_t mask) {
    if (_renderMode != kRender || !_drawable)
        return;
    dx::Draw d = makeDraw(false);
    if (mask & kAccumBufferBit) {
        std::vector<float> &a = _drawable->accum;
        a.resize(size_t(_drawable->width) * size_t(_drawable->height) * 4);
        const Color &c = state.accumClear;
        for (int y = d.viewport.y; y < d.viewport.y + d.viewport.height; ++y)
            for (int x = d.viewport.x; x < d.viewport.x + d.viewport.width; ++x) {
                float *p = &a[(size_t(y) * size_t(_drawable->width) + size_t(x)) * 4];
                p[0] = c.r, p[1] = c.g, p[2] = c.b, p[3] = c.a;
            }
    }
    const uint32_t keep = d.cfg.keep;
    const dx::PixelFormat f = colorFormat();
    const uint32_t keepAll = f.r | f.g | f.b;
    const uint32_t stencil = state.stencil.write & 0xff;
    const bool color = (mask & kColorBufferBit) && keep != keepAll;
    const bool depth = (mask & kDepthBufferBit) && state.depth.mask;
    const bool stencils = (mask & kStencilBufferBit) && stencil;
    if ((!color && !depth && !stencils) || !d.viewport.width || !d.viewport.height)
        return;
    const Color &c = state.color.clear;
    if ((!color || !keep) && (!stencils || stencil == 0xff)) {
        const auto byte = [](float v) { return uint32_t(v * 255 + 0.5f); };
        const auto to = targets();
        for (size_t i = 0; i < to.size(); ++i) {
            _device->target = to[i];
            _device->depth = _drawable->depth;
            _device->viewport = d.viewport;
            const uint32_t both = i == 0 ? (depth ? 2u : 0u) | (stencils ? 4u : 0u) : 0u;
            if (color || both)
                _device->clear(0, 0, (color ? 1u : 0u) | both,
                               0xff000000u | byte(c.r) << 16 | byte(c.g) << 8 | byte(c.b), state.depth.clear,
                               uint32_t(state.stencil.clear) & 0xff);
        }
        return;
    }
    // Some of the bits alone: as a rectangle that every pixel passes.
    dx::Draw::PixelConfig plain;
    plain.keep = color ? keep : keepAll;
    plain.zTest = plain.zWrite = depth;
    plain.zFunc = 8;
    plain.stencil = stencils;
    plain.stencilFunc = 8;
    plain.stencilPass = plain.stencilZFail = 3;
    plain.stencilRef = uint32_t(state.stencil.clear) & 0xff;
    plain.stencilRead = 0xff;
    plain.stencilWrite = stencil;
    plain.simpleStages = true;
    d.cfg = plain;
    ClipVertex corner{};
    corner.x = float(d.viewport.x) - 0.5f, corner.y = float(d.viewport.y) - 0.5f;
    corner.z = state.depth.clear, corner.w = 1;
    corner.diffuse = c;
    std::vector<Triangle> triangles;
    rectangle(corner, float(d.viewport.width), float(d.viewport.height), triangles);
    submit(d, std::move(triangles));
}

} // namespace reluva::x86::gl
