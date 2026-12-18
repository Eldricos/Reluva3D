// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The context's drawing (docs/common/graphics/opengl.md, Drawing): vertices
// through the matrices, primitives clipped in clip coordinates and drawn
// in window coordinates, and each fragment through texturing, fog and the
// per-fragment operations, as the OpenGL 1.1 specification's chapters 2
// to 4 order them.

#include "graphics/opengl/context.h"

#include <algorithm>
#include <cmath>

namespace reluva::gl {

namespace {

// The clip volume's planes, each as (a, b, c, d) with a·x + b·y + c·z + d·w >= 0 inside.
constexpr float kPlanes[6][4] = {{1, 0, 0, 1}, {-1, 0, 0, 1}, {0, 1, 0, 1}, {0, -1, 0, 1}, {0, 0, 1, 1}, {0, 0, -1, 1}};

float edge(float ax, float ay, float bx, float by, float px, float py) {
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

// The same in double: exact for positions on a 1/256 grid within +-2^20.
double exactEdge(double ax, double ay, double bx, double by, double px, double py) {
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

// Which of a shared edge's two triangles draws the pixels on it: the one
// that goes up the edge, or along it leftwards if it's flat. Reluva's
// choice; the specification asks only that one of them does.
bool ownsEdge(float ax, float ay, float bx, float by) {
    const float dy = by - ay;
    return dy > 0 || (dy == 0 && bx < ax);
}

int wrap(int i, int size) {
    const int m = i % size;
    return m < 0 ? m + size : m;
}

} // namespace

Context::Vertex Context::transform(const Vec4 &o) const {
    auto mul = [](const Matrix &m, const Vec4 &v) {
        return Vec4{
            m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12] * v.w, m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13] * v.w,
            m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14] * v.w, m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15] * v.w};
    };
    Vertex v;
    const Vec4 eye = mul(_modelview.back(), o);
    v.clip = mul(_projection.back(), eye);
    // Without lighting the current colour is clamped to 0-1 here.
    for (size_t i = 0; i < 4; ++i)
        v.colour[i] = std::clamp(_state.colour[i], 0.0f, 1.0f);
    v.tex = mul(_textureMatrix.back(), _state.tex);
    // Fog's distance from the eye as the specification lets it be
    // approximated: the eye coordinates' |z|.
    v.distance = std::fabs(eye.w != 0 ? eye.z / eye.w : eye.z);
    return v;
}

Context::WindowVertex Context::toWindow(const Vertex &v) const {
    WindowVertex w;
    const float invW = 1.0f / v.clip.w;
    const float xd = v.clip.x * invW;
    const float yd = v.clip.y * invW;
    const float zd = v.clip.z * invW;
    w.x = (xd + 1) * float(_state.viewportWidth) * 0.5f + float(_state.viewportX);
    w.y = (yd + 1) * float(_state.viewportHeight) * 0.5f + float(_state.viewportY);
    w.z = float((_state.depthFar - _state.depthNear) * 0.5 * zd + (_state.depthNear + _state.depthFar) * 0.5);
    w.invW = invW;
    for (size_t i = 0; i < 4; ++i)
        w.colour[i] = v.colour[i] * invW;
    w.tex = {v.tex.x * invW, v.tex.y * invW, v.tex.z * invW, v.tex.w * invW};
    w.distance = v.distance * invW;
    return w;
}

