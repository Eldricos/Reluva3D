// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/cursor.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/formats/texture.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::newworlds {

// The game's mouse cursors (docs/engines/newworlds/systems/interface.md#mouse-cursors): it hides the
// system's and draws its own, one picture at a time, colour-keyed, at the
// pointer less the picture's hotspot, over everything. The pictures are
// glblgui.cat's lbp/gui/*.lbp, in the theme's order (the same for every
// race). The game gives them to System::setMouseCursor (cursor()); the
// data viewer draws them into its frames.
enum class CursorKind {
    kPoint,
    kAttack,
    kMove,
    kBuild,
    kProtect,
    kDemolish,
    kPersonnel,
    kSelect,
    kNoPoint,
    kNoAttack,
    kNoMove,
    kNoBuild,
    kScan,
    kNoDemolish,
    kNoPersonnel,
};

class GameCursors {
public:
    // False if the archives have none of them.
    bool load(const Archives &archives);
    bool loaded() const { return _loaded; }
    // The kind's picture as the system's pointer (the pointer's own if the
    // archives lack it): its colour key see-through, the rest opaque, as
    // draw() draws it.
    const Cursor &cursor(CursorKind kind) const;
    // Drawn into the surface (RGBA32) at the pointer, what was under it
    // kept for restore().
    void draw(Surface &s, int x, int y, CursorKind kind);
    void restore(Surface &s);

private:
    struct Picture {
        Texture image;
        int hotX = 0;
        int hotY = 0;
        Cursor cursor;
    };
    std::array<Picture, 15> _pictures;
    bool _loaded = false;
    int _savedX = 0;
    int _savedY = 0;
    int _savedW = 0;
    int _savedH = 0;
    std::vector<uint8_t> _saved;
};

} // namespace reluva::newworlds
