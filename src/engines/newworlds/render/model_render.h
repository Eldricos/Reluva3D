// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/formats/texture.h"

#include <array>
#include <string>
#include <vector>

namespace reluva::newworlds {

// A model with the textures the name rule gives it (model_textures.h),
// doors' and aprons' included.
struct TexturedModel {
    GeoModel geo;
    std::vector<Texture> textures; // in the order its faces number them; empty where none was found
    std::vector<uint8_t>
        glowSlots; // per slot: 1 where its model description draws the texture again unlit, by its alpha (MdlMaterial::glowSet)
};

// Reads a model by its full name ("geo/fed/fch.geo") from the first archive
// holding it. False if none does or it doesn't decode.
bool loadTexturedModel(const Archives &archives, const std::vector<TextureFile> &textureFiles, const std::string &name,
                       TexturedModel &out);

// How a model view is lit: its light's colour, and how opaque the model
// is (below 1, see-through, faces blended in drawing order).
struct ModelViewStyle {
    Color light{255, 255, 255};
    float opacity = 1;
    int cull = 0; // the faces dropped by their winding on screen: 1 those anticlockwise, -1 clockwise, 0 none
    // The light: ambient plus diffuse x how much a face faces it (both
    // sides alike); and whether faces without a texture are left out.
    float ambient = 0.45f;
    float diffuse = 0.55f;
    bool texturedOnly = false;
    // Or a planet's light (STNW.exe's per-vertex light, 0x513c40): each
    // channel its ambient plus its diffuse x how much a face's outward side
    // faces the sun (one-sided), at most 1; sun the direction it shines from,
    // in the model's own axes.
    bool planetLight = false;
    std::array<float, 3> planetAmbient{};
    std::array<float, 3> planetDiffuse{};
    std::array<float, 3> sun{0, 0, 1};
};

// The briefings' model views: a third opaque for every side, the game's
// ghost alpha (0x4d87a5; the J6 Klingon recording's shield generator
// shows the briefing's grid through it). Lit flat, as the
// game's: all ambient, no diffuse; the caller sets the light's colour,
// the model's race's (briefingModelLight).
ModelViewStyle briefingModelStyle(char side);

// Draws a model over what's in the target, framed by its size, turned by
// yaw (radians) and seen from pitch above, lit from above: as the
// briefings' model views show one. False if it has no vertices.
bool drawModelView(Surface &target, Rasterizer &raster, const TexturedModel &m, float yaw, float pitch = 0.35f,
                   const ModelViewStyle &style = {});
bool drawModelView(Surface &target, Rasterizer &raster, const TexturedModel &m, float yaw, float pitch,
                   const ModelViewStyle &style, float distance);
// A briefing's model view as the game's orbit camera frames it: turned by
// `turn` (radians), the eye rising and dipping with it; k the camera's
// d x 0.00125 (1.25 for a new camera's 1000).
bool drawModelOrbit(Surface &target, Rasterizer &raster, const TexturedModel &m, float turn,
                    const ModelViewStyle &style, float k = 1.25f);

} // namespace reluva::newworlds
