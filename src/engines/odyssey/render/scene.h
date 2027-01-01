// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the data viewer's 3D pages share: textures read through the
// search, and models with their supermodels made into meshes, posed by an
// animation and drawn where they're placed.

#include "engines/odyssey/formats/mdl.h"
#include "engines/odyssey/kotor/resources.h"

#include "graphics/gfx3d.h"

#include <array>
#include <random>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::odyssey {

/** How a texture is drawn, from its pixels' format and its TXI. */
enum class TextureBlend : uint8_t {
    kOpaque,   // no alpha, or alpha that's an environment map's mask
    kAlpha,    // alpha blended
    kAdditive, // `blending additive`
};

/**
 * Textures by name, read through the search as TPC, else TGA, each made
 * once in a renderer. The renderer must outlive it, or release() be called
 * first.
 */
class TextureCache {
public:
    /** A texture made in `renderer`, and how it blends. */
    struct Texture {
        gfx::TextureId id = 0; // 0 if it couldn't be read
        TextureBlend blend = TextureBlend::kOpaque;
        // The cube map its TXI's `envmaptexture` or `bumpyshinytexture`
        // names (0: none, or not a cube map), and for bumpy-shiny, the
        // normal map of its `bumpmaptexture` the reflection is bent by.
        gfx::TextureId reflection = 0;
        gfx::TextureId bump = 0;
        // An animated sheet's frames, each a texture (the first is `id`),
        // and frames a second; and the bump map's, as the water's are.
        std::vector<gfx::TextureId> frames;
        float fps = 0;
        std::vector<gfx::TextureId> bumpFrames;
        float bumpFps = 0;
        // The TXI's `wateralpha`: how opaque the water is (guessed).
        float waterAlpha = 1;
    };
    /** A normal map made, each of its frames a texture if it's an animated sheet. */
    struct NormalMap {
        std::vector<gfx::TextureId> frames; // empty if it doesn't read
        float fps = 0;
    };

    TextureCache(const kotor::Resources &resources, gfx::Renderer3D &renderer)
        : _resources(resources), _renderer(renderer) {}
    ~TextureCache() { release(); }
    TextureCache(const TextureCache &) = delete;
    TextureCache &operator=(const TextureCache &) = delete;

    /** The texture of a name, case ignored, read the first time it's asked for. */
    const Texture &get(const std::string &name);
    /** A cube map of a name, its six faces as the game hands them to OpenGL; 0 if it isn't one. */
    gfx::TextureId cube(const std::string &name);
    /**
     * A normal map of a name, made to point along this renderer's v: a
     * TPC's as it is, or a TGA's whose TXI says `isbumpmap 1`, a height
     * map, made into one.
     */
    const NormalMap &normalMap(const std::string &name);
    /** Every texture asked for that the search hasn't, by name in lower case. */
    size_t missing() const { return _missing.size(); }
    const std::vector<std::string> &missingNames() const { return _missing; }
    /** Destroys every texture made. */
    void release();

private:
    const kotor::Resources &_resources;
    gfx::Renderer3D &_renderer;
    std::map<std::string, Texture> _textures; // by name, lower case
    std::map<std::string, gfx::TextureId> _cubes;
    std::map<std::string, NormalMap> _normalMaps;
    std::vector<std::string> _missing;
};

/**
 * Whether the cube maps the textures' TXIs name are reflected, and how:
 * mixed in by one minus the texture's alpha (the default, as pictures of
 * the original show), or added by one minus it or by it, to compare.
 * How the game combines them isn't traced (drawing.md).
 */
enum class Reflections : uint8_t { kOff, kMixed, kOneMinusAlpha, kAlpha };

/** The setting after `r`, round again from off. */
inline Reflections nextReflections(Reflections r) {
    return r == Reflections::kMixed           ? Reflections::kOneMinusAlpha
           : r == Reflections::kOneMinusAlpha ? Reflections::kAlpha
           : r == Reflections::kAlpha         ? Reflections::kOff
                                              : Reflections::kMixed;
}
/** For the pages' help lines. */
inline const char *reflectionsName(Reflections r) {
    return r == Reflections::kOff             ? "off"
           : r == Reflections::kMixed         ? "mixed by one minus alpha"
           : r == Reflections::kOneMinusAlpha ? "added by one minus alpha"
                                              : "added by alpha";
}

/** A light of a model's, as its rest pose and placing put it. */
struct SceneLight {
    gfx::Vec3 position{};
    gfx::Vec3 color{}; // times its multiplier
    float radius = 0;
    bool ambientOnly = false;
    bool shadow = false; // its flag that it casts shadows (mdl.md)
};

/** How a model without lightmaps is lit: an ambient, and up to four lights. */
struct ObjectLighting {
    gfx::Vec3 ambient{};
    std::array<gfx::VertexLight, 4> lights{};
    int count = 0;
    // The light its shadow is cast from, if any.
    bool casts = false;
    gfx::Vec3 shadowFrom{};
};

