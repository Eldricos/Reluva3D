// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/model.h"
#include "engines/gamepp/formats/text.h"
#include "engines/gamepp/scene/shape.h"
#include "engines/gamepp/scene/text_layout.h"
#include "engines/gamepp/snapshot.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::gamepp {

class GameFiles;

/** Where something is, and how it's turned: a point is the rows by its coordinates, summed, plus `place`. */
struct Placed {
    std::array<std::array<float, 3>, 3> rows{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    Model::Vec3 place{};

    Model::Vec3 turned(const Model::Vec3 &v) const;
    Model::Vec3 at(const Model::Vec3 &v) const;
    /** A point's place as seen from here, for one that turns and doesn't scale. */
    Model::Vec3 seen(const Model::Vec3 &v) const;
    void keep(Snapshot &s) { s(rows, place); }
    bool operator==(const Placed &) const = default;
};

/** Channels 0 to 1, red first. */
using SceneColour = std::array<float, 4>;

struct SceneVertex {
    Model::Vec3 place{}; ///< As the camera sees it: x right, y up, z ahead.
    std::array<float, 2> uv{};
    SceneColour colour{1, 1, 1, 1}; ///< Lit; the texture is multiplied by it.
    float clear = 1;                ///< How much of it isn't in the fog.
};

/** How big a picture that's turned to the camera is, and what it shows. */
struct SceneSprite {
    float width = 0;                          ///< From its middle to its sides: half of what's seen.
    float height = 0;                         ///< Likewise.
    int32_t angle = 0;                        ///< In 65536ths of a turn.
    std::array<float, 4> part = {0, 0, 1, 1}; ///< Of the texture: its left, top, right and bottom.
};

/**
 * Adds a sprite's two triangles, nearer the camera than its middle for it
 * not to sink into what it lies on, and smaller to look the same.
 * @param middle In the space that the camera is in, as the corners will be.
 */
void addSprite(std::vector<SceneVertex> &vertices, const SceneVertex &middle, const Placed &camera,
               const SceneSprite &sprite);

/** Triangles drawn at once. */
struct SceneBatch {
    std::string texture;                           ///< Of the textures' folder; empty for none.
    bool blended = false;                          ///< By alpha, and then its depth isn't kept.
    bool adds = false;                             ///< To what's behind, where it's blended.
    bool keyed = false;                            ///< Its magenta isn't drawn.
    bool brightAsAlpha = false;                    ///< The texture is how much of the colour shows, as a font's is.
    bool darkAsAlpha = false;                      ///< The texture is how much black shows, by how dark it is.
    std::shared_ptr<const image::Image> picture{}; ///< Made as the game runs, instead of a texture.
    std::vector<SceneVertex> vertices{};           ///< In threes.
};
/** Whether a picture is added to what's behind it, by how its name starts (0x724f8c). */
bool isAdded(const std::string &picture);
bool isKeyed(const std::string &picture);
/** Whether a picture is how much of a colour shows, by its name's start too (0x67f286). */
bool isBrightAsAlpha(const std::string &picture);
/** Whether it's how much black shows, by how dark it is: the same way (0x725006). */
bool isDarkAsAlpha(const std::string &picture);

/** What a stage shows. The stages are drawn over one another in order, each with depths of its own. */
struct SceneView {
    bool flat = false; ///< Without perspective.
    float width = 1;   ///< Of the picture: at a distance of 1, or all of it when flat.
    float nearZ = 1;
    float farZ = 1000;
    std::array<float, 3> fog{}; ///< Its colour; black for what's added.
    std::vector<SceneBatch> batches{};
};

/**
 * What the scripts have put on the screen: stages, each a camera with
 * lights, models and flat objects of its own
 * (docs/engines/gamepp/systems/scene.md). Things are known by numbers
 * from 1; one there isn't is passed over.
 */
class Scene {
public:
    /** The flat stages' own size, whatever the screen's. */
    static constexpr float kAspect = 4.0f / 3.0f;

