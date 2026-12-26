// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::gfx {

// GPU 3D rendering for engines that need it, behind an interface any
// backend can implement (System::init3D). Engines upload textures and
// static meshes once, then each frame set a camera, issue draw calls and
// finish with an optional 2D overlay on top.
//
// Conventions: right-handed world, matrices column-major (m[col * 4 + row])
// and applied as M * v. Clip space has +Y up and depth 0 (near) to 1 (far),
// which perspective() produces. Front faces are counter-clockwise on
// screen.

/** A 4x4 matrix, column-major (m[col * 4 + row]). */
using Mat4 = std::array<float, 16>;
/** A point or direction: x, y, z. */
using Vec3 = std::array<float, 3>;

/** The identity matrix. */
Mat4 identity();
/** a * b: b applied first. */
Mat4 multiply(const Mat4 &a, const Mat4 &b);
/**
 * A projection for a camera looking down -Z: depth 0 at zNear, 1 at zFar.
 * @param fovY The vertical field of view, in radians.
 * @param aspect Width over height.
 */
Mat4 perspective(float fovY, float aspect, float zNear, float zFar);
/** A view matrix looking from `eye` along `forward`, `up` roughly up. */
Mat4 lookAlong(const Vec3 &eye, const Vec3 &forward, const Vec3 &up);
/** The point after M * (x, y, z, 1) and the divide by w (none for a w of 0). */
Vec3 transformPoint(const Mat4 &m, const Vec3 &p);

/** A mesh's vertex. */
struct Vertex {
    float pos[3];
    float uv[2];  // first texture coordinates
    float uv2[2]; // second set, e.g. lightmap coordinates
    float normal[3];
    uint8_t color[4]; // RGBA, 255 = 1.0
};

/** A texture or mesh the renderer made; 0 is none. */
///@{
using TextureId = uint32_t;
using MeshId = uint32_t;
///@}

/** How a texture is sampled. */
struct TextureParams {
    bool clamp = false;       // clamp coordinates to the edge instead of repeating
    bool mipmaps = true;      // generate mipmaps and filter between them
    bool nearest = false;     // nearest-neighbour instead of linear filtering
    bool mipNearest = false;  // the nearest mipmap instead of blending two (bilinear, not trilinear)
    bool anisotropic = false; // anisotropic filtering, for mipmapped textures
};

/** Blend factors for result = src * srcFactor + dst * dstFactor. */
enum class Blend : uint8_t {
    kZero,
    kOne,
    kSrcColor,
    kOneMinusSrcColor,
    kDstColor,
    kOneMinusDstColor,
    kSrcAlpha,
    kOneMinusSrcAlpha,
    kDstAlpha,
    kOneMinusDstAlpha,
};
/** Which faces are culled: none, the back ones or the front ones. */
enum class Cull : uint8_t { kNone, kBack, kFront };
/**
 * Which fragments an alpha test keeps: all, alpha > 0, alpha < 0.5, alpha >=
 * 0.5, or as DrawCall::alphaFunc and alphaRef say.
 */
enum class AlphaTest : uint8_t { kNone, kGt0, kLt128, kGe128, kCompare };
/** A comparison of a value with a reference, as Direct3D numbers them less one (D3DCMPFUNC). */
enum class Compare : uint8_t { kNever, kLess, kEqual, kLessEqual, kGreater, kNotEqual, kGreaterEqual, kAlways };

/** How a draw call blends, tests depth and culls. */
struct DrawState {
    // One/Zero: opaque
    Blend src = Blend::kOne;
    Blend dst = Blend::kZero;
    bool depthTest = true;   // passes when nearer or equal
    bool depthEqual = false; // with depthTest: passes only when equal, for extra passes over drawn geometry
    bool depthLess = false;  // with depthTest: passes only when nearer, not when equal
    bool depthWrite = true;
    bool depthBias = false; // pulled towards the camera, for decals on walls
    Cull cull = Cull::kBack;
    AlphaTest alphaTest = AlphaTest::kNone;

    /** Equal when every field is. */
    bool operator==(const DrawState &) const = default;
};

