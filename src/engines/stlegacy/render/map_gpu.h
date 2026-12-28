// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A map's objects drawn on the GPU through the effects (model_gpu.h): each
// object's definition's model where the map puts it, by its transform
// (0x486a90 reads it, 0x4c7d00 gives it the object), lit by the map's
// lights as the program lights a draw (render/lights.h), and shadowed by
// the others (render/shadow.h). See docs/engines/stlegacy/systems/scene.md.

#include "engines/stlegacy/formats/m3d.h"
#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/render/model_gpu.h"
#include "engines/stlegacy/render/lights.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/** A map's objects and lights, read for drawing; the scene's draw of them on a GpuModel. */
class GpuMap {
public:
    /** An object drawn by its model. */
    struct Object {
        size_t index = 0; // in SolMap::objects
        size_t model = 0; // in models()
        gfx::Mat4 world = gfx::identity();
        gfx::Vec3 centre{}; // its model's sphere, placed
        float radius = 1;
    };
    /** A model the objects are drawn by: the meshes of its first level of detail. */
    struct Model {
        std::string path;
        M3dModel model;
        std::vector<Xform> nodes;
        std::vector<int> meshes;
        gfx::Vec3 centre{}; // in the model's own place, the viewer's axes
        float radius = 1;
    };

    /**
     * Reads what's drawn of a map (`bytes` its file, as `map` was read from):
     * each object's definition and its model, its baseName's or its own
     * name's (0x4c886f); and the lights its objects
     * make (0x4c8ce0 to 0x4c8e72): dlight's and ambientlight's, coloured as
     * the map saves them (lightColorRed, Green and Blue, 0x489682), and a
     * point light for each object whose definition has pointLightColor.
     */
    void load(const GameFiles &files, const SolMap &map, const std::vector<uint8_t> &bytes);

    const std::vector<Object> &objects() const { return _objects; }
    const std::vector<Model> &models() const { return _models; }
    /** The scene's lights, in the viewer's axes, in the map's order. */
    const std::vector<SceneLight> &lights() const { return _lights; }
    /**
     * The light the shadows are cast by and flagged for the shadow pass, or
     * -1: the brightest directed light, else the brightest point light (a
     * stand-in: which the program's is, isn't traced).
     */
    int shadowLight() const { return _shadowLight; }
    /** The map's objects with no model found (their definition's or its name's). */
    size_t withoutModel() const { return _withoutModel; }
    /** The lights by kind: directed, point, ambient. */
    std::array<size_t, 3> lightCounts() const;

    /**
     * Moves the `i`th of objects() to a transform (three axis rows, then
     * the position, in the game's axes), its model drawn at `scale`.
     */
    void place(size_t i, const float *transform, float scale);
    /** Puts each model on `gpu` as a part, in models()' order (GpuModel::begin first). */
    void addParts(GpuModel &gpu, const GameFiles &files, bool textured) const;
    /** Adds the objects to `gpu`'s scene, each lit by gatherLights: visible in `viewProj`'s sight, every one casting. */
    void addInstances(GpuModel &gpu, const gfx::Mat4 &viewProj) const;

private:
    std::vector<Object> _objects;
    std::vector<Model> _models;
    std::vector<SceneLight> _lights;
    int _shadowLight = -1;
    size_t _withoutModel = 0;
};

/** Whether a sphere is at least partly inside the view's frustum, by its six planes. */
bool sphereInView(const gfx::Mat4 &viewProj, const gfx::Vec3 &centre, float radius);

/**
 * The Maps page's camera on the GPU: turned about a point, z up, A/D and
 * W/S turning it, +/- nearer and further, far enough out to see a whole map.
 */
struct MapCamera {
    float yaw = 0.7f;
    float pitch = 0.6f;
    float zoom = 1;

    bool handleKey(uint32_t pressed);
    /**
     * The view of a sphere, `radius` 2.8 times `zoom` away, deep enough to
     * see a sphere of `scene` about it too.
     */
    GpuView view(const gfx::Vec3 &centre, float radius, float scene) const;
};

} // namespace reluva::stlegacy
