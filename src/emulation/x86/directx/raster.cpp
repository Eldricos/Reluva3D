// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 7's fixed-function pipeline in software, as the DirectX 7
// documentation describes it:
// - vertices are transformed by the world, view and projection matrices
//   (row vectors) and lit in camera space by the enabled lights and the
//   material (or the vertex colours, as the material sources say);
// - triangles are clipped to the view volume, projected into the
//   viewport, culled by their winding on the screen, and filled with
//   pixel centres at whole coordinates and a top-left rule;
// - each pixel goes through the depth test, the texture stages (with
//   wrapping, mip levels and bilinear filtering), the colour key, the
//   alpha test, fog and blending, into the render target and Z buffer,
//   whatever their pixel formats.

#include "common/maths.h"
#include "emulation/x86/directx/d3d8.h"
#include "emulation/x86/directx/device.h"
#include "emulation/x86/directx/gpu_raster.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <mutex>
#include <numbers>
#include <numeric>
#include <thread>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#define RELUVA_SPAN4 1
#endif

namespace reluva::x86::dx {

// The steps of a pixel's way, inlined into the triangle's loop: called for
// every pixel, their calls cost more than much of their work.
#if defined(_MSC_VER)
#define RELUVA_PIXEL_STEP __forceinline
#else
#define RELUVA_PIXEL_STEP [[gnu::always_inline]] inline
#endif

namespace {

// Render states.
enum : uint32_t {
    kZEnable = 7,
    kShadeMode = 9,
    kZWriteEnable = 14,
    kAlphaTestEnable = 15,
    kSrcBlend = 19,
    kDestBlend = 20,
    kCullMode = 22,
    kZFunc = 23,
    kAlphaRef = 24,
    kAlphaFunc = 25,
    kAlphaBlendEnable = 27,
    kFogEnable = 28,
    kSpecularEnable = 29,
    kFogColor = 34,
    kFogTableMode = 35,
    kFogStart = 36,
    kFogEnd = 37,
    kFogDensity = 38,
    kColorKeyEnable = 41,
    kRangeFogEnable = 48,
    kStencilEnable = 52,
    kStencilFail = 53,
    kStencilZFail = 54,
    kStencilPass = 55,
    kStencilFunc = 56,
    kStencilRef = 57,
    kStencilMask = 58,
    kStencilWriteMask = 59,
    kTextureFactor = 60,
    kClipping = 136,
    kClipPlaneEnable = 152,
    kLighting = 137,
    kAmbient = 139,
    kFogVertexMode = 140,
    kColorVertex = 141,
    kLocalViewer = 142,
    kNormalizeNormals = 143,
    kDiffuseSource = 145,
    kSpecularSource = 146,
    kAmbientSource = 147,
    kEmissiveSource = 148,
    // Direct3D 8's own.
    kZBias = 47,
    kVertexBlend = 151,
    kPointSize = 154,
    kPointSizeMin = 155,
    kPointSpriteEnable = 156,
    kPointScaleEnable = 157,
    kPointScaleA = 158,
    kPointScaleB = 159,
    kPointScaleC = 160,
    kPointSizeMax = 166,
    kColorWriteEnable = 168,
    kBlendOp = 171
};
// Texture stage states.
enum : uint32_t {
    kColorOp = 1,
    kColorArg1 = 2,
    kColorArg2 = 3,
    kAlphaOp = 4,
    kAlphaArg1 = 5,
    kAlphaArg2 = 6,
    kBumpMat00 = 7, // then 01, 10 and 11
    kTexCoordIndex = 11,
    kAddressU = 13,
    kAddressV = 14,
    kBorderColor = 15,
    kMagFilter = 16,
    kMinFilter = 17,
    kMipFilter = 18,
    kBumpLuminanceScale = 22,
    kBumpLuminanceOffset = 23,
    kTextureTransformFlags = 24,
    // Direct3D 8's own.
    kColorArg0 = 26,
    kAlphaArg0 = 27,
    kResultArg = 28
};
// Texture operations (D3DTOP) that make the next stage's coordinates.
constexpr uint32_t kOpBump = 22;
constexpr uint32_t kOpBumpLuminance = 23;
// Those of three arguments, and the argument that's a stage's own constant:
// Direct3D 8's numbers for them, which 7 leaves free.
constexpr uint32_t kOpMultiplyAdd = 25;
constexpr uint32_t kOpBlend = 26;
constexpr uint32_t kArgTexture = 2;
constexpr uint32_t kArgConstant = 6;
constexpr uint32_t kArgTemp = 5; // Direct3D 8's temporary register
// The most weights a vertex is blended by (D3DVBF_3WEIGHTS), each value up
// to it being how many.
constexpr uint32_t kMostBlendWeights = 3;

float asFloat(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
float vertexFloat(const uint8_t *p) {
    float f;
    std::memcpy(&f, p, 4);
    return f;
}
uint32_t vertexWord(const uint8_t *p) {
    uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}
// x / 255, x / 31 and x / 63 as floats, by table.
struct Fractions {
    float of255[256];
    float of31[32];
    float of63[64];
    Fractions() {
        for (int i = 0; i < 256; ++i)
            of255[i] = float(i) / 255;
        for (int i = 0; i < 32; ++i)
            of31[i] = float(i) / 31;
        for (int i = 0; i < 64; ++i)
            of63[i] = float(i) / 63;
    }
};
const Fractions kFractions;
// Toward 0; the lowest int for one an int doesn't hold and for a NaN, as an
// x86 has it (an ARM gives the nearest, or 0).
int truncateInt(float v) {
#ifdef RELUVA_SPAN4
    return _mm_cvttss_si32(_mm_set_ss(v));
#else
    return v >= -0x1p31f && v < 0x1p31f ? int(v) : std::numeric_limits<int>::min();
#endif
}
// std::floor to an int, for values an int holds.
int floorInt(float v) {
    const int i = truncateInt(v);
    return int(uint32_t(i) - uint32_t(float(i) > v)); // wrapping past the lowest, as floor4 does
}

Color unpack(uint32_t argb) {
    const float *f = kFractions.of255;
    return {f[argb >> 16 & 0xff], f[argb >> 8 & 0xff], f[argb & 0xff], f[argb >> 24]};
}
uint32_t pack(float r, float g, float b, float a) {
    auto c = [](float v) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return c(a) << 24 | c(r) << 16 | c(g) << 8 | c(b);
}
Color add(const Color &a, const Color &b) {
    return {a.r + b.r, a.g + b.g, a.b + b.b, a.a + b.a};
}
Color mul(const Color &a, const Color &b) {
    return {a.r * b.r, a.g * b.g, a.b * b.b, a.a * b.a};
}
Color scale(const Color &a, float k) {
    return {a.r * k, a.g * k, a.b * k, a.a * k};
}

void transformPoint(const Matrix &m, const float in[4], float out[4]) {
    for (int j = 0; j < 4; ++j)
        out[j] = in[0] * m[size_t(j)] + in[1] * m[size_t(4 + j)] + in[2] * m[size_t(8 + j)] + in[3] * m[size_t(12 + j)];
}
void transformNormal(const Matrix &m, const float in[3], float out[3]) {
    for (int j = 0; j < 3; ++j)
        out[j] = in[0] * m[size_t(j)] + in[1] * m[size_t(4 + j)] + in[2] * m[size_t(8 + j)];
}
float dot3(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
void normalize3(float v[3]) {
    const float l = std::sqrt(dot3(v, v));
    if (l > 0)
        v[0] /= l, v[1] /= l, v[2] /= l;
}

bool compare(uint32_t func, float a, float b) { // a (new) against b (stored)
    switch (func) {
    case 1:
        return false;
    case 2:
        return a < b;
    case 3:
        return a == b;
    case 4:
        return a <= b;
    case 5:
        return a > b;
    case 6:
        return a != b;
    case 7:
        return a >= b;
    default:
        return true;
    }
}

// What a stencil operation (D3DSTENCILOP) makes of `v`, 0 to `max`.
uint32_t stencilOp(uint32_t op, uint32_t v, uint32_t ref, uint32_t max) {
    switch (op) {
    case 2:
        return 0;
    case 3:
        return ref & max;
    case 4:
        return v < max ? v + 1 : max;
    case 5:
        return v ? v - 1 : 0;
    case 6:
        return ~v & max;
    case 7:
        return (v + 1) & max;
    case 8:
        return (v - 1) & max;
    default:
        return v;
    }
}

// OpenGL's logic operations, from GL_CLEAR's 0 to GL_SET's 15: a bit is set
// if the operation's bit for the two bits together is.
uint32_t logicOp(int op, uint32_t s, uint32_t d) {
    return (op & 1 ? s & d : 0) | (op & 2 ? s & ~d : 0) | (op & 4 ? ~s & d : 0) | (op & 8 ? ~s & ~d : 0);
}

float blendFactor(uint32_t f, const Color &src, const Color &dst, int channel) {
    const float s[4] = {src.r, src.g, src.b, src.a};
    const float d[4] = {dst.r, dst.g, dst.b, dst.a};
    switch (f) {
    case 1:
        return 0;
    case 2:
        return 1;
    case 3:
        return s[channel];
    case 4:
        return 1 - s[channel];
    case 5:
        return src.a;
    case 6:
        return 1 - src.a;
    case 7:
        return dst.a;
    case 8:
        return 1 - dst.a;
    case 9:
        return d[channel];
    case 10:
        return 1 - d[channel];
    case 11:
        return channel == 3 ? 1 : std::min(src.a, 1 - dst.a);
    case 12:
        return src.a; // BOTHSRCALPHA: source alpha, destination 1 - it
    case 13:
        return 1 - src.a; // BOTHINVSRCALPHA
    default:
        return 1;
    }
}

// A clip-space vertex between two, `t` of the way.
ClipVertex lerp(const ClipVertex &a, const ClipVertex &b, float t) {
    ClipVertex r;
    r.x = a.x + (b.x - a.x) * t;
    r.y = a.y + (b.y - a.y) * t;
    r.z = a.z + (b.z - a.z) * t;
    r.w = a.w + (b.w - a.w) * t;
    auto mix = [t](const Color &p, const Color &q) {
        return Color{p.r + (q.r - p.r) * t, p.g + (q.g - p.g) * t, p.b + (q.b - p.b) * t, p.a + (q.a - p.a) * t};
    };
    r.diffuse = mix(a.diffuse, b.diffuse);
    r.specular = mix(a.specular, b.specular);
    for (int i = 0; i < 10; ++i)
        for (int j = 0; j < 2; ++j)
            r.tex[i][j] = a.tex[i][j] + (b.tex[i][j] - a.tex[i][j]) * t;
    return r;
}

// The distance of a clip-space vertex inside each plane of the view volume.
float planeDistance(const ClipVertex &v, int plane) {
    switch (plane) {
    case 0:
        return v.z; // near
    case 1:
        return v.w - v.z; // far
    case 2:
        return v.w + v.x;
    case 3:
        return v.w - v.x;
    case 4:
        return v.w + v.y;
    default:
        return v.w - v.y;
    }
}

float planeDistance(const ClipVertex &v, const std::array<float, 4> &plane) {
    return v.x * plane[0] + v.y * plane[1] + v.z * plane[2] + v.w * plane[3];
}

// The inverse of a matrix, by elimination with the largest pivots; nothing
// if it has none.
std::optional<Matrix> inverse(const Matrix &m) {
    std::array<std::array<double, 8>, 4> rows{};
    for (size_t r = 0; r < 4; ++r) {
        for (size_t c = 0; c < 4; ++c)
            rows[r][c] = double(m[4 * r + c]);
        rows[r][4 + r] = 1;
    }
    for (size_t c = 0; c < 4; ++c) {
        size_t best = c;
        for (size_t r = c + 1; r < 4; ++r)
            if (std::fabs(rows[r][c]) > std::fabs(rows[best][c]))
                best = r;
        if (rows[best][c] == 0)
            return std::nullopt;
        std::swap(rows[c], rows[best]);
        const double pivot = rows[c][c];
        for (double &value : rows[c])
            value /= pivot;
        for (size_t r = 0; r < 4; ++r) {
            const double times = rows[r][c];
            if (r != c)
                for (size_t k = 0; k < 8; ++k)
                    rows[r][k] -= times * rows[c][k];
        }
    }
    Matrix out;
    for (size_t r = 0; r < 4; ++r)
        for (size_t c = 0; c < 4; ++c)
            out[4 * r + c] = float(rows[r][4 + c]);
    return out;
}

} // namespace

void TriangleSetup::place(ClipVertex &v) const {
    const float rhw = 1 / v.w;
    v.x = float(viewport.x) + (v.x * rhw + 1) * float(viewport.width) / 2;
    v.y = float(viewport.y) + (1 - v.y * rhw) * float(viewport.height) / 2;
    v.z = viewport.minZ + v.z * rhw * (viewport.maxZ - viewport.minZ);
    v.w = rhw;
}

void TriangleSetup::add(const ClipVertex &a, const ClipVertex &b, const ClipVertex &c,
                        std::vector<std::array<ClipVertex, 3>> &out) const {
    // Each plane adds at most one corner: 3, 6 of the view volume, and the
    // program's.
    struct Polygon {
        ClipVertex v[9 + Device::kClipPlanes];
        size_t n = 0;
        size_t size() const { return n; }
        ClipVertex &operator[](size_t i) { return v[i]; }
        const ClipVertex &operator[](size_t i) const { return v[i]; }
    } polys[2];
    Polygon *poly = &polys[0];
    poly->v[0] = a, poly->v[1] = b, poly->v[2] = c, poly->n = 3;
    // Flat shaded, the triangle is the first vertex's colour however it's
    // clipped (which can cut that vertex away): every corner given it,
    // the fog factor (specular's alpha) still each its own.
    if (flat)
        for (size_t i = 1; i < 3; ++i) {
            poly->v[i].diffuse = a.diffuse;
            poly->v[i].specular = {a.specular.r, a.specular.g, a.specular.b, poly->v[i].specular.a};
        }
    if (!projected) {
        for (int plane = 0; plane < 6 + int(planes.size()) && poly->n; ++plane) {
            auto inside = [&](const ClipVertex &v) {
                return plane < 6 ? planeDistance(v, plane) : planeDistance(v, planes[size_t(plane - 6)]);
            };
            Polygon &next = poly == &polys[0] ? polys[1] : polys[0];
            next.n = 0;
            for (size_t i = 0; i < poly->n; ++i) {
                const ClipVertex &p = (*poly)[i];
                const ClipVertex &q = (*poly)[(i + 1) % poly->n];
                const float dp = inside(p);
                const float dq = inside(q);
                if (dp >= 0)
                    next.v[next.n++] = p;
                if ((dp >= 0) != (dq >= 0))
                    next.v[next.n++] = lerp(p, q, dp / (dp - dq));
            }
            poly = &next;
        }
        if (poly->n < 3)
            return;
        for (size_t i = 0; i < poly->n; ++i) {
            if (poly->v[i].w <= 0)
                return;
            place(poly->v[i]);
        }
    }
    const Polygon &shape = *poly;
    // Winding on the screen (y down): positive is clockwise.
    float area = 0;
    for (size_t i = 0; i < shape.size(); ++i) {
        const ClipVertex &p = shape[i];
        const ClipVertex &q = shape[(i + 1) % shape.size()];
        area += p.x * q.y - q.x * p.y;
    }
    if ((cull == 2 && area > 0) || (cull == 3 && area < 0) || area == 0)
        return;
    for (size_t i = 1; i + 1 < shape.size(); ++i)
        out.push_back({shape[0], shape[i], shape[i + 1]});
}

size_t TriangleSetup::count(uint32_t primitive, size_t indices) {
    if (primitive == 4)
        return indices / 3;
    return (primitive == 5 || primitive == 6) && indices >= 3 ? indices - 2 : 0;
}

void TriangleSetup::addRange(uint32_t primitive, std::vector<ClipVertex> v, std::span<const uint32_t> order,
                             size_t first, size_t last, std::vector<std::array<ClipVertex, 3>> &out) const {
    Projected was;
    projectAll(v, was);
    each(primitive, v, was, order, first, last,
         [&out](const ClipVertex &a, const ClipVertex &b, const ClipVertex &c) { out.push_back({a, b, c}); });
}

void TriangleSetup::projectAll(std::vector<ClipVertex> &v, Projected &was) const {
    was.clip.clear();
    was.outside.assign(v.size(), flat ? kAlone : 0);
    if (projected)
        return;
    was.clip.resize(v.size());
    for (size_t i = 0; i < v.size(); ++i) {
        was.clip[i] = {v[i].x, v[i].y, v[i].z, v[i].w};
        was.outside[i] |= projectOne(v[i]);
    }
}

uint16_t TriangleSetup::projectOne(ClipVertex &v) const {
    uint16_t outside = 0;
    for (int plane = 0; plane < 6; ++plane)
        outside |= uint16_t(!(planeDistance(v, plane) >= 0) << plane);
    for (size_t plane = 0; plane < planes.size(); ++plane)
        outside |= uint16_t(!(planeDistance(v, planes[plane]) >= 0) << (6 + plane));
    if (v.w > 0)
        place(v);
    else
        outside |= kAlone;
    return outside;
}

bool TriangleSetup::mayShow(const ClipVertex &a, const ClipVertex &b, const ClipVertex &c, uint32_t allOutside,
                            uint32_t anyOutside) const {
    if (allOutside & ~uint32_t(kAlone))
        return false;
    if (anyOutside || flat)
        return true;
    return faces(a, b, c) && ceilOf(std::min({a.x, b.x, c.x})) <= floorOf(std::max({a.x, b.x, c.x})) &&
           ceilOf(std::min({a.y, b.y, c.y})) <= floorOf(std::max({a.y, b.y, c.y}));
}

// Vertices.

// What's done to a draw's vertices, all of it taken from the device's
// states, so that another thread can do it later. (Not the Ramp device's,
// whose ramps are the device's own.)
struct VertexTransform {
    VertexLayout layout;
    // Direct3D 8's vertex blending: a point by several world matrices, each
    // taken by one of the vertex's weights, the last by what they leave of 1.
    int weights = 0;
    std::array<Matrix, kMostBlendWeights + 1> worlds;
    Matrix toClip; // from the object or, blended, the world
    Matrix toEye;
    bool normalize = false;
    bool lighting = false;
    bool colorVertex = false;
    bool specularOn = false;
    bool localViewer = false;
    bool lightsAtMostWhite = false;
    Material material;
    Color ambientLight;
    // Where the material's colours come from (D3DMATERIALCOLORSOURCE).
    uint32_t diffuseSource = 0;
    uint32_t ambientSource = 0;
    uint32_t specularSource = 0;
    uint32_t emissiveSource = 0;
    uint32_t fogMode = 0;
    bool rangeFog = false;
    float fogStart = 0;
    float fogEnd = 0;
    float fogDensity = 0;
    /** An enabled light, in camera space. */
    struct EyeLight {
        Light l;
        float pos[3];
        float dir[3];
    };
    std::vector<EyeLight> eyeLights;
    const Device *ramp = nullptr;
    bool shiny = false;
    bool plainTexture = false;
    /** A set of coordinates the draw takes. */
    struct Set {
        uint32_t index = 0; // D3DTSS_TEXCOORDINDEX
        uint32_t flags = 0; // D3DTSS_TEXTURETRANSFORMFLAGS
        Matrix transform{}; // if the flags ask for it
    };
    std::array<Set, 8> coordinates;
    int sets = 0;
    bool wide = false; // more than u and v are taken
    std::shared_ptr<const PixelProgram> program;
    Device::Placing place;

    VertexTransform(Device &d, const VertexLayout &vertices);
    void run(const uint8_t *mem, uint32_t stride, uint32_t count, std::vector<ClipVertex> &out) const;
    /** Where run puts a vertex in clip space, alone; not for one that came projected. */
    void position(const uint8_t *v, ClipVertex &out) const;
    /** Takes a vertex's point and normal to the world, by its weights. */
    void toWorld(const uint8_t *v, float (&p)[4], float (&n)[3]) const;
};

VertexTransform::VertexTransform(Device &d, const VertexLayout &vertices)
    : layout(vertices), normalize(d.renderStates[kNormalizeNormals] != 0),
      lighting(d.renderStates[kLighting] && !layout.rhw), colorVertex(d.renderStates[kColorVertex] != 0),
      specularOn(d.ramp ? d.rampSpecular() : d.renderStates[kSpecularEnable] != 0),
      localViewer(d.renderStates[kLocalViewer] != 0), lightsAtMostWhite(d.lightsAtMostWhite), material(d.material),
      ambientLight(unpack(d.renderStates[kAmbient])), diffuseSource(d.renderStates[kDiffuseSource]),
      ambientSource(d.renderStates[kAmbientSource]), specularSource(d.renderStates[kSpecularSource]),
      emissiveSource(d.renderStates[kEmissiveSource]),
      fogMode(d.renderStates[kFogEnable] ? d.renderStates[kFogVertexMode] : 0),
      rangeFog(d.renderStates[kRangeFogEnable] != 0), fogStart(asFloat(d.renderStates[kFogStart])),
      fogEnd(asFloat(d.renderStates[kFogEnd])), fogDensity(asFloat(d.renderStates[kFogDensity])),
      ramp(d.ramp ? &d : nullptr),
      // The Ramp device's shades: white lit by grey lights, the material's
      // colours coming after, from its ramp.
      shiny(d.ramp && d.rampSpecular()), plainTexture(d.ramp && d.copiesTexture()),
      sets(d._pixelProgram ? int(d._pixelProgram->shader->sets()) : d._stages), wide(d._pixelProgram || d._cfg.thirds),
      program(d._pixelProgram), place(d.placing()) {
    const Matrix view = d.transforms[2];
    const Matrix worldView = multiply(d.transforms[1], view);
    const uint32_t blend = d.version8 && !layout.rhw ? d.renderStates[kVertexBlend] : 0;
    weights = blend <= kMostBlendWeights ? std::min(int(blend), layout.position - 3) : 0;
    for (int k = 0; weights && k <= weights; ++k)
        worlds[size_t(k)] = d.transform(k ? Device::kWorldMatrices + uint32_t(k) : 1);
    toEye = weights ? view : worldView;
    toClip = multiply(multiply(toEye, d.transforms[3]), d.clipVolume);
    if (lighting)
        for (const auto &[i, light] : d.lights) {
            if (!light.enabled)
                continue;
            EyeLight e{light, {}, {}};
            if (ramp) {
                const float level = greyOf(light.diffuse);
                e.l.diffuse = e.l.specular = {level, level, level, 1};
                e.l.ambient = {0, 0, 0, 0};
            }
            const float p[4] = {light.position[0], light.position[1], light.position[2], 1};
            float q[4];
            transformPoint(view, p, q);
            e.pos[0] = q[0], e.pos[1] = q[1], e.pos[2] = q[2];
            transformNormal(view, light.direction, e.dir);
            if (light.type == 4) // parallel, from the light to the object's origin
                for (size_t k = 0; k < 3; ++k)
                    e.dir[k] = worldView[12 + k] - q[k];
            normalize3(e.dir);
            eyeLights.push_back(e);
        }
    for (int st = 0; st < sets; ++st) {
        const auto &states = d.stageStates[size_t(st)];
        Set &set = coordinates[size_t(st)];
        set.index = states[kTexCoordIndex];
        set.flags = states[kTextureTransformFlags];
        if ((set.flags & 0xff) && !layout.rhw)
            set.transform = d.transforms[16 + uint32_t(st)];
    }
}

void VertexTransform::toWorld(const uint8_t *v, float (&p)[4], float (&n)[3]) const {
    float point[4] = {0, 0, 0, 0};
    float direction[3] = {0, 0, 0};
    float left = 1;
    for (int k = 0; k <= weights; ++k) {
        const float weight = k < weights ? vertexFloat(v + 12 + 4 * k) : left;
        left -= weight;
        float moved[4];
        transformPoint(worlds[size_t(k)], p, moved);
        for (int j = 0; j < 4; ++j)
            point[j] += weight * moved[j];
        transformNormal(worlds[size_t(k)], n, moved);
        for (int j = 0; j < 3; ++j)
            direction[j] += weight * moved[j];
    }
    std::copy(std::begin(point), std::end(point), p);
    std::copy(std::begin(direction), std::end(direction), n);
}

void VertexTransform::position(const uint8_t *v, ClipVertex &out) const {
    float p[4] = {vertexFloat(v), vertexFloat(v + 4), vertexFloat(v + 8), 1};
    float n[3] = {0, 0, 0};
    if (weights)
        toWorld(v, p, n);
    float clip[4];
    transformPoint(toClip, p, clip);
    out.x = clip[0], out.y = clip[1], out.z = clip[2], out.w = clip[3];
}

void VertexTransform::run(const uint8_t *mem, uint32_t stride, uint32_t count, std::vector<ClipVertex> &out) const {
    out.resize(count);
    const Color white{1, 1, 1, 1};
    const Color black{0, 0, 0, 0};
    std::array<ShaderValue, 8> whole{}; // if wide: a vertex's coordinates, all four of each set
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *v = mem + i * stride;
        ClipVertex &o = out[i];
        const bool hasDiffuse = layout.diffuse;
        const bool hasSpecular = layout.specular;
        const Color vDiffuse = hasDiffuse ? unpack(vertexWord(v + layout.diffuseAt)) : Color{1, 1, 1, 1};
        const Color vSpecular = hasSpecular ? unpack(vertexWord(v + layout.specularAt)) : Color{0, 0, 0, 0};
        float eye[4] = {0, 0, 0, 1};
        float normal[3] = {0, 0, 0};
        float specularAlpha = vSpecular.a; // the colour's, not the fog's
        if (layout.rhw) {
            o.x = vertexFloat(v), o.y = vertexFloat(v + 4), o.z = vertexFloat(v + 8), o.w = vertexFloat(v + 12);
            o.diffuse = vDiffuse;
            o.specular = vSpecular;
            if (!hasSpecular)
                o.specular.a = 1; // no fog factor given: none
        } else {
            float p[4] = {vertexFloat(v), vertexFloat(v + 4), vertexFloat(v + 8), 1};
            float n[3] = {0, 0, 0};
            if (layout.normal)
                n[0] = vertexFloat(v + layout.normalAt), n[1] = vertexFloat(v + layout.normalAt + 4),
                n[2] = vertexFloat(v + layout.normalAt + 8);
            if (weights)
                toWorld(v, p, n);
            float clip[4];
            transformPoint(toClip, p, clip);
            o.x = clip[0], o.y = clip[1], o.z = clip[2], o.w = clip[3];
            transformPoint(toEye, p, eye);
            if (layout.normal) {
                transformNormal(toEye, n, normal);
                if (normalize)
                    normalize3(normal);
            }
            if (lighting) {
                auto source = [&](uint32_t from, const Color &fromMaterial) {
                    if (!colorVertex)
                        return fromMaterial;
                    if (from == 1 && hasDiffuse)
                        return vDiffuse;
                    if (from == 2 && hasSpecular)
                        return vSpecular;
                    return fromMaterial;
                };
                const Color mDiffuse = ramp ? white : source(diffuseSource, material.diffuse);
                const Color mAmbient = ramp ? black : source(ambientSource, material.ambient);
                const Color mSpecular = ramp ? white : source(specularSource, material.specular);
                const Color mEmissive = ramp ? black : source(emissiveSource, material.emissive);
                Color d = add(mEmissive, mul(ambientLight, mAmbient));
                Color fallen = ambientLight; // with lightsAtMostWhite: the light alone
                Color sp{};
                float toEye[3] = {-eye[0], -eye[1], -eye[2]};
                if (localViewer)
                    normalize3(toEye);
                else
                    toEye[0] = 0, toEye[1] = 0, toEye[2] = -1;
                for (const EyeLight &e : eyeLights) {
                    const Light &l = e.l;
                    float toLight[3];
                    float atten = 1;
                    float spot = 1;
                    if (l.type == 3 || l.type == 4) { // directional
                        toLight[0] = -e.dir[0], toLight[1] = -e.dir[1], toLight[2] = -e.dir[2];
                    } else {
                        toLight[0] = e.pos[0] - eye[0], toLight[1] = e.pos[1] - eye[1], toLight[2] = e.pos[2] - eye[2];
                        const float dist = std::sqrt(dot3(toLight, toLight));
                        if (l.range > 0 && dist > l.range)
                            continue;
                        normalize3(toLight);
                        const float a = l.att0 + l.att1 * dist + l.att2 * dist * dist;
                        atten = a > 0 ? 1 / a : 1;
                        if (l.attenuationByRange) {
                            const float left = l.range > 0 ? (l.range - dist) / l.range : 1;
                            atten = std::clamp(l.att0 + l.att1 * left + l.att2 * left * left, 0.0f, 1.0f);
                        }
                        if (l.attenuationAtMostOne)
                            atten = std::min(atten, 1.0f);
                        if (l.type == 2 || l.type == 5) { // spot
                            const float rho = -dot3(toLight, e.dir);
                            const float cosPhi = maths::cos(l.phi / 2);
                            const float cosTheta = maths::cos(l.theta / 2);
                            if (rho <= cosPhi)
                                spot = 0;
                            else if (rho < cosTheta)
                                spot = maths::pow((rho - cosPhi) / std::max(cosTheta - cosPhi, 1e-6f),
                                                  l.falloff > 0 ? l.falloff : 1);
                        }
                    }
                    d = add(d, scale(mul(l.ambient, mAmbient), atten));
                    const float ndotl = std::max(0.0f, dot3(normal, toLight));
                    d = add(d, scale(mul(l.diffuse, mDiffuse), atten * spot * ndotl));
                    fallen = add(fallen, add(scale(l.ambient, atten), scale(l.diffuse, atten * spot * ndotl)));
                    if (specularOn && ndotl > 0 && material.power > 0) {
                        float h[3] = {toLight[0] + toEye[0], toLight[1] + toEye[1], toLight[2] + toEye[2]};
                        normalize3(h);
                        const float s = maths::pow(std::max(0.0f, dot3(normal, h)), material.power);
                        sp = add(sp, scale(mul(l.specular, mSpecular), atten * spot * s));
                    }
                }
                // A lit colour is clamped to 0..1 at the vertex, as Direct3D
                // does: two bright lights on a surface saturate it, they
                // don't brighten its texture past white.
                auto clamp01 = [](float v) { return std::clamp(v, 0.0f, 1.0f); };
                if (lightsAtMostWhite)
                    d = add(mEmissive, mul({clamp01(fallen.r), clamp01(fallen.g), clamp01(fallen.b), 1}, mDiffuse));
                o.diffuse = {clamp01(d.r), clamp01(d.g), clamp01(d.b), mDiffuse.a};
                o.specular = {clamp01(sp.r), clamp01(sp.g), clamp01(sp.b), 1};
                specularAlpha = clamp01(sp.a);
            } else {
                o.diffuse = vDiffuse;
                o.specular = vSpecular;
                o.specular.a = hasSpecular ? vSpecular.a : 1;
            }
            if (fogMode) {
                const float dist = rangeFog ? std::sqrt(dot3(eye, eye)) : eye[2];
                float f = 1;
                if (fogMode == 3)
                    f = fogEnd != fogStart ? (fogEnd - dist) / (fogEnd - fogStart) : 1;
                else if (fogMode == 1)
                    f = maths::exp(-fogDensity * dist);
                else if (fogMode == 2)
                    f = maths::exp(-(fogDensity * dist) * (fogDensity * dist));
                o.specular.a = std::clamp(f, 0.0f, 1.0f);
            }
        }
        if (ramp) {
            // "The blue component of a vertex color is used to define the
            // brightness of a lit vertex."
            float shade = o.diffuse.b;
            if (lighting && shiny)
                shade = 0.75f * shade * (1 - o.specular.r) + o.specular.r;
            const float alpha = lighting ? material.diffuse.a : vDiffuse.a;
            const float fog = o.specular.a;
            std::tie(o.diffuse, o.specular) = ramp->rampAt(shade);
            if (plainTexture)
                o.specular = black;
            o.diffuse.a = alpha;
            o.specular.a = fog;
        }
        // Each stage's coordinates: a set of the vertex's, or generated.
        for (int st = 0; st < sets; ++st) {
            const Set &from = coordinates[size_t(st)];
            const uint32_t index = from.index;
            const uint32_t set = index & 0xffff;
            const uint32_t gen = index >> 16;
            float coord[4] = {0, 0, 1, 0};
            int given = 0; // if wide: how many of the four the vertex has
            if (gen && !layout.rhw) {
                float g[3] = {0, 0, 0};
                if (gen == 1) { // CAMERASPACENORMAL
                    g[0] = normal[0], g[1] = normal[1], g[2] = normal[2];
                } else if (gen == 2) { // CAMERASPACEPOSITION
                    g[0] = eye[0], g[1] = eye[1], g[2] = eye[2];
                } else { // CAMERASPACEREFLECTIONVECTOR
                    float e[3] = {eye[0], eye[1], eye[2]};
                    normalize3(e);
                    const float k = 2 * dot3(e, normal);
                    g[0] = e[0] - k * normal[0], g[1] = e[1] - k * normal[1], g[2] = e[2] - k * normal[2];
                }
                coord[0] = g[0], coord[1] = g[1], coord[2] = g[2], coord[3] = 1;
                given = 3;
            } else if (int(set) < layout.texSets) {
                const uint8_t *t = v + layout.texAt[set];
                coord[0] = vertexFloat(t);
                if (layout.texSize[set] > 1)
                    coord[1] = vertexFloat(t + 4);
                given = layout.texSize[set];
                if (wide && given > 2) {
                    coord[2] = vertexFloat(t + 8);
                    coord[3] = given > 3 ? vertexFloat(t + 12) : 1;
                }
            }
            const uint32_t transformFlags = from.flags;
            if (wide) {
                float r[4] = {coord[0], coord[1], given > 2 ? coord[2] : 0, given > 3 ? coord[3] : 1};
                if ((transformFlags & 0xff) && !layout.rhw)
                    transformPoint(from.transform, coord, r);
                std::copy(std::begin(r), std::end(r), whole[size_t(st)].begin());
                projectLast(whole[size_t(st)], transformFlags);
                if (!program && (!(transformFlags & 0xff) || layout.rhw)) // only a transform's are divided
                    whole[size_t(st)][3] = 1;
                continue;
            }
            if ((transformFlags & 0xff) && !layout.rhw) {
                float r[4];
                transformPoint(from.transform, coord, r);
                if ((transformFlags & 0x100) && r[(transformFlags & 0xff) - 1] != 0) { // PROJECTED
                    const float q = r[(transformFlags & 0xff) - 1];
                    r[0] /= q, r[1] /= q;
                }
                coord[0] = r[0], coord[1] = r[1];
            }
            o.tex[st][0] = coord[0], o.tex[st][1] = coord[1];
        }
        if (program)
            program->shader->pack(whole, specularAlpha, &o.tex[0][0]);
        else if (wide)
            place(whole, o);
    }
}

void Device::transformAndLight(const VertexLayout &layout, const uint8_t *mem, uint32_t stride, uint32_t count,
                               std::vector<ClipVertex> &out) {
    VertexTransform(*this, layout).run(mem, stride, count, out);
}

Device::Placing Device::placing() const {
    Placing place;
    place.stages = _stages;
    for (size_t st = 0; st < size_t(_stages); ++st) {
        place.divided[st] = (stageStates[st][kTextureTransformFlags] & 0x100) != 0; // PROJECTED
        place.thirds[st] = _cfg.stage[st].third;
    }
    return place;
}

void Device::Placing::operator()(const std::array<ShaderValue, 8> &coordinates, ClipVertex &out) const {
    for (size_t st = 0; st < size_t(stages); ++st) {
        const ShaderValue &t = coordinates[st];
        const float by = divided[st] && t[3] != 0 ? t[3] : 1;
        out.tex[st][0] = t[0] / by, out.tex[st][1] = t[1] / by;
        if (const int third = thirds[st])
            (&out.tex[0][0])[third - 8] = t[2] / by;
    }
}

DrawMemory::DrawMemory() : _spare(std::make_shared<Spare>()) {
}

uint8_t *DrawMemory::take(size_t bytes, std::shared_ptr<const void> &keep) {
    constexpr size_t kBlock = size_t(4) << 20;
    if (bytes > kBlock / 2) { // rare, and no use to another
        std::shared_ptr<uint8_t[]> own(new uint8_t[bytes]);
        keep = own;
        return own.get();
    }
    if (!_block || _used + bytes > kBlock) {
        Block block;
        {
            const std::lock_guard<std::mutex> lock(_spare->mutex);
            if (!_spare->blocks.empty()) {
                block = std::move(_spare->blocks.back());
                _spare->blocks.pop_back();
            }
        }
        if (!block)
            block.reset(new uint8_t[kBlock]);
        _block = std::shared_ptr<uint8_t>(block.release(), [spare = _spare](uint8_t *p) {
            const std::lock_guard<std::mutex> lock(spare->mutex);
            spare->blocks.emplace_back(p);
        });
        _used = 0;
    }
    uint8_t *at = _block.get() + _used;
    _used += (bytes + 15) & ~size_t(15);
    keep = _block;
    return at;
}

void Primitives::light() {
    if (!transform)
        return;
    transform->run(raw, stride, vertexCount, vertices);
    if (nearer != 0)
        for (ClipVertex &p : vertices)
            p.z -= nearer;
}

const Primitives::Part &Primitives::lit(size_t first, size_t last) const {
    constexpr uint32_t kNone = 0xffffffff;
    static thread_local Part part;
    part.order.clear();
    part.vertices.clear();
    part.raw.clear();
    const size_t all = transform ? vertexCount : vertices.size();
    if (part.place.size() < all)
        part.place.resize(all, kNone);
    std::vector<uint32_t> &used = part.used;
    used.clear();
    const auto add = [&](uint32_t vertex) {
        uint32_t &at = part.place[vertex];
        if (at == kNone) {
            at = uint32_t(used.size());
            used.push_back(vertex);
        }
        part.order.push_back(at);
    };
    for (size_t t = first; t < last; ++t) {
        const std::array<size_t, 3> corners = TriangleSetup::corners(primitive, t);
        for (const size_t corner : corners)
            add(order[corner]);
    }
    // Most of a detailed model's triangles face away, are off the screen or
    // fall between pixels: found by their positions, before anything is lit.
    if (transform && !transform->layout.rhw) {
        part.spots.resize(used.size());
        part.outside.resize(used.size());
        for (size_t i = 0; i < used.size(); ++i) {
            transform->position(raw + size_t(used[i]) * stride, part.spots[i]);
            part.outside[i] = setup.projectOne(part.spots[i]);
        }
        size_t kept = 0;
        for (size_t t = 0; t + 2 < part.order.size(); t += 3) {
            const uint32_t a = part.order[t];
            const uint32_t b = part.order[t + 1];
            const uint32_t c = part.order[t + 2];
            if (!setup.mayShow(part.spots[a], part.spots[b], part.spots[c],
                               part.outside[a] & part.outside[b] & part.outside[c],
                               part.outside[a] | part.outside[b] | part.outside[c]))
                continue;
            for (const uint32_t corner : {a, b, c})
                part.order[kept++] = corner;
        }
        part.order.resize(kept);
        // The vertices of those alone, in the order they come to.
        part.renumbered.assign(used.size(), kNone);
        for (const uint32_t vertex : used)
            part.place[vertex] = kNone;
        part.kept.clear();
        for (uint32_t &corner : part.order) {
            uint32_t &at = part.renumbered[corner];
            if (at == kNone) {
                at = uint32_t(part.kept.size());
                part.kept.push_back(used[corner]);
            }
            corner = at;
        }
        used.swap(part.kept);
    } else {
        for (const uint32_t vertex : used)
            part.place[vertex] = kNone;
    }
    if (transform) {
        const size_t size = size_t(transform->layout.size);
        part.raw.resize(used.size() * size);
        for (size_t i = 0; i < used.size(); ++i)
            std::memcpy(part.raw.data() + i * size, raw + size_t(used[i]) * stride, size);
        transform->run(part.raw.data(), uint32_t(size), uint32_t(used.size()), part.vertices);
        if (nearer != 0)
            for (ClipVertex &p : part.vertices)
                p.z -= nearer;
    } else {
        for (const uint32_t vertex : used)
            part.vertices.push_back(vertices[vertex]);
    }
    setup.projectAll(part.vertices, part.projected);
    return part;
}

const std::vector<std::array<ClipVertex, 3>> &Primitives::triangles() {
    std::call_once(_once, [this] {
        light();
        setup.addRange(primitive, std::move(vertices), order, 0, count(), _triangles);
    });
    return _triangles;
}

Matrix Device::transform(uint32_t which) const {
    const auto it = transforms.find(which);
    return it == transforms.end() ? identity() : it->second;
}

Matrix Device::worldToClip() const {
    return multiply(multiply(multiply(transform(1), transform(2)), transform(3)), clipVolume);
}

ClipVertex Device::transformed(float x, float y, float z) const {
    const float p[4] = {x, y, z, 1};
    float q[4];
    transformPoint(worldToClip(), p, q);
    ClipVertex v{};
    v.x = q[0], v.y = q[1], v.z = q[2], v.w = q[3];
    return v;
}

ClipVertex Device::project(const ClipVertex &v) const {
    return setup().project(v);
}

// ZBIAS, 0 to 16: each a 16-bit Z buffer's step nearer.
float Device::nearerBy() const {
    return float(std::min(renderStates[kZBias], 16u)) / 65536;
}

TriangleSetup Device::setup() const {
    Viewport area = viewport;
    if (version8) {
        const float nearer = nearerBy();
        area.minZ -= nearer, area.maxZ -= nearer;
    }
    return {area, _projected, _cfg.flat, renderStates[kCullMode], _clipPlanes};
}

// The clip planes in use, taken from the world to clip space: a plane goes
// by the inverse of the matrix its points go by.
void Device::setClipPlanes() {
    _clipPlanes.clear();
    const uint32_t enabled = renderStates[kClipPlaneEnable];
    if (!enabled || _projected)
        return;
    const auto back = inverse(multiply(multiply(transforms[2], transforms[3]), clipVolume));
    if (!back)
        return;
    for (size_t i = 0; i < kClipPlanes; ++i) {
        if (!(enabled >> i & 1))
            continue;
        std::array<float, 4> plane{};
        for (size_t r = 0; r < 4; ++r)
            for (size_t k = 0; k < 4; ++k)
                plane[r] += (*back)[4 * r + k] * clipPlanes[i][k];
        _clipPlanes.push_back(plane);
    }
}

std::optional<float> Device::depthAt(uint32_t fvf, const uint8_t *vertices, uint32_t stride,
                                     const std::array<uint32_t, 3> &corners, int x, int y) {
    const VertexLayout layout(fvf);
    _projected = layout.rhw;
    _stages = 0;
    setClipPlanes();
    std::vector<ClipVertex> v;
    for (const uint32_t corner : corners) {
        std::vector<ClipVertex> one;
        transformAndLight(layout, vertices + size_t(corner) * stride, stride, 1, one);
        v.push_back(one[0]);
    }
    std::vector<std::array<ClipVertex, 3>> parts;
    setup().add(v[0], v[1], v[2], parts);
    std::optional<float> nearest;
    for (const auto &t : parts) {
        // Its corners' shares of the point: twice the areas opposite them.
        auto area = [&](const ClipVertex &a, const ClipVertex &b) {
            return (b.x - a.x) * (float(y) - a.y) - (b.y - a.y) * (float(x) - a.x);
        };
        const float shares[3] = {area(t[1], t[2]), area(t[2], t[0]), area(t[0], t[1])};
        const float whole = shares[0] + shares[1] + shares[2];
        if (whole == 0 || shares[0] / whole < 0 || shares[1] / whole < 0 || shares[2] / whole < 0)
            continue;
        const float z = (shares[0] * t[0].z + shares[1] * t[1].z + shares[2] * t[2].z) / whole;
        nearest = nearest ? std::min(*nearest, z) : z;
    }
    return nearest;
}

// Primitives.

void Device::draw(uint32_t primitive, uint32_t fvf, uint32_t vertices, uint32_t stride, uint32_t vertexCount,
                  uint32_t indices, uint32_t indexCount) {
    Cpu &c = s->cpu;
    if (!vertexCount || !c.valid(vertices, uint64_t(stride) * vertexCount))
        return;
    std::vector<uint32_t> order;
    if (indices) {
        if (!c.valid(indices, uint64_t(indexCount) * 2))
            return;
        order.resize(indexCount);
        for (uint32_t i = 0; i < indexCount; ++i)
            order[i] = c.read16(indices + 2 * i);
    }
    drawVertices(primitive, fvf, c.bytes() + vertices, stride, vertexCount, indices ? &order : nullptr);
}

void Device::drawVertices(uint32_t primitive, uint32_t fvf, const uint8_t *vertices, uint32_t stride,
                          uint32_t vertexCount, const std::vector<uint32_t> *indices, const Shared &kept) {
    const VertexLayout layout(fvf);
    if (!layout.position || !target || !vertexCount)
        return;
    beginVertices(layout.rhw);
    // Triangles' are left to the threads that draw them.
    if (primitive >= 4 && primitive <= 6 && !ramp && !capturing()) {
        auto prims = std::make_shared<Primitives>();
        prims->primitive = primitive;
        if (kept.indices) {
            prims->order = *kept.indices;
            prims->keepOrder = kept.indices;
        } else {
            if (indices && (indices->empty() || !within(*indices, vertexCount)))
                return;
            const size_t count = indices ? indices->size() : vertexCount;
            auto *order = reinterpret_cast<uint32_t *>(_drawMemory.take(count * sizeof(uint32_t), prims->keepOrder));
            if (indices)
                std::copy(indices->begin(), indices->end(), order);
            else
                std::iota(order, order + count, 0);
            prims->order = {order, count};
        }
        prims->transform = std::make_shared<const VertexTransform>(*this, layout);
        if (kept.vertices) {
            prims->raw = vertices;
            prims->keepRaw = kept.vertices;
        } else {
            const size_t bytes = size_t(vertexCount - 1) * stride + size_t(layout.size);
            uint8_t *copy = _drawMemory.take(bytes, prims->keepRaw);
            std::memcpy(copy, vertices, bytes);
            prims->raw = copy;
        }
        prims->stride = stride;
        prims->vertexCount = vertexCount;
        if (version8 && _projected)
            prims->nearer = nearerBy();
        drawTriangles(std::move(prims));
        return;
    }
    std::vector<ClipVertex> v;
    transformAndLight(layout, vertices, stride, vertexCount, v);
    std::vector<float> sizes;
    if (version8 && primitive == 1)
        sizes = pointSizes(layout, vertices, stride, vertexCount);
    drawClipVertices(primitive, std::move(v), indices, sizes);
}

void Device::beginVertices(bool projected) {
    _projected = projected;
    _stages = _pixelProgram ? int(_pixelProgram->shader->stages) : 0;
    // Direct3D 8 leaves out a stage whose first argument is a texture that
    // isn't set, and those after it (Microsoft's "Texture Blending").
    const auto processed = [&](size_t st) {
        return stageStates[st][kColorOp] != 1 &&
               !(version8 && (stageStates[st][kColorArg1] & 0xf) == kArgTexture && !textures[st]);
    };
    while (!_pixelProgram && _stages < 8 && processed(size_t(_stages)))
        ++_stages;
    for (int st = 0; st < _stages; ++st)
        _bound[st] = texture(st);
    takePalette();
    configure();
    // The processor will draw with them, or a scene keeps them.
    if (!GpuRaster::canDraw(target.get(), _cfg) || s->owner.sceneCapture != DirectX::SceneCapture::kNone)
        for (int st = 0; st < _stages; ++st)
            if (_bound[st] && _bound[st]->onGpu)
                _bound[st] = texture(st, true);
    setClipPlanes();
}

bool Device::within(const std::vector<uint32_t> &indices, uint32_t vertices) {
    uint32_t most = 0;
    for (const uint32_t i : indices)
        most = std::max(most, i);
    return most < vertices;
}

std::vector<uint32_t> Device::orderOf(uint32_t vertices, const std::vector<uint32_t> *indices) {
    std::vector<uint32_t> order;
    if (indices) {
        if (within(*indices, vertices))
            order = *indices;
        return order;
    }
    order.resize(vertices);
    std::iota(order.begin(), order.end(), 0);
    return order;
}

void Device::drawClipVertices(uint32_t primitive, std::vector<ClipVertex> v, const std::vector<uint32_t> *indices,
                              const std::vector<float> &sizes) {
    if (v.empty())
        return;
    std::vector<uint32_t> order = orderOf(uint32_t(v.size()), indices);
    if (order.empty())
        return;
    const size_t n = order.size();
    if (version8 && _projected)
        for (ClipVertex &p : v) // as setup() has it for the others
            p.z -= nearerBy();
    if (version8 && primitive == 1) {
        drawPoints(v, order, sizes);
        return;
    }
    if (primitive >= 4 && primitive <= 6) {
        drawTriangles(primitive, std::move(v), std::move(order));
        return;
    }
    switch (primitive) {
    case 1: // points
        for (size_t i = 0; i < n; ++i)
            point(v[order[i]]);
        break;
    case 2: // line list
        for (size_t i = 0; i + 1 < n; i += 2)
            line(v[order[i]], v[order[i + 1]]);
        break;
    case 3: // line strip
        for (size_t i = 0; i + 1 < n; ++i)
            line(v[order[i]], v[order[i + 1]]);
        break;
    default:
        break;
    }
    target->touched();
    if (depth)
        depth->touched();
}

std::vector<float> Device::pointSizes(const VertexLayout &layout, const uint8_t *vertices, uint32_t stride,
                                      uint32_t count) const {
    const bool scaled = renderStates[kPointScaleEnable] && !layout.rhw;
    const Matrix worldView = multiply(transforms.at(1), transforms.at(2));
    std::vector<float> sizes(count, asFloat(renderStates[kPointSize]));
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *vertex = vertices + size_t(i) * stride;
        if (layout.pointSizeAt >= 0)
            sizes[i] = vertexFloat(vertex + layout.pointSizeAt);
        if (scaled) {
            const float at[4] = {vertexFloat(vertex), vertexFloat(vertex + 4), vertexFloat(vertex + 8), 1};
            float eye[4];
            transformPoint(worldView, at, eye);
            const float d = std::sqrt(dot3(eye, eye));
            const float fall = asFloat(renderStates[kPointScaleA]) + asFloat(renderStates[kPointScaleB]) * d +
                               asFloat(renderStates[kPointScaleC]) * d * d;
            sizes[i] *= float(viewport.height) * (fall > 0 ? std::sqrt(1 / fall) : 1);
        }
    }
    return sizes;
}

void Device::drawPoints(const std::vector<ClipVertex> &points, const std::vector<uint32_t> &order,
                        const std::vector<float> &sizes) {
    const bool sprite = renderStates[kPointSpriteEnable] != 0;
    const float least = asFloat(renderStates[kPointSizeMin]);
    const float most = std::min(asFloat(renderStates[kPointSizeMax]), kMaxPointSize);
    std::vector<ClipVertex> corners;
    std::vector<uint32_t> squares;
    for (const uint32_t i : order) {
        ClipVertex p = points[i];
        if (!_projected) {
            if (p.w <= 0 || p.z < 0 || p.z > p.w)
                continue;
            p = project(p);
        }
        const float size = std::max(std::min(sizes[i], most), least);
        const uint32_t first = uint32_t(corners.size());
        for (const auto &[u, v] : {std::pair{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}) {
            ClipVertex corner = p;
            corner.x += (u - 0.5f) * size;
            corner.y += (v - 0.5f) * size;
            if (sprite && _pixelProgram) {
                std::array<ShaderValue, 8> across;
                across.fill({u, v, 0, 1});
                float *tex = &corner.tex[0][0];
                _pixelProgram->shader->pack(across, _pixelProgram->shader->specularAlpha(tex), tex);
            } else if (sprite) {
                for (auto &tex : corner.tex)
                    tex[0] = u, tex[1] = v;
            }
            corners.push_back(corner);
        }
        for (const uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u})
            squares.push_back(first + k);
    }
    // Set up as they are, whichever way round triangles are culled.
    const bool projected = std::exchange(_projected, true);
    const uint32_t cull = std::exchange(renderStates[kCullMode], 1);
    drawTriangles(4, std::move(corners), std::move(squares));
    _projected = projected;
    renderStates[kCullMode] = cull;
}

// The draws given and not yet drawn, drawn in order by threads of their
// own while the program goes on: as many as there are processors, up to
// 8. Each draws only its own rows (groups of 8, dealt round), every draw in
// turn, so each pixel is drawn by one thread, in the order one alone would
// draw it. Each goes through the draws at its own pace: a thread with less
// to draw in one moves on to the next without waiting for the others, and
// a draw is done once every thread is past it. (Drawing draws in batches,
// every thread waiting for the slowest at the end of each, a profile at
// 1024x768 found the threads idle a third of the time.)
struct DrawQueue {
    struct Job {
        Draw draw;
        std::vector<std::array<ClipVertex, 3>> triangles;
        double area; // roughly, by the triangles' bounding boxes
        // Instead of triangles: filling the rows of one band of bands (a
        // clear), in turn with the draws.
        std::function<void(int band, int bands)> fill = {};
        // Or a primitive's lit vertices, their triangles set up by the
        // first thread to come to them, for all.
        std::shared_ptr<Primitives> primitives = {};
    };
    explicit DrawQueue(DirectX::DrawThreads) {
        const int n = std::clamp(int(std::thread::hardware_concurrency()), 1, 8);
        _passed.assign(size_t(n), 0);
        for (int i = 0; i < n; ++i)
            _threads.emplace_back([this, i, n] { work(i, n); });
    }
    ~DrawQueue() {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _quit = true;
        }
        _wake.notify_all();
        for (std::thread &t : _threads)
            t.join();
    }
    // Threads asleep are woken once the jobs since the last wake come to
    // this many pixels (by their bounding boxes), or something waits for
    // them: waking them for each of many small draws took a fifth of the
    // program's thread in a profile of LEGO Island. Those awake take new
    // jobs as they come.
    static constexpr double kWakeArea = 32 * 1024;

