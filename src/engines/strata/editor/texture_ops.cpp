// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/editor/texture_ops.h"

namespace reluva::strata::edit {

namespace {

// Whether a wall has a back side of its own: a wall inside one sector is
// drawn by its front from both sides.
bool hasBack(const Wall &w) {
    return w.twoSided() && w.front != w.back;
}

} // namespace

void pasteWall(Wall &to, const Wall &from, bool everything) {
    const auto unlessNone = [](int &part, int texture) {
        if (texture != kNone)
            part = texture;
    };
    const auto offsets = [](Side &side, const Side &like) {
        side.offsetX = like.offsetX;
        side.offsetY = like.offsetY;
    };
    const Side &f = from.frontSide;
    if (!to.twoSided()) {
        // The wall above or below an opening's gap, never its grate: a solid wall's middle is never see-through.
        unlessNone(to.frontSide.middle, !from.twoSided() ? f.middle : f.upper != kNone ? f.upper : f.lower);
        offsets(to.frontSide, f);
    } else if (!from.twoSided()) {
        // The opening's grate, if any, stays: a solid wall's texture isn't one.
        for (Side *side : {&to.frontSide, &to.backSide}) {
            unlessNone(side->upper, f.middle);
            unlessNone(side->lower, f.middle);
            offsets(*side, f);
        }
    } else {
        const bool inside = to.front == to.back; // its grate is all it shows: never taken away
        const auto side = [&](Side &s, const Side &like) {
            unlessNone(s.upper, like.upper);
            unlessNone(s.lower, like.lower);
            if (inside)
                unlessNone(s.middle, like.middle);
            else
                s.middle = like.middle;
            offsets(s, like);
        };
        side(to.frontSide, f);
        side(to.backSide, hasBack(from) ? from.backSide : f);
    }
    if (everything) {
        to.flags = from.flags;
        to.special = from.special;
        to.tag = from.tag;
    }
}

void pasteSector(Sector &to, const Sector &from, bool everything) {
    if (from.floorTex != kNone)
        to.floorTex = from.floorTex;
    if (from.ceilTex != kNone)
        to.ceilTex = from.ceilTex;
    if (!everything)
        return;
    to.floorZ = from.floorZ;
    to.ceilZ = from.ceilZ;
    to.light = from.light;
    to.lightFx = from.lightFx;
    to.damage = from.damage;
    to.flags = from.flags;
    to.tag = from.tag;
}

} // namespace reluva::strata::edit
