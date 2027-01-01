// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What an OpenGL context keeps, by the groups glPushAttrib saves.

#pragma once

#include "emulation/x86/directx/device.h"
#include "emulation/x86/opengl/gl_constants.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86::dx {
class GlideDraws; // glide_draws.h
} // namespace reluva::x86::dx

namespace reluva::x86::gl {

using dx::Color;

/** Coordinates: of a vertex, a normal, a texture or a plane. */
using Vector = std::array<float, 4>;

/** A matrix as OpenGL keeps one: by columns, for column vectors. */
struct Matrix {
    std::array<float, 16> m{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    /** This times `o`: `o` is done first. */
    Matrix operator*(const Matrix &o) const;
    Vector operator*(const Vector &v) const;
    /** The row vector `v` times this: what a plane becomes, given the inverse. */
    Vector row(const Vector &v) const;
    /** All zeros if it has none. */
    Matrix inverse() const;
    Matrix transposed() const;
};

/** The texture units, for GL_ARB_multitexture: as many as the cards of the time had. */
constexpr int kUnits = 2;
constexpr int kLights = 8;
constexpr int kClipPlanes = 6;
constexpr int kLargestTexture = 2048;
// The MiniGL's GL_MAX_TEXTURE_SIZE, as the Voodoo's texture unit takes no
// larger (3dfxgl.dll's glGetIntegerv, 0x100036bd).
constexpr int kMiniGlLargestTexture = 256;
constexpr int kTextureLevels = 12;
/** How deep the stacks go, and lists call one another. */
///@{
constexpr size_t kMatrixDepth = 32;
constexpr size_t kSmallMatrixDepth = 4; // projection's and texture's; OpenGL asks for 2 at least
constexpr size_t kAttributeDepth = 16;
constexpr size_t kNameDepth = 64;
constexpr int kListDepth = 64;
///@}
constexpr int kPixelMapSize = 256;
constexpr int kEvaluatorOrder = 30;

/** A pixel rectangle's way in and out of the program's memory (glPixelStore). */
struct PixelStore {
    bool swapBytes = false;
    bool lsbFirst = false;
    int rowLength = 0;
    int skipRows = 0;
    int skipPixels = 0;
    int alignment = 4;
};

/** An image of a texture's: a level's pixels. */
struct TextureImage {
    int width = 0;
    int height = 0;
    int border = 0;
    uint32_t internalFormat = kRgba; // as it was asked for
    uint32_t base = kRgba;           // GL_ALPHA, GL_LUMINANCE, GL_LUMINANCE_ALPHA, GL_INTENSITY, GL_RGB or GL_RGBA
    std::vector<uint32_t> argb;
    std::vector<uint8_t> indices; // with a palette of its own or the shared one: its colours by number
    std::vector<uint8_t> blocks;  // as it was given, if it came compressed
};

/** A texture object. */
struct Texture {
    uint32_t target = 0; // GL_TEXTURE_1D or 2D, once it's been bound
    uint32_t minFilter = kNearestMipmapLinear;
    uint32_t magFilter = kLinear;
    uint32_t wrapS = kRepeat;
    uint32_t wrapT = kRepeat;
    Color border;
    float priority = 1;
    std::array<TextureImage, kTextureLevels> levels;
    std::vector<uint32_t> palette; // GL_EXT_paletted_texture's, 0xAARRGGBB
    /** The pixel code's copy, made when it's drawn with; a draw waiting holds it. */
    std::shared_ptr<dx::DecodedTexture> decoded;
    bool changed = true;
};

/** Texture coordinates made up (glTexGen), for one of s, t, r and q. */
struct TexGen {
    uint32_t mode = kEyeLinear;
    Vector object{};
    Vector eye{};
};

/** GL_ARB_texture_env_combine: how one of colour and alpha is made. */
struct Combine {
    uint32_t mode = kModulate;
    std::array<uint32_t, 3> source{kTexture, kPrevious, kConstant};
    std::array<uint32_t, 3> operand{};
    float scale = 1;
};

/** One texture unit's state. */
struct Unit {
    std::shared_ptr<Texture> bound1d;
    std::shared_ptr<Texture> bound2d;
    uint32_t name1d = 0;
    uint32_t name2d = 0;
    uint32_t environment = kModulate;
    Color color;
    Combine rgb;
    Combine alpha;
    std::array<TexGen, 4> generate;
};

/** A light, as glLight sets it; its position and direction in eye coordinates. */
struct Light {
    Color ambient{0, 0, 0, 1};
    Color diffuse{0, 0, 0, 1};
    Color specular{0, 0, 0, 1};
    Vector position{0, 0, 1, 0};
    Vector direction{0, 0, -1, 0};
    float exponent = 0;
    float cutoff = 180;
    float constant = 1;
    float linear = 0;
    float quadratic = 0;
};
/** A face's material. */
struct Material {
    Color ambient{0.2f, 0.2f, 0.2f, 1};
    Color diffuse{0.8f, 0.8f, 0.8f, 1};
    Color specular{0, 0, 0, 1};
    Color emission{0, 0, 0, 1};
    float shininess = 0;
    std::array<float, 3> indexes{0, 1, 1};
};

/** What glEnable takes, but for texturing, which each unit has. */
enum class Cap : uint8_t {
    kAlphaTest,
    kAutoNormal,
    kBlend,
    kColorLogicOp,
    kColorMaterial,
    kCullFace,
    kDepthTest,
    kDither,
    kFog,
    kIndexLogicOp,
    kLighting,
    kLineSmooth,
    kLineStipple,
    kNormalize,
    kPointSmooth,
    kPolygonOffsetFill,
    kPolygonOffsetLine,
    kPolygonOffsetPoint,
    kPolygonSmooth,
    kPolygonStipple,
    kRescaleNormal,
    kScissorTest,
    kSharedPalette,
    kStencilTest,
    kLight0,
    kClipPlane0 = kLight0 + kLights,
    kMap1 = kClipPlane0 + kClipPlanes,
    kMap2 = kMap1 + 9,
    // Each texture unit's: 1D, 2D, and making s, t, r and q.
    kTexture = kMap2 + 9,
    kCount = kTexture + 6 * kUnits
};

/** The state glPushAttrib saves, in its groups. */
struct Attributes {
    struct Current {
        Color color{1, 1, 1, 1};
        float index = 1;
        Vector normal{0, 0, 1, 0};
        std::array<Vector, kUnits> tex{Vector{0, 0, 0, 1}, Vector{0, 0, 0, 1}};
        bool edge = true;
        Vector raster{0, 0, 0, 1}; // in the window, its w the clip coordinates'
        float rasterDistance = 0;
        Color rasterColor{1, 1, 1, 1};
        float rasterIndex = 1;
        std::array<Vector, kUnits> rasterTex{Vector{0, 0, 0, 1}, Vector{0, 0, 0, 1}};
        bool rasterValid = true;
    } current;
    struct Point {
        float size = 1;
        float least = 0; // GL_EXT_point_parameters
        float most = 64;
        float fade = 1;
        std::array<float, 3> attenuation{1, 0, 0};
    } point;
    struct Line {
        float width = 1;
        int factor = 1;
        uint32_t pattern = 0xffff;
    } line;
    struct Polygon {
        uint32_t cull = kBack;
        uint32_t front = kCcw;
        std::array<uint32_t, 2> mode{kFill, kFill}; // the front's, the back's
        float factor = 0;
        float units = 0;
    } polygon;
    std::array<uint32_t, 32> stipple{}; // rows from the bottom
    struct PixelMode {
        std::array<float, 4> scale{1, 1, 1, 1};
        std::array<float, 4> bias{};
        float depthScale = 1;
        float depthBias = 0;
        int indexShift = 0;
        int indexOffset = 0;
        bool mapColor = false;
        bool mapStencil = false;
        float zoomX = 1;
        float zoomY = 1;
        uint32_t readBuffer = kBack;
    } pixel;
    struct Lighting {
        std::array<Light, kLights> lights;
        std::array<Material, 2> materials; // the front's, the back's
        Color ambient{0.2f, 0.2f, 0.2f, 1};
        bool localViewer = false;
        bool twoSided = false;
        bool separateSpecular = false;
        uint32_t colorFace = kFrontAndBack;
        uint32_t colorMode = kAmbientAndDiffuse;
        uint32_t shade = kSmooth;
    } lighting;
    struct Fog {
        uint32_t mode = kExp;
        float density = 1;
        float start = 0;
        float end = 1;
        float index = 0;
        Color color;
    } fog;
    struct Depth {
        uint32_t func = kLess;
        bool mask = true;
        float clear = 1;
    } depth;
    Color accumClear;
    struct Stencil {
        uint32_t func = kAlways;
        int ref = 0;
        uint32_t read = 0xffffffff;
        uint32_t write = 0xffffffff;
        uint32_t fail = kKeep;
        uint32_t depthFail = kKeep;
        uint32_t pass = kKeep;
        int clear = 0;
    } stencil;
    struct Viewport {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        float near = 0;
        float far = 1;
    } viewport;
    struct Transform {
        uint32_t mode = kModelview;
        std::array<Vector, kClipPlanes> planes{}; // in eye coordinates
    } transform;
    struct ColorBuffer {
        uint32_t alphaFunc = kAlways;
        float alphaRef = 0;
        uint32_t source = kOne;
        uint32_t destination = kZero;
        uint32_t logicOp = kCopy;
        uint32_t drawBuffer = kBack;
        std::array<bool, 4> mask{true, true, true, true};
        Color clear;
        uint32_t indexMask = 0xffffffff;
        float indexClear = 0;
    } color;
    std::array<uint32_t, 6> hints{kDontCare, kDontCare, kDontCare, kDontCare, kDontCare, kDontCare};
    struct Evaluators {
        int segments1 = 1;
        std::array<float, 2> domain1{0, 1};
        std::array<int, 2> segments2{1, 1};
        std::array<float, 4> domain2{0, 1, 0, 1};
    } evaluators;
    uint32_t listBase = 0;
    struct Textures {
        std::array<Unit, kUnits> units;
        int active = 0;
    } texture;
    struct Scissor {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    } scissor;
    std::array<bool, size_t(Cap::kCount)> enabled{};
};

/** A vertex array of the program's (glVertexPointer and the like). */
struct Array {
    bool enabled = false;
    int size = 4;
    uint32_t type = kFloat;
    int stride = 0;
    uint32_t pointer = 0;
};
/** The state glPushClientAttrib saves. */
struct ClientState {
    PixelStore pack;
    PixelStore unpack;
    Array vertex;
    Array normal{false, 3, kFloat, 0, 0};
    Array color;
    Array index{false, 1, kFloat, 0, 0};
    Array edge{false, 1, kUnsignedByte, 0, 0};
    std::array<Array, kUnits> tex;
    int activeTexture = 0;
    int lockFirst = 0; // glLockArraysEXT's
    int lockCount = 0;
};

/** A vertex transformed and lit. */
struct Vertex {
    Vector clip{};
    float eyeZ = 0;
    Color color;
    Color secondary; // the specular's own, with GL_SEPARATE_SPECULAR_COLOR
    Color backColor;
    Color backSecondary;
    std::array<Vector, kUnits> tex{};
    float pointSize = 1;
    bool edge = true;
};

/** A display list: commands (Op), each its number, how many words follow, and those. */
struct DisplayList {
    std::vector<uint32_t> words;
};

/** An evaluator (glMap1, glMap2): its control points, packed. */
struct EvaluatorMap {
    int components = 0;
    int orderU = 1;
    int orderV = 1;
    float u1 = 0;
    float u2 = 1;
    float v1 = 0;
    float v2 = 1;
    std::vector<float> points;
};

/** A window's buffers, which every context drawing in it shares. */
struct Drawable {
    uint32_t window = 0;
    int width = 0;
    int height = 0;
    bool doubled = true;
    // The MiniGL's: 5:6:5 colour and 16 bits of depth with no stencil, as
    // a Voodoo's frame buffer is, shown on the board's own output.
    bool miniGl = false;
    std::shared_ptr<dx::Surface> front; // made when it's drawn in or read
    std::shared_ptr<dx::Surface> back;
    std::shared_ptr<dx::Surface> depth; // 24 bits and 8 of stencil, or the MiniGL's 16
    std::vector<float> accum;           // four a pixel, when it's used
    bool frontDrawn = false;            // drawn in since it was last shown
    // The MiniGL's triangles drawn by the Voodoo's pipeline, where the
    // machine has it draw them (OpenGl::provideMiniGl).
    std::shared_ptr<dx::GlideDraws> glide;
};

} // namespace reluva::x86::gl