    void push(Job job) {
        const double area = job.area + (job.fill ? kWakeArea : 0);
        auto shared = std::make_shared<const Job>(std::move(job));
        bool wake = false;
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _jobs.push_back(std::move(shared));
            ++_pushed;
            _heldArea += area;
            if (_sleeping > 0 && _heldArea >= kWakeArea) {
                wake = true;
                _heldArea = 0;
            }
        }
        if (wake)
            _wake.notify_all();
    }
    // How many jobs have been pushed: a mark finishThrough can wait for.
    uint64_t pushed() {
        std::lock_guard<std::mutex> lock(_mutex);
        return _pushed;
    }
    // Waits for the first `count` jobs pushed to be drawn.
    void finishThrough(uint64_t count) {
        std::unique_lock<std::mutex> lock(_mutex);
        wakeHeld(lock);
        _done.wait(lock, [&] { return _drawn >= count; });
    }
    // Waits for every job pushed to be drawn.
    void finish() {
        std::unique_lock<std::mutex> lock(_mutex);
        wakeHeld(lock);
        _done.wait(lock, [this] { return _drawn == _pushed; });
    }
    // Draws jobs in order on this thread (DrawThreads::kOne).
    static void draw(const std::vector<Job> &jobs, DirectX::DrawThreads) {
        Draw::Raster r;
        for (const Job &j : jobs) {
            if (j.fill)
                j.fill(0, 1);
            for (const auto &t : j.primitives ? j.primitives->triangles() : j.triangles)
                j.draw.rasterize(r, t[0], t[1], t[2]);
        }
    }