void Context::assemble() {
    const auto &v = _vertices;
    const size_t n = v.size();
    // Flat shading takes each primitive's colour from one vertex (the
    // specification's table 2.6): the last of each, the first of a polygon.
    const bool flat = _state.shadeModel == kFlat;
    auto colourOf = [&](size_t i) { return flat ? &v[i].colour : nullptr; };
    switch (_mode) {
    case kPoints:
        for (const Vertex &p : v)
            point(p);
        break;
    case kLines:
        for (size_t i = 0; i + 1 < n; i += 2)
            line(v[i], v[i + 1], colourOf(i + 1));
        break;
    case kLineStrip:
    case kLineLoop:
        for (size_t i = 0; i + 1 < n; ++i)
            line(v[i], v[i + 1], colourOf(i + 1));
        if (_mode == kLineLoop && n > 2)
            line(v[n - 1], v[0], colourOf(0));
        break;
    case kTriangles:
        for (size_t i = 0; i + 2 < n; i += 3)
            polygon({v[i], v[i + 1], v[i + 2]}, colourOf(i + 2));
        break;
    case kTriangleStrip:
        // Each triangle wound as the first is.
        for (size_t i = 0; i + 2 < n; ++i)
            polygon(i % 2 ? std::vector<Vertex>{v[i + 1], v[i], v[i + 2]}
                          : std::vector<Vertex>{v[i], v[i + 1], v[i + 2]},
                    colourOf(i + 2));
        break;
    case kTriangleFan:
        for (size_t i = 1; i + 1 < n; ++i)
            polygon({v[0], v[i], v[i + 1]}, colourOf(i + 1));
        break;
    case kQuads:
        for (size_t i = 0; i + 3 < n; i += 4)
            polygon({v[i], v[i + 1], v[i + 2], v[i + 3]}, colourOf(i + 3));
        break;
    case kQuadStrip:
        for (size_t i = 0; i + 3 < n; i += 2)
            polygon({v[i], v[i + 1], v[i + 3], v[i + 2]}, colourOf(i + 3));
        break;
    case kPolygon:
        if (n >= 3)
            polygon(v, colourOf(0));
        break;
    default:
        break;
    }
}

void Context::polygon(std::vector<Vertex> poly, const Colour *flat) {
    if (!_fb)
        return;
    const Colour flatColour = flat ? *flat : Colour{};
    // Clipped against each plane in turn (Sutherland and Hodgman), what's
    // interpolated interpolated in clip coordinates, linearly.
    for (const auto &p : kPlanes) {
        if (poly.empty())
            return;
        auto distance = [&p](const Vertex &v) {
            return p[0] * v.clip.x + p[1] * v.clip.y + p[2] * v.clip.z + p[3] * v.clip.w;
        };
        std::vector<Vertex> out;
        for (size_t i = 0; i < poly.size(); ++i) {
            const Vertex &a = poly[i];
            const Vertex &b = poly[(i + 1) % poly.size()];
            const float da = distance(a);
            const float db = distance(b);
            if (da >= 0)
                out.push_back(a);
            if ((da >= 0) != (db >= 0)) {
                const float t = da / (da - db);
                Vertex m;
                auto lerp = [t](float x, float y) { return x + (y - x) * t; };
                m.clip = {lerp(a.clip.x, b.clip.x), lerp(a.clip.y, b.clip.y), lerp(a.clip.z, b.clip.z),
                          lerp(a.clip.w, b.clip.w)};
                for (size_t k = 0; k < 4; ++k)
                    m.colour[k] = lerp(a.colour[k], b.colour[k]);
                m.tex = {lerp(a.tex.x, b.tex.x), lerp(a.tex.y, b.tex.y), lerp(a.tex.z, b.tex.z),
                         lerp(a.tex.w, b.tex.w)};
                m.distance = lerp(a.distance, b.distance);
                out.push_back(m);
            }
        }
        poly = std::move(out);
    }
    if (poly.size() < 3)
        return;
    std::vector<WindowVertex> w;
    w.reserve(poly.size());
    for (const Vertex &v : poly)
        w.push_back(toWindow(v));
    // Facing by the polygon's area in window coordinates.
    float area = 0;
    for (size_t i = 0; i < w.size(); ++i) {
        const WindowVertex &a = w[i];
        const WindowVertex &b = w[(i + 1) % w.size()];
        area += a.x * b.y - b.x * a.y;
    }
    if (isEnabled(kCullFace) && cullsFront(area))
        return;
    prepare();
    ++_primitivesDrawn;
    for (size_t i = 1; i + 1 < w.size(); ++i)
        triangle(w[0], w[i], w[i + 1], flat ? &flatColour : nullptr);
}

