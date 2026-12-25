// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/conquest.h"
#include "engines/zero/render/assets.h"

#include <vector>

namespace reluva::zero::swbf {

/**
 * The side's icon that turns over each command post, in the colour of what
 * its holders are to the player
 * (docs/engines/zero/games/swbf/systems/battle-drawing.md).
 */
class PostHolograms {
public:
    /** All must outlive it. @param file The map's. */
    PostHolograms(const Catalog &catalog, Assets &assets, const Conquest &conquest, const MissionSetup &setup,
                  size_t file);

    void update(float seconds);
    /** Draws them, in the frame begun, as a player of `team` sees them from `eye`. */
    void draw(const gfx::Vec3 &eye, int team, const Light &light, Pass pass);

private:
    // One post's.
    struct Image {
        float height = 3.5f; // metres over the post
        float size = 2.5f;
        float visible = 200; // metres
        float rate = 0.2f;   // turns a second
        float strength = 0.5f;
        float delay = 2.2f; // seconds after the post's taken
        float fadeIn = 2;   // seconds
        int team = 0;
        float since = 0; // it was theirs
    };

    Assets &_assets;
    const Conquest &_conquest;
    const MissionSetup &_setup;
    size_t _file;
    std::vector<Image> _images;
    float _seconds = 0;
};

} // namespace reluva::zero::swbf
