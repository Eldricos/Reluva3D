// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/interface/objects.h"
#include "engines/zero/render/assets.h"
#include "graphics/gfx3d.h"

#include <array>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero {

/** A game's fonts, each read once, as it's asked for. */
class InterfaceFonts {
public:
    /** The catalog must outlive it; `file` is where names are looked for first (Catalog::find). */
    InterfaceFonts(const Catalog &catalog, size_t file) : _catalog(catalog), _file(file) {}
    /** A font by name, any case; null if it's missing or can't be read. */
    const Font *find(const std::string &name);

private:
    const Catalog &_catalog;
    size_t _file;
    std::map<std::string, std::unique_ptr<Font>> _fonts;
};

/**
 * Draws the interface's objects, and pictures over the whole screen, in one
 * frame: begin(), then what's drawn from the back to the front, then end().
 */
class InterfacePainter {
public:
    /** They must outlive it; `file` is where names are looked for first (Catalog::find). */
    InterfacePainter(gfx::Renderer3D &renderer, Assets &assets, const Catalog &catalog, size_t file);
    ~InterfacePainter();
    InterfacePainter(const InterfacePainter &) = delete;
    InterfacePainter &operator=(const InterfacePainter &) = delete;

    /** Starts a frame. */
    void begin();
    /** Adds an object and all within it. */
    void add(const InterfaceObject &object);
    /** Adds a texture of the renderer's, or a `part` of it (0 to 1), over a part of the screen. */
    void addPicture(gfx::TextureId texture, const InterfaceRect &rect, const InterfaceColor &color,
                    const InterfaceRect &part = {0, 0, 1, 1});
    /** Adds a texture by name, the same way. */
    void addPicture(const std::string &texture, const InterfaceRect &rect, const InterfaceColor &color,
                    const InterfaceRect &part = {0, 0, 1, 1});
    /** What shines on the models that are lit, from the eye's side. */
    void setLight(const Light &light) { _light = light; }
    /** Draws what was added. */
    Error end();

    /** The screen's size, in pixels. */
    ///@{
    float width() const { return _width; }
    float height() const { return _height; }
    ///@}

private:
    // Quads of a texture, or a model, in the order they're drawn.
    struct Run {
        gfx::TextureId texture = 0;
        uint32_t first = 0; // quad
        uint32_t count = 0;
        const InterfaceModel *model = nullptr;
        gfx::Mat4 place{};
        InterfaceColor color{};
    };
    void addObject(const InterfaceObject &object, const gfx::Mat4 &parent, const InterfaceColor &color);
    void addText(const InterfaceText &text, const gfx::Mat4 &place, const InterfaceColor &color);
    void addFlashyText(const InterfaceFlashyText &text, const gfx::Mat4 &place, const InterfaceColor &color);
    void addImage(const InterfaceImage &image, const gfx::Mat4 &place, const InterfaceColor &color);
    void addQuad(gfx::TextureId texture, const gfx::Mat4 &place, const InterfaceColor &color, const InterfaceRect &rect,
                 const InterfaceRect &part, bool turned = false);
    void drawModel(const Run &run);
    gfx::TextureId fontPage(const Font &font, size_t page);
    gfx::TextureId masked(const std::string &texture, const std::string &mask);
    Error decode(const std::string &name, Surface &out) const;

    gfx::Renderer3D &_renderer;
    Assets &_assets;
    const Catalog &_catalog;
    size_t _file;
    float _width;
    float _height;
    std::map<std::pair<const Font *, size_t>, gfx::TextureId> _pages;
    std::map<std::pair<std::string, std::string>, gfx::TextureId> _masked;
    std::vector<gfx::Vertex> _vertices;
    std::vector<Run> _runs;
    Light _light;
    gfx::MeshId _mesh = 0;
    size_t _room = 0; // quads the mesh has room for
};

} // namespace reluva::zero
