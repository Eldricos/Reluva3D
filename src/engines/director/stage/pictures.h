// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/director/formats/movie.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::director {

/** A bitmap member as the stage draws it. */
struct Picture {
    Surface pixels; ///< in full colour
    /** The point that goes to a sprite's place, from the top left corner. */
    ///@{
    int registrationX = 0;
    int registrationY = 0;
    ///@}
    std::string problem; ///< why it can't be drawn; empty when it can

    /** For each pixel, whether it is white and joined to the picture's edge by white: what Matte clears. */
    const std::vector<uint8_t> &outside() const;

private:
    mutable std::vector<uint8_t> _outside; // made when first asked for
};

/** The pictures drawn lately, kept decoded. */
class Pictures {
public:
    /** The picture of a bitmap member, which stays valid until trim(). */
    const Picture &get(const Movie::Found &bitmap);
    /** Lets go of them all once they take too much room, but for those that set() gave. */
    void trim();
    /** Gives a member another picture, in full colour, for as long as this is there. */
    void set(const Movie::Found &bitmap, const Surface &pixels);

private:
    std::unordered_map<const Member *, Picture> _pictures;
    std::unordered_map<const Member *, Picture> _given;
    size_t _bytes = 0;
};

} // namespace reluva::director