bool Context::cullsFront(float area) const {
    const bool front = (_state.frontFace == kCcw) == (area > 0);
    return _state.cullFace == kFrontAndBack || (_state.cullFace == kFront) == front;
}

void Context::triangle(const WindowVertex &a, const WindowVertex &b, const WindowVertex &c, const Colour *flat) {
    // Positions snapped to 1/256 pixel, as hardware's fixed point: the edge
    // functions then come out exact in double, and a pixel centre on an
    // edge two triangles share is 0 to both, so the tie rule decides.
    WindowVertex sa = a;
    WindowVertex sb = b;
    WindowVertex sc = c;
    for (WindowVertex *v : {&sa, &sb, &sc}) {
        v->x = std::round(v->x * 256.0f) / 256.0f;
        v->y = std::round(v->y * 256.0f) / 256.0f;
    }
    const WindowVertex *v0 = &sa;
    const WindowVertex *v1 = &sb;
    const WindowVertex *v2 = &sc;
    float area = edge(v0->x, v0->y, v1->x, v1->y, v2->x, v2->y);
    if (area == 0 || !std::isfinite(area))
        return;
    if (area < 0) {
        std::swap(v1, v2);
        area = -area;
    }
    const int x0 = std::max(0, int(std::floor(std::min({v0->x, v1->x, v2->x}))));
    const int x1 = std::min(_fb->width() - 1, int(std::ceil(std::max({v0->x, v1->x, v2->x}))));
    const int y0 = std::max(0, int(std::floor(std::min({v0->y, v1->y, v2->y}))));
    const int y1 = std::min(_fb->height() - 1, int(std::ceil(std::max({v0->y, v1->y, v2->y}))));
    const bool own0 = ownsEdge(v1->x, v1->y, v2->x, v2->y);
    const bool own1 = ownsEdge(v2->x, v2->y, v0->x, v0->y);
    const bool own2 = ownsEdge(v0->x, v0->y, v1->x, v1->y);
    const float inv = 1.0f / area;
    const TextureObject *tex = _active.texture;
    // The level of detail only matters when the filters differ.
    const bool needLod = tex && (tex->minFilter != tex->magFilter || tex->minFilter >= kNearestMipmapNearest);
    // Values at a point, the barycentric weights from the edge functions,
    // each value over w interpolated and divided by 1/w's.
    struct At {
        float b0;
        float b1;
        float b2;
        float invW;
    };
    auto weights = [&](float px, float py) {
        At w{edge(v1->x, v1->y, v2->x, v2->y, px, py) * inv, edge(v2->x, v2->y, v0->x, v0->y, px, py) * inv,
             edge(v0->x, v0->y, v1->x, v1->y, px, py) * inv, 0};
        w.invW = w.b0 * v0->invW + w.b1 * v1->invW + w.b2 * v2->invW;
        return w;
    };
    auto value = [&](const At &w, float a0, float a1, float a2) {
        return (w.b0 * a0 + w.b1 * a1 + w.b2 * a2) / w.invW;
    };
    auto texCoords = [&](const At &w, float &s, float &t) {
        const float q = value(w, v0->tex.w, v1->tex.w, v2->tex.w);
        s = value(w, v0->tex.x, v1->tex.x, v2->tex.x);
        t = value(w, v0->tex.y, v1->tex.y, v2->tex.y);
        if (q != 0 && q != 1) {
            s /= q;
            t /= q;
        }
    };
    for (int y = y0; y <= y1; ++y) {
        const float py = float(y) + 0.5f;
        for (int x = x0; x <= x1; ++x) {
            const float px = float(x) + 0.5f;
            const double e0 = exactEdge(v1->x, v1->y, v2->x, v2->y, px, py);
            const double e1 = exactEdge(v2->x, v2->y, v0->x, v0->y, px, py);
            const double e2 = exactEdge(v0->x, v0->y, v1->x, v1->y, px, py);
            if (e0 < 0 || e1 < 0 || e2 < 0 || (e0 == 0 && !own0) || (e1 == 0 && !own1) || (e2 == 0 && !own2))
                continue;
            const At w = weights(px, py);
            if (!(w.invW > 0))
                continue;
            Fragment f;
            f.x = x;
            f.y = y;
            // Depth is linear in window coordinates.
            f.z = w.b0 * v0->z + w.b1 * v1->z + w.b2 * v2->z;
            if (flat)
                f.colour = *flat;
            else
                for (size_t k = 0; k < 4; ++k)
                    f.colour[k] = value(w, v0->colour[k], v1->colour[k], v2->colour[k]);
            f.distance = value(w, v0->distance, v1->distance, v2->distance);
            if (tex) {
                texCoords(w, f.s, f.t);
                if (needLod) {
                    const auto &level = tex->levels[0];
                    float sx = 0;
                    float tx = 0;
                    float sy = 0;
                    float ty = 0;
                    texCoords(weights(px + 1, py), sx, tx);
                    texCoords(weights(px, py + 1), sy, ty);
                    const float dudx = (sx - f.s) * float(level.width);
                    const float dvdx = (tx - f.t) * float(level.height);
                    const float dudy = (sy - f.s) * float(level.width);
                    const float dvdy = (ty - f.t) * float(level.height);
                    const float rho =
                        std::max(std::sqrt(dudx * dudx + dvdx * dvdx), std::sqrt(dudy * dudy + dvdy * dvdy));
                    f.lod = rho > 0 ? std::log2(rho) : -1000.0f;
                }
            }
            fragment(f);
        }
    }
}

