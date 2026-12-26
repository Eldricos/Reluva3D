// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/world/collision.h"
#include "engines/jedi/world/scene.h"
#include "engines/jedi/world/view.h"

#include <memory>
#include <vector>

namespace reluva::jedi {

template<typename Number>
class SceneDrawer;

/** The camera in the eyes of a player at the start of a level. */
Camera cameraAtStart(const Scene &scene);

/** What a player may change of how a level is drawn. */
struct DrawingSettings {
    Frame frame;            // the part of the screen it's drawn on
    int columnStep = 1;     // 1 keeps every column of a picture; 2 every other one, made as wide as two; and so on
    int modelPlainness = 0; // from 0, models as they are, to 3, with neither textures nor shades by corner
};

/**
 * Draws a level in its palette: a sector's walls, sky, floor and ceiling,
 * then the sectors seen through its openings, then what stands in it
 * (docs/engines/jedi/games/darkforces/systems/drawing.md). At 320 by 200 it
 * is to the pixel as the original does it; on a larger screen it's the same
 * in finer numbers.
 */
class SceneRenderer {
public:
    explicit SceneRenderer(const Scene &scene);
    ~SceneRenderer();
    SceneRenderer(const SceneRenderer &) = delete;
    SceneRenderer &operator=(const SceneRenderer &) = delete;

    void set(const DrawingSettings &settings) { _settings = settings; }
    const Frame &frame() const { return _settings.frame; }

    /** Draws on a screen of the frame's size, leaving what is outside its part. */
    void draw(const Camera &camera, Surface &screen);
    /**
     * Draws a picture over the last one, by the light at a distance in it; colour 0 is see-through.
     * @param x,y Where, in the original's pixels.
     */
    void drawInFront(const Picture &picture, Fixed x, Fixed y, Fixed distance);
    /** Widens the columns that are kept, which comes last. */
    void widenColumns();

    /** What was in the last picture: every wall, by sectors, and the first objects. */
    ///@{
    const std::vector<WallPlace> &drawnWalls() const;
    const std::vector<int> &drawnObjects() const;
    ///@}

private:
    bool isFine() const { return !_settings.frame.screen.isOriginal(); }

    DrawingSettings _settings;
    std::unique_ptr<SceneDrawer<Fixed>> _exact;
    std::unique_ptr<SceneDrawer<Fine>> _fine;
};

} // namespace reluva::jedi
