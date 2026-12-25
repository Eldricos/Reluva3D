// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/models.h"
#include "graphics/gfx3d.h"

#include <array>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva::zero {

/** The light, fog and distances things are drawn with. */
struct Light {
    gfx::Vec3 ambientTop{0.45f, 0.45f, 0.45f}; ///< On what faces up.
    gfx::Vec3 ambientBottom{0.45f, 0.45f, 0.45f};
    gfx::Vec3 sun{0.7f, 0.7f, 0.7f};
    gfx::Vec3 toSun{0.41f, 0.81f, 0.41f}; ///< A unit vector.
    gfx::Vec3 fog{};
    float fogNear = 0;
    float fogFar = 0;   ///< 0: no fog.
    float showFrom = 0; ///< Nothing nearer is drawn.
    float fadeNear = 0; ///< From here to fadeFar things fade out.
    float fadeFar = 0;  ///< 0: they never do.
    float seconds = 0;  ///< For what moves by itself.
    /** What shines for a moment nearby: shots, explosions. */
    std::array<gfx::VertexLight, 4> lamps{};
    int lampCount = 0;

    /** All of it for a draw. */
    gfx::Shading shading() const;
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
        gfx::TextureId bump = 0; ///< A normal map; 0: none.
        int bone = -1;           ///< What it's fixed to; none when it bends, or its bone isn't known.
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
    /**
     * The same not shared, for something that bends by itself, with
     * `texture` where the model has "override_texture". Its maker releases it.
     */
    std::unique_ptr<DrawnModel> ownModel(const std::string &name, size_t file, const std::string &texture = {});
    /** Frees the meshes of one that isn't shared. */
    void release(const DrawnModel &model);
    /** The model's copy for the distance, or without one, the model itself. */
    const DrawnModel *farModel(const std::string &name, size_t file);
    /**
     * Draws a model's parts that belong to `pass`, with its bones at `pose`
     * (in its own space), its colours times `tint`.
     */
    void draw(const DrawnModel &model, const gfx::Mat4 &place, const std::vector<gfx::Mat4> &pose, const Light &light,
              Pass pass, const std::array<float, 4> &tint = {1, 1, 1, 1});
    /** Draws a model behind everything drawn after it, with nothing of the light. */
    void drawSky(const DrawnModel &model, const gfx::Mat4 &place, float brightness = 1);
    /**
     * Draws a plant, both its sides, with no light but the fog and distances
     * of `light`, its picture times `color`.
     */
    void drawPlant(const DrawnModel &model, const gfx::Mat4 &place, const Light &light, const gfx::Vec3 &color);
    /** Draws a patch's cards the same way (PlantPatch::cards). */
    void drawCards(gfx::MeshId mesh, uint32_t count, gfx::TextureId texture, const gfx::Mat4 &place, const Light &light,
                   const gfx::Vec3 &color);
    /** Moves the vertices of the parts that bend to where `pose` puts them. */
    Error bend(DrawnModel &model, const std::vector<gfx::Mat4> &pose);
    /** What was missing or couldn't be read. */
    const std::set<std::string> &problems() const { return _problems; }
    /** Adds to problems(). */
    void report(const std::string &problem) { _problems.insert(problem); }
    /** Lets everything go. */
    void clear();

private:
    std::unique_ptr<DrawnModel> make(const std::string &name, const CatalogEntry &from, const std::string &replacement);

    gfx::Renderer3D &_renderer;
    const Catalog &_catalog;
    std::map<const CatalogEntry *, gfx::TextureId> _textures;
    std::map<const CatalogEntry *, std::unique_ptr<DrawnModel>> _models;
    std::set<std::string> _problems;
};

} // namespace reluva::zero