void Context::line(Vertex a, Vertex b, const Colour *flat) {
    if (!_fb)
        return;
    // Clipped by the part of the line in each plane's half.
    float t0 = 0;
    float t1 = 1;
    for (const auto &p : kPlanes) {
        const float da = p[0] * a.clip.x + p[1] * a.clip.y + p[2] * a.clip.z + p[3] * a.clip.w;
        const float db = p[0] * b.clip.x + p[1] * b.clip.y + p[2] * b.clip.z + p[3] * b.clip.w;
        if (da < 0 && db < 0)
            return;
        if (da < 0)
            t0 = std::max(t0, da / (da - db));
        else if (db < 0)
            t1 = std::min(t1, da / (da - db));
    }
    if (t0 >= t1)
        return;
    auto at = [&](float t) {
        Vertex m;
        auto lerp = [t](float x, float y) { return x + (y - x) * t; };
        m.clip = {lerp(a.clip.x, b.clip.x), lerp(a.clip.y, b.clip.y), lerp(a.clip.z, b.clip.z),
                  lerp(a.clip.w, b.clip.w)};
        for (size_t k = 0; k < 4; ++k)
            m.colour[k] = lerp(a.colour[k], b.colour[k]);
        m.tex = {lerp(a.tex.x, b.tex.x), lerp(a.tex.y, b.tex.y), lerp(a.tex.z, b.tex.z), lerp(a.tex.w, b.tex.w)};
        m.distance = lerp(a.distance, b.distance);
        return m;
    };
    const Vertex ca = t0 > 0 ? at(t0) : a;
    const Vertex cb = t1 < 1 ? at(t1) : b;
    prepare();
    ++_primitivesDrawn;
    lineFragments(toWindow(ca), toWindow(cb), flat);
}

