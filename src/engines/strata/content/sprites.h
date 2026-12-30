// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/content/palette.h"
#include "engines/strata/render/renderer.h"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::strata {

/**
 * Which side of a thing at `thing` facing `facing` (radians) is seen
 * from `eye`: 1 its front, then each a step of 45 degrees round to its
 * left as the viewer goes (3 its left side, seen with it facing the
 * screen's left), 5 its back, to 8 its front right.
 */
int viewFrom(Vec2 thing, float facing, Vec2 eye);
/** The name of a frame's picture from `view`: "GRUNT_WALK1@3". */
std::string viewName(std::string_view frame, int view);

/**
 * Every picture of a thing, by frame name (things.h's states name them):
 * Strata's own, painted as it starts, replaced or added to by pictures in
 * a project's sprites/ folder. The player's weapons are frames too, drawn
 * over the view rather than in the world.
 */
class SpriteSet {
public:
    /** The built-in frames, painted for `palette`. */
    explicit SpriteSet(const Palette &palette);

    /**
     * Adds (or replaces built-in frames with) every PNG, TGA or BMP in
     * `dir`, each named after its file in upper case, standing on its
     * bottom row's centre. Pictures that can't be read are left out, each
     * with a line in `warnings`.
     */
    void loadFolder(const std::filesystem::path &dir, std::vector<std::string> &warnings);

    /** A frame by name, in any case: a warning picture if there's no such frame. */
    const SpriteFrame &get(std::string_view name) const;
    /**
     * A frame as seen from `view` (viewFrom()): its own picture of that
     * side, `name@view`; or else the opposite side's mirrored, `flip`
     * set; or else the frame itself, the same from every side.
     */
    const SpriteFrame &view(std::string_view name, int view, bool &flip) const;
    /** Whether there's a frame of this name. */
    bool has(std::string_view name) const;
    /** The names of every frame, sorted. */
    std::vector<std::string> names() const;

private:
    void add(const std::string &name, SpriteFrame frame);

    const Palette &_palette;
    std::map<std::string, SpriteFrame, std::less<>> _frames;
    SpriteFrame _missing;
};

} // namespace reluva::strata