private:
    // Under the lock: wakes the threads asleep if jobs are waiting.
    void wakeHeld(std::unique_lock<std::mutex> &lock) {
        if (_sleeping == 0 || _drawn == _pushed)
            return;
        _heldArea = 0;
        lock.unlock();
        _wake.notify_all();
        lock.lock();
    }
    void work(int band, int bands) {
        Draw::Raster r;
        r.band = band, r.bands = bands;
        std::unique_lock<std::mutex> lock(_mutex);
        for (;;) {
            while (_passed[size_t(band)] == _pushed) {
                if (_quit)
                    return;
                ++_sleeping;
                _wake.wait(lock);
                --_sleeping;
            }
            std::shared_ptr<const Job> job = _jobs[size_t(_passed[size_t(band)] - _first)];
            lock.unlock();
            if (job->fill)
                job->fill(band, bands);
            for (const auto &t : job->primitives ? job->primitives->triangles() : job->triangles)
                job->draw.rasterize(r, t[0], t[1], t[2]);
            job.reset();
            lock.lock();
            ++_passed[size_t(band)];
            const uint64_t least = *std::min_element(_passed.begin(), _passed.end());
            if (least > _drawn) {
                // Every thread is past these: let them go (their surfaces
                // with them), not under the lock.
                std::vector<std::shared_ptr<const Job>> gone;
                while (_first < least) {
                    gone.push_back(std::move(_jobs.front()));
                    _jobs.pop_front();
                    ++_first;
                }
                _drawn = least;
                lock.unlock();
                _done.notify_all();
                gone.clear();
                lock.lock();
            }
        }
    }
    std::mutex _mutex;
    std::condition_variable _wake;
    std::condition_variable _done;
    std::deque<std::shared_ptr<const Job>> _jobs; // from job number _first on
    uint64_t _first = 0;
    uint64_t _pushed = 0;
    uint64_t _drawn = 0;
    std::vector<uint64_t> _passed; // by thread: the jobs it's past
    int _sleeping = 0;
    double _heldArea = 0; // pushed since the threads were last woken
    bool _quit = false;
    std::vector<std::thread> _threads;
};