void Context::lineFragments(const WindowVertex &a, const WindowVertex &b, const Colour *flat) {
    // Aliased lines as the specification lets them be approximated: the
    // pixel column (or row) of each pixel centre along the major axis from
    // the first end to, not including, the last; a wide line repeats it
    // across the minor axis.
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const bool xMajor = std::fabs(dx) >= std::fabs(dy);
    const float major0 = xMajor ? a.x : a.y;
    const float major1 = xMajor ? b.x : b.y;
    if (major0 == major1)
        return;
    const int width = std::max(1, int(std::lround(_state.lineWidth)));
    const bool up = major1 > major0;
    const int first = up ? int(std::ceil(major0 - 0.5f)) : int(std::floor(major0 - 0.5f));
    const int last = up ? int(std::ceil(major1 - 0.5f)) - 1 : int(std::floor(major1 - 0.5f)) + 1;
    const bool textured = _active.texture != nullptr;
    for (int i = first; up ? i <= last : i >= last; i += up ? 1 : -1) {
        const float t = (float(i) + 0.5f - major0) / (major1 - major0);
        const float minor = xMajor ? a.y + t * dy : a.x + t * dx;
        const float invW = a.invW + (b.invW - a.invW) * t;
        if (!(invW > 0))
            continue;
        auto value = [&](float x, float y) { return (x + (y - x) * t) / invW; };
        Fragment f;
        f.z = a.z + (b.z - a.z) * t;
        if (flat)
            f.colour = *flat;
        else
            for (size_t k = 0; k < 4; ++k)
                f.colour[k] = value(a.colour[k], b.colour[k]);
        f.distance = value(a.distance, b.distance);
        if (textured) {
            const float q = value(a.tex.w, b.tex.w);
            f.s = value(a.tex.x, b.tex.x) / (q != 0 ? q : 1);
            f.t = value(a.tex.y, b.tex.y) / (q != 0 ? q : 1);
        }
        const int centre = int(std::floor(minor));
        for (int k = 0; k < width; ++k) {
            const int m = centre - (width - 1) / 2 + k;
            f.x = xMajor ? i : m;
            f.y = xMajor ? m : i;
            fragment(f);
        }
    }
}

void Context::point(const Vertex &v) {
    if (!_fb)
        return;
    for (const auto &p : kPlanes)
        if (p[0] * v.clip.x + p[1] * v.clip.y + p[2] * v.clip.z + p[3] * v.clip.w < 0)
            return;
    const WindowVertex w = toWindow(v);
    prepare();
    ++_primitivesDrawn;
    // An aliased point: a square of its size's pixels about its centre,
    // which an odd size puts in a pixel's middle, an even one on a corner.
    const int size = std::max(1, int(std::lround(_state.pointSize)));
    const float cx = size % 2 ? std::floor(w.x) + 0.5f : std::floor(w.x + 0.5f);
    const float cy = size % 2 ? std::floor(w.y) + 0.5f : std::floor(w.y + 0.5f);
    Fragment f;
    f.z = w.z;
    f.colour = v.colour;
    f.distance = v.distance;
    if (_active.texture) {
        f.s = v.tex.x / (v.tex.w != 0 ? v.tex.w : 1);
        f.t = v.tex.y / (v.tex.w != 0 ? v.tex.w : 1);
    }
    const int left = int(std::ceil(cx - float(size) * 0.5f - 0.5f));
    const int bottom = int(std::ceil(cy - float(size) * 0.5f - 0.5f));
    for (int j = 0; j < size; ++j)
        for (int i = 0; i < size; ++i) {
            f.x = left + i;
            f.y = bottom + j;
            fragment(f);
        }
}

void Context::rasterPos(float x, float y, float z, float w) {
    if (_inBegin)
        return setError(kInvalidOperation);
    const Vertex v = transform({x, y, z, w});
    RasterPosition &r = _state.raster;
    r.valid = true;
    for (const auto &p : kPlanes)
        if (p[0] * v.clip.x + p[1] * v.clip.y + p[2] * v.clip.z + p[3] * v.clip.w < 0)
            r.valid = false;
    if (!r.valid)
        return;
    const WindowVertex wv = toWindow(v);
    r.x = wv.x;
    r.y = wv.y;
    r.z = wv.z;
    r.colour = v.colour;
    r.tex = v.tex;
    r.distance = v.distance;
}

