// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/render/painter.h"
#include "engines/paganitzu/ui/console.h"
#include "graphics/draw.h"

namespace reluva::paganitzu {

/** Opens one of the game's boxes from its middle, ten pixels more on each side at a time (0986:2d7c). */
void openBox(Painter &painter, Console &console, Rect area, Painter::Edges edges);
/** With the part's own edges. */
inline void openBox(Painter &painter, Console &console, Rect area) {
    openBox(painter, console, area, painter.edges());
}

} // namespace reluva::paganitzu
