// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/zero/formats/ucfb.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::zero {

/** What a texture is. */
enum class TextureKind : uint8_t { kFlat = 1, kCube = 2, kVolume = 3 };

/**
 * A texture in one of the formats it's there in
 * (docs/engines/zero/games/swbf/formats/textures.md). Its pixels are the
 * file's, and last as long as they do.
 */
struct TextureImage {
    uint32_t format = 0; ///< Direct3D 9's number for it (D3DFORMAT).
    int width = 0;
    int height = 0;
    int depth = 1; ///< Of a volume.
    TextureKind kind = TextureKind::kFlat;
    /** The mip levels, the largest first, of each face: one, or a cube's six. */
    std::vector<std::vector<UcfbChunk>> faces;
};

/** A "tex_" chunk. */
struct Texture {
    std::string name;
    std::vector<TextureImage> images; ///< The same picture, a format each.
};

/** Reads a "tex_" chunk. */
Error readTexture(const UcfbChunk &chunk, Texture &out);

/** A format's name: "DXT1", "A8R8G8B8"; or its number. */
std::string formatName(uint32_t format);

/** The picture there with the most of its colour kept; null if there's none. */
const TextureImage *bestImage(const Texture &texture);

/**
 * One mip level as RGBA. A bump map (V8U8) becomes the colours of its
 * normals.
 * @param slice Which layer of a volume.
 */
Error decodeTexture(const TextureImage &image, size_t face, size_t level, int slice, Surface &out);

} // namespace reluva::zero