void Context::drawPixels(int width, int height, uint32_t format, uint32_t type, const uint8_t *pixels,
                         size_t available) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (width < 0 || height < 0)
        return setError(kInvalidValue);
    if (!validFormat(format, type, "glDrawPixels"))
        return;
    // Nothing's drawn from a raster position outside the clip volume.
    if (!_fb || !_state.raster.valid || width == 0 || height == 0)
        return;
    if (!pixels || available < imageBytes(width, height, format, type)) {
        note("glDrawPixels' pixels aren't all in the program's memory: not drawn");
        return;
    }
    std::vector<Colour> rgba;
    if (!unpack(width, height, format, type, pixels, rgba, "glDrawPixels"))
        return;
    const RasterPosition &r = _state.raster;
    prepare();
    Fragment f;
    f.z = r.z;
    f.distance = r.distance;
    if (_active.texture) {
        f.s = r.tex.x / (r.tex.w != 0 ? r.tex.w : 1);
        f.t = r.tex.y / (r.tex.w != 0 ? r.tex.w : 1);
    }
    // At a zoom of 1, pixel (i, j) is the fragment whose centre is in
    // [x + i, x + i + 1) by [y + j, y + j + 1).
    ++_primitivesDrawn;
    for (int j = 0; j < height; ++j)
        for (int i = 0; i < width; ++i) {
            f.x = int(std::ceil(r.x + float(i) - 0.5f));
            f.y = int(std::ceil(r.y + float(j) - 0.5f));
            f.colour = rgba[size_t(j) * size_t(width) + size_t(i)];
            fragment(f);
        }
}

void Context::prepare() {
    _active.texture = texturing() ? &_textures.at(_state.texture) : nullptr;
    _active.fog = isEnabled(kFog);
    _active.alphaTest = isEnabled(kAlphaTest);
    _active.depthTest = isEnabled(kDepthTest) && _fb->format().depthBits > 0;
    _active.blend = isEnabled(kBlend);
}

bool Context::texturing() const {
    if (!isEnabled(kTexture2d))
        return false;
    auto it = _textures.find(_state.texture);
    return it != _textures.end() && complete(it->second);
}

bool Context::complete(const TextureObject &t) const {
    if (t.levels.empty() || t.levels[0].width <= 0)
        return false;
    if (t.minFilter == kNearest || t.minFilter == kLinear)
        return true;
    // Mipmapped: every level down to 1 by 1, each half the last, of one base format.
    int w = t.levels[0].width;
    int h = t.levels[0].height;
    for (size_t i = 1;; ++i) {
        if (w == 1 && h == 1)
            return true;
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
        if (i >= t.levels.size() || t.levels[i].width != w || t.levels[i].height != h ||
            t.levels[i].base != t.levels[0].base)
            return false;
    }
}

Context::Colour Context::texel(const TextureObject &t, const TextureImage &image, int i, int j) const {
    if (i < 0 || j < 0 || i >= image.width || j >= image.height)
        return t.border;
    return image.texels[size_t(j) * size_t(image.width) + size_t(i)];
}

