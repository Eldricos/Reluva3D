// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "image/image.h"

#include <memory>

namespace reluva::yahtzee {

/** The table backdrops, title artwork and high-score animations in Yahtzee's .RLE files. */
class RleImage {
public:
    RleImage();
    ~RleImage();

    /** Reads the palette and finds the records. A failed load clears the previous image. */
    Error load(std::vector<uint8_t> bytes);
    /** Number of previewable frames. An overlay without a base frame counts as one. */
    size_t frameCount() const;
    /** Stored color depth of each frame. */
    int depth() const;
    /** Decodes a frame in file order, preserving untouched pixels from its predecessors. */
    Error frame(size_t index, image::Image &out) const;

private:
    struct Data;
    std::unique_ptr<Data> _data;
};

} // namespace reluva::yahtzee