Device::~Device() {
    finishDraws();
    if (s) {
        s->devices.erase(this);
        s->lateDraws.erase(this);
    }
}

void Device::finishQueue() {
    if (_queue)
        _queue->finish();
}

void Device::finishDraws() {
    if (_queue)
        _queue->finish();
    if (GpuRaster *g = gpu())
        g->sync();
}

GpuRaster *Device::gpu() const {
    return s->owner.drawThreads == DirectX::DrawThreads::kGpu ? s->gpuRaster() : nullptr;
}

DirectX::DrawThreads Device::drawMode() const {
    gpu(); // without a GPU, kGpu becomes kAuto
    return s->owner.drawThreads;
}

GpuRaster *Device::gpuFor(const Draw &d) const {
    GpuRaster *g = gpu();
    if (!g || GpuRaster::canDraw(d))
        return g;
    g->sync();
    return nullptr;
}

uint64_t Device::drawsQueued() {
    return _queue ? _queue->pushed() : 0;
}

void Device::finishDrawsThrough(uint64_t count) {
    if (_queue)
        _queue->finishThrough(count);
    if (GpuRaster *g = gpu())
        g->sync();
}

Draw Device::current() const {
    Draw d;
    d.cfg = _cfg;
    d.stages = _stages;
    std::copy(std::begin(_bound), std::end(_bound), d.bound);
    d.program = _pixelProgram;
    d.viewport = viewport;
    d.target = target;
    d.depth = depth;
    d.palette = _palette;
    d.nearest = _nearest;
    return d;
}

// The draw's triangles: drawn on threads of their own (DrawQueue), in
// turn with the draws before them, while the program goes on; with
// DirectX::DrawThreads::kOne, here and now.
void Device::drawBatch() {
    if (_batch.empty())
        return;
    if (DirectX::Scene *scene = capturing()) {
        keep(*scene);
        if (s->owner.sceneCapture == DirectX::SceneCapture::kInstead) {
            cover();
            _batch.clear();
            return;
        }
    }
    submit(current(), std::move(_batch));
    _batch.clear();
}

void Device::submit(Draw draw, std::vector<std::array<ClipVertex, 3>> triangles) {
    if (triangles.empty())
        return;
    double area = 0; // roughly, by bounding boxes
    for (const auto &t : triangles) {
        const auto [x0, x1] = std::minmax({t[0].x, t[1].x, t[2].x});
        const auto [y0, y1] = std::minmax({t[0].y, t[1].y, t[2].y});
        area += double(x1 - x0) * double(y1 - y0);
    }
    const DirectX::DrawThreads mode = drawMode();
    std::vector<DrawQueue::Job> job;
    job.push_back({std::move(draw), std::move(triangles), area});
    // Drawn here or on the GPU: after what's still queued for the threads
    // (from before drawThreads changed), as it would be drawn there.
    if (mode == DirectX::DrawThreads::kOne || mode == DirectX::DrawThreads::kGpu)
        finishQueue();
    if (mode == DirectX::DrawThreads::kGpu)
        if (GpuRaster *g = gpuFor(job.front().draw)) {
            g->add(std::move(job.front().draw), std::move(job.front().triangles));
            return;
        }
    if (mode == DirectX::DrawThreads::kOne || mode == DirectX::DrawThreads::kGpu) {
        DrawQueue::draw(job, mode);
        return;
    }
    if (!_queue)
        _queue = std::make_shared<DrawQueue>(mode);
    _queue->push(std::move(job.front()));
}

// A triangle primitive: its triangles set up and drawn on the draw
// threads, in turn with the draws before them, while the program goes on
// (setting them up here took a fifth of LEGO Island's thread); with
// DirectX::DrawThreads::kOne, here and now.
void Device::drawTriangles(uint32_t primitive, std::vector<ClipVertex> vertices, std::vector<uint32_t> order) {
    auto prims = std::make_shared<Primitives>();
    prims->primitive = primitive;
    prims->vertices = std::move(vertices);
    const auto kept = std::make_shared<const std::vector<uint32_t>>(std::move(order));
    prims->order = *kept;
    prims->keepOrder = kept;
    drawTriangles(std::move(prims));
}

void Device::drawTriangles(std::shared_ptr<Primitives> prims) {
    drawBatch();
    target->touched();
    if (depth)
        depth->touched();
    prims->setup = setup();
    // Set up here for a scene kept, which takes them as set up.
    if (capturing()) {
        _batch = prims->triangles();
        drawBatch();
        return;
    }
    const DirectX::DrawThreads mode = drawMode();
    Draw draw = current();
    if (mode == DirectX::DrawThreads::kOne || mode == DirectX::DrawThreads::kGpu)
        finishQueue();
    if (mode == DirectX::DrawThreads::kGpu)
        if (GpuRaster *g = gpuFor(draw)) {
            g->add(std::move(draw), std::move(prims));
            return;
        }
    // Their pixels aren't known until they're set up: roughly, for waking
    // the threads, so many a triangle.
    const double area = double(prims->order.size()) * 64;
    std::vector<DrawQueue::Job> job;
    job.push_back({std::move(draw), {}, area, {}, std::move(prims)});
    if (mode == DirectX::DrawThreads::kOne || mode == DirectX::DrawThreads::kGpu) {
        DrawQueue::draw(job, mode);
        return;
    }
    if (!_queue)
        _queue = std::make_shared<DrawQueue>(mode);
    _queue->push(std::move(job.front()));
}

// Scenes kept for the engine.

DirectX::Scene *Device::capturing() {
    if (s->owner.sceneCapture == DirectX::SceneCapture::kNone || !target ||
        (target->d.format.flags & kPfPaletteIndexed8) || // its colours are the palette's
        !(target->d.caps[0] & (kCapsPrimarySurface | kCapsBackBuffer | kCapsFrontBuffer)))
        return nullptr;
    std::shared_ptr<DirectX::Scene> &scene = s->scenes[target->d.memory];
    if (!scene) {
        scene = std::make_shared<DirectX::Scene>();
        scene->width = target->d.width;
        scene->height = target->d.height;
    }
    return scene.get();
}

void Device::cover() {
    // What was drawn there before is under the scene, as the triangles
    // would be drawn over it; what's around them stays. (The bounds of
    // Draw::rasterize, without the edges: a little more than drawn.)
    const uint32_t key = sceneKey(target->d.format);
    const int left = std::max(viewport.x, 0);
    const int top = std::max(viewport.y, 0);
    const int right = std::min(viewport.x + viewport.width, target->d.width);
    const int bottom = std::min(viewport.y + viewport.height, target->d.height);
    for (const auto &t : _batch) {
        const auto [x0, x1] = std::minmax({t[0].x, t[1].x, t[2].x});
        const auto [y0, y1] = std::minmax({t[0].y, t[1].y, t[2].y});
        const int l = std::max(left, int(std::ceil(x0)));
        const int r = std::min(right - 1, int(std::floor(x1)));
        const int u = std::max(top, int(std::ceil(y0)));
        const int d = std::min(bottom - 1, int(std::floor(y1)));
        if (l <= r && u <= d)
            target->fill({l, u, r + 1, d + 1}, key);
    }
}

void Device::keep(DirectX::Scene &scene) {
    DirectX::Scene::Step step;
    step.first = uint32_t(scene.vertices.size());
    step.count = uint32_t(_batch.size() * 3);
    step.viewport[0] = viewport.x, step.viewport[1] = viewport.y;
    step.viewport[2] = viewport.width, step.viewport[3] = viewport.height;
    const PixelConfig &k = _cfg;
    step.zTest = k.zTest, step.zWrite = k.zWrite, step.zFunc = k.zFunc;
    step.alphaTest = k.alphaTest, step.alphaFunc = k.alphaFunc, step.alphaRef = k.alphaRef / 255;
    step.blend = k.blend, step.srcBlend = k.srcBlend, step.destBlend = k.destBlend;
    step.colorKey = k.colorKey, step.fog = k.fog, step.specular = k.specular;
    step.fogColor = pack(k.fogColor.r, k.fogColor.g, k.fogColor.b, k.fogColor.a);
    step.fogTable = k.fogTableMode;
    step.cull = renderStates[kCullMode];
    if (_stages > 0) {
        const StageConfig &st = k.stage[0];
        step.colorOp = st.colorOp, step.colorArg1 = st.colorArg1, step.colorArg2 = st.colorArg2;
        step.alphaOp = st.alphaOp, step.alphaArg1 = st.alphaArg1, step.alphaArg2 = st.alphaArg2;
        step.addressU = st.addressU, step.addressV = st.addressV;
        step.linear = st.magFilter >= 2;
        if (const DecodedTexture *t = _bound[0]; t && !t->levels.empty()) {
            if (!t->scene) {
                auto made = std::make_shared<DirectX::Scene::Texture>();
                made->width = t->levels[0].width;
                made->height = t->levels[0].height;
                made->argb = t->levels[0].argb;
                made->keyed = t->levels[0].keyed;
                t->scene = std::move(made);
            }
            step.texture = t->scene;
        }
    }
    scene.steps.push_back(std::move(step));
    for (const auto &tri : _batch)
        for (const ClipVertex &v : tri) {
            // Flat shading takes each triangle's colours from its first corner.
            const ClipVertex &lit = k.flat ? tri[0] : v;
            scene.vertices.push_back({v.x, v.y, v.z, v.w,
                                      pack(lit.diffuse.r, lit.diffuse.g, lit.diffuse.b, lit.diffuse.a),
                                      pack(lit.specular.r, lit.specular.g, lit.specular.b, lit.specular.a),
                                      _stages > 0 ? v.tex[0][0] : 0, _stages > 0 ? v.tex[0][1] : 0});
        }
}

void Device::endScene() {
    if (s->owner.sceneCapture != DirectX::SceneCapture::kAlso || !target)
        return;
    auto it = s->scenes.find(target->d.memory);
    if (it == s->scenes.end() || !it->second)
        return;
    finishDraws();
    DirectX::Scene &scene = *it->second;
    scene.software.assign(size_t(target->d.width) * size_t(target->d.height), 0);
    const ArgbConverter convert(target->d.format, target->paletteArgb());
    for (int y = 0; y < target->d.height; ++y)
        convert.row(s->cpu.bytes() + target->d.memory + uint32_t(y * target->d.pitch), target->d.width,
                    scene.software.data() + size_t(y) * size_t(target->d.width));
}

void Device::depthFilled(uint32_t value) {
    DirectX::Scene *scene = capturing();
    if (!scene || !depth)
        return;
    DirectX::Scene::Step step;
    step.first = uint32_t(scene->vertices.size());
    step.clearDepth = true;
    step.depth = float(double(value & (depth->d.format.g ? depth->d.format.g : 0xffff)) /
                       double(depth->d.format.g ? depth->d.format.g : 0xffff));
    step.viewport[2] = target->d.width, step.viewport[3] = target->d.height;
    scene->steps.push_back(step);
}

// Clips a triangle to the view volume, projects it, culls it by its
// winding, and fills what's left.
void Device::triangle(const ClipVertex &a, const ClipVertex &b, const ClipVertex &c) {
    setup().add(a, b, c, _batch);
    if (!_batching)
        drawBatch();
}

void Device::line(const ClipVertex &a0, const ClipVertex &b0) {
    ClipVertex a = a0;
    ClipVertex b = b0;
    if (!_projected) {
        for (int plane = 0; plane < 6; ++plane) {
            const float da = planeDistance(a, plane);
            const float db = planeDistance(b, plane);
            if (da < 0 && db < 0)
                return;
            if (da < 0)
                a = lerp(a, b, da / (da - db));
            else if (db < 0)
                b = lerp(a, b, da / (da - db));
        }
        for (const auto &plane : _clipPlanes) {
            const float da = planeDistance(a, plane);
            const float db = planeDistance(b, plane);
            if (da < 0 && db < 0)
                return;
            if (da < 0)
                a = lerp(a, b, da / (da - db));
            else if (db < 0)
                b = lerp(a, b, da / (da - db));
        }
        if (a.w <= 0 || b.w <= 0)
            return;
        a = project(a), b = project(b);
    }
    finishDraws(); // drawn here and now: after the draws before
    const Draw d = current();
    Draw::Raster r; // lines and points: the largest mip level
    d.prepareSamplers(r);
    const int steps = std::max(1, int(std::max(std::fabs(b.x - a.x), std::fabs(b.y - a.y))));
    float attr[kAttributes];
    for (int i = 0; i <= steps; ++i) {
        const ClipVertex p = lerp(a, b, float(i) / float(steps));
        Draw::attributesOf(p, attr);
        d.pixel(r, int(std::lround(p.x)), int(std::lround(p.y)), p.z, p.w > 0 ? 1 / p.w : 1, attr);
    }
}