Context::Colour Context::sampleLevel(const TextureObject &t, const TextureImage &image, uint32_t filter, float s,
                                     float t2) const {
    if (t.wrapS == kClamp)
        s = std::clamp(s, 0.0f, 1.0f);
    if (t.wrapT == kClamp)
        t2 = std::clamp(t2, 0.0f, 1.0f);
    const float u = s * float(image.width);
    const float v = t2 * float(image.height);
    auto index = [](float c, uint32_t mode, int size) {
        const int i = int(std::floor(c));
        return mode == kRepeat ? wrap(i, size) : i;
    };
    if (filter == kNearest) {
        int i = index(u, t.wrapS, image.width);
        int j = index(v, t.wrapT, image.height);
        // With clamping, a coordinate of 1 is the last texel.
        i = std::min(i, image.width - 1);
        j = std::min(j, image.height - 1);
        return texel(t, image, i, j);
    }
    // Linear: the four texels about the point, weighted by where it is
    // between their centres; with clamping, those past the edge are the
    // border colour.
    const float fu = u - 0.5f;
    const float fv = v - 0.5f;
    const int i0f = int(std::floor(fu));
    const int j0f = int(std::floor(fv));
    const float alpha = fu - float(i0f);
    const float beta = fv - float(j0f);
    int i0 = i0f;
    int i1 = i0f + 1;
    int j0 = j0f;
    int j1 = j0f + 1;
    if (t.wrapS == kRepeat) {
        i0 = wrap(i0, image.width);
        i1 = wrap(i1, image.width);
    }
    if (t.wrapT == kRepeat) {
        j0 = wrap(j0, image.height);
        j1 = wrap(j1, image.height);
    }
    const Colour a = texel(t, image, i0, j0);
    const Colour b = texel(t, image, i1, j0);
    const Colour c = texel(t, image, i0, j1);
    const Colour d = texel(t, image, i1, j1);
    Colour out;
    for (size_t k = 0; k < 4; ++k)
        out[k] = (1 - alpha) * (1 - beta) * a[k] + alpha * (1 - beta) * b[k] + (1 - alpha) * beta * c[k] +
                 alpha * beta * d[k];
    return out;
}

Context::Colour Context::sample(const TextureObject &t, float s, float t2, float lod) const {
    // Magnified up to c, minified past it (the specification's 3.8.5).
    const float c =
        t.magFilter == kLinear && (t.minFilter == kNearestMipmapNearest || t.minFilter == kNearestMipmapLinear) ? 0.5f
                                                                                                                : 0.0f;
    const TextureImage &base = t.levels[0];
    if (lod <= c)
        return sampleLevel(t, base, t.magFilter, s, t2);
    if (t.minFilter == kNearest || t.minFilter == kLinear)
        return sampleLevel(t, base, t.minFilter, s, t2);
    const int q = int(t.levels.size()) - 1;
    const uint32_t within =
        t.minFilter == kNearestMipmapNearest || t.minFilter == kNearestMipmapLinear ? kNearest : kLinear;
    if (t.minFilter == kNearestMipmapNearest || t.minFilter == kLinearMipmapNearest) {
        const int d = lod <= 0.5f ? 0 : std::min(q, int(std::ceil(lod + 0.5f)) - 1);
        return sampleLevel(t, t.levels[size_t(d)], within, s, t2);
    }
    const int d1 = std::min(q, int(std::floor(lod)));
    const int d2 = std::min(q, d1 + 1);
    const float frac = lod - std::floor(lod);
    const Colour a = sampleLevel(t, t.levels[size_t(d1)], within, s, t2);
    const Colour b = sampleLevel(t, t.levels[size_t(d2)], within, s, t2);
    Colour out;
    for (size_t k = 0; k < 4; ++k)
        out[k] = (1 - frac) * a[k] + frac * b[k];
    return out;
}

Context::Colour Context::applyTexEnv(const Colour &f, const Colour &t, uint32_t base) const {
    // The specification's tables 3.17 and 3.18, by the texture's base
    // format: L and I are in t's red, as are A's in its alpha.
    Colour out = f;
    const Colour &env = _state.texEnvColour;
    switch (_state.texEnvMode) {
    case kReplace:
        switch (base) {
        case kAlpha:
            out[3] = t[3];
            break;
        case kLuminance:
        case kRgb:
            out = {t[0], t[1], t[2], f[3]};
            break;
        default: // LA, I, RGBA
            out = t;
            break;
        }
        break;
    case kModulate:
        if (base != kAlpha)
            for (size_t k = 0; k < 3; ++k)
                out[k] = f[k] * t[k];
        if (base != kLuminance && base != kRgb)
            out[3] = f[3] * t[3];
        break;
    case kDecal:
        if (base == kRgb)
            out = {t[0], t[1], t[2], f[3]};
        else if (base == kRgba)
            for (size_t k = 0; k < 3; ++k)
                out[k] = f[k] * (1 - t[3]) + t[k] * t[3];
        // Undefined for the other formats: the fragment kept.
        break;
    default: // GL_BLEND
        if (base == kAlpha) {
            out[3] = f[3] * t[3];
            break;
        }
        for (size_t k = 0; k < 3; ++k)
            out[k] = f[k] * (1 - t[k]) + env[k] * t[k];
        if (base == kLuminanceAlpha || base == kRgba)
            out[3] = f[3] * t[3];
        else if (base == kIntensity)
            out[3] = f[3] * (1 - t[3]) + env[3] * t[3];
        break;
    }
    return out;
}

