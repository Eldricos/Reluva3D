// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/gfx3d.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::idtech3 {

/**
 * The camera's axes in the space of the surface being rebuilt (the
 * world's for the level, a model's own for a model). `left` is turned
 * the other way already when seen in a mirror.
 */
struct FacingCamera {
    gfx::Vec3 left{};
    gfx::Vec3 up{};
    gfx::Vec3 forward{};
};

/**
 * One quad of an autosprite (`kind` 1) or autosprite2 (2) surface turned
 * to face the camera. An autosprite is rebuilt round its middle (as wide
 * as its corners reach / sqrt 2, its texture the whole image); an
 * autosprite2 turned about its long axis, its corners keeping their
 * texture coordinates.
 * @param in The quad's four vertices.
 * @param indices Its two triangles, relative to `in` (autosprite2 reads
 *     which way round its edges run).
 * @param out Four vertices, otherwise as `in`.
 */
void faceCamera(int kind, const gfx::Vertex *in, const uint32_t *indices, const FacingCamera &camera, gfx::Vertex *out);

/**
 * deformVertexes text: `text` written over the quad the first four of
 * `in` make, upright, in place of the whole surface, as the original
 * lays it out (jk2mp.exe 0x48a670). Each letter is a 1/16 x 1/16 cell of
 * the shader's image (16 rows of 16 characters); spaces only move on.
 * Appends four vertices and six indices a letter.
 * @param in At least four vertices; their first's normal faces the text.
 * @param facing The letters' normal (the camera's backwards).
 */
void textQuads(const gfx::Vertex *in, const std::string &text, const gfx::Vec3 &facing,
               std::vector<gfx::Vertex> &vertices, std::vector<uint32_t> &indices);

/**
 * The strings `text0` to `text7` write: Elite Force's renderers and Jedi
 * Outcast's single player's draw "Raven Software" for each (stvoyHM.exe
 * 0x47c018, stvoy.exe 0x46a016, jk2sp.exe 0x47a8dc); only Jedi Outcast's
 * multiplayer takes them from the view (refdef_t's text).
 */
using DeformTexts = std::array<std::string, 8>;
const DeformTexts &ravenDeformTexts();

} // namespace reluva::idtech3
