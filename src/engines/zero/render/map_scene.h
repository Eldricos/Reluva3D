// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/foliage.h"
#include "engines/zero/formats/sky.h"
#include "engines/zero/formats/terrain.h"
#include "engines/zero/formats/water.h"
#include "engines/zero/formats/worlds.h"
#include "engines/zero/render/assets.h"
#include "engines/zero/render/plant_patch.h"

#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reluva::zero {

/** The file of the catalog's that has a map's "wrld", for each map. */
std::vector<size_t> mapFiles(const Catalog &catalog);

/**
 * The model a class or something placed shows, without its ".msh": the
 * GeometryName of its own, else its class's; empty for what has none (a
 * sound, a place where vehicles come).
 */
std::string geometryOf(const WorldObject &object, const ObjectClass &type);

/**
 * A map as it starts: its ground, water, sky, what grows and what's placed
 * in it, drawn (docs/engines/zero/games/swbf/systems/drawing.md).
 */
class MapScene {
public:
    /** What to draw. */
    struct Shown {
        bool ground = true;
        bool objects = true;
        bool plants = true;
        bool water = true;
        bool sky = true;
        bool fog = true;
    };

    /** Both must outlive it. */
    MapScene(gfx::Renderer3D &renderer, const Catalog &catalog)
        : _renderer(renderer), _catalog(catalog), _assets(renderer, catalog) {}
    ~MapScene() { clear(); }
    MapScene(const MapScene &) = delete;
    MapScene &operator=(const MapScene &) = delete;

    /**
     * Loads the map of a file, letting the last one go. `forBattle` leaves
     * out what a battle puts on it itself: guns and droids, which can break.
     */
    Error load(size_t file, bool forBattle = false);
    /** Draws it, in the frame begun, as seen from `eye`, `seconds` after some start. */
    void draw(const gfx::Vec3 &eye, const Facing &facing, const Shown &shown, float seconds) {
        draw(eye, facing, shown, seconds, {});
    }
    /** Something to draw with it: first with what's solid, then with what's seen through. */
    using Others = std::function<void(const Light &, Pass)>;
    void draw(const gfx::Vec3 &eye, const Facing &facing, const Shown &shown, float seconds, const Others &others);
    /** Up to four lights that shine on it for the next draws. */
    void setLamps(const std::vector<gfx::VertexLight> &lamps);
    /** Lets it go. */
    void clear();

    /** Its models and textures, for others on it. */
    Assets &assets() { return _assets; }
    /** Its world, as read. */
    const World &world() const { return _world; }
    /** How many of its objects have a model. */
    size_t drawn() const { return _objects.size(); }
    /** Where to begin looking: above the middle of what's placed. */
    const gfx::Vec3 &middle() const { return _middle; }
    /** The colour far off, to clear the frame with. */
    Color farColor() const;
    /** What was missing or couldn't be read. */
    const std::set<std::string> &problems() const { return _assets.problems(); }

private:
    struct Object {
        const DrawnModel *model;
        const DrawnModel *far; // what the far scene shows of it
        size_t kind;           // one number for each model
        gfx::Mat4 place;
    };
    // The patches of ground that mix the same textures.
    struct Ground {
        gfx::MeshId mesh = 0;
        uint32_t count = 0;
        std::array<gfx::TextureId, kMostPatchTextures> textures{};
        std::array<float, kMostPatchTextures> sizes{}; // how far each goes before it repeats
    };
    // The ground again, coarse, with one picture over all of it.
    struct FarGround {
        gfx::MeshId mesh = 0;
        uint32_t count = 0;
        gfx::TextureId texture = 0;
        gfx::TextureId detail = 0;
        float size = 1;
        float cell = 1;
    };
    struct Sea {
        gfx::MeshId mesh = 0;
        uint32_t count = 0;
    };
    // A class of grass or leaves, its cards made anew for each view.
    struct Patch {
        PlantPatch plant;
        gfx::MeshId mesh = 0;
        uint32_t count = 0;
        gfx::TextureId texture = 0;
    };
    // A plant: a model, or a patch.
    struct Growing {
        const DrawnModel *model = nullptr;
        const Patch *patch = nullptr;
        size_t kind = 0;    // one number for each model or patch
        float fadeNear = 0; // it fades out from here
        float distance = 0; // to here
        gfx::Vec3 color{1, 1, 1};
        gfx::Mat4 place{};
    };
    struct Dome {
        const DrawnModel *model = nullptr;
        float offset = 0;
        float movement = 1;
    };

    Error loadGround(const Terrain &terrain, size_t file);
    Error loadFarGround(const Terrain &terrain, size_t file);
    Error loadWater(const Terrain &terrain, size_t file);
    void loadSky(size_t file);
    void loadPlants(const Terrain &terrain, size_t file);
    // A class of grass or leaves by its name, in any case; null if it's neither.
    const Patch *patchOf(const std::string &name, size_t file);
    // The patches that hang on the bones of something placed.
    void hangPatches(const ObjectClass &type, const DrawnModel &model, const gfx::Mat4 &place, size_t file);
    void growPatch(const Patch *patch, const gfx::Vec3 &at);
    // The first chunk of settings of a kind in a file; false without one.
    bool settings(uint32_t wanted, size_t file, ConfigItem &out) const;

    void drawFar(const gfx::Vec3 &eye, const Facing &facing, const Shown &shown, const Light &light);
    void drawGround(const Light &light);
    void drawSea(const Light &light);
    void drawPlants(const gfx::Vec3 &eye, const Facing &facing, const Light &light);
    void drawObjects(const gfx::Vec3 &eye, const Facing &facing, const Light &light, float from, float to, Pass pass,
                     const DrawnModel *Object::*shows = &Object::model);

    gfx::Renderer3D &_renderer;
    const Catalog &_catalog;
    Assets _assets;
    std::vector<gfx::VertexLight> _lamps;
    World _world;
    Sky _sky;
    std::vector<Object> _objects;
    std::vector<Ground> _ground;
    gfx::TextureId _groundDetail = 0;
    float _groundCell = 1;
    FarGround _farGround;
    std::vector<Sea> _seas;
    WaterLook _waterLook;
    gfx::TextureId _waterTexture = 0;
    std::vector<gfx::TextureId> _glints; // where the water glints, one after another
    std::vector<Growing> _plants;
    std::map<std::string, Patch> _patches; // by name, in small letters
    std::vector<Dome> _domes;
    gfx::Vec3 _middle{};
};

} // namespace reluva::zero
