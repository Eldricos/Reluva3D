// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/legochess/formats/animation.h"
#include "engines/legochess/formats/game_data.h"
#include "engines/legochess/formats/scene.h"
#include "graphics/gfx3d.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::legochess {

/** The game's points in the renderer's space: Y up and Z towards the eye, not down and away. */
gfx::Mat4 toRenderer();

/**
 * The game's models uploaded to the renderer, each at its place and with
 * its faces' looks as they are then, drawn each frame: the solid first,
 * then the see-through from the farthest.
 */
class Scene {
public:
    /** Both must outlive it. */
    Scene(gfx::Renderer3D &renderer, const GameData &data) : _renderer(renderer), _data(data) {}
    ~Scene() { clear(); }
    Scene(const Scene &) = delete;
    Scene &operator=(const Scene &) = delete;

    /** Lets go of every model and texture. */
    void clear();
    /** Reads and adds a model (GameData::readModel), standing as its file has it. */
    Error add(const std::string &path);
    /** How many models there are. */
    size_t size() const { return _models.size(); }
    /** A model, as read. */
    const Model &model(size_t index) const { return _models[index].model; }

    /** Puts a model's parts where `nodes` say: a frame of its animation. */
    void pose(size_t index, const std::vector<Node> &nodes);
    /** Changes faces of a model, until changed again. */
    void change(size_t index, const std::vector<SurfaceChange> &changes);
    /** Gives a model's faces the looks its file has. */
    void restore(size_t index);

    /** The corners, in the renderer's space, of a box round every model as it stands; false for none. */
    bool bounds(gfx::Vec3 &lo, gfx::Vec3 &hi) const;
    /** Draws every model, for a camera at `eye`; between the renderer's beginFrame() and endFrame(). */
    void draw(const gfx::Vec3 &eye);

    /** What's drawn, and the textures that couldn't be read. */
    ///@{
    size_t triangles() const;
    const std::vector<std::string> &missing() const { return _missing; }
    ///@}

private:
    // A part's faces with one look, in a mesh of their own.
    struct Group {
        gfx::MeshId mesh = 0;
        uint32_t indices = 0;
        uint32_t texture = 0;
        uint32_t flags = 0;
    };
    struct Part {
        std::vector<Group> groups;
        gfx::Mat4 place = gfx::identity();
        bool stale = true; // its faces' looks have changed since its groups were made
    };
    struct Placed {
        Model model;
        std::string folder;
        std::vector<FaceSurface> looks; // each face's now
        std::vector<Part> parts;
    };
    void upload(Placed &placed, size_t part);
    void release(Part &part);
    gfx::TextureId texture(const std::string &folder, uint32_t number, uint32_t flags);

    gfx::Renderer3D &_renderer;
    const GameData &_data;
    std::vector<Placed> _models;
    std::map<std::pair<std::string, std::array<uint32_t, 2>>, gfx::TextureId> _textures; // folder; number, flags
    std::vector<std::string> _missing;
};

/** A camera going round a point, turned by dragging the mouse and brought nearer by the wheel or +/-. */
struct Orbit {
    gfx::Vec3 center{};
    float radius = 1;
    float yaw = 0.6f;
    float pitch = 0.35f;
    float distance = 2.6f;
    bool dragging = false;
    int lastX = 0;
    int lastY = 0;

    /** Looks at the box `lo`..`hi` from a little above. */
    void frame(const gfx::Vec3 &lo, const gfx::Vec3 &hi);
    /** The mouse and +/-: true if it was one of them. */
    bool handle(const Event &ev);
    /** The view and projection, for a frame of `width` by `height`; `eye` is where it looks from. */
    gfx::Mat4 viewProj(int width, int height, gfx::Vec3 &eye) const;
};

/** A capture's camera's view and projection, for a frame of `width` by `height`. */
gfx::Mat4 cameraView(const CameraPath::Frame &camera, int width, int height, gfx::Vec3 &eye);

} // namespace reluva::legochess
