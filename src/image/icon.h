// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/cursor.h"
#include "image/image.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::image {

/**
 * A Windows icon or mouse cursor, as ICO and CUR files and executables'
 * resources hold them (docs/common/graphics/icon.md).
 */
struct Icon {
    Image picture; // see-through where its mask says
    int bits = 0;  // a pixel, as stored
    int hotX = 0;  // a cursor's hotspot
    int hotY = 0;
    // One byte a pixel, 1 where Windows would invert the screen under it;
    // the picture is see-through there. Empty when no pixel does.
    std::vector<uint8_t> inverts;

    /**
     * As a mouse pointer for System::setMouseCursor. That can't invert the
     * screen, so inverting pixels come out black.
     */
    Cursor cursor() const;
};

/**
 * One picture: an icon resource, or an entry of an ICO or CUR file. A DIB
 * of 1, 4, 8, 24 or 32 bits with its mask, or a PNG, at most 256 x 256.
 */
Error decodeIcon(std::span<const uint8_t> data, Icon &out);
/** A cursor resource: its hotspot, then a picture as decodeIcon reads. */
Error decodeCursorResource(std::span<const uint8_t> data, Icon &out);

/**
 * Every picture in an ICO or CUR file that can be read, in its order; fails
 * if none can.
 */
Error readIconFile(std::span<const uint8_t> file, std::vector<Icon> &out);

/** The numbers of the icon or cursor resources a group resource lists, in its order. */
std::vector<uint16_t> readIconGroup(std::span<const uint8_t> data);

} // namespace reluva::image
