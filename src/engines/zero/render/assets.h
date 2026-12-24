// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/models.h"
#include "graphics/gfx3d.h"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva::zero {

/** The light things are drawn in. */
struct Light {
    gfx::Vec3 ambient{0.45f, 0.45f, 0.45f};
    gfx::Vec3 sun{0.7f, 0.7f, 0.7f};
    gfx::Vec3 toSun{0.4f, 0.8f, 0.4f};
    gfx::Vec3 fog{};
    float fogNear = 0;
    float fogFar = 0; ///< 0: no fog.
};

/** Which of a model's parts to draw: what's behind the see-through ones goes first. */
enum class Pass : uint8_t { kOpaque, kTranslucent };

/** A model uploaded, with its skeleton. */
struct DrawnModel {
    /** A segment. */
    struct Part {
        gfx::MeshId mesh = 0;
        uint32_t count = 0;
        gfx::TextureId texture = 0;
        int bone = -1; ///< What it's fixed to; none when it bends, or its bone isn't known.
    };
    Model model;
    Skeleton skeleton;
    std::vector<gfx::Mat4> rest; ///< The bones at rest, in the model's space.
    std::vector<Part> parts;     ///< One for each segment.
    gfx::Vec3 centre{};
    float radius = 1;
};

/** A game's textures and models, each read and uploaded once, as it's asked for. */
class Assets {
public:
    /** Both must outlive it. */
    Assets(gfx::Renderer3D &renderer, const Catalog &catalog) : _renderer(renderer), _catalog(catalog) {}
    ~Assets() { clear(); }
    Assets(const Assets &) = delete;
    Assets &operator=(const Assets &) = delete;

    /**
     * A texture by name, as seen from a file (Catalog::find); 0, which draws
     * white, if it's missing or can't be read.
     */
    gfx::TextureId texture(const std::string &name, size_t file);
    /** A model by name; null if it's missing or can't be read. */
    DrawnModel *model(const std::string &name, size_t file);
    /** Draws a model's parts that belong to `pass`, with its bones at `pose` (in its own space). */
    void draw(const DrawnModel &model, const gfx::Mat4 &place, const std::vector<gfx::Mat4> &pose, const Light &light,
              Pass pass);
    /** Draws a model round the camera, behind everything. */
    void drawSky(const DrawnModel &model);
    /** Moves the vertices of the parts that bend to where `pose` puts them. */
    Error bend(DrawnModel &model, const std::vector<gfx::Mat4> &pose);
    /** What was missing or couldn't be read. */
    const std::set<std::string> &problems() const { return _problems; }
    /** Lets everything go. */
    void clear();

private:
    gfx::Renderer3D &_renderer;
    const Catalog &_catalog;
    std::map<const CatalogEntry *, gfx::TextureId> _textures;
    std::map<const CatalogEntry *, std::unique_ptr<DrawnModel>> _models;
    std::set<std::string> _problems;
};

} // namespace reluva::zero