void Device::point(const ClipVertex &a0) {
    ClipVertex a = a0;
    if (!_projected) {
        for (int plane = 0; plane < 6; ++plane)
            if (planeDistance(a, plane) < 0)
                return;
        for (const auto &plane : _clipPlanes)
            if (planeDistance(a, plane) < 0)
                return;
        a = project(a);
    }
    finishDraws();
    const Draw d = current();
    Draw::Raster r;
    d.prepareSamplers(r);
    float attr[kAttributes];
    Draw::attributesOf(a, attr);
    d.pixel(r, int(std::lround(a.x)), int(std::lround(a.y)), a.z, a.w > 0 ? 1 / a.w : 1, attr);
}

float Draw::lodOf(int stage, int width, int height, bool cube, const ClipVertex &a, const ClipVertex &b,
                  const ClipVertex &c, double area) const {
    float uv[3][3];
    const ClipVertex *v[3] = {&a, &b, &c};
    const int third = cfg.stage[stage].third;
    for (int i = 0; i < 3; ++i) {
        uv[i][0] = v[i]->tex[stage][0], uv[i][1] = v[i]->tex[stage][1];
        uv[i][2] = third ? (&v[i]->tex[0][0])[third - 8] : 0;
        if (!program)
            continue;
        const PixelShader::Lookup &from = program->shader->lookups[size_t(stage)];
        if (from.set < 0)
            return 0;
        const ShaderValue all = program->shader->coordinates(&v[i]->tex[0][0], uint32_t(from.set));
        const bool divided = (from.divided || program->stages[size_t(stage)].projected) && all[3] != 0;
        uv[i][0] = divided ? all[0] / all[3] : all[0];
        uv[i][1] = divided ? all[1] / all[3] : all[1];
        uv[i][2] = all[2];
    }
    if (cube) {
        // By the solid angle the directions span (Van Oosterom and Strackee's
        // formula), of which a face has a sixth of the sphere's; twice over,
        // as `area` is.
        for (auto &direction : uv)
            normalize3(direction);
        const float *p = uv[0];
        const float *q = uv[1];
        const float *w = uv[2];
        const float n[3] = {q[1] * w[2] - q[2] * w[1], q[2] * w[0] - q[0] * w[2], q[0] * w[1] - q[1] * w[0]};
        const double angle =
            2 * maths::atan2(std::fabs(double(dot3(p, n))), 1.0 + dot3(p, q) + dot3(q, w) + dot3(w, p));
        const double edge = width;
        const double texels = angle * edge * edge * 3 / std::numbers::pi;
        return texels > 0 ? float(0.5 * maths::log2(texels / area)) : 0;
    }
    const double du1 = (uv[1][0] - uv[0][0]) * width;
    const double dv1 = (uv[1][1] - uv[0][1]) * height;
    const double du2 = (uv[2][0] - uv[0][0]) * width;
    const double dv2 = (uv[2][1] - uv[0][1]) * height;
    const double texels = std::fabs(du1 * dv2 - du2 * dv1);
    return texels > 0 ? float(0.5 * maths::log2(texels / area)) : 0;
}

// Fills a projected triangle: every pixel whose centre (whole
// coordinates) is inside, or on a top or left edge.
void Draw::rasterize(Raster &r, const ClipVertex &a, const ClipVertex &b, const ClipVertex &c) const {
    const int left = std::max(viewport.x, 0);
    const int top = std::max(viewport.y, 0);
    const int right = std::min(viewport.x + viewport.width, target->d.width);
    const int bottom = std::min(viewport.y + viewport.height, target->d.height);
    const int x0 = std::max(left, int(std::ceil(std::min({a.x, b.x, c.x}))));
    const int x1 = std::min(right - 1, int(std::floor(std::max({a.x, b.x, c.x}))));
    const int y0 = std::max(top, int(std::ceil(std::min({a.y, b.y, c.y}))));
    const int y1 = std::min(bottom - 1, int(std::floor(std::max({a.y, b.y, c.y}))));
    if (x0 > x1 || y0 > y1)
        return;
    if (r.bands > 1) { // none of this thread's rows: nothing to set up
        bool mine = false;
        for (int g = y0 >> 3; g <= y1 >> 3 && !mine; ++g)
            mine = g % r.bands == r.band;
        if (!mine)
            return;
    }
    // Edge functions, oriented so the inside is positive whatever the winding.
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
        // Positive on the side of v[i].
        e[i].a = sign * (p.y - q.y);
        e[i].b = sign * (q.x - p.x);
        e[i].c = sign * (double(p.x) * q.y - double(q.x) * p.y);
        e[i].topLeft = e[i].a > 0 || (e[i].a == 0 && e[i].b > 0);
    }
    // Attributes divided by w, and 1/w, to interpolate in screen space.
    float attr[3][kAttributes];
    const int count = 8 + 2 * pairs();
    for (int i = 0; i < 3; ++i) {
        attributesOf(*v[i], attr[i]);
        for (int k = 0; k < count; ++k)
            attr[i][k] *= v[i]->w;
    }
    for (int st = 0; st < stages; ++st)
        if (const DecodedTexture *t = bound[st]; t && !t->levels.empty())
            r.lod[st] = lodOf(st, t->levels[0].width, t->levels[0].height, t->faces > 1, a, b, c, area);
        else
            r.lod[st] = 0;
    prepareSamplers(r);
    // z, 1/w and the attributes (divided by w) are planes on the screen:
    // f = fx x + fy y + f0.
    const int n = 2 + count;
    float values[3][2 + kAttributes];
    for (int i = 0; i < 3; ++i) {
        values[i][0] = v[i]->z;
        values[i][1] = v[i]->w;
        for (int k = 0; k < count; ++k)
            values[i][2 + k] = attr[i][k];
    }
    float fx[2 + kAttributes];
    float fy[2 + kAttributes];
    float f0[2 + kAttributes];
    for (int k = 0; k < n; ++k) {
        fx[k] = float((e[0].a * values[0][k] + e[1].a * values[1][k] + e[2].a * values[2][k]) / area);
        fy[k] = float((e[0].b * values[0][k] + e[1].b * values[1][k] + e[2].b * values[2][k]) / area);
        f0[k] = float((e[0].c * values[0][k] + e[1].c * values[1][k] + e[2].c * values[2][k]) / area);
    }
    float flatColors[8];
    for (int k = 0; k < 8; ++k)
        flatColors[k] = attr[0][k] / a.w; // the first vertex's colours
    float row[2 + kAttributes];
    float here[kAttributes];
    const bool quick = span4Fits();
    for (int y = y0; y <= y1; ++y) {
        if (r.bands > 1 && (y >> 3) % r.bands != r.band) // another thread's row
            continue;
        // The row's span: where each edge is inside, then each pixel there
        // tested exactly.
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
        if (empty || from > to)
            continue;
        const int xs = int(from);
        const int xe = int(to);
        for (int k = 0; k < n; ++k)
            row[k] = f0[k] + fy[k] * float(y) + fx[k] * float(xs);
        // The pixels inside: each edge's test only changes once along the
        // row, so they run from the first inside to the last.
        auto inside = [&](int x) {
            for (const Edge &ed : e) {
                const double w = ed.a * x + ed.b * y + ed.c;
                if (!(w > 0 || (w == 0 && ed.topLeft)))
                    return false;
            }
            return true;
        };
        int first = xs;
        int last = xe;
        while (first <= last && !inside(first))
            ++first;
        while (last >= first && !inside(last))
            --last;
        for (int x = xs; x < first; ++x)
            for (int k = 0; k < n; ++k)
                row[k] += fx[k];
        int x = first;
        if (quick)
            x = span4(r, x, last, y, row, fx, n, count, flatColors);
        for (; x <= last; ++x) {
            Depth depthHere;
            if (passes(x, y, row[0], depthHere)) { // the attributes only for pixels that pass
                const float rhw = row[1];
                const float inv = rhw != 0 ? 1 / rhw : 0;
                for (int k = 0; k < count; ++k)
                    here[k] = row[2 + k] * inv;
                if (cfg.flat)
                    std::copy(flatColors, flatColors + 8, here);
                shade(r, x, y, row[0], inv, here, depthHere);
            }
            for (int k = 0; k < n; ++k)
                row[k] += fx[k];
        }
    }
}

bool Draw::span4Fits() const {
#ifdef RELUVA_SPAN4
    const PixelConfig &cf = cfg;
    return cf.simpleStages && !cf.beyond7 && !(cf.stencilMask && cf.zBytes == 2) && !cf.colorKey && !cf.stencil &&
           !cf.keep && cf.logicOp < 0 && !cf.stipple &&
           (cf.target == PixelConfig::Target::kRgb565 || cf.target == PixelConfig::Target::kRgb888) &&
           (!cf.blend || (cf.srcBlend == 5 && cf.destBlend == 6)) &&
           (!cf.fog || cf.fogTableMode == 0 || cf.fogTableMode == 3);
#else
    return false;
#endif
}

#ifdef RELUVA_SPAN4
namespace {
// floorInt, four at a time.
__m128i floor4(__m128 v) {
    const __m128i i = _mm_cvttps_epi32(v);
    return _mm_add_epi32(i, _mm_castps_si128(_mm_cmpgt_ps(_mm_cvtepi32_ps(i), v)));
}
// Each pixel's weight (0..256) in its four 16-bit channels: pixels 0 and 1
// (low) or 2 and 3 (high).
__m128i weights(__m128i w, bool high) {
    const __m128i w16 = _mm_packs_epi32(w, w);          // w0 w1 w2 w3 w0 w1 w2 w3
    const __m128i pairs = _mm_unpacklo_epi16(w16, w16); // w0 w0 w1 w1 w2 w2 w3 w3
    return high ? _mm_unpackhi_epi32(pairs, pairs) : _mm_unpacklo_epi32(pairs, pairs);
}
// sample's mix on 16-bit channels: (p (256 - w) + q w) >> 8.
__m128i mix16(__m128i p, __m128i q, __m128i w) {
    const __m128i iw = _mm_sub_epi16(_mm_set1_epi16(256), w);
    return _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(p, iw), _mm_mullo_epi16(q, w)), 8);
}
} // namespace

// sample, four at a time, for a texture that wraps both ways with sizes
// powers of two and no colour key: its texels are found by masks, as
// sample's are (they're the same texels where all four are inside). False
// for any other, or weights out of 0..256 (u or v beyond an int), left to
// sample.
bool Draw::sample4(const Raster &r, int stage, __m128 u, __m128 v, __m128i &out) const {
    const Sampler &sm = r.samplers[stage];
    if (!sm.argb || !sm.wrapPow2)
        return false;
    const __m128 fx = _mm_mul_ps(u, _mm_set1_ps(sm.fw));
    const __m128 fy = _mm_mul_ps(v, _mm_set1_ps(sm.fh));
    const __m128i mx = _mm_set1_epi32(sm.width - 1);
    const __m128i my = _mm_set1_epi32(sm.height - 1);
    alignas(16) int32_t xs[4];
    alignas(16) int32_t ys[4];
    alignas(16) uint32_t t[4][4]; // t00, t10, t01, t11
    if (!sm.linear) {
        _mm_store_si128(reinterpret_cast<__m128i *>(xs), _mm_and_si128(floor4(fx), mx));
        _mm_store_si128(reinterpret_cast<__m128i *>(ys), _mm_and_si128(floor4(fy), my));
        for (int i = 0; i < 4; ++i)
            t[0][i] = sm.argb[size_t(ys[i]) * size_t(sm.width) + size_t(xs[i])];
        out = _mm_load_si128(reinterpret_cast<const __m128i *>(t[0]));
        return true;
    }
    const __m128 gx = _mm_sub_ps(fx, _mm_set1_ps(0.5f));
    const __m128 gy = _mm_sub_ps(fy, _mm_set1_ps(0.5f));
    const __m128i ix = floor4(gx);
    const __m128i iy = floor4(gy);
    const __m128 k256 = _mm_set1_ps(256.0f);
    const __m128i ax = _mm_cvttps_epi32(_mm_mul_ps(_mm_sub_ps(gx, _mm_cvtepi32_ps(ix)), k256));
    const __m128i ay = _mm_cvttps_epi32(_mm_mul_ps(_mm_sub_ps(gy, _mm_cvtepi32_ps(iy)), k256));
    // Out of 0..256 (only from coordinates no int holds): sample's way.
    const __m128i none = _mm_setzero_si128();
    const __m128i most = _mm_set1_epi32(256);
    const __m128i bad = _mm_or_si128(_mm_or_si128(_mm_cmpgt_epi32(none, ax), _mm_cmpgt_epi32(ax, most)),
                                     _mm_or_si128(_mm_cmpgt_epi32(none, ay), _mm_cmpgt_epi32(ay, most)));
    if (_mm_movemask_epi8(bad))
        return false;
    alignas(16) int32_t x1s[4];
    alignas(16) int32_t y1s[4];
    const __m128i one = _mm_set1_epi32(1);
    _mm_store_si128(reinterpret_cast<__m128i *>(xs), _mm_and_si128(ix, mx));
    _mm_store_si128(reinterpret_cast<__m128i *>(x1s), _mm_and_si128(_mm_add_epi32(ix, one), mx));
    _mm_store_si128(reinterpret_cast<__m128i *>(ys), _mm_and_si128(iy, my));
    _mm_store_si128(reinterpret_cast<__m128i *>(y1s), _mm_and_si128(_mm_add_epi32(iy, one), my));
    for (int i = 0; i < 4; ++i) {
        const uint32_t *r0 = sm.argb + size_t(ys[i]) * size_t(sm.width);
        const uint32_t *r1 = sm.argb + size_t(y1s[i]) * size_t(sm.width);
        t[0][i] = r0[xs[i]], t[1][i] = r0[x1s[i]], t[2][i] = r1[xs[i]], t[3][i] = r1[x1s[i]];
    }
    const __m128i zero = _mm_setzero_si128();
    __m128i half[2];
    for (int h = 0; h < 2; ++h) {
        auto unpack16 = [&](const uint32_t *p) {
            const __m128i v4 = _mm_load_si128(reinterpret_cast<const __m128i *>(p));
            return h ? _mm_unpackhi_epi8(v4, zero) : _mm_unpacklo_epi8(v4, zero);
        };
        const __m128i wx = weights(ax, h == 1);
        const __m128i wy = weights(ay, h == 1);
        half[h] = mix16(mix16(unpack16(t[0]), unpack16(t[1]), wx), mix16(unpack16(t[2]), unpack16(t[3]), wx), wy);
    }
    out = _mm_packus_epi16(half[0], half[1]);
    return true;
}
#endif