/** A Wave's f: noise is smoothly interpolated random values at whole numbers. */
enum class WaveFunc : uint8_t { kSin, kTriangle, kSquare, kSawtooth, kInverseSawtooth, kNoise };
/**
 * A periodic function of time: base + amplitude * f(phase + time * frequency),
 * f with period 1 and values in -1..1 (sawtooths 0..1).
 */
struct Wave {
    WaveFunc func = WaveFunc::kSin;
    float base = 0;
    float amplitude = 0;
    float phase = 0;
    float frequency = 0;
};
/** The wave's value at `time` seconds, as the GPU computes it too. */
float evaluate(const Wave &wave, float time);

/**
 * Where texture coordinates come from: the first or second set, a
 * reflection of the camera off the surface (environment mapping), or the
 * position's dot products with two vectors.
 */
enum class TexGen : uint8_t { kUv, kUv2, kEnvironment, kVector };
/**
 * Where colour and alpha come from (times DrawCall::color). Lighting: the
 * draw call's ambient light, plus its directed light times how much the
 * normal faces the light's direction (alpha 1). Shadow: 1 -
 * min(shadowStrength / |distance(position, shadowLight) - shadowReach|,
 * shadowMax) at each vertex, its place in the world (after the model
 * matrix, divided by its w): a projected shadow, darkest where it falls
 * close to its caster.
 */
enum class ColorSource : uint8_t { kConstant, kVertex, kOneMinusVertex, kLighting, kShadow };

/** Moves vertices on the GPU each frame. */
struct Deform {
    /** What it does, as the fields below say for each. */
    enum class Type : uint8_t { kNone, kWave, kBulge, kMove, kNormal } type = Type::kNone;
    // Wave: along the normal by the wave's value, its phase offset by
    // (x + y + z) * spread. Move: by `vector` times the wave's value.
    // Normal: the positions stay; each normal is pushed along x, y and z
    // by the wave's amplitude times a noise of the position (and time
    // times the wave's frequency), then made unit length again, for
    // lighting that shimmers.
    Wave wave;
    float spread = 0;
    Vec3 vector{};
    // Bulge: along the normal by height * sin(u * width + time * speed).
    float width = 0;
    float height = 0;
    float speed = 0;
};

/**
 * A light added for a frame (a shot, an explosion): it brightens what's
 * within `radius` of `origin`, fading to nothing at the edge.
 */
struct DynamicLight {
    Vec3 origin{};
    float radius = 0;
    Vec3 color{};  // 1 = full
    float fog = 0; // a volume light's: how much it hides what's behind it, through its middle
};
/** The most dynamic lights a draw takes (Renderer3D::setDynamicLights). */
constexpr int kMaxDynamicLights = 16;

/**
 * A light on a mesh's vertices (ColorSource::kLighting with
 * vertexLightCount > 0): UE1's actor lighting, worked out per vertex.
 */
struct VertexLight {
    Vec3 position{};
    float radius = 0;
    Vec3 color{};          // 1 = full
    bool cylinder = false; // surfaceLighting: by its distance across, whatever the facing
};
/** The most vertex lights a draw call has (DrawCall::vertexLights). */
constexpr int kMaxVertexLights = 6;
/**
 * How much of a volume light (a glowing sphere, densest at its centre and
 * fading to nothing at its radius, (1 - (d / r)^2)) lies between `eye` and
 * `at`: 1 for a line straight through the whole of it.
 */
inline float volumeGlow(const Vec3 &eye, const Vec3 &at, const DynamicLight &l) {
    const float rx = at[0] - eye[0];
    const float ry = at[1] - eye[1];
    const float rz = at[2] - eye[2];
    const float len = std::sqrt(rx * rx + ry * ry + rz * rz);
    if (len <= 0 || l.radius <= 0)
        return 0;
    const float ux = rx / len;
    const float uy = ry / len;
    const float uz = rz / len;
    const float cx = l.origin[0] - eye[0];
    const float cy = l.origin[1] - eye[1];
    const float cz = l.origin[2] - eye[2];
    const float along = cx * ux + cy * uy + cz * uz;
    const float r2 = l.radius * l.radius;
    const float b2 = cx * cx + cy * cy + cz * cz - along * along;
    if (b2 >= r2)
        return 0;
    const float half = std::sqrt(r2 - b2);
    const float s1 = std::max(0.0f, along - half) - along;
    const float s2 = std::min(len, along + half) - along;
    if (s2 <= s1)
        return 0;
    const float amount = (s2 - s1) * (1 - b2 / r2) - (s2 * s2 * s2 - s1 * s1 * s1) / (3 * r2);
    return amount * 3 / (4 * l.radius);
}

