// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/pages/picture.h"
#include "engines/gamepp/scene/scene.h"
#include "graphics/gfx3d.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::gamepp {

/** Draws a scene's views with the 3D renderer: docs/engines/gamepp/systems/scene.md. */
class SceneRenderer {
public:
    /** Both outlive this. */
    SceneRenderer(gfx::Renderer3D &renderer, TextureStore &textures) : _renderer(renderer), _textures(textures) {}
    ~SceneRenderer();
    SceneRenderer(const SceneRenderer &) = delete;
    SceneRenderer &operator=(const SceneRenderer &) = delete;

    /** Draws and shows a frame. */
    Error draw(const std::vector<SceneView> &views);

private:
    /** How a texture's pixels are taken. */
    enum class Reading : uint8_t { kPlain, kKeyed, kBrightAsAlpha, kDarkAsAlpha };

    Error findTexture(const SceneBatch &batch, gfx::TextureId &out);
    Error findPicture(const std::shared_ptr<const image::Image> &picture, gfx::TextureId &out);
    Error fillMesh(const std::vector<SceneView> &views);

    gfx::Renderer3D &_renderer;
    TextureStore &_textures;
    std::map<std::pair<std::string, Reading>, gfx::TextureId> _made;
    /** Those made as the game runs, for as long as they're drawn. */
    std::map<std::shared_ptr<const image::Image>, gfx::TextureId> _pictures;
    gfx::MeshId _mesh = 0;
    std::vector<gfx::Vertex> _vertices; ///< A frame's, and unused ones up to the mesh's size.
};

} // namespace reluva::gamepp