// The pixel loop, depthTest, shade's quick stages and finish, four pixels
// at a time in SSE: the same operations in the same order on each, so the
// same results to the bit (no fused multiply-adds either way). Texels and
// the depth test are still taken one pixel at a time.
int Draw::span4(const Raster &r, int x, int last, int y, float *row, const float *fx, int n, int count,
                const float *flatColors) const {
#ifdef RELUVA_SPAN4
    const PixelConfig &cf = cfg;
    const __m128 zero = _mm_setzero_ps();
    const __m128 one = _mm_set1_ps(1.0f);
    const __m128 half = _mm_set1_ps(0.5f);
    // std::clamp(v, 0, 1), NaN kept as it does: (v < 0) ? 0 : (1 < v) ? 1 : v.
    auto clamp01 = [&](__m128 v) { return _mm_max_ps(zero, _mm_min_ps(one, v)); };
    // uint32_t(std::clamp(v, 0, 1) * max + 0.5f); a NaN gives 0, as the
    // scalar conversion (through 64 bits) does.
    auto channel = [&](__m128 v, float max) {
        const __m128 c = _mm_add_ps(_mm_mul_ps(clamp01(v), _mm_set1_ps(max)), half);
        return _mm_and_si128(_mm_cvttps_epi32(c), _mm_castps_si128(_mm_cmpord_ps(c, c)));
    };
    const __m128 of255 = _mm_set1_ps(255.0f);
    // A channel of four texels as kFractions.of255 has it: float(i) / 255.
    auto fractions = [&](__m128i t, int shift) {
        return _mm_div_ps(_mm_cvtepi32_ps(_mm_and_si128(_mm_srli_epi32(t, shift), _mm_set1_epi32(0xff))), of255);
    };
    const bool rgb565 = cf.target == PixelConfig::Target::kRgb565;
    alignas(16) float lane[2 + kAttributes][4];
    alignas(16) uint32_t texel[4];
    alignas(16) int32_t out[3][4];
    alignas(16) float dst[3][4];
    for (; x + 3 <= last; x += 4) {
        for (int i = 0; i < 4; ++i)
            for (int k = 0; k < n; ++k) {
                lane[k][i] = row[k];
                row[k] += fx[k];
            }
        uint8_t *zAt[4];
        uint32_t zNew[4];
        bool pass[4];
        int passing = 0;
        if (cf.zTest && cf.zBytes == 2 && x >= 0 && y >= 0 && x + 3 < cf.targetWidth && y < cf.targetHeight &&
            x + 3 < cf.depthWidth && y < cf.depthHeight) {
            // depthTest on a 16-bit depth buffer, four at a time:
            // uint32_t(double(clamp(z, 0, 1)) * zMax + 0.5) against what's there.
            const __m128 z = clamp01(_mm_load_ps(lane[0]));
            const __m128d zMax = _mm_set1_pd(cf.zMax);
            const __m128d halfD = _mm_set1_pd(0.5);
            auto depth2 = [&](__m128 two) {
                const __m128d d = _mm_add_pd(_mm_mul_pd(_mm_cvtps_pd(two), zMax), halfD);
                return _mm_cvttpd_epi32(_mm_and_pd(d, _mm_cmpord_pd(d, d))); // two, low; a NaN gives 0
            };
            const __m128i zn = _mm_unpacklo_epi64(depth2(z), depth2(_mm_movehl_ps(z, z)));
            uint8_t *base = cf.depthAt + uint32_t(y * cf.depthPitch) + uint32_t(x) * 2;
            const __m128i stored = _mm_and_si128(
                _mm_unpacklo_epi16(_mm_loadl_epi64(reinterpret_cast<const __m128i *>(base)), _mm_setzero_si128()),
                _mm_set1_epi32(int(cf.zMask)));
            __m128i ok;
            switch (cf.zFunc) { // compare: new against stored, both whole numbers
            case 1:
                ok = _mm_setzero_si128();
                break;
            case 2:
                ok = _mm_cmplt_epi32(zn, stored);
                break;
            case 3:
                ok = _mm_cmpeq_epi32(zn, stored);
                break;
            case 4:
                ok = _mm_xor_si128(_mm_cmpgt_epi32(zn, stored), _mm_set1_epi32(-1));
                break;
            case 5:
                ok = _mm_cmpgt_epi32(zn, stored);
                break;
            case 6:
                ok = _mm_xor_si128(_mm_cmpeq_epi32(zn, stored), _mm_set1_epi32(-1));
                break;
            case 7:
                ok = _mm_xor_si128(_mm_cmplt_epi32(zn, stored), _mm_set1_epi32(-1));
                break;
            default:
                ok = _mm_set1_epi32(-1);
                break;
            }
            alignas(16) uint32_t zs[4];
            alignas(16) uint32_t oks[4];
            _mm_store_si128(reinterpret_cast<__m128i *>(zs), zn);
            _mm_store_si128(reinterpret_cast<__m128i *>(oks), ok);
            for (int i = 0; i < 4; ++i) {
                zAt[i] = base + 2 * i, zNew[i] = zs[i];
                passing += pass[i] = oks[i] != 0;
            }
        } else
            for (int i = 0; i < 4; ++i) {
                Depth its;
                passing += pass[i] = depthTest(x + i, y, lane[0][i], its);
                zAt[i] = its.at, zNew[i] = its.value;
            }
        if (!passing)
            continue;
        // inv = rhw != 0 ? 1 / rhw : 0, and the attributes times it.
        const __m128 rhw = _mm_load_ps(lane[1]);
        const __m128 inv = _mm_and_ps(_mm_div_ps(one, rhw), _mm_cmpneq_ps(rhw, zero));
        __m128 here[kAttributes];
        for (int k = 0; k < count; ++k)
            here[k] = _mm_mul_ps(_mm_load_ps(lane[2 + k]), inv);
        if (cf.flat)
            for (int k = 0; k < 8; ++k)
                here[k] = _mm_set1_ps(flatColors[k]);
        // Texture stages. Sources: diffuse, current, texture, factor, specular.
        __m128 src[5][4] = {
            {here[0], here[1], here[2], here[3]},
            {here[0], here[1], here[2], here[3]},
            {},
            {_mm_set1_ps(cf.factor.r), _mm_set1_ps(cf.factor.g), _mm_set1_ps(cf.factor.b), _mm_set1_ps(cf.factor.a)},
            {here[4], here[5], here[6], here[7]}};
        for (int st = 0; st < stages; ++st) {
            const StageConfig &sc = cf.stage[st];
            if (sc.usesTexture) {
                __m128i t;
                if (!sample4(r, st, here[8 + 2 * st], here[9 + 2 * st], t)) {
                    alignas(16) float u[4];
                    alignas(16) float v[4];
                    _mm_store_ps(u, here[8 + 2 * st]);
                    _mm_store_ps(v, here[9 + 2 * st]);
                    for (int i = 0; i < 4; ++i)
                        texel[i] = pass[i] ? sample(r, st, u[i], v[i], nullptr) : 0;
                    t = _mm_load_si128(reinterpret_cast<const __m128i *>(texel));
                }
                src[2][0] = fractions(t, 16), src[2][1] = fractions(t, 8), src[2][2] = fractions(t, 0);
                src[2][3] = fractions(t, 24);
            }
            __m128 result[4];
            auto apply = [&](uint32_t op, const __m128 *x1, const __m128 *x2, int from, int to) {
                for (int i = from; i < to; ++i)
                    result[i] = clamp01(op == 4 ? _mm_mul_ps(x1[i], x2[i]) : op == 2 ? x1[i] : x2[i]);
            };
            apply(sc.colorOp, src[sc.source[0]], src[sc.source[1]], 0, 3);
            if (sc.alphaOp != 1)
                apply(sc.alphaOp, src[sc.source[2]], src[sc.source[3]], 3, 4);
            else
                result[3] = src[1][3];
            for (int i = 0; i < 4; ++i)
                src[1][i] = result[i];
        }
        __m128 *current = src[1];
        // finish: specular, alpha test, fog, blending, the write.
        if (cf.specular)
            for (int i = 0; i < 3; ++i)
                current[i] = _mm_min_ps(_mm_add_ps(current[i], here[4 + i]), one); // std::min(1, v)
        if (cf.alphaTest) {
            alignas(16) float a[4];
            _mm_store_ps(a, current[3]);
            for (int i = 0; i < 4; ++i)
                if (pass[i] && !compare(cf.alphaFunc, float(floorInt(a[i] * 255 + 0.5f)), cf.alphaRef))
                    pass[i] = false;
        }
        if (cf.fog) {
            __m128 f = here[7]; // the specular alpha: the vertices' fog
            if (cf.fogTableMode == 3) {
                const __m128 d = cf.fogByZ ? _mm_load_ps(lane[0]) : inv;
                f = cf.fogEnd != cf.fogStart
                        ? _mm_div_ps(_mm_sub_ps(_mm_set1_ps(cf.fogEnd), d), _mm_set1_ps(cf.fogEnd - cf.fogStart))
                        : one;
            }
            f = clamp01(f);
            const __m128 nf = _mm_sub_ps(one, f);
            const float fog[3] = {cf.fogColor.r, cf.fogColor.g, cf.fogColor.b};
            for (int i = 0; i < 3; ++i)
                current[i] = _mm_add_ps(_mm_mul_ps(current[i], f), _mm_mul_ps(_mm_set1_ps(fog[i]), nf));
        }
        const uint32_t bytes = cf.targetBytes;
        uint8_t *at[4];
        for (int i = 0; i < 4; ++i)
            at[i] = cf.targetAt + uint32_t(y * cf.targetPitch) + uint32_t(x + i) * bytes;
        __m128 o[3] = {current[0], current[1], current[2]};
        if (cf.blend) {
            const Fractions &fr = kFractions;
            for (int i = 0; i < 4; ++i) {
                uint32_t raw = 0;
                std::memcpy(&raw, at[i], bytes);
                if (rgb565)
                    dst[0][i] = fr.of31[raw >> 11 & 31], dst[1][i] = fr.of63[raw >> 5 & 63],
                    dst[2][i] = fr.of31[raw & 31];
                else
                    dst[0][i] = fr.of255[raw >> 16 & 0xff], dst[1][i] = fr.of255[raw >> 8 & 0xff],
                    dst[2][i] = fr.of255[raw & 0xff];
            }
            const __m128 a = current[3];
            const __m128 ia = _mm_sub_ps(one, current[3]);
            for (int i = 0; i < 3; ++i)
                o[i] = _mm_add_ps(_mm_mul_ps(current[i], a), _mm_mul_ps(_mm_load_ps(dst[i]), ia));
        }
        if (rgb565) {
            _mm_store_si128(reinterpret_cast<__m128i *>(out[0]), channel(o[0], 31));
            _mm_store_si128(reinterpret_cast<__m128i *>(out[1]), channel(o[1], 63));
            _mm_store_si128(reinterpret_cast<__m128i *>(out[2]), channel(o[2], 31));
        } else
            for (int i = 0; i < 3; ++i)
                _mm_store_si128(reinterpret_cast<__m128i *>(out[i]), channel(o[i], 255));
        for (int i = 0; i < 4; ++i) {
            if (!pass[i])
                continue;
            if (rgb565) {
                const uint16_t v = uint16_t(uint32_t(out[0][i]) << 11 | uint32_t(out[1][i]) << 5 | uint32_t(out[2][i]));
                std::memcpy(at[i], &v, 2);
            } else {
                const uint32_t v = uint32_t(out[0][i]) << 16 | uint32_t(out[1][i]) << 8 | uint32_t(out[2][i]);
                std::memcpy(at[i], &v, 4);
            }
            if (zAt[i] && cf.zWrite) {
                if (cf.zBytes == 2)
                    std::memcpy(zAt[i], &zNew[i], 2);
                else
                    std::memcpy(zAt[i], &zNew[i], cf.zBytes);
            }
        }
    }
#else
    (void)r, (void)last, (void)y, (void)row, (void)fx, (void)n, (void)count, (void)flatColors;
#endif
    return x;
}

// Textures.

namespace {

// A bump map's pixel as DecodedTexture has it; a channel it hasn't got is 1.
uint32_t bumpArgb(const PixelFormat &f, uint32_t raw) {
    const uint32_t masks[4] = {f.r, f.g, f.b, f.a};
    constexpr int kTo[4] = {16, 8, 0, 24};
    uint32_t argb = 0;
    for (int i = 0; i < 4; ++i) {
        const uint32_t mask = masks[i];
        uint32_t v = 255;
        if (mask) {
            const uint32_t most = mask >> std::countr_zero(mask);
            v = (raw & mask) >> std::countr_zero(mask);
            if (f.signedChannels() >> i & 1) {
                const int half = int(most / 2); // the largest above 0
                const int value = int(v) > half ? int(v) - int(most) - 1 : int(v);
                v = uint32_t(128 + std::lround(float(std::max(value, -half)) * 127 / float(half)));
            } else {
                v = (v * 255 + most / 2) / most;
            }
        }
        argb |= v << kTo[i];
    }
    return argb;
}

} // namespace

const DecodedTexture *Device::texture(int stage, bool needed) {
    const std::shared_ptr<Surface> &t = textures[size_t(stage)];
    if (!t)
        return nullptr;
    // The surface and its smaller mip levels, then a cube's other faces and theirs.
    std::vector<Surface *> &levels = _levels;
    levels.clear();
    const size_t faces = 1 + (t->resource ? t->resource->faces.size() : 0);
    for (size_t face = 0; face < faces; ++face) {
        levels.push_back(face ? t->resource->faces[face - 1].get() : t.get());
        Surface *l = levels.back();
        while (l) {
            Surface *next = nullptr;
            for (const auto &a : l->attached)
                if (a->d.caps[0] & kCapsMipMap)
                    next = a.get();
            if (next)
                levels.push_back(next);
            l = next;
        }
    }
    DecodedTexture &d = decoded[t.get()];
    bool fresh = !d.owner.owner_before(t) && !t.owner_before(d.owner) && d.levels.size() == levels.size();
    for (size_t i = 0; fresh && i < levels.size(); ++i)
        fresh = d.versions[i] == levels[i]->d.version;
    GpuRaster *const g = gpu();
    if (fresh && (!d.onGpu || (!needed && g && g->has(*t))))
        return &d;
    finishQueue(); // a draw waiting may use the texture as it was decoded (the GPU has its own copy)
    const bool onGpu = !needed && g && levels.size() == 1 && t->resource && !t->hasSrcKey && g->drewLast(*t);
    if (g && !onGpu)
        for (const Surface *l : levels) // one drawn into there, brought back to be read
            g->sync(l);
    if (decoded.size() > 4096) // forget textures since freed
        for (auto it = decoded.begin(); it != decoded.end();)
            it = it->second.owner.expired() ? decoded.erase(it) : std::next(it);
    DecodedTexture &fill = decoded[t.get()];
    fill.owner = t;
    fill.scene.reset();
    fill.levels.clear();
    fill.versions.clear();
    fill.faces = faces;
    fill.onGpu = onGpu;
    fill.signedChannels = version8 ? t->d.format.signedChannels() : 0;
    if (onGpu) {
        fill.levels.push_back({t->d.width, t->d.height, {}, {}});
        fill.versions.push_back(t->d.version);
        return &fill;
    }
    for (Surface *l : levels) {
        DecodedTexture::Level level{l->d.width, l->d.height, {}, {}};
        if (fill.signedChannels) {
            for (int y = 0; y < l->d.height; ++y)
                for (int x = 0; x < l->d.width; ++x)
                    level.argb.push_back(bumpArgb(l->d.format, l->pixel(x, y)));
            level.keyed.assign(level.argb.size(), 0);
            fill.levels.push_back(std::move(level));
            fill.versions.push_back(l->d.version);
            continue;
        }
        const std::vector<uint32_t> raws = l->pixels();
        level.argb.resize(raws.size());
        level.keyed.assign(raws.size(), 0);
        const uint32_t *pal = l->paletteArgb() ? l->paletteArgb() : t->paletteArgb();
        const ArgbConverter convert(l->d.format, pal);
        for (size_t at = 0; at < raws.size(); ++at) {
            level.argb[at] = convert(raws[at]);
            if (t->hasSrcKey && raws[at] >= t->srcKeyLow && raws[at] <= t->srcKeyHigh)
                level.keyed[at] = 1;
        }
        fill.levels.push_back(std::move(level));
        fill.versions.push_back(l->d.version);
    }
    return &fill;
}

void Draw::prepareSamplers(Raster &r) const {
    for (int st = 0; st < stages; ++st) {
        Sampler &sm = r.samplers[st];
        const DecodedTexture *t = bound[st];
        if (!t || t->levels.empty()) {
            sm.argb = nullptr;
            continue;
        }
        const StageConfig &sc = cfg.stage[st];
        const float l = r.lod[st];
        size_t level = 0;
        if (sc.mipFilter >= 2 && l > 0)
            level = std::min(t->levels.size() / t->faces - 1, size_t(sc.mipFilter == 3 ? std::lround(l) : int(l)));
        const DecodedTexture::Level &tex = t->levels[level];
        sm.argb = tex.argb.data();
        sm.keyed = tex.keyed.data();
        sm.width = tex.width, sm.height = tex.height;
        sm.fw = float(tex.width), sm.fh = float(tex.height);
        sm.linear = (l > 0 ? sc.minFilter : sc.magFilter) >= 2;
        sm.addressU = sc.addressU, sm.addressV = sc.addressV, sm.border = sc.border;
        auto pow2 = [](int n) { return n > 0 && (n & (n - 1)) == 0; };
        sm.wrapPow2 = sc.addressU <= 1 && sc.addressV <= 1 && pow2(tex.width) && pow2(tex.height);
        sm.clampBoth = sc.addressU == 3 && sc.addressV == 3;
        if (t->faces > 1) {
            sm.level = level;
            sm.wrapPow2 = false, sm.clampBoth = true;
        }
    }
}

RELUVA_PIXEL_STEP uint32_t Draw::sample(const Raster &r, int stage, float u, float v, bool *keyed) const {
    return sampleFrom(r.samplers[stage], u, v, keyed);
}

uint32_t Draw::sampleCube(const Raster &r, int stage, float x, float y, float z) const {
    if (!r.samplers[stage].argb)
        return 0xffffffffu;
    // The face the longest part points at, and where on it.
    const float ax = std::fabs(x);
    const float ay = std::fabs(y);
    const float az = std::fabs(z);
    size_t face = 0;
    float right = 0;
    float down = 0;
    float most = 0;
    if (az >= ax && az >= ay)
        face = z >= 0 ? 4 : 5, right = z >= 0 ? x : -x, down = -y, most = az;
    else if (ay >= ax)
        face = y >= 0 ? 2 : 3, right = x, down = y >= 0 ? z : -z, most = ay;
    else
        face = x >= 0 ? 0 : 1, right = x >= 0 ? -z : z, down = -y, most = ax;
    const auto across = [most](float v) {
        const float t = (v / most + 1) / 2;
        return t > 0 ? std::min(t, 1.0f) : 0; // no direction, not a number: 0
    };
    Sampler sampler = r.samplers[stage];
    const DecodedTexture &t = *bound[stage];
    sampler.argb = t.levels[face * (t.levels.size() / t.faces) + sampler.level].argb.data();
    return sampleFrom(sampler, across(right), across(down), nullptr);
}

