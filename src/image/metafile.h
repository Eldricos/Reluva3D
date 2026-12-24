// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/draw.h"
#include "image/image.h"

#include <cstdint>
#include <set>
#include <span>

namespace reluva {
class WindowsFont;
}
namespace reluva::winhelp {
struct Picture;
}

namespace reluva::image {

/** What a Windows metafile (WMF) says of its size. */
struct MetafileInfo {
    // What it draws in, in its own units: from a placeable file's header, or
    // else its first window; empty if it has neither.
    Rect bounds;
    int unitsPerInch = 0; // a placeable file's; 0 for others
};

/** Reads a metafile's header; fails if it isn't one. */
Error readMetafileInfo(std::span<const uint8_t> data, MetafileInfo &out);

/** How a metafile is drawn. */
struct MetafileOptions {
    // Fonts to draw text in where the face's name is the one asked for;
    // other text is in the built-in font.
    std::span<const WindowsFont> fonts;
    // If set, gets the functions of the records left out, as Windows numbers them.
    std::set<uint16_t> *skipped = nullptr;
};

/**
 * Plays a metafile (docs/common/graphics/metafile.md) over a picture, its
 * bounds filling it. Pixels drawn come out opaque. Fails on a damaged file,
 * with what came before the damage drawn.
 */
Error drawMetafile(std::span<const uint8_t> data, Image &target, const MetafileOptions &options = {});

/** The same over a help file's picture: the winhelp::DrawMetafile for winhelp::readPicture. */
Error drawHelpMetafile(std::span<const uint8_t> data, winhelp::Picture &picture);

} // namespace reluva::image
