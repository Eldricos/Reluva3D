// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Phoenix VR's pictures (.vr): stills and panoramas, coded by 4X's DCT
// codec, and their animations. See docs/engines/phoenixvr/games/shmummy/formats/vr.md.

#include "common/types.h"
#include "engines/phoenixvr/render/colour.h"
#include "image/image.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

constexpr int kStillWidth = 640;
constexpr int kStillHeight = 480;
/** A panorama is stored as a strip this wide, its six faces' tiles one under another. */
constexpr int kPanoramaWidth = 256;
constexpr int kPanoramaHeight = 6144;
constexpr int kFaceSize = 512;

/**
 * One frame of an animation: the 8×8 blocks it replaces, each by the
 * index of its top-left pixel in the picture as stored (x + y × width),
 * and the blocks' pixels, coded as a picture's are.
 */
struct VrFrame {
    std::vector<uint32_t> blocks;
    std::vector<uint8_t> coded;
};

/** An animation of a picture, by the name the scripts give it (`Play_Animbloc`). */
struct VrAnimation {
    std::string name;
    std::vector<VrFrame> frames;
};

/** A .vr file as read, its picture and frames still coded. */
struct VrFile {
    bool panorama = false; // STWP; else STPC, a still
    std::vector<uint8_t> coded;
    std::vector<VrAnimation> animations;

    /** The animation named `name` (in any case), or nullptr. */
    const VrAnimation *animation(const std::string &name) const;
};

/** Reads a .vr file's chunks; nothing is decoded yet. */
Error parseVr(const std::vector<uint8_t> &data, VrFile &out);

/**
 * Decodes the picture: a still 640×480, or a panorama as stored, a strip
 * 256×6144 (panoramaFace() takes a face out of it). Opaque RGBA; in
 * ColourDepth::kHigh, store565's 5-6-5 colours, dithered as game.exe's for a
 * 16-bit display; in kTrue the codec's 24 bits, not dithered.
 */
Error decodeVrPicture(const VrFile &file, image::Image &out, ColourDepth colour = ColourDepth::kHigh);

/**
 * Decodes a frame's blocks onto the picture they belong to, as
 * decodeVrPicture gave it, in the same `colour`.
 */
Error applyVrFrame(const VrFrame &frame, image::Image &picture, ColourDepth colour = ColourDepth::kHigh);

/**
 * Face `face` (0-5: four sides, then the ceiling and the floor) of a
 * panorama's strip, 512×512: its four 256×256 tiles stored top left, top
 * right, bottom right, bottom left.
 */
image::Image panoramaFace(const image::Image &strip, int face);

} // namespace reluva::phoenixvr
