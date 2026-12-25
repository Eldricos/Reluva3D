// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What episodes 1 to 3 keep in their programs. See
// docs/engines/keen/formats/vorticons-program.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::keen::vorticons {

/** What a tile does. */
struct TileInfo {
    int16_t frames = 1;    ///< How many tiles it's drawn as in turn, from the first of them.
    int16_t behaviour = 0; ///< What happens to who touches it.
    // Whether it stops who comes at each side.
    int16_t top = 0;
    int16_t right = 0;
    int16_t bottom = 0;
    int16_t left = 0;
};

/** A program unpacked, and where what Reluva reads from it is. */
class Program {
public:
    /** Unpacks one; fails if it isn't the release Reluva knows of that episode. */
    Error load(std::span<const uint8_t> file, int episode);

    /** Each tile's, in Graphics::tiles' order. */
    const std::vector<TileInfo> &tiles() const { return _tiles; }
    /** The text screen it leaves behind: 25 rows of 80 characters, each with its colours. */
    std::span<const uint8_t> exitScreen() const { return _exitScreen; }
    /** Episodes 2 and 3's sounds, and all after them; none in episode 1's, which has a file. */
    std::span<const uint8_t> sounds() const { return _sounds; }
    /** A text of episodes 2 and 3 by its file's name in episode 1 (HELPTEXT); none if it's not one. */
    std::span<const uint8_t> text(const std::string &name) const;

private:
    std::vector<uint8_t> _image;
    int _episode = 0;
    std::vector<TileInfo> _tiles;
    std::span<const uint8_t> _exitScreen;
    std::span<const uint8_t> _sounds;
};

} // namespace reluva::keen::vorticons