    enum class LightKind : uint8_t { kAmbient, kDirectional, kOmni };
    struct Light {
        LightKind kind = LightKind::kAmbient;
        bool on = true;
        std::vector<int32_t> stages;
        SceneColour colour{};
        Model::Vec3 place{}; ///< Or where a directional one shines to.
        float inner = 0;
        float outer = 0;
        void keep(Snapshot &s) { s(kind, on, stages, colour, place, inner, outer); }
    };
    struct Material {
        std::string texture;
        SceneColour colour{1, 1, 1, 1};
        std::optional<SceneColour> ambient; ///< What the light from all round is by, if not the colour.
        SceneColour emissive{0, 0, 0, 0};   ///< Whatever the light.
        bool blended = false;
        bool adds = false; ///< To what's behind it.
        bool bothSides = false;
        std::array<float, 2> slide{}; ///< How far across and down its picture moves in one of setTextureFrame's.
        bool isLit = false;           ///< For a shape without normals: it goes dark, but for the light from all round.
        void keep(Snapshot &s) { s(texture, colour, ambient, emissive, blended, adds, bothSides, slide, isLit); }
    };
    /** A part of a flat object, shown by itself. */
    struct Group {
        enum class Kind : uint8_t { kRectangle, kText, kLine } kind = Kind::kRectangle;
        bool shown = false;
        std::string texture;
        uint32_t material = 0;
        int32_t sharing = -1;                  ///< The group whose material it has instead.
        std::array<float, 4> part{0, 0, 1, 1}; ///< Of its picture: left, top, right, bottom.
        uint32_t font = 0;
        SceneColour colour{1, 1, 1, 1};
        std::vector<std::array<float, 2>>
            corners; ///< Top left, top right, bottom left, bottom right; a line's two ends.
        std::vector<TextQuad> text;
        void keep(Snapshot &s) { s(kind, shown, texture, material, sharing, part, font, colour, corners, text); }
    };
    struct Flat {
        float depth = 0; ///< Larger is nearer.
        std::vector<Group> groups;
        void keep(Snapshot &s) { s(depth, groups); }
    };
    /** What an instance shows: a file's model, or shapes that a script draws. */
    struct Object {
        struct Part {
            uint32_t corners = 0;
            uint32_t lines = 0;
            uint32_t material = 0; ///< In `materials`.
            void keep(Snapshot &s) { s(corners, lines, material); }
        };
        uint32_t model = 0;
        std::vector<Part> parts;
        std::vector<uint32_t> materials; ///< The scene's.
        std::vector<ShapeCorners> corners;
        std::vector<ShapeLines> lines;
        void keep(Snapshot &s) { s(model, parts, materials, corners, lines); }
    };
    /** One animation, or two mixed. */
    struct Motion {
        struct Source {
            uint32_t animation = 0;
            float faster = 1; ///< Its frame is the instance's by this, and then
            float later = 0;  ///< this more.
            void keep(Snapshot &s) { s(animation, faster, later); }
        };
        enum class Kind : uint8_t { kFirst, kSecond, kBlend } kind = Kind::kFirst;
        std::array<Source, 2> of{};
        float much = 0; ///< Of the second.
        void keep(Snapshot &s) { s(kind, of, much); }
    };
    struct Instance {
        /** Another model to show from a distance on. */
        struct Further {
            float squared = 0;
            uint32_t model = 0;
            void keep(Snapshot &s) { s(squared, model); }
            bool operator==(const Further &) const = default;
        };
        bool shown = false;
        int32_t stage = 0;
        uint32_t flat = 0; ///< One of the four.
        uint32_t model = 0;
        uint32_t object = 0;
        std::vector<Further> further; ///< Besides the one it has, the nearest first.
        uint32_t animation = 0;       ///< One of the two.
        uint32_t motion = 0;
        std::map<uint32_t, Placed> turns; ///< By joint, before the animation's own.
        float light = 1;                  ///< How much of it reaches it.
        float frame = 0;
        float fade = 1;
        bool testDepth = true;
        bool shaded = false;    ///< Lit by the shade rather than its own colours.
        bool backwards = false; ///< Its triangles are seen from their backs.
        bool measured = false;  ///< Its bounds are to be known.
        Placed placed;
        std::map<uint32_t, uint32_t> materials; ///< Instead of the model's, by their numbers in it.
        bool operator==(const Instance &) const = default;
        void keep(Snapshot &s) {
            s(shown, stage, flat, model, object, further, animation, motion, turns, light, frame, fade, testDepth,
              shaded, backwards, measured, placed, materials);
        }
    };
    /** How much light there is by where it is in x and z, in cells. */
    struct Shade {
        int32_t columns = 0; ///< 0 for none: everything has its own colours.
        int32_t rows = 0;
        std::array<float, 2> least{};
        std::array<float, 2> cells{}; ///< To a unit of length.
        std::vector<float> light;     ///< By rows; what's outside has the nearest's.

        float at(const Model::Vec3 &place) const;
    };
    struct Stage {
        int32_t order = 0;
        bool active = false;
        bool flat = false;
        float width = 1;
        float nearZ = 1;
        float farZ = 1000;
        float fog = 0; ///< The share of its depth that it fills, up to the furthest.
        std::array<float, 3> fogColour{};
        Placed camera;
        std::optional<SceneColour> background;
        std::vector<SceneBatch> drawn; ///< Besides the instances, placed in the stage.
        int32_t extends = -1;          ///< The stage whose camera and lens it has; -1 for its own.
        void keep(Snapshot &s) {
            s(order, active, flat, width, nearZ, farZ, fog, fogColour, camera, background, extends);
        }
    };
    struct Font {
        std::string name;
        GameFont characters;
    };

    /** @param files Outlives this. */
    explicit Scene(const GameFiles &files) : _files(files) {}