float Context::fogFactor(float c) const {
    float f;
    switch (_state.fogMode) {
    case kLinearFog:
        f = _state.fogEnd != _state.fogStart ? (_state.fogEnd - c) / (_state.fogEnd - _state.fogStart) : 1.0f;
        break;
    case kExp2: {
        const float dc = _state.fogDensity * c;
        f = std::exp(-dc * dc);
        break;
    }
    default:
        f = std::exp(-_state.fogDensity * c);
        break;
    }
    return std::clamp(f, 0.0f, 1.0f);
}

bool Context::compare(uint32_t func, float a, float b) {
    switch (func) {
    case kNever:
        return false;
    case kLess:
        return a < b;
    case kEqual:
        return a == b;
    case kLequal:
        return a <= b;
    case kGreater:
        return a > b;
    case kNotequal:
        return a != b;
    case kGequal:
        return a >= b;
    default:
        return true;
    }
}

Context::Colour Context::blend(const Colour &s, const Colour &d) const {
    auto factor = [&](uint32_t f, size_t k) -> float {
        switch (f) {
        case kZero:
            return 0;
        case kOne:
            return 1;
        case kSrcColor:
            return s[k];
        case kOneMinusSrcColor:
            return 1 - s[k];
        case kDstColor:
            return d[k];
        case kOneMinusDstColor:
            return 1 - d[k];
        case kSrcAlpha:
            return s[3];
        case kOneMinusSrcAlpha:
            return 1 - s[3];
        case kDstAlpha:
            return d[3];
        case kOneMinusDstAlpha:
            return 1 - d[3];
        default: // GL_SRC_ALPHA_SATURATE
            return k == 3 ? 1.0f : std::min(s[3], 1 - d[3]);
        }
    };
    Colour out;
    for (size_t k = 0; k < 4; ++k)
        out[k] = std::clamp(s[k] * factor(_state.blendSrc, k) + d[k] * factor(_state.blendDst, k), 0.0f, 1.0f);
    return out;
}

void Context::fragment(Fragment f) {
    // Pixels outside the window aren't the context's.
    if (f.x < 0 || f.y < 0 || f.x >= _fb->width() || f.y >= _fb->height())
        return;
    if (const TextureObject *t = _active.texture)
        f.colour = applyTexEnv(f.colour, sample(*t, f.s, f.t, f.lod), t->levels[0].base);
    if (_active.fog) {
        const float k = fogFactor(f.distance);
        for (size_t i = 0; i < 3; ++i)
            f.colour[i] = k * f.colour[i] + (1 - k) * _state.fogColour[i];
    }
    if (_active.alphaTest && !compare(_state.alphaFunc, f.colour[3], _state.alphaRef))
        return;
    if (_active.depthTest) {
        const auto z = uint32_t(std::lround(std::clamp(f.z, 0.0f, 1.0f) * float(_fb->maxDepth())));
        if (!compare(_state.depthFunc, float(z), float(_fb->depth(f.x, f.y))))
            return;
        if (_state.depthMask)
            _fb->setDepth(f.x, f.y, z);
    }
    // Drawn into the back buffer of a double-buffered window, without dithering.
    if (_active.blend)
        f.colour = blend(f.colour, _fb->colourOf(1, f.x, f.y));
    _fb->setColour(1, f.x, f.y, f.colour);
}

} // namespace reluva::gl