/**
 * How a draw call mixes up to four textures and is lit, instead of all of
 * DrawCall's texture coordinate, colour, lighting, deform and fog fields:
 * what games drew with Direct3D 8's vertex and pixel shaders (about 2001 to
 * 2005). DrawCall::color multiplies the result; its mesh, place, texture
 * (the first of the four) and state are used as ever, but the alpha test
 * is `cutOut`.
 *
 * Light is ambient, by how far up the normal points; the vertices' own
 * light; a sun; and point lights: together at most `mostLight`. Distances
 * are depths along the view.
 */
struct Shading {
    /** What the textures after the first are. */
    enum class Kind : uint8_t {
        kPlain,  ///< Not used.
        kDetail, ///< [0], its colour doubled, multiplies the first; fading out by distance.
        /**
         * [0] is a normal map (red along u, green along v, blue out; 128 is
         * none), for the sun and the shine; its alpha is how much shines.
         */
        kBump,
        kShine, ///< Not used: the first texture's alpha is how much shines.
        /**
         * [0] and [1] mix with the first by the vertices' uv2: the first's
         * share, the second's, and the third's what's left. [2] is a detail
         * texture, as for kDetail.
         */
        kMix,
        kGlint, ///< [0] and [1], mixed by `glintMix`, are where the shine shows, as on water.
        /** [0] multiplies the first by the vertices' uv2 as they are (not `map`): a lightmap. */
        kLightmap,
    };
    /** How much of `reflection` shows: all of it, or by the first texture's alpha or one minus it. */
    enum class ReflectionShare : uint8_t { kWhole, kAlpha, kOneMinusAlpha };
    /** What a vertex's colour does. */
    enum class VertexColors : uint8_t { kNone, kTint, kLight };

    Kind kind = Kind::kPlain;
    std::array<TextureId, 3> textures{}; ///< After DrawCall::texture; 0: white.
    /**
     * For each of the four, two rows giving u and v: row . (u, v, 0, 1), of
     * the vertex's uv; or with `mapFromWorld`, row . (its place in the world, 1).
     */
    std::array<std::array<std::array<float, 4>, 2>, 4> map{{{{{1, 0, 0, 0}, {0, 1, 0, 0}}},
                                                            {{{1, 0, 0, 0}, {0, 1, 0, 0}}},
                                                            {{{1, 0, 0, 0}, {0, 1, 0, 0}}},
                                                            {{{1, 0, 0, 0}, {0, 1, 0, 0}}}}};
    bool mapFromWorld = false;

    VertexColors vertexColors = VertexColors::kNone;
    float vertexLightScale = 1; ///< Of kLight's colours.
    Vec3 ambientTop{1, 1, 1};   ///< On what faces up (y).
    Vec3 ambientBottom{1, 1, 1};
    Vec3 sun{};
    Vec3 toSun{0, 1, 0}; ///< A unit vector, in the world.
    float mostLight = 1;
    /** Each fades as 1 - (distance / radius)^2, and by the angle to the normal; `cylinder` isn't used. */
    std::array<VertexLight, 4> lights{};
    int lightCount = 0;
    Vec3 shine{}; ///< The sun's reflection, by the cosine between the normal and halfway to the eye.
    float shinePower = 32;
    float glintMix = 0; ///< 0: [0], 1: [1].

    float detailNear = 0; ///< Where a detail texture starts to fade, and
    float detailFar = 0;  ///< where it's gone; 0: it never fades.
    Vec3 fogColor{};
    float fogNear = 0;
    float fogFar = 0;   ///< 0: no fog.
    float showFrom = 0; ///< Nothing nearer than this is drawn.
    float fadeNear = 0; ///< Where its alpha starts to fade, and
    float fadeFar = 0;  ///< where it's gone; 0: it never fades.
    /** The alpha is the first texture's times the colours'; else the colours' alone. */
    bool textureAlpha = true;
    float cutOut = 0; ///< Pixels whose first texture's alpha is less aren't drawn.