RELUVA_PIXEL_STEP uint32_t Draw::sampleFrom(const Sampler &sm, float u, float v, bool *keyed) {
    if (!sm.argb)
        return 0xffffffffu;
    auto address = [](int i, int size, uint32_t mode, bool &border) {
        if (mode <= 1) // wrap: the common case first
            return i >= 0 && i < size ? i : ((i % size) + size) % size;
        switch (mode) {
        case 2: { // mirror
            const int period = 2 * size;
            int m = ((i % period) + period) % period;
            return m < size ? m : period - 1 - m;
        }
        case 3:
            return std::clamp(i, 0, size - 1); // clamp
        default:                               // border
            if (i < 0 || i >= size)
                border = true;
            return std::clamp(i, 0, size - 1);
        }
    };
    auto texel = [&](int x, int y, bool &isKeyed) {
        if (sm.wrapPow2) {
            x &= sm.width - 1;
            y &= sm.height - 1;
        } else if (sm.clampBoth) {
            x = std::clamp(x, 0, sm.width - 1);
            y = std::clamp(y, 0, sm.height - 1);
        } else {
            bool border = false;
            x = address(x, sm.width, sm.addressU, border);
            y = address(y, sm.height, sm.addressV, border);
            if (border)
                return sm.border;
        }
        const size_t at = size_t(y) * size_t(sm.width) + size_t(x);
        if (keyed)
            isKeyed = isKeyed || sm.keyed[at];
        return sm.argb[at];
    };
    const float fx = u * sm.fw;
    const float fy = v * sm.fh;
    if (!sm.linear) {
        bool k = false;
        const uint32_t r = texel(floorInt(fx), floorInt(fy), k);
        if (keyed)
            *keyed = k;
        return r;
    }
    const float gx = fx - 0.5f;
    const float gy = fy - 0.5f;
    const int ix = floorInt(gx);
    const int iy = floorInt(gy);
    // 8-bit weights
    const int ax = int((gx - float(ix)) * 256);
    const int ay = int((gy - float(iy)) * 256);
    // Two channels at a time (0x00ff00ff masks), weights out of 256.
    auto mix = [](uint32_t p, uint32_t q, int w) {
        const uint32_t rb = ((p & 0xff00ff) * uint32_t(256 - w) + (q & 0xff00ff) * uint32_t(w)) >> 8 & 0xff00ff;
        const uint32_t ag = ((p >> 8 & 0xff00ff) * uint32_t(256 - w) + (q >> 8 & 0xff00ff) * uint32_t(w)) & 0xff00ff00;
        return rb | ag;
    };
    if (!keyed && ix >= 0 && iy >= 0 && ix + 1 < sm.width && iy + 1 < sm.height) { // all four inside: no addressing
        const uint32_t *p = sm.argb + size_t(iy) * size_t(sm.width) + size_t(ix);
        return mix(mix(p[0], p[1], ax), mix(p[sm.width], p[sm.width + 1], ax), ay);
    }
    if (!keyed && sm.wrapPow2) { // wrapping across an edge: the texel's addressing, by masks
        const int mx = sm.width - 1;
        const int my = sm.height - 1;
        const size_t x0 = size_t(ix & mx);
        const size_t x1 = size_t((ix + 1) & mx);
        const uint32_t *r0 = sm.argb + size_t(iy & my) * size_t(sm.width);
        const uint32_t *r1 = sm.argb + size_t((iy + 1) & my) * size_t(sm.width);
        return mix(mix(r0[x0], r0[x1], ax), mix(r1[x0], r1[x1], ax), ay);
    }
    bool k00 = false;
    bool k10 = false;
    bool k01 = false;
    bool k11 = false;
    const uint32_t t00 = texel(ix, iy, k00);
    const uint32_t t10 = texel(ix + 1, iy, k10);
    const uint32_t t01 = texel(ix, iy + 1, k01);
    const uint32_t t11 = texel(ix + 1, iy + 1, k11);
    // The colour key keys the nearest texel's colour.
    if (keyed)
        *keyed = ax < 128 ? (ay < 128 ? k00 : k01) : (ay < 128 ? k10 : k11);
    return mix(mix(t00, t10, ax), mix(t01, t11, ax), ay);
}

// Pixels.

void Device::configure() {
    PixelConfig &c = _cfg;
    c.zTest = renderStates[kZEnable] && depth;
    c.zWrite = c.zTest && renderStates[kZWriteEnable];
    c.zFunc = renderStates[kZFunc];
    c.setSurfaces(s->cpu.pixels(), *target, depth.get());
    c.stencil = renderStates[kStencilEnable] && depth && c.stencilMask;
    c.stencilFail = renderStates[kStencilFail];
    c.stencilZFail = renderStates[kStencilZFail];
    c.stencilPass = renderStates[kStencilPass];
    c.stencilFunc = renderStates[kStencilFunc];
    c.stencilRef = renderStates[kStencilRef];
    c.stencilRead = renderStates[kStencilMask];
    c.stencilWrite = renderStates[kStencilWriteMask];
    c.alphaTest = renderStates[kAlphaTestEnable] != 0;
    c.alphaFunc = renderStates[kAlphaFunc];
    c.alphaRef = float(renderStates[kAlphaRef] & 0xff);
    c.blend = renderStates[kAlphaBlendEnable] != 0;
    c.srcBlend = renderStates[kSrcBlend], c.destBlend = renderStates[kDestBlend];
    if (c.srcBlend == 12) // BOTHSRCALPHA
        c.srcBlend = 5, c.destBlend = 6;
    else if (c.srcBlend == 13) // BOTHINVSRCALPHA
        c.srcBlend = 6, c.destBlend = 5;
    c.fog = renderStates[kFogEnable] != 0;
    c.fogTableMode = renderStates[kFogTableMode];
    c.fogStart = asFloat(renderStates[kFogStart]);
    c.fogEnd = asFloat(renderStates[kFogEnd]);
    c.fogDensity = asFloat(renderStates[kFogDensity]);
    c.fogColor = unpack(renderStates[kFogColor]);
    c.fogByZ = _projected || transforms[3][15] != 0; // W-fog with a perspective projection
    c.colorKey = renderStates[kColorKeyEnable] != 0;
    c.specular = ramp || renderStates[kSpecularEnable] != 0;
    c.flat = renderStates[kShadeMode] == 1;
    c.factor = unpack(renderStates[kTextureFactor]);
    for (int i = 0; i < _stages; ++i) {
        const auto &st = stageStates[size_t(i)];
        c.stage[i] = {st[kColorOp],
                      st[kColorArg1],
                      st[kColorArg2],
                      st[kAlphaOp],
                      st[kAlphaArg1],
                      st[kAlphaArg2],
                      st[kAddressU],
                      st[kAddressV],
                      st[kBorderColor],
                      st[kMagFilter],
                      st[kMinFilter],
                      st[kMipFilter],
                      {asFloat(st[kBumpMat00]), asFloat(st[kBumpMat00 + 1]), asFloat(st[kBumpMat00 + 2]),
                       asFloat(st[kBumpMat00 + 3])},
                      asFloat(st[kBumpLuminanceScale]),
                      asFloat(st[kBumpLuminanceOffset]),
                      {},
                      false,
                      1,
                      1,
                      {},
                      1,
                      1,
                      false,
                      0};
    }
    c.findQuickStages(_stages);
    c.keep = 0;
    c.blendOp = 1;
    c.beyond7 = false;
    c.thirds = 0;
    if (version8)
        configure8();
}

void Draw::PixelConfig::setSurfaces(uint8_t *memory, const Surface &color, const Surface *z) {
    targetAt = memory + color.d.memory;
    targetWidth = color.d.width, targetHeight = color.d.height, targetPitch = color.d.pitch;
    targetBytes = color.d.format.bytes();
    const PixelFormat &f = color.d.format;
    target = f.flags & (kPfPaletteIndexed8 | kPfAlphaPixels)                   ? Target::kGeneric
             : f.bits == 16 && f.r == 0xf800 && f.g == 0x07e0 && f.b == 0x001f ? Target::kRgb565
             : f.bits == 32 && f.r == 0xff0000 && f.g == 0xff00 && f.b == 0xff ? Target::kRgb888
                                                                               : Target::kGeneric;
    if (!z)
        return;
    depthAt = memory + z->d.memory;
    depthWidth = z->d.width, depthHeight = z->d.height, depthPitch = z->d.pitch;
    zMask = z->d.format.g ? z->d.format.g : 0xffff;
    zMax = double(zMask);
    zBytes = z->d.format.bytes();
    stencilMask = z->d.format.stencilMask();
    stencilShift = stencilMask ? uint32_t(std::countr_zero(stencilMask)) : 0;
}

void Draw::PixelConfig::findQuickStages(int stages) {
    simpleStages = true;
    for (int i = 0; i < stages; ++i) {
        StageConfig &sc = stage[i];
        const uint32_t args[4] = {sc.colorArg1, sc.colorArg2, sc.alphaArg1, sc.alphaArg2};
        sc.usesTexture = false;
        for (int k = 0; k < 4; ++k) {
            const uint32_t a = args[k] & 0xf;
            sc.source[k] = uint8_t(a == 0 || a == 2 || a == 3 || a == 4 ? a : 1);
            if ((args[k] & 0x30) || a == kArgConstant)
                simpleStages = false;
        }
        const bool alphaUsed = sc.alphaOp != 1;
        sc.usesTexture =
            sc.source[0] == 2 || sc.source[1] == 2 || (alphaUsed && (sc.source[2] == 2 || sc.source[3] == 2));
        if (sc.colorOp < 2 || sc.colorOp > 4 || sc.alphaOp < 1 || sc.alphaOp > 4 || sc.colorScale != 1 ||
            sc.alphaScale != 1)
            simpleStages = false;
    }
}

void Draw::pixel(Raster &r, int x, int y, float z, float eyeW, const float *attr) const {
    Depth depthHere;
    if (passes(x, y, z, depthHere))
        shade(r, x, y, z, eyeW, attr, depthHere);
}

RELUVA_PIXEL_STEP bool Draw::passes(int x, int y, float z, Depth &out) const {
    if (program && program->shader->writesDepth)
        return true;
    return depthTest(x, y, z, out);
}

// Whether there's anything to do for a pixel: false off the target, or
// failing the depth or stencil test with nothing to write.
RELUVA_PIXEL_STEP bool Draw::depthTest(int x, int y, float z, Depth &out) const {
    const PixelConfig &cf = cfg;
    if (x < 0 || y < 0 || x >= cf.targetWidth || y >= cf.targetHeight)
        return false;
    if (cf.stipple && !((*cf.stipple)[size_t(y & 31)] >> (31 - (x & 31)) & 1))
        return false;
    if ((!cf.zTest && !cf.stencil) || x >= cf.depthWidth || y >= cf.depthHeight)
        return true;
    uint8_t *at = cf.depthAt + uint32_t(y * cf.depthPitch) + uint32_t(x) * cf.zBytes;
    uint32_t raw = 0;
    if (cf.zBytes == 2)
        std::memcpy(&raw, at, 2);
    else if (cf.zBytes == 4)
        std::memcpy(&raw, at, 4);
    else
        std::memcpy(&raw, at, cf.zBytes);
    const uint32_t zNew = uint32_t(double(std::clamp(z, 0.0f, 1.0f)) * cf.zMax + 0.5); // >= 0: truncating is flooring
    const bool nearer = !cf.zTest || compare(cf.zFunc, float(zNew), float(raw & cf.zMask));
    if (!cf.stencil) {
        if (!nearer)
            return false;
        if (cf.zWrite)
            out.at = at, out.value = (raw & cf.stencilMask) | zNew;
        return true;
    }
    const uint32_t most = cf.stencilMask >> cf.stencilShift;
    const uint32_t stored = (raw & cf.stencilMask) >> cf.stencilShift;
    const bool passes =
        compare(cf.stencilFunc, float(cf.stencilRef & cf.stencilRead & most), float(stored & cf.stencilRead));
    const uint32_t op = !passes ? cf.stencilFail : nearer ? cf.stencilPass : cf.stencilZFail;
    const uint32_t made = stencilOp(op, stored, cf.stencilRef, most);
    const uint32_t stencilNow = (stored & ~cf.stencilWrite) | (made & cf.stencilWrite);
    out.hidden = !passes || !nearer;
    uint32_t value = (raw & ~cf.stencilMask) | stencilNow << cf.stencilShift;
    if (!out.hidden && cf.zWrite)
        value = (value & cf.stencilMask) | zNew;
    if (value != raw)
        out.at = at, out.value = value;
    return !out.hidden || out.at;
}

// A pixel past the depth test: texture stages, then the rest (finish).
RELUVA_PIXEL_STEP void Draw::shade(const Raster &r, int x, int y, float z, float eyeW, const float *attr,
                                   const Depth &depthHere) const {
    if (program) {
        shadeByProgram(r, x, y, z, eyeW, attr, depthHere);
        return;
    }
    const PixelConfig &cf = cfg;
    // Texture stages.
    if (cf.simpleStages && !cf.colorKey) {
        // Sources: diffuse, current, texture, factor, specular.
        float src[5][4] = {{attr[0], attr[1], attr[2], attr[3]},
                           {attr[0], attr[1], attr[2], attr[3]},
                           {},
                           {cf.factor.r, cf.factor.g, cf.factor.b, cf.factor.a},
                           {attr[4], attr[5], attr[6], attr[7]}};
        for (int st = 0; st < stages; ++st) {
            const StageConfig &sc = cf.stage[st];
            if (sc.usesTexture) {
                const uint32_t t = sample(r, st, attr[8 + 2 * st], attr[9 + 2 * st], nullptr);
                const float *f = kFractions.of255;
                src[2][0] = f[t >> 16 & 0xff], src[2][1] = f[t >> 8 & 0xff], src[2][2] = f[t & 0xff];
                src[2][3] = f[t >> 24];
            }
            float result[4];
            auto apply = [&](uint32_t op, const float *x1, const float *x2, int from, int to) {
                if (op == 4)
                    for (int i = from; i < to; ++i)
                        result[i] = std::clamp(x1[i] * x2[i], 0.0f, 1.0f);
                else
                    for (int i = from; i < to; ++i)
                        result[i] = std::clamp(op == 2 ? x1[i] : x2[i], 0.0f, 1.0f);
            };
            apply(sc.colorOp, src[sc.source[0]], src[sc.source[1]], 0, 3);
            if (sc.alphaOp != 1)
                apply(sc.alphaOp, src[sc.source[2]], src[sc.source[3]], 3, 4);
            else
                result[3] = src[1][3];
            for (int i = 0; i < 4; ++i)
                src[1][i] = result[i];
        }
        finish(x, y, z, eyeW, attr, Color{src[1][0], src[1][1], src[1][2], src[1][3]}, depthHere);
        return;
    }
    const Color diffuse{attr[0], attr[1], attr[2], attr[3]};
    const Color specular{attr[4], attr[5], attr[6], attr[7]};
    Color current = diffuse;
    Color temp;
    bool keyed = false;
    // What a bump mapping stage does to the next one's texture.
    float moveU = 0;
    float moveV = 0;
    float dim = 1;
    for (int st = 0; st < stages; ++st) {
        const StageConfig &sc = cf.stage[st];
        bool k = false;
        const float *at = attr + 8 + 2 * st;
        Color tex = unpack(sc.third ? sampleCube(r, st, at[0], at[1], attr[sc.third])
                                    : sample(r, st, at[0] + moveU, at[1] + moveV, cf.colorKey ? &k : nullptr));
        tex = {tex.r * dim, tex.g * dim, tex.b * dim, tex.a};
        moveU = moveV = 0;
        dim = 1;
        const bool bump = sc.colorOp == kOpBump || sc.colorOp == kOpBumpLuminance;
        if (bump && bound[st]) {
            // The map's du and dv (toArgb's: 128 is 0), -1 to just under 1.
            const float du = (tex.r * 255 - 128) / 128;
            const float dv = (tex.g * 255 - 128) / 128;
            moveU = du * sc.bump[0] + dv * sc.bump[2];
            moveV = du * sc.bump[1] + dv * sc.bump[3];
            if (sc.colorOp == kOpBumpLuminance)
                dim = std::clamp(tex.b * sc.luminanceScale + sc.luminanceOffset, 0.0f, 1.0f);
        }
        if (bound[st] && k)
            keyed = true;
        auto arg = [&](uint32_t a, float *v) {
            const Color *c;
            switch (a & 0xf) {
            case 0:
                c = &diffuse;
                break;
            case 2:
                c = &tex;
                break;
            case 3:
                c = &cf.factor;
                break;
            case 4:
                c = &specular;
                break;
            case kArgTemp:
                c = cf.beyond7 ? &temp : &current;
                break;
            case kArgConstant:
                c = &sc.constant;
                break;
            default:
                c = &current;
                break;
            }
            v[0] = c->r, v[1] = c->g, v[2] = c->b, v[3] = c->a;
            if (a & 0x10)
                for (int i = 0; i < 4; ++i)
                    v[i] = 1 - v[i];
            if (a & 0x20)
                v[0] = v[1] = v[2] = v[3];
        };
        // One operation on three channels (colour) or one (alpha).
        auto apply = [&](uint32_t op, uint32_t arg0, uint32_t arg1, uint32_t arg2, float times, float *out, int from,
                         int to) {
            float x1[4];
            float x2[4];
            arg(arg1, x1);
            arg(arg2, x2);
            auto each = [&](auto f) {
                for (int i = from; i < to; ++i)
                    out[i] = std::clamp(f(i) * times, 0.0f, 1.0f);
            };
            float x0[4];
            if (op == kOpMultiplyAdd || op == kOpBlend)
                arg(arg0, x0);
            switch (op) {
            case 2:
                each([&](int i) { return x1[i]; });
                break;
            case 3:
                each([&](int i) { return x2[i]; });
                break;
            case 5:
                each([&](int i) { return 2 * x1[i] * x2[i]; });
                break;
            case 6:
                each([&](int i) { return 4 * x1[i] * x2[i]; });
                break;
            case 7:
                each([&](int i) { return x1[i] + x2[i]; });
                break;
            case 8:
                each([&](int i) { return x1[i] + x2[i] - 0.5f; });
                break;
            case 9:
                each([&](int i) { return 2 * (x1[i] + x2[i] - 0.5f); });
                break;
            case 10:
                each([&](int i) { return x1[i] - x2[i]; });
                break;
            case 11:
                each([&](int i) { return x1[i] + x2[i] - x1[i] * x2[i]; });
                break;
            case 12:
                each([&](int i) { return x1[i] * diffuse.a + x2[i] * (1 - diffuse.a); });
                break;
            case 13:
                each([&](int i) { return x1[i] * tex.a + x2[i] * (1 - tex.a); });
                break;
            case 14:
                each([&](int i) { return x1[i] * cf.factor.a + x2[i] * (1 - cf.factor.a); });
                break;
            case 15:
                each([&](int i) { return x1[i] + x2[i] * (1 - tex.a); });
                break;
            case 16:
                each([&](int i) { return x1[i] * current.a + x2[i] * (1 - current.a); });
                break;
            case 18:
                each([&](int i) { return x1[i] + x1[3] * x2[i]; });
                break; // MODULATEALPHA_ADDCOLOR
            case 19:
                each([&](int i) { return x1[i] * x2[i] + x1[3]; });
                break; // MODULATECOLOR_ADDALPHA
            case 20:
                each([&](int i) { return x1[i] + (1 - x1[3]) * x2[i]; });
                break; // MODULATEINVALPHA_ADDCOLOR
            case 21:
                each([&](int i) { return (1 - x1[i]) * x2[i] + x1[3]; });
                break; // MODULATEINVCOLOR_ADDALPHA
            case 24: {
                // DOTPRODUCT3: of the arguments as -1 to 1, in every channel.
                const float dot = 4 * ((x1[0] - 0.5f) * (x2[0] - 0.5f) + (x1[1] - 0.5f) * (x2[1] - 0.5f) +
                                       (x1[2] - 0.5f) * (x2[2] - 0.5f));
                each([&](int) { return dot; });
                break;
            }
            case kOpMultiplyAdd:
                each([&](int i) { return x0[i] + x1[i] * x2[i]; });
                break;
            case kOpBlend:
                each([&](int i) { return x0[i] * x1[i] + (1 - x0[i]) * x2[i]; });
                break;
            default:
                each([&](int i) { return x1[i] * x2[i]; });
                break; // MODULATE and the rest
            }
        };
        float result[4] = {current.r, current.g, current.b, current.a};
        if (!bump) // which leaves the colour as it was
            apply(sc.colorOp, sc.colorArg0, sc.colorArg1, sc.colorArg2, sc.colorScale, result, 0,
                  sc.colorOp == 24 ? 4 : 3);
        if (sc.alphaOp != 1)
            apply(sc.alphaOp, sc.alphaArg0, sc.alphaArg1, sc.alphaArg2, sc.alphaScale, result, 3, 4);
        (sc.toTemp ? temp : current) = {result[0], result[1], result[2], result[3]};
    }
    if (cf.colorKey && keyed)
        return;
    finish(x, y, z, eyeW, attr, current, depthHere);
}

