// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/model.h"
#include "engines/gamepp/formats/text.h"
#include "engines/gamepp/scene/text_layout.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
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
};

/** Channels 0 to 1, red first. */
using SceneColour = std::array<float, 4>;

struct SceneVertex {
    Model::Vec3 place{}; ///< As the camera sees it: x right, y up, z ahead.
    std::array<float, 2> uv{};
    SceneColour colour{1, 1, 1, 1}; ///< Lit; the texture is multiplied by it.
};

/** Triangles drawn at once. */
struct SceneBatch {
    std::string texture;               ///< Of the textures' folder; empty for none.
    bool blended = false;              ///< By alpha, and then its depth isn't kept.
    bool keyed = false;                ///< Its magenta isn't drawn.
    bool brightAsAlpha = false;        ///< The texture is how much of the colour shows, as a font's is.
    std::vector<SceneVertex> vertices; ///< In threes.
};

/** What a stage shows. The stages are drawn over one another in order, each with depths of its own. */
struct SceneView {
    bool flat = false; ///< Without perspective.
    float width = 1;   ///< Of the picture: at a distance of 1, or all of it when flat.
    float nearZ = 1;
    float farZ = 1000;
    std::vector<SceneBatch> batches;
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
    };
    struct Material {
        std::string texture;
        SceneColour colour{1, 1, 1, 1};
        bool blended = false;
    };
    /** A part of a flat object, shown by itself. */
    struct Group {
        enum class Kind : uint8_t { kRectangle, kText, kLine } kind = Kind::kRectangle;
        bool shown = false;
        std::string texture;
        uint32_t material = 0;
        uint32_t font = 0;
        SceneColour colour{1, 1, 1, 1};
        std::vector<std::array<float, 2>>
            corners; ///< Top left, top right, bottom left, bottom right; a line's two ends.
        std::vector<TextQuad> text;
    };
    struct Flat {
        float depth = 0; ///< Larger is nearer.
        std::vector<Group> groups;
    };
    struct Instance {
        bool shown = false;
        int32_t stage = 0;
        uint32_t flat = 0; ///< One of the two.
        uint32_t model = 0;
        uint32_t animation = 0;
        float frame = 0;
        float fade = 1;
        bool testDepth = true;
        Placed placed;
        std::map<uint32_t, uint32_t> materials; ///< Instead of the model's, by their numbers in it.
    };
    struct Stage {
        int32_t order = 0;
        bool active = false;
        bool flat = false;
        float width = 1;
        float nearZ = 1;
        float farZ = 1000;
        Placed camera;
        int32_t extends = -1; ///< The stage whose camera and lens it has; -1 for its own.
    };
    struct Font {
        std::string name;
        GameFont characters;
    };

    /** @param files Outlives this. */
    explicit Scene(const GameFiles &files) : _files(files) {}

    /** A new one's number. */
    ///@{
    uint32_t addLight(Light light);
    uint32_t addMaterial(Material material);
    uint32_t addFlat(float depth);
    uint32_t addInstance(Instance instance);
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
    const Font *font(uint32_t number) const;
    ///@}
    Stage &stage(int32_t number) { return _stages[number]; }
    uint32_t modelOf(const std::string &path);
    uint32_t animationOf(const std::string &path);
    uint32_t fontOf(const std::string &path);

    /** Takes away the instances and lights not in these, and the flat objects that no instance left has either. */
    void keepOnly(const std::set<uint32_t> &instances, const std::set<uint32_t> &lights, std::set<uint32_t> flats);

    /** Everything to draw now, the furthest stage first. */
    std::vector<SceneView> views() const;

private:
    struct Shown;
    void addModel(const Instance &instance, const Placed &camera, std::vector<Shown> &out) const;
    void addFlat(const Instance &instance, const Placed &camera, std::vector<Shown> &out) const;
    void addGroup(const Instance &instance, const Group &group, float depth, const Placed &camera,
                  std::vector<Shown> &out) const;
    SceneColour lit(int32_t stage, const SceneColour &colour, const Model::Vec3 &place,
                    const Model::Vec3 &normal) const;

    const GameFiles &_files;
    std::map<int32_t, Stage> _stages;
    std::vector<Light> _lights;
    std::vector<Material> _materials;
    std::vector<Flat> _flats;
    std::vector<Instance> _instances;
    std::vector<std::unique_ptr<Model>> _models;
    std::vector<std::unique_ptr<Animation>> _animations;
    std::vector<std::unique_ptr<Font>> _fonts;
    std::map<std::string, uint32_t> _read; ///< The files' numbers, by path.
};

} // namespace reluva::gamepp
