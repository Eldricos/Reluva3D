// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The native game drawn: its map's scene through phase 7's renderer
// (render/map_gpu.h), its objects where the world has them, seen from the
// cinematic's camera while it has a shot, else by a camera turned about the
// player's ship.

#include "common/types.h"
#include "engines/stlegacy/game/game.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/render/map_gpu.h"
#include "engines/stlegacy/render/model_gpu.h"
#include "engines/stlegacy/render/textures.h"

#include <cstdint>
#include <vector>

namespace reluva::gfx {
class Renderer3D;
} // namespace reluva::gfx

namespace reluva::stlegacy {

/** A game's scene on the GPU, and the camera it is seen by. */
class GameView {
public:
    explicit GameView(const GameFiles &files) : _files(files), _textures(files, kModelTexture) {}

    /** Reads the game's map's models and lights and puts them on `renderer`. */
    Error begin(gfx::Renderer3D &renderer, const Game &game, GraphicsDetail detail);
    /**
     * Draws a frame, `overlay` (RGBA32, the view's size) over it if given:
     * by the game's camera (Game::camera) once it has one, else by the
     * viewer's about the player's ship.
     */
    void draw(const Game &game, const Surface *overlay);
    /** A key for the viewer's camera (MapCamera::handleKey); whether it was one. */
    bool handleKey(uint32_t pressed) { return _camera.handleKey(pressed); }

    const GpuMap &scene() const { return _scene; }
    const GpuStats &stats() const { return _gpu.stats(); }

private:
    const GameFiles &_files;
    TextureCache _textures;
    GpuMap _scene;
    GpuModel _gpu;
    MapCamera _camera;
    // The scene's object of each of the world's, by the world's index; -1 for none.
    std::vector<int> _drawn;
};

} // namespace reluva::stlegacy
