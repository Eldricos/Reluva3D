// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// An area drawn from an eye: its rooms, those seen from the room the eye
// is in, its objects with their shadows, its grass and, for the data
// viewer, its walkmeshes. The game and the area page both draw with it.

#include "engines/odyssey/render/area.h"
#include "engines/odyssey/render/scene.h"
#include "graphics/gfx3d.h"

#include <cstddef>
#include <vector>

namespace reluva::odyssey {

/** What AreaView::draw() shows. */
struct AreaViewOptions {
    bool objects = true;
    bool walkmeshes = false;
    bool visibility = true; ///< Only the rooms the VIS has seen from the eye's.
    bool fog = true;
    bool grass = true;
    bool shadows = true;
    Reflections reflections = Reflections::kMixed;
};

/** What a frame drew. */
struct AreaViewDrawn {
    size_t rooms = 0;
    const Area::Room *inside = nullptr; ///< The room the eye is in; nullptr if none.
};

/** Draws an area; keeps the meshes its shadows need, made in the renderer it's given. */
class AreaView {
public:
    explicit AreaView(gfx::Renderer3D &renderer) : _renderer(renderer) {}
    ~AreaView() { release(); }
    AreaView(const AreaView &) = delete;
    AreaView &operator=(const AreaView &) = delete;

    /**
     * Begins a frame and draws the area into it, `more` drawn with its
     * creatures, as `viewProj` sees it from `eye` looking along `forward`.
     * The caller ends the frame.
     *
     * @param time Seconds, for the models' animations.
     */
    AreaViewDrawn draw(const Area &area, const gfx::Mat4 &viewProj, const gfx::Vec3 &eye, const gfx::Vec3 &forward,
                       float time, const AreaViewOptions &options, const std::vector<Area::Placed> &more = {});

    /** Destroys the shadows' meshes. */
    void release();

private:
    void drawShadows(const Area &area, const std::vector<Area::Placed> &more, const gfx::Vec3 &eye,
                     const gfx::Vec3 &forward, const std::array<gfx::Vec3, 2> &axes, float time);

    gfx::Renderer3D &_renderer;
    std::vector<gfx::Vertex> _volume; // this frame's shadow volumes
    gfx::MeshId _volumeMesh = 0;
    size_t _volumeRoom = 0; // the vertices _volumeMesh holds
    gfx::MeshId _shadeMesh = 0;
};

} // namespace reluva::odyssey
