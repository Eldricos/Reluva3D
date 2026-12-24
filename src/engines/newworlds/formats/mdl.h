// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/newworlds/formats/arf.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::newworlds {

// A .mdl model description (chunk tag 0x2c): the names of a model's parts and
// points, and its states. See docs/engines/newworlds/formats/mdl.md. The geometry
// that follows (each state's model, as in the .geo files) isn't read here.
struct MdlModel {
    struct Name {
        std::string name;
        int32_t value = 0; // -1 for none
    };
    std::string title;               // e.g. "klnbirdofpreymetamodel"
    std::vector<Name> parts;         // nodes: main, turret_1, gun_1, head, pelvis, ...
    std::vector<Name> points;        // the model's attachments, by number: turret_axis_1, BAY_0_LOCK, PORTAL
    std::vector<Name> places;        // muzzle_flash_1, BAY_0, VEHICLE_DOCK
    std::vector<Name> animated;      // the parts animations move (crewman's limbs, conbee's arm)
    std::vector<std::string> states; // normal / low detail, constructed / deconstructed, stand / walk
    // For animated models: where each animated part is in the pose the
    // geometry is stored in (the first records after the states).
    std::vector<PartTransform> reference;
};

Error parseMdl(const std::vector<uint8_t> &data, MdlModel &out);

// A texture slot's material in a model description's state (after its geometry):
// how it's drawn (0x0e plain, 0x0a the sky's, 0x11 and 0x15 the decor's: a
// texture; 8 and 9 a flat colour; 0x10 an environment map) and either the
// texture set it shows, by resource id (a TextureSet container: an .mmb and
// its levels; docs/engines/newworlds/formats/cat.md#resource-ids), or its colour.
struct MdlMaterial {
    uint32_t kind = 0;
    uint32_t textureSet = 0;              // 0 for a colour
    std::array<float, 3> colour{1, 1, 1}; // red, green, blue (0-1), for kinds 8 and 9
    bool env = false;                     // a layer of it is an environment map
    uint32_t envSet = 0; // that map's own texture set (kMdlFixedEnvironmentMap), else 0: the planet's pair
    // an animated sheet's frames (kMdlAnimatedSheet)
    uint32_t columns = 1;
    uint32_t rows = 1;
    // A layered material's unlit layer (kMdlUnlitTexture) over the first:
    // its texture set (in all but one of misc.cat's, the first layer's
    // own), else 0. Its texels are drawn at full light, blended by their
    // alpha, over the lit first layer.
    uint32_t glowSet = 0;
    bool layered = false; // a layered material's (its first layer's alpha off)
    bool isColour() const { return textureSet == 0; }
};
// The kind of an environment-map record. Its record is 28 bytes: the kind,
// 0, 0, the map's first texture set (glblgame's ice_env.eb0, which the game
// swaps for the planet's own), two values (0x8000 and 0x2000 throughout)
// and the second set (ice_env.eb1).
inline constexpr uint32_t kMdlEnvironmentMap = 0x10;
// The kind of a fixed environment map's record (the alpine water and
// crack tiles'): 24 bytes, the kind, 0, 0, its own texture set, then
// 0x8000 and 0x2000. One map, reflected as the camera sees it, not the
// planet's pair (docs/engines/newworlds/systems/rendering.md#environment-maps).
inline constexpr uint32_t kMdlFixedEnvironmentMap = 0x0f;
// The kind of an animated sheet's record (a building's lights, say): 40
// bytes, the kind, 0, 0, the texture set, then the sheet's columns and rows
// (2, 4), each frame's size across it as floats (0.5, 0.25), and two values
// (0x8000, 0x4000). Its header is a lone 3, one word.
inline constexpr uint32_t kMdlAnimatedSheet = 0x13;
// The plain textured kind: every building's and unit's skin, lit. As a
// layered material's first layer (types 1, 2 and 0x16) its texture's alpha
// is turned off (STNW.exe 0x510a4a, 0x510b6a): drawn opaque. Alone, the
// game keeps the alpha, blending by it and dropping the clear texels, as
// Reluva's play view does. (fms, whose alpha is clear on its deck plates
// and which a recording shows solid, has those on its layered slot.) The trees' and bushes' kind, 0x15, and a
// door's sheet (kAnimatedSheet) are see-through by it.
inline constexpr uint32_t kMdlOpaqueTexture = 0x0e;
// The unlit textured kind (the sky's; 0x5127c0 draws it at full light):
// as a layered material's second layer over a plain one, the same texture
// again, blended by its alpha one depth step nearer, so the texels its
// alpha marks (lamps, windows, the Metar hub's spikes) glow. 293 of
// misc.cat's layered materials are so.
inline constexpr uint32_t kMdlUnlitTexture = 0x0a;
// The first state's materials of a model description whose geometry has at least
// `slots` texture slots: the list is its slot count, then each slot's
// material, a 16-byte record (kind, then 0, 0, texture set; or a colour
// kind and three floats), or a layered one (two words, a type, 1, 2 or
// 0x16, and the number of layers after the first; then a record per layer;
// or a lone 3 and an animated sheet). Of a layered one, the first layer that
// isn't the environment map is taken, `env` says whether one of them is,
// and `glowSet` names an unlit layer after it.
// Empty if no such list is found.
std::vector<MdlMaterial> mdlMaterials(const std::vector<uint8_t> &data, size_t slots);
// A ground tile's model description's last block: each texture slot's node layer
// (0-2; -1 none), so each face's (STNW.exe's loader 0x509eea: u32 count,
// u32 1, count values; read by GetLocalHeightAndGradient, 0x4f4294). Empty
// if the file doesn't end with one for this many slots.
std::vector<int> mdlSlotLayers(const std::vector<uint8_t> &data, size_t slots);

} // namespace reluva::newworlds