    /**
     * A cube map (Renderer3D::createCubeTexture) that the ray from the eye
     * reflects into, off the normal (kBump's bumped one), after the light
     * and the shine and before the fog; 0: none.
     */
    TextureId reflection = 0;
    /** Rows taking a direction in the world to the cube map's: row . direction. */
    std::array<Vec3, 3> reflectionRows{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    Vec3 reflectionColor{1, 1, 1}; ///< Multiplies what's reflected.
    ReflectionShare reflectionShare = ReflectionShare::kWhole;
    /** Mixed in by its share, rather than its share of it added. */
    bool reflectionMixes = false;
};

/** One draw: a run of a mesh's triangles, where and how to draw them. */
struct DrawCall {
    MeshId mesh = 0;
    uint32_t firstIndex = 0;
    uint32_t indexCount = 0;
    int32_t vertexOffset = 0; // added to every index, e.g. to pick an animation frame's vertices
    // Positions and normals blended towards those this many vertices on
    // instead (another animation frame's), by `backLerp` (0: none).
    int32_t oldVertexOffset = 0;
    float backLerp = 0;
    // Places the mesh in the world. Deforms and texture coordinates from
    // positions (Vector, turbulence) use the mesh's own coordinates.
    Mat4 model = identity();
    TextureId texture = 0; // 0: white
    TexGen texGen = TexGen::kUv;
    // TexGen::Vector's two vectors
    Vec3 texVector0{};
    Vec3 texVector1{};
    // Texture coordinates go through rows (pre) then a turbulence, then
    // rows (post): each pair of rows maps (u, v) to (row0 . (u, v, 1),
    // row1 . (u, v, 1)). Turbulence adds amplitude * sin(2 pi (p + phase))
    // with p = (x + z) / 1024 to u and p = y / 1024 to v.
    std::array<float, 3> preRow0{1, 0, 0};
    std::array<float, 3> preRow1{0, 1, 0};
    float turbAmplitude = 0;
    float turbPhase = 0;
    std::array<float, 3> postRow0{1, 0, 0};
    std::array<float, 3> postRow1{0, 1, 0};
    // The fragment is texture * colour, the colour's RGB and alpha each
    // from the constant, the vertex colour, or one minus it, times the
    // constant. Components may exceed 1 (results are clamped).
    std::array<float, 4> color{1, 1, 1, 1};
    ColorSource rgbSource = ColorSource::kConstant;
    ColorSource alphaSource = ColorSource::kConstant;
    // for ColorSource::Lighting, 1 = full
    Vec3 ambientLight{};
    Vec3 directedLight{};
    Vec3 lightDirection{0, 0, 1}; // towards the light, in world space
    // Two more directed lights (fills) for ColorSource::Lighting, added
    // as the first is: each a colour (none by default) and the way to it.
    std::array<Vec3, 2> fillLight{};
    std::array<Vec3, 2> fillDirection{};
    // Lit as Direct3D lights a material (with ColorSource::Lighting):
    // emissive + materialAmbient x ambientLight + color x the directed
    // lights, rather than color x (ambient + directed).
    bool materialLit = false;
    Vec3 materialAmbient{};
    Vec3 materialEmissive{};
    // Fog mixed in after texturing: none nearer than fogNear, all fogColor
    // from fogFar on (fogFar 0: none). Black fades additive draws out.
    Vec3 fogColor{};
    float fogNear = 0;
    float fogFar = 0;
    // Instead of the directed light, these lights: each vertex gets
    // min(1, ambientLight + vertexLightScale x the sum over them of colour
    // x (1 - distance / radius) x (max(0, (cos + 1)^2 - 1.5) + 6 x
    // (specular x cos')^2 where cos' > 0)): cos the angle between the
    // vertex's normal and the light, cos' between the camera's ray to the
    // vertex and the light mirrored in the vertex's plane.
    std::array<VertexLight, kMaxVertexLights> vertexLights{};
    int vertexLightCount = 0;
    float vertexLightScale = 1;
    float specular = 0;
    // The lights as UE1 lights surfaces instead (movers): min(1, ambient +
    // the sum of colour x (1 - 3 f^2 + 2 f^3) x max(0, cos)), f = distance /
    // radius; a cylinder light 1 - f^2 by its distance across.
    bool surfaceLighting = false;
    Vec3 shadowLight{}; // for ColorSource::kShadow
    float shadowReach = 0;
    float shadowStrength = 0;
    float shadowMax = 0;
    // > 0: the fragment's alpha is instead clamp(distance from the camera
    // / fogDistance), for blending a fog colour over drawn geometry.
    float fogDistance = 0;
    // fogDistance measured by depth in the view instead (Direct3D's table
    // fog, as UE1's renderer uses).
    bool fogByViewDepth = false;
    // The depth (0 near to 1 far) from each vertex's uv2[1] instead of the
    // position, interpolated straight across the screen: for vertices
    // given already on the screen with Direct3D's z.
    bool screenDepth = false;
    // AlphaTest::kCompare's test: the fragment's alpha, as a whole number
    // 0 to 255, against alphaRef's (0 to 1, as 0 to 255).
    Compare alphaFunc = Compare::kAlways;
    float alphaRef = 0;
    // Direct3D's specular colour for vertices given lit: each vertex's
    // normal taken as a colour (0 to 1) and added after texturing.
    bool specularFromNormal = false;
    // Direct3D's vertex fog: uv2[0] is how much of the fragment's colour
    // stays (1: all, 0: none), the rest tableFogColor; instead of tableFog.
    bool vertexFog = false;
    // > 0: the fragment's colour is blended towards tableFogColor by a 3D
    // card's table fog, (1 - e^(-w / tableFog)) / (1 - e^(-52428.8 /
    // tableFog)) clamped to 0..1, w from the vertices' uv2[0] (their
    // distance along the view), as THRASH's renderers fog; or with
    // tableFogFromDepth, w the depth along the view as projected.
    float tableFog = 0;
    std::array<float, 3> tableFogColor{};
    bool tableFogFromDepth = false;
    // > 0: the fragment's alpha is instead how fogged it is in a fog
    // volume, as Quake 3 has it: by its distance along the view axis
    // over fogDepth, scaled down by how far it is under the volume's
    // surface, fogPlane (xyz: the normal out of the volume, w: its
    // distance; a zero normal: no surface, inside everywhere).
    float fogDepth = 0;
    std::array<float, 4> fogPlane{0, 0, 0, 1};
    std::array<Deform, 2> deforms{};
    float time = 0;            // seconds, for the deforms
    bool followCamera = false; // positions are relative to the camera (skies)
    // Instead of the texture and colour, the light the frame's dynamic
    // lights (Renderer3D::setDynamicLights) cast on each pixel: for a pass
    // over drawn geometry that adds it.
    bool dynamicLights = false;
    // The texture times that light (alpha tested as usual): for a pass
    // that adds it over drawn geometry, so the light adds to what's there
    // (UE1's texture x (lightmap + dynamic light)).
    bool dynamicLightsTextured = false;
    // Instead, the glow of the frame's volume lights (setVolumeLights)
    // between the camera and each pixel: colour the sum of each colour x
    // its glow, alpha the sum of each fog x its glow (at most 1), for a
    // pass blended One, OneMinusSrcAlpha over drawn geometry.
    bool volumeLights = false;
    // Several textures and their light instead (see Shading for which of
    // the fields above still count); read during draw(), then let go.
    const Shading *shading = nullptr;
    DrawState state;
};

/** A rectangle of new pixels for a texture (RGBA, w * h, rows top to bottom). */
struct TextureRegion {
    TextureId texture = 0;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    const uint8_t *rgba = nullptr;
};

/**
 * A GPU renderer for 3D engines (this file's opening comment says how it's
 * used). Draws happen in order between beginFrame and endFrame.
 */
class Renderer3D {
public:
    virtual ~Renderer3D() = default;