    /**
     * A point as another stage has it at the same place of the screen, and
     * as far along from its nearest to its furthest (0x742670); without
     * perspective that's from the stage's least depth, and with it from the
     * camera.
     */
    Model::Vec3 convert(int32_t from, const Model::Vec3 &point, int32_t to) const;

    /** A new one's number. */
    ///@{
    uint32_t addLight(Light light);
    uint32_t addMaterial(Material material);
    uint32_t addFlat(float depth);
    uint32_t addInstance(Instance instance);
    uint32_t addObject(Object object);
    uint32_t addMotion(Motion motion);
    /** From 0, in its object. */
    int32_t addGroup(uint32_t flat, Group group);
    ///@}
    /** nullptr for one there isn't. A file's is read the first time, by its path in the archive. */
    ///@{
    Light *light(uint32_t number);
    Material *material(uint32_t number);
    Flat *flat(uint32_t number);
    Group *group(uint32_t flat, int32_t number);
    Instance *instance(uint32_t number);
    Object *object(uint32_t number);
    Motion *motion(uint32_t number);
    const Model *model(uint32_t number) const;
    const Animation *animation(uint32_t number) const;
    const Font *font(uint32_t number) const;
    ///@}
    Stage &stage(int32_t number) { return _stages[number]; }
    /** A stage's own, or the one it has from another. */
    Placed cameraOf(int32_t stage) const;
    /** The stage whose camera a stage is seen by: its own, or the one it extends. */
    const Stage &seenBy(const Stage &stage) const;
    uint32_t modelOf(const std::string &path);
    uint32_t animationOf(const std::string &path);
    uint32_t fontOf(const std::string &path);

    template<typename Do>
    void eachShown(Do &&what) const {
        for (const Instance &i : _instances)
            if (i.shown)
                what(i);
    }
    /** The model an instance shows from near; nullptr if it has none. */
    const Model *modelOf(const Instance &instance) const;
    /** Where one of an instance's model's mounts is now, in the world; its own place for one it hasn't. */
    Placed mountOf(const Instance &instance, uint32_t mount) const;

    /**
     * The part of the screen that an instance fills, as another stage has
     * it: left, top, right, bottom. Nothing if none of it is on the screen.
     */
    std::optional<std::array<float, 4>> boundsOf(const Instance &instance, int32_t to) const;

    /** How much further off models keep their detail: their distances for having less are multiplied by it. */
    void setDetail(float detail) { _detail = detail; }
    /** How far the pictures that slide have got, for all of them (Material::slide). */
    void setTextureFrame(float frame) { _textureFrame = frame; }

    /** What scripts still have the numbers of. */
    struct Kept {
        std::set<uint32_t> instances{};
        std::set<uint32_t> lights{};
        std::set<uint32_t> flats{};
        std::set<uint32_t> objects{};
    };
    /** Takes away the rest, but for the flat and other objects of an instance that's kept. */
    void keepOnly(Kept kept);

    /** Takes away what the stages draw besides instances, for it to be put there anew. */
    void clearDrawn();

    /** Everything to draw now, the furthest stage first. */
    std::vector<SceneView> views() const;

    /** All but what's put there for each picture. Loading is for a new one. */
    void keep(Snapshot &s);

    void setShade(Shade shade) { _shade = std::move(shade); }

private:
    struct Shown;
    /** Whatever it is that the instance shows. */
    void addShown(const Instance &instance, const Stage &seen, std::vector<Shown> &out) const;
    std::array<float, 2> slidBy(const Material &material) const;
    void addModel(const Instance &instance, const Stage &seen, std::vector<Shown> &out) const;
    void addObject(const Instance &instance, const Object &object, const Stage &seen, std::vector<Shown> &out) const;
    void addFlat(const Instance &instance, const Placed &camera, std::vector<Shown> &out) const;
    void addGroup(const Instance &instance, const Group &group, float depth, const Placed &camera,
                  std::vector<Shown> &out) const;
    std::vector<JointPose> poseOfInstance(const Instance &instance, const Model &model) const;
    /** What a place shows of a colour, by the lights of its stage; without a normal, by the light all round only. */
    SceneColour lit(const Instance &instance, const SceneColour &colour, const Material *material,
                    const Model::Vec3 &place, const std::optional<Model::Vec3> &normal) const;

    const GameFiles &_files;
    std::map<int32_t, Stage> _stages;
    float _detail = 1;
    float _textureFrame = 0;
    std::vector<Light> _lights;
    std::vector<Material> _materials;
    std::vector<Flat> _flats;
    Shade _shade;
    std::vector<Instance> _instances;
    std::vector<Object> _objects;
    std::vector<Motion> _motions;
    std::vector<std::unique_ptr<Model>> _models;
    std::vector<std::unique_ptr<Animation>> _animations;
    std::vector<std::unique_ptr<Font>> _fonts;
    std::map<std::string, uint32_t> _read; ///< The files' numbers, by path.
};

} // namespace reluva::gamepp
