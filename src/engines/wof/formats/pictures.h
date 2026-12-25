// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's pictures: the wheel, its wedges, the champions screen's
// heading and the hostess (docs/engines/wof/formats/pictures.md). All
// become kCLUT8 surfaces of the CGA's 0 to 3.

#include "common/types.h"
#include "engines/wof/formats/program.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::wof {

/**
 * Reads `count` pictures that each have a header, all of one size.
 * @return An error if there are fewer, or one is of another size; what
 *         follows them is passed over, as by the game.
 */
Error readPictures(std::span<const uint8_t> file, int count, int width, int height, std::vector<Surface> &out);

/** One of the hostess's pictures. */
struct HostessPicture {
    Surface picture;
    Surface mask; // 3 where what's behind her stays, 0 where she is
};

/** Reads GIRL.DAT, whose sizes are in the program. */
Error readHostess(std::span<const uint8_t> file, std::span<const HostessShape> shapes,
                  std::vector<HostessPicture> &out);

/** Draws her on a kCLUT8 surface with her top left at (x, y), clipped to it. */
void drawHostess(Surface &screen, int x, int y, const HostessPicture &hostess);

} // namespace reluva::wof