    /** Makes a texture from RGBA pixels, rows top to bottom. */
    virtual Error createTexture(int width, int height, const uint8_t *rgba, const TextureParams &params,
                                TextureId &out) = 0;
    /**
     * Makes a cube map, for Shading::reflection, from six square faces of
     * RGBA pixels in the order +x, -x, +y, -y, +z, -z, each face's rows
     * from its t of 0 on, as OpenGL and Vulkan look them up. A renderer
     * that can't fails. destroyTexture frees it.
     */
    virtual Error createCubeTexture(int size, const std::array<const uint8_t *, 6> &faces, const TextureParams &params,
                                    TextureId &out) {
        (void)size, (void)faces, (void)params;
        out = 0;
        return Error::fail("Cube maps can't be made");
    }
    /** Frees a texture. */
    virtual void destroyTexture(TextureId id) = 0;
    /**
     * Replaces rectangles of textures made without mipmaps (a lightmap as
     * its lights change), all at once, before the frame's draws use them.
     * A renderer that can't leaves them as they were.
     */
    virtual Error updateTextures(const std::vector<TextureRegion> &regions) {
        (void)regions;
        return {};
    }
    /** Makes a mesh: indices refer to `vertices`; every three make a triangle. */
    virtual Error createMesh(const std::vector<Vertex> &vertices, const std::vector<uint32_t> &indices,
                             MeshId &out) = 0;
    /**
     * A mesh of its own indices over another's vertices (shared, not
     * copied; destroyed before that one), for another view's selection.
     */
    virtual Error createIndexedMesh(MeshId vertices, const std::vector<uint32_t> &indices, MeshId &out) = 0;
    /**
     * Replaces a mesh's indices (its vertices kept), as a level's visible
     * surfaces change.
     */
    virtual Error setMeshIndices(MeshId id, const std::vector<uint32_t> &indices) = 0;
    /**
     * Replaces a mesh's vertices (its indices kept), as a skinned model
     * moves each frame; draws after see the new ones, frames before the old.
     * A renderer that can't fails.
     */
    virtual Error setMeshVertices(MeshId id, const std::vector<Vertex> &vertices) {
        (void)id, (void)vertices;
        return Error::fail("Vertices can't be replaced");
    }
    /** Frees a mesh. */
    virtual void destroyMesh(MeshId id) = 0;

