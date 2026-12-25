// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/content/palette.h"
#include "engines/strata/content/sounds.h"
#include "engines/strata/content/sprites.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/game/things.h"
#include "engines/strata/project.h"

#include <string>
#include <vector>

namespace reluva::strata {

/**
 * Everything a project's maps are made of and played with: the built-in
 * textures, sprites, sounds and things, with the project's own over them.
 * Not to be copied or moved: the textures and sprites keep the palette.
 */
struct Content {
    Project project;
    Palette palette;
    TextureSet textures{palette};
    SpriteSet sprites{palette};
    SoundBank sounds;
    ThingCatalog things;
    std::vector<std::string> warnings; // what of the project's own couldn't be used

    Content() = default;
    Content(const Content &) = delete;
    Content &operator=(const Content &) = delete;

    /** Adds the project's textures, sprites, sounds and things.ini. */
    void load(const Project &p);
};

} // namespace reluva::strata
