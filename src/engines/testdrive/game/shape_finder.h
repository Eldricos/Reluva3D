// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The shapes a screen is drawn with, by name.

#include "common/types.h"
#include "engines/testdrive/formats/pictures.h"
#include "engines/testdrive/game_data.h"

#include <string>

namespace reluva::testdrive {

/** A shape that moves over a picture, and the outline that goes before it. */
struct OutlinedShape {
    const Shape *shape = nullptr;
    const Shape *outline = nullptr;
};

/** Finds shapes by name, and remembers the first that isn't there. */
class ShapeFinder {
public:
    /** `data` has to outlive this and what it finds. */
    explicit ShapeFinder(const GameData &data) : _data(data) {}

    /** The shape, or an empty one if it isn't there. */
    const Shape *find(const std::string &file, const std::string &name);
    /** Fails if one wasn't there. */
    Error error() const { return _missing.empty() ? Error::success() : Error::fail(_missing); }

private:
    const GameData &_data;
    std::string _missing;
};

} // namespace reluva::testdrive