    /** The size given to System::init3D: the frame's pixels. */
    ///@{
    virtual int width() const = 0;
    virtual int height() const = 0;
    ///@}
    /** The GPU and driver doing the work, for diagnostics. */
    virtual std::string deviceName() const = 0;

    /**
     * Whether frames begin with what the last one left (true), as a
     * software renderer's buffer does, rather than cleared (the default).
     */
    virtual void setKeepFrame(bool keep) { (void)keep; }
    /**
     * That nothing reads the frame's alpha (no DstAlpha blend factors): the
     * renderer may then leave it other than the blend factors say, and
     * draw the blends of the source alpha (source factor zero, one or
     * SrcAlpha; destination zero, one or OneMinusSrcAlpha) with one
     * pipeline state, which costs less to switch between. Off by default.
     */
    virtual void setFrameAlphaUnused(bool unused) { (void)unused; }
    /**
     * Begins a frame: any number of draws (in order) follow, then endFrame.
     * `viewProj` maps world positions to clip space; `eye` is the camera's
     * position.
     */
    virtual void beginFrame(const Mat4 &viewProj, const Vec3 &eye, Color clear) = 0;
    /** Draws, in the frame begun. */
    virtual void draw(const DrawCall &call) = 0;
    /**
     * A new view for the draws that follow, within the frame (a 2D layer
     * over the 3D view).
     */
    virtual void setView(const Mat4 &viewProj, const Vec3 &eye) = 0;
    /**
     * The dynamic lights for draws with DrawCall::dynamicLights (at most
     * kMaxDynamicLights; the rest are left out).
     */
    virtual void setDynamicLights(const std::vector<DynamicLight> &lights) = 0;
    /**
     * The volume lights for draws with DrawCall::volumeLights (as many).
     * A renderer without them draws no glow.
     */
    virtual void setVolumeLights(const std::vector<DynamicLight> &lights) { (void)lights; }
    /**
     * Where the draws that follow land in the frame, in pixels (w or h 0:
     * all of it), within the frame.
     */
    virtual void setViewport(int x, int y, int w, int h) = 0;
    /**
     * The share of the depth range the draws that follow use, from the
     * near end (1: all of it; reset each frame). Drawn with less, things
     * stay in front of the rest, as the original's first-person weapon.
     */
    virtual void setDepthRange(float maxDepth) = 0;
    /**
     * Forgets the depths drawn so far, so the draws that follow aren't
     * hidden by them (a second scene over the first, as the original
     * clears depth for each view).
     */
    virtual void clearDepth() = 0;
    /** The depth and the stencil's marks both cleared (after a mirror's pass). */
    virtual void clearDepthAndStencil() { clearDepth(); }
    /**
     * A per-pixel mark (stencil) for drawing one view inside part of
     * another, as a mirror: Mark marks where the draws that follow land
     * (whatever their depth); Inside draws only where marked; None (the
     * default, again each frame) neither. The marks are cleared each frame
     * and kept by clearDepth(). SkyMark and SkyInside do the same with
     * marks of their own (the sky, drawn only where the level's sky
     * surfaces are seen), apart from the others.
     *
     * The level modes nest views inside views (a mirror seen in a mirror),
     * at the level setStencilLevel gave: LevelMark raises the mark from
     * level - 1 to level where the draws that follow land and pass the
     * depth test; LevelInside draws only where it's level; Unmark lowers it
     * from level to level - 1; Once (at level 1 only) draws only where not
     * marked yet, marking it (overlapping shadows darkening once).
     *
     * Shadow volumes count on the whole stencil, so a frame that uses
     * them uses none of the marks above while they're counted: Volume
     * counts the closed volumes the draws that follow make, a back face
     * up and a front face down where it fails the depth test, drawing
     * nothing of its own if its blend is (zero, one) and no depth if it
     * writes none; it needs no culling. Shadowed then draws only where
     * the count isn't 0, setting it back to 0, so overlapping shadows
     * darken once and the next volumes start clean.
     */
    enum class StencilMode : uint8_t {
        kNone,
        kMark,
        kInside,
        kSkyMark,
        kSkyInside,
        kLevelMark,
        kLevelInside,
        kOnce,
        kUnmark,
        kVolume,
        kShadowed
    };
    /** Whether it has a stencil buffer; without one, there are no marks. */
    virtual bool hasStencil() const = 0;
    /** The stencil mode for the draws that follow. */
    virtual void setStencilMode(StencilMode mode) = 0;
    /** The level the level modes work at (1 by default, again each frame). */
    virtual void setStencilLevel(uint8_t level) { (void)level; }
    /**
     * A value of the engine's own for Mark to write (where a draw passes
     * its depth test) and Inside to compare with, whole: the stencil as a
     * number (AWE's shadows: 1 shadowed, 2 the player, 0 the others),
     * until the frame ends. Without it, Mark and Inside keep to their bit.
     */
    virtual void setStencilReference(uint8_t ref) { (void)ref; }
    /**
     * A mirrored view: the draws that follow have their faces' winding
     * the other way round, so culling keeps the same faces (until set
     * back, and each frame).
     */
    virtual void setMirrored(bool mirrored) = 0;
    /**
     * The brightness the finished frame is shown with: each colour raised
     * to 1 / gamma (1: as drawn), as the original's brightness setting.
     */
    virtual void setGamma(float gamma) = 0;
    /**
     * Multisampling (anti-aliasing) for the frames that follow: up to
     * `samples` samples a pixel, the most of 4, 2 and 1 at or below it
     * that the device has.
     * @return The count used (1: none).
     */
    virtual int setMultisampling(int samples) {
        (void)samples;
        return 1;
    }
    /**
     * Presents the frame, with `overlay` (RGBA32, the frame's size, blended
     * by its alpha) on top if given.
     */
    virtual void endFrame(const Surface *overlay) = 0;
    /**
     * Keeps a copy of the next finished frame (as shown, brightness
     * included, without the overlay) for takeCapture().
     */
    virtual void captureNextFrame() = 0;
    /**
     * The kept frame: width() x height(), RGBA, rows top to bottom; false
     * if none was kept since the last call (or it couldn't be read back).
     */
    virtual bool takeCapture(std::vector<uint8_t> &rgba) = 0;
};

} // namespace reluva::gfx
