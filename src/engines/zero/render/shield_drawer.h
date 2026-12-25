// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/effects.h"
#include "engines/zero/render/assets.h"

namespace reluva::zero {

/** Draws the shields round droidekas and over fields (docs/engines/zero/games/swbf/formats/effects.md). */
class ShieldDrawer {
public:
    /** Everything given must outlive it. */
    ShieldDrawer(gfx::Renderer3D &renderer, Assets &assets) : _renderer(renderer), _assets(assets) {}
    ~ShieldDrawer();
    ShieldDrawer(const ShieldDrawer &) = delete;
    ShieldDrawer &operator=(const ShieldDrawer &) = delete;

    /** How much of one shows, 0 to 1, `seconds` later. */
    static float shown(const EffectShield &shield, float was, bool on, float seconds);
    /**
     * Draws one, over what's drawn already.
     * @param place Its middle, and which way it's turned.
     * @param inside Whether the eye is in it.
     */
    void draw(const EffectShield &shield, size_t file, const gfx::Mat4 &place, float shows, const Light &light,
              bool inside);

private:
    Error makeBall();

    gfx::Renderer3D &_renderer;
    Assets &_assets;
    gfx::MeshId _ball = 0; // as big as 1
    uint32_t _indices = 0;
};

} // namespace reluva::zero
