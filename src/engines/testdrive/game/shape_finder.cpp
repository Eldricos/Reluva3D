// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/shape_finder.h"

namespace reluva::testdrive {

const Shape *ShapeFinder::find(const std::string &file, const std::string &name) {
    static const Shape kNothing;
    if (const Shape *shape = _data.shape(file, name))
        return shape;
    if (_missing.empty())
        _missing = file + " has no picture \"" + name + "\"";
    return &kNothing;
}

} // namespace reluva::testdrive