/** An animated sheet's frame at `time`, `fallback` if it has none. */
gfx::TextureId frameAt(const std::vector<gfx::TextureId> &frames, float fps, float time, gfx::TextureId fallback);

/** What a model's draw shows. */
struct DrawOptions {
    bool textures = true;
    bool lightmaps = true;
    bool walkmesh = false; // AABB meshes, which the game doesn't draw
    bool hidden = false;   // the meshes not drawn: characters' bones, those with no texture
    // By one minus the texture's alpha unless set otherwise: by the alpha,
    // the Endar Spire's floors take bright patches the original's don't
    // show (drawing.md).
    Reflections reflections = Reflections::kMixed;
    // Lit by a light from above and in front, for models without
    // lightmaps; rooms are drawn with their own.
    bool lit = true;
    const ObjectLighting *lighting = nullptr; // with `lit`, in place of that light
    // In place of each textured mesh's own texture: a creature's body
    // texture of its appearance (nullptr or id 0: none).
    const TextureCache::Texture *texture = nullptr;
    // None nearer than fogNear, all fogColor from fogFar on; fogFar 0: none.
    gfx::Vec3 fogColor{};
    float fogNear = 0;
    float fogFar = 0;
    float time = 0; // seconds, for the animated sheets' frames
    // The camera's right and up in the world, that particles face it; zero: none drawn.
    gfx::Vec3 cameraRight{};
    gfx::Vec3 cameraUp{};
};

/** The right and up of a camera looking along `forward`, with z up. */
std::array<gfx::Vec3, 2> cameraAxes(const gfx::Vec3 &forward);

/**
 * A model as the 3D pages draw it: its tree, its supermodels' animations,
 * its meshes made in a renderer, and the pose an animation gives it at a
 * time. Its meshes are made by load() and destroyed with it or by
 * release(); the renderer and the texture cache must outlive them.
 */
/** A node turned over its pose, about where it stands, with all below it: a head looking. */
struct NodeTurn {
    int node = -1;   ///< -1 for none
    float yaw = 0;   ///< radians about the model's up axis, anticlockwise from above
    float pitch = 0; ///< radians about its right, up positive
};

/** The matrix that turns as `NodeTurn` says about `point`, leaving it where it is. */
gfx::Mat4 turnedAbout(const gfx::Vec3 &point, float yaw, float pitch);

class SceneModel {
public:
    /** An animation it can play: its own, or a supermodel's. */
    struct Animation {
        const Model *owner = nullptr; // the model or supermodel holding it
        const MDLAnimation *animation = nullptr;
        const SceneModel *lender = nullptr; // another model's, lent by lend(); nullptr for its own
    };

    SceneModel() = default;
    ~SceneModel() { release(); }
    SceneModel(const SceneModel &) = delete;
    SceneModel &operator=(const SceneModel &) = delete;

    /**
     * Reads a model, its MDX and its supermodels through the search, and
     * makes its meshes.
     * @return An error if the model doesn't read; a supermodel that
     *         doesn't leaves its animations out, as problems() says.
     */
    Error load(const kotor::Resources &resources, const std::string &name, gfx::Renderer3D &renderer,
               TextureCache &textures);
    /** Destroys its meshes. */
    void release();

    const Model &model() const { return _model; }
    /** The supermodels' names in turn, and why any didn't read. */
    const std::vector<std::string> &chain() const { return _chain; }
    const std::vector<std::string> &problems() const { return _problems; }
    /** Its animations, its own first, then each supermodel's not named already. */
    const std::vector<Animation> &animations() const { return _animations; }
    /** The index of an animation by name, case ignored, or -1. */
    int findAnimation(const std::string &name) const;
    /**
     * Adds `from`'s animations it hasn't one of the same name for, to play
     * on its own nodes by their names; `from` must outlive them, until
     * unlend(from).
     */
    void lend(const SceneModel &from);
    /** Takes away the animations `from` lent; those after them move down. */
    void unlend(const SceneModel &from);

    /**
     * Poses it as animation `index` has it `time` seconds in (looping);
     * -1 for its rest pose.
     */
    void pose(int index, float time, const NodeTurn &turn = {});
    /**
     * Sets its face, over the pose, between two of lip-sync's 16 mouth
     * shapes: `talk`, a model's animation of that name, has one shape a
     * frame, a fifteenth of its length apart (formats/lip.md). Only the
     * nodes it keys move; `talk` may be another model's.
     */
    void poseFace(const MDLAnimation &talk, int from, int to, float blend);
    /** A node's place in the model, as posed; the identity for -1. */
    gfx::Mat4 nodeMatrix(int node) const;
    /** The rest pose's box: least then greatest corner; zero for no meshes. */
    const std::array<gfx::Vec3, 2> &bounds() const { return _bounds; }
    /** Its lights, where `place` and its rest pose put them. */
    std::vector<SceneLight> lights(const gfx::Mat4 &place) const;
    /** Meshes, faces and vertices it draws. */
    std::array<size_t, 3> counts() const;