namespace {

// The draw's textures as a pixel shader samples them.
class StageTextures : public PixelTextures {
public:
    using Sample = uint32_t (Draw::*)(const Draw::Raster &, int, float, float, bool *) const;
    using SampleCube = uint32_t (Draw::*)(const Draw::Raster &, int, float, float, float) const;
    StageTextures(const Draw &draw, const Draw::Raster &raster, Sample sample, SampleCube sampleCube)
        : _draw(draw), _raster(raster), _sample(sample), _sampleCube(sampleCube) {}
    ShaderValue sample(uint32_t stage, const ShaderValue &at) const override {
        if (!_raster.samplers[stage].argb)
            return {0, 0, 0, 1};
        // Within what a texture repeats (D3DCAPS8's MaxTextureRepeat), which fits an int.
        const auto within = [](float t) { return t > -8192 ? std::min(t, 8192.0f) : -8192.0f; };
        const uint32_t argb = _draw.bound[stage]->faces > 1
                                  ? (_draw.*_sampleCube)(_raster, int(stage), at[0], at[1], at[2])
                                  : (_draw.*_sample)(_raster, int(stage), within(at[0]), within(at[1]), nullptr);
        const Color c = unpack(argb);
        ShaderValue out{c.r, c.g, c.b, c.a};
        if (const uint32_t isSigned = _draw.bound[stage]->signedChannels)
            for (size_t i = 0; i < 4; ++i)
                if (isSigned >> i & 1)
                    out[i] = std::max((out[i] * 255 - 128) / 127, -1.0f);
        return out;
    }

private:
    const Draw &_draw;
    const Draw::Raster &_raster;
    Sample _sample;
    SampleCube _sampleCube;
};

} // namespace

void Draw::shadeByProgram(const Raster &r, int x, int y, float z, float eyeW, const float *attr,
                          Depth depthHere) const {
    PixelShader::Output out;
    if (!program->shader->run(*program, attr, StageTextures(*this, r, &Draw::sample, &Draw::sampleCube), out))
        return;
    if (program->shader->writesDepth) {
        z = std::clamp(out.depth, 0.0f, 1.0f);
        if (!depthTest(x, y, z, depthHere))
            return;
    }
    finish(x, y, z, eyeW, attr, {out.color[0], out.color[1], out.color[2], out.color[3]}, depthHere);
}

// The rest of a pixel's way, from its colour after the texture stages:
// specular, alpha test, fog, blending, the write.
RELUVA_PIXEL_STEP void Draw::finish(int x, int y, float z, float eyeW, const float *attr, Color current,
                                    const Depth &depthHere) const {
    const PixelConfig &cf = cfg;
    const Color specular{attr[4], attr[5], attr[6], attr[7]};
    if (cf.specular)
        current = {std::min(1.0f, current.r + specular.r), std::min(1.0f, current.g + specular.g),
                   std::min(1.0f, current.b + specular.b), current.a};
    // Alpha test, against the reference in 0..255.
    if (cf.alphaTest && !compare(cf.alphaFunc, float(floorInt(current.a * 255 + 0.5f)), cf.alphaRef))
        return;
    auto writeDepth = [&] {
        if (!depthHere.at)
            return;
        if (cf.zBytes == 2)
            std::memcpy(depthHere.at, &depthHere.value, 2);
        else
            std::memcpy(depthHere.at, &depthHere.value, cf.zBytes);
    };
    if (depthHere.hidden) { // its stencil alone, now it's known to be there
        writeDepth();
        return;
    }
    // Fog: by depth (table fog) or from the vertices.
    if (cf.fog) {
        float f = specular.a;
        if (cf.fogTableMode) {
            const float d = cf.fogByZ ? z : eyeW;
            if (cf.fogTableMode == 3)
                f = cf.fogEnd != cf.fogStart ? (cf.fogEnd - d) / (cf.fogEnd - cf.fogStart) : 1;
            else if (cf.fogTableMode == 1)
                f = maths::exp(-cf.fogDensity * d);
            else
                f = maths::exp(-(cf.fogDensity * d) * (cf.fogDensity * d));
        }
        f = std::clamp(f, 0.0f, 1.0f);
        const Color &fog = cf.fogColor;
        current = {current.r * f + fog.r * (1 - f), current.g * f + fog.g * (1 - f), current.b * f + fog.b * (1 - f),
                   current.a};
    }
    // Blending with what's there, and the write in the target's format.
    const uint32_t bytes = cf.targetBytes;
    uint8_t *at = cf.targetAt + uint32_t(y * cf.targetPitch) + uint32_t(x) * bytes;
    auto readTarget = [&]() -> Color {
        uint32_t raw = 0;
        std::memcpy(&raw, at, bytes);
        const Fractions &f = kFractions;
        if (cf.target == PixelConfig::Target::kRgb565)
            return {f.of31[raw >> 11 & 31], f.of63[raw >> 5 & 63], f.of31[raw & 31], 1};
        if (cf.target == PixelConfig::Target::kRgb888)
            return {f.of255[raw >> 16 & 0xff], f.of255[raw >> 8 & 0xff], f.of255[raw & 0xff], 1};
        return unpack(target->d.format.toArgb(raw, palette ? palette->argb.data() : nullptr));
    };
    float out[4] = {current.r, current.g, current.b, current.a};
    if (cf.blend) {
        const Color dst = readTarget();
        const float sv[4] = {current.r, current.g, current.b, current.a};
        const float dv[4] = {dst.r, dst.g, dst.b, dst.a};
        if (cf.blendOp > 1) {
            for (int i = 0; i < 4; ++i) {
                const float from = sv[i] * blendFactor(cf.srcBlend, current, dst, i);
                const float to = dv[i] * blendFactor(cf.destBlend, current, dst, i);
                out[i] = cf.blendOp == 2   ? from - to
                         : cf.blendOp == 3 ? to - from
                         : cf.blendOp == 4 ? std::min(sv[i], dv[i])
                                           : std::max(sv[i], dv[i]);
            }
        } else if (cf.srcBlend == 5 && cf.destBlend == 6) { // SRCALPHA, INVSRCALPHA: the usual
            const float a = current.a;
            const float ia = 1 - current.a;
            for (int i = 0; i < 4; ++i)
                out[i] = sv[i] * a + dv[i] * ia;
        } else {
            for (int i = 0; i < 4; ++i)
                out[i] = sv[i] * blendFactor(cf.srcBlend, current, dst, i) +
                         dv[i] * blendFactor(cf.destBlend, current, dst, i);
        }
    }
    // The logic operation, and the bits the mask keeps.
    auto kept = [&](uint32_t v) {
        if (!cf.keep && cf.logicOp < 0)
            return v;
        uint32_t old = 0;
        std::memcpy(&old, at, bytes);
        if (cf.logicOp >= 0)
            v = logicOp(cf.logicOp, v, old);
        return (old & cf.keep) | (v & ~cf.keep);
    };
    auto channel = [](float v, float max) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * max + 0.5f); };
    if (cf.target == PixelConfig::Target::kRgb565) {
        const uint16_t v = uint16_t(kept(channel(out[0], 31) << 11 | channel(out[1], 63) << 5 | channel(out[2], 31)));
        std::memcpy(at, &v, 2);
    } else if (cf.target == PixelConfig::Target::kRgb888) {
        const uint32_t v = kept(channel(out[0], 255) << 16 | channel(out[1], 255) << 8 | channel(out[2], 255));
        std::memcpy(at, &v, 4);
    } else {
        const uint32_t argb = pack(out[0], out[1], out[2], out[3]);
        const uint32_t v = kept(nearest ? (*nearest)(argb) : target->d.format.fromArgb(argb));
        std::memcpy(at, &v, bytes);
    }
    writeDepth();
}

void Device::configure8() {
    PixelConfig &c = _cfg;
    const uint32_t written = renderStates[kColorWriteEnable];
    const PixelFormat &f = target->d.format;
    c.keep = ~((written & 1 ? f.r : 0) | (written & 2 ? f.g : 0) | (written & 4 ? f.b : 0) |
               (written & 8 ? ~(f.r | f.g | f.b) : 0));
    if (!f.a && (written & 7) == 7)
        c.keep = 0; // its bits of no channel don't matter
    c.blendOp = renderStates[kBlendOp];
    c.beyond7 = (c.blend && c.blendOp != 1) || _pixelProgram;
    if (_pixelProgram)
        c.specular = false; // the shader's to add
    for (int i = 0; i < _stages; ++i) {
        const auto &st = stageStates[size_t(i)];
        StageConfig &sc = c.stage[i];
        sc.mipFilter = st[kMipFilter] + 1;         // Direct3D 7's NONE is 1, not 0
        sc.magFilter = std::min(sc.magFilter, 2u); // the others drawn as linear
        sc.minFilter = std::min(sc.minFilter, 2u);
        sc.colorArg0 = st[kColorArg0], sc.alphaArg0 = st[kAlphaArg0];
        sc.toTemp = (st[kResultArg] & 0xf) == kArgTemp;
        // "If no texture is set for this stage, the default argument is
        // D3DTA_DIFFUSE" (D3DTSS_ALPHAARG1).
        if (!textures[size_t(i)] && sc.alphaArg1 == 2)
            sc.alphaArg1 = 0, sc.source[2] = 0;
        bool own = sc.toTemp;
        for (const uint32_t a : {sc.colorArg0, sc.colorArg1, sc.colorArg2, sc.alphaArg0, sc.alphaArg1, sc.alphaArg2})
            own = own || (a & 0xf) == kArgTemp;
        // Cubes' third coordinates go where there's room after the pairs:
        // for four with every stage in use, for all of them up to six.
        if (!_pixelProgram && _bound[i] && _bound[i]->faces > 1 && 2 * _stages + c.thirds < 20) {
            sc.third = 8 + 2 * _stages + c.thirds++;
            own = true;
        }
        if (own) {
            c.simpleStages = false;
            c.beyond7 = true;
        }
    }
}

// Clear(count, D3DRECT*, flags, colour, z, stencil): the rectangles (or
// the viewport) of the target (flag 1), the Z buffer (flag 2) and its
// stencil (flag 4), within the viewport.
void Device::clear(uint32_t count, uint32_t rects, uint32_t flags, uint32_t color, float z, uint32_t stencil) {
    Cpu &c = s->cpu;
    const Rect vp{viewport.x, viewport.y, viewport.x + viewport.width, viewport.y + viewport.height};
    if (DirectX::Scene *scene = capturing(); scene && (flags & 3)) {
        DirectX::Scene::Step step;
        step.first = uint32_t(scene->vertices.size());
        step.clearColor = (flags & 1) != 0;
        step.clearDepth = (flags & 2) && depth;
        step.color = color;
        step.depth = std::clamp(z, 0.0f, 1.0f);
        step.viewport[0] = viewport.x, step.viewport[1] = viewport.y;
        step.viewport[2] = viewport.width, step.viewport[3] = viewport.height;
        scene->steps.push_back(step);
        if (s->owner.sceneCapture == DirectX::SceneCapture::kInstead && (flags & 1)) {
            target->fill({vp.left, vp.top, vp.right, vp.bottom}, sceneKey(target->d.format));
            flags &= ~1u;
        }
    }
    std::vector<Rect> areas;
    if (count && rects && c.valid(rects, 16 * count))
        for (uint32_t i = 0; i < count; ++i) {
            Rect r = Rect::read(c, rects + 16 * i);
            r.left = std::max(r.left, vp.left), r.top = std::max(r.top, vp.top);
            r.right = std::min(r.right, vp.right), r.bottom = std::min(r.bottom, vp.bottom);
            areas.push_back(r);
        }
    else
        areas.push_back(vp);
    // Filled in turn with the draws (DrawQueue), by rows: where the surfaces
    // are now, as the draws queued are drawn where they were.
    struct Fill {
        uint8_t *at;
        int width;
        int height;
        int pitch;
        uint32_t bytes;
        uint32_t value;
        uint32_t mask; // the bits filled
    };
    std::vector<Fill> fills;
    uint8_t *mem = c.pixels();
    if ((flags & 1) && target) {
        if (const auto palette = targetPalette())
            palette->want({color & 0xffffff}, [&] { return std::vector<uint32_t>{color}; });
        fills.push_back({mem + target->d.memory, target->d.width, target->d.height, target->d.pitch,
                         target->d.format.bytes(), targetValue(color), 0xffffffffu});
        target->touched();
    }
    // The Z buffer alone, its stencil alone, or both: with no stencil, all
    // the pixel's bits are the Z buffer's.
    const uint32_t stencilMask = depth ? depth->d.format.stencilMask() : 0;
    const bool clearZ = (flags & 2) && depth;
    const bool clearStencil = (flags & 4) && stencilMask;
    if (clearZ || clearStencil) {
        const double max = double(depth->d.format.g ? depth->d.format.g : 0xffff);
        const uint32_t mask = (clearZ ? ~stencilMask : 0) | (clearStencil ? stencilMask : 0);
        const uint32_t value = uint32_t(std::floor(double(std::clamp(z, 0.0f, 1.0f)) * max + 0.5)) |
                               (stencilMask ? stencil << std::countr_zero(stencilMask) & stencilMask : 0);
        fills.push_back({mem + depth->d.memory, depth->d.width, depth->d.height, depth->d.pitch,
                         depth->d.format.bytes(), value & mask, mask});
        depth->touched();
    }
    if (fills.empty() || areas.empty())
        return;
    const std::shared_ptr<Surface> clearedTarget = (flags & 1) ? target : nullptr;
    const std::shared_ptr<Surface> clearedDepth = clearZ || clearStencil ? depth : nullptr;
    if (GpuRaster *g = gpu(); g && GpuRaster::canClear(clearedTarget.get(), clearedDepth.get()) &&
                              g->clear(clearedTarget, clearedDepth, areas, clearedTarget ? fills.front().value : 0,
                                       fills.back().value, fills.back().mask))
        return;
    auto fill = [fills, areas](int band, int bands) {
        for (const Fill &f : fills)
            for (Rect r : areas) {
                r.left = std::max(r.left, 0), r.top = std::max(r.top, 0);
                r.right = std::min(r.right, f.width), r.bottom = std::min(r.bottom, f.height);
                for (int y = r.top; y < r.bottom; ++y) {
                    if (bands > 1 && (y >> 3) % bands != band) // another thread's rows
                        continue;
                    uint8_t *row = f.at + uint32_t(y * f.pitch) + uint32_t(r.left) * f.bytes;
                    if (f.mask != 0xffffffffu) {
                        for (int x = r.left; x < r.right; ++x, row += f.bytes) {
                            uint32_t v = 0;
                            std::memcpy(&v, row, f.bytes);
                            v = (v & ~f.mask) | f.value;
                            std::memcpy(row, &v, f.bytes);
                        }
                    } else if (f.bytes == 2) {
                        const uint16_t v = uint16_t(f.value);
                        for (int x = r.left; x < r.right; ++x, row += 2)
                            std::memcpy(row, &v, 2);
                    } else if (f.bytes == 4) {
                        for (int x = r.left; x < r.right; ++x, row += 4)
                            std::memcpy(row, &f.value, 4);
                    } else {
                        for (int x = r.left; x < r.right; ++x, row += f.bytes)
                            for (uint32_t b = 0; b < f.bytes; ++b)
                                row[b] = uint8_t(f.value >> (8 * b));
                    }
                }
            }
    };
    double area = 0;
    for (const Rect &r : areas)
        area += double(std::max(0, r.right - r.left)) * double(std::max(0, r.bottom - r.top));
    queueRows(std::move(fill), area);
}

void Device::queueRows(std::function<void(int band, int bands)> rows, double area) {
    const DirectX::DrawThreads mode = drawMode();
    if (GpuRaster *g = gpu())
        g->sync(); // what's drawn there first
    if (mode == DirectX::DrawThreads::kOne || mode == DirectX::DrawThreads::kGpu) {
        finishQueue();
        rows(0, 1);
        return;
    }
    if (!_queue)
        _queue = std::make_shared<DrawQueue>(mode);
    _queue->push({Draw{}, {}, area, std::move(rows)});
}

} // namespace reluva::x86::dx

namespace reluva::x86 {

void DirectX::State::depthFilled(dx::Surface &z, uint32_t value) {
    for (dx::Device *device : devices)
        if (device->depth.get() == &z)
            device->depthFilled(value);
}

} // namespace reluva::x86
