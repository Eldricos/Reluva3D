// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/terrain.h"
#include "engines/zero/formats/worlds.h"
#include "engines/zero/render/assets.h"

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

/** A map as it starts: its ground, water, sky and what's placed in it, drawn. */
class MapScene {
public:
    /** What to draw. */
    struct Shown {
        bool ground = true;
        bool objects = true;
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

    /** Loads the map of a file, letting the last one go. */
    Error load(size_t file);
    /** Draws it, in the frame begun, as seen from `eye`. */
    void draw(const gfx::Vec3 &eye, const Shown &shown);
    /** Lets it go. */
    void clear();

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
        gfx::Mat4 place;
    };
    // The triangles that have one texture in one of the layers.
    struct Layer {
        gfx::MeshId mesh = 0;
        uint32_t count = 0;
        gfx::TextureId texture = 0;
        bool blended = false;
        bool water = false;
    };

    Error loadGround(const Terrain &terrain, size_t file);
    Error loadWater(const Water &water, size_t file);
    void loadSky(size_t file);
    Error addLayer(const std::vector<gfx::Vertex> &vertices, const std::vector<uint32_t> &indices, Layer layer);

    gfx::Renderer3D &_renderer;
    const Catalog &_catalog;
    Assets _assets;
    World _world;
    Light _light;
    std::vector<Object> _objects;
    std::vector<Layer> _layers;
    std::vector<const DrawnModel *> _domes;
    gfx::Vec3 _middle{};
};

} // namespace reluva::zero