    /** Draws it placed by `place` (applied last). */
    void draw(gfx::Renderer3D &renderer, const gfx::Mat4 &place, const DrawOptions &options) const;
    /**
     * Adds the shadow volume its casting meshes make, as posed, to `out`:
     * triangles in the world, each wound to face out of its volume.
     *
     * @param light Where the light is, in the world.
     * @param floor The height the volume stops at.
     */
    void shadowVolume(const gfx::Mat4 &place, const gfx::Vec3 &light, float floor, std::vector<gfx::Vertex> &out) const;

private:
    struct Mesh {
        int node = -1;
        gfx::MeshId id = 0;
        uint32_t indices = 0;
        TextureCache::Texture texture;
        TextureCache::Texture lightmap;
        std::array<float, 3> diffuse{1, 1, 1};
        float alpha = 1;
        bool render = true;
        bool aabb = false;
        bool skinned = false;
        bool shadow = false;               // casts one, drawn or not
        std::vector<gfx::Vertex> vertices; // a skin's, in its node's space, at rest
        // A caster's: its positions as last posed (a skin's in the model,
        // others in their node) and its triangles.
        std::vector<gfx::Vec3> shadowPositions;
        std::vector<uint32_t> shadowIndices;
    };
    /** A particle, in its emitter's space. */
    struct Particle {
        gfx::Vec3 position{};
        gfx::Vec3 velocity{};
        float age = 0;
        float life = 0; // seconds; < 0: for ever
    };
    /** An emitter's settings at a time: its node's controllers, the animation's over them. */
    struct EmitterSettings {
        float birthrate = 0;
        float life = 0;
        float velocity = 0;
        float randomVelocity = 0;
        float spread = 0;
        float gravity = 0;
        float drag = 0;
        float xSize = 0;
        float ySize = 0;
        float fps = 0;
        float frameStart = 0;
        float frameEnd = 0;
        float percentMid = 0.5f;
        std::array<float, 3> alpha{1, 1, 1};         // start, mid, end
        std::array<std::array<float, 2>, 3> size{};  // start, mid, end: across, up
        std::array<std::array<float, 3>, 3> color{}; // start, mid, end
        bool hasMid = false;
    };
    struct Emitter {
        int node = -1;
        TextureCache::Texture texture;
        std::array<int, 2> grid{1, 1};
        enum class Update : uint8_t { kFountain, kSingle, kOther } update = Update::kOther;
        enum class Blend : uint8_t { kNormal, kLighten, kPunch } blend = Blend::kNormal;
        EmitterSettings now;
        std::vector<Particle> particles;
        std::mt19937 draws;
        float last = -1; // the time it was last stepped to
        float owed = 0;  // the part of a particle birthrate has given and none born for yet
        gfx::MeshId mesh = 0;
    };
    void makeEmitter(int node, TextureCache &textures);
    void stepEmitters(int animation, float time);
    void drawEmitters(gfx::Renderer3D &renderer, const gfx::Mat4 &place, const DrawOptions &options) const;
    void makeMesh(int node, gfx::Renderer3D &renderer, TextureCache &textures);
    void skin(Mesh &mesh);
    void turnNode(const NodeTurn &turn);
    // Draws a mesh's reflection over `drawn`, its own draw just made.
    void reflect(gfx::Renderer3D &renderer, const TextureCache::Texture &texture, const gfx::DrawCall &drawn,
                 Reflections share, float time) const;

    Model _model;
    std::vector<std::unique_ptr<Model>> _supermodels; // in turn
    std::vector<std::string> _chain;
    std::vector<std::string> _problems;
    std::vector<Animation> _animations;
    std::vector<Mesh> _meshes;
    std::vector<Emitter> _emitters;
    bool _hiddenCasters = false;    // has casting meshes that aren't drawn, which alone cast
    std::vector<gfx::Mat4> _rest;   // each node's place in the model, at rest
    std::vector<gfx::Mat4> _posed;  // as posed
    std::vector<gfx::Mat4> _locals; // as posed, each in its parent's space
    std::array<gfx::Vec3, 2> _bounds{};
    gfx::Renderer3D *_renderer = nullptr;
};

/** A rigid transform's matrix: a rotation (w, x, y, z), then a move. */
gfx::Mat4 placement(const std::array<float, 3> &position, const std::array<float, 4> &orientation);
/** A turn about z by `radians`, then a move: as the areas place their objects. */
gfx::Mat4 placement(const std::array<float, 3> &position, float radians);

} // namespace reluva::odyssey
