// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's pictures read for drawing: a DDS's level or another picture
// file whole, and the textures by name as the program finds them.

#include "common/types.h"
#include "engines/stlegacy/game_files.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>

namespace reluva::stlegacy {

/**
 * A picture file as RGBA: a DDS's first face at the largest level no
 * wider or taller than `maxSize` (0 for the largest there is), or a TGA,
 * BMP, JPEG or PNG whole.
 */
Error loadPicture(const GameFiles &files, const std::string &path, image::Image &out, uint32_t maxSize = 0);

/**
 * Textures by name, found as the program finds them
 * (GameFiles::findTexture), each read once at no more than `maxSize`.
 */
class TextureCache {
public:
    TextureCache(const GameFiles &files, uint32_t maxSize) : _files(files), _maxSize(maxSize) {}
    /** The texture `name`, or null when it isn't found or can't be read. */
    const image::Image *find(const std::string &name);
    /** How many names asked for weren't found, or couldn't be read. */
    size_t missing() const;
    void clear() { _cache.clear(); }

private:
    const GameFiles &_files;
    uint32_t _maxSize;
    std::map<std::string, std::unique_ptr<image::Image>> _cache; // lowercased name -> null when missing
};

} // namespace reluva::stlegacy
