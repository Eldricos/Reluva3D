// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/director/formats/movie.h"
#include "engines/director/stage/pictures.h"

#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reluva::director {

/** What a channel shows that its frame doesn't say: how far a film loop is, or a film's picture. */
struct Moving {
    size_t loopFrame = 0; ///< from 0; past the loop's end it goes round
    const Surface *film = nullptr;
};

/** A sprite that couldn't be drawn, and the place it would have had. */
struct Undrawn {
    MemberRef what;
    std::string why;
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;
};

/** Draws a score's frames as Director does (docs/engines/director/systems/stage.md). */
class Painter {
public:
    /** Finds a member; `own` is the cast that a film loop's -1 stands for, null outside one. */
    using Find = std::function<Movie::Found(MemberRef what, const Cast *own)>;
    explicit Painter(Find find) : _find(std::move(find)) {}

    /**
     * Draws a frame's sprites over what is in `out` (kRGBA32).
     * @param moving One for each channel, or fewer.
     * @param own The cast, if the frame is a film loop's.
     * @return What it couldn't draw. What isn't in its cast is among them.
     */
    std::vector<Undrawn> paint(const Frame &frame, std::span<const Moving> moving, Surface &out,
                               const Cast *own = nullptr);

private:
    // Where a score's places are on the stage: a film loop's are moved, and stretched with its sprite.
    struct Placing {
        LoopArea from;
        LoopArea to;
    };
    struct Loop {
        Score score;
        LoopArea area;
        std::string problem;
    };
    void paintScore(const Frame &frame, std::span<const Moving> moving, const Cast *own, const Placing *placing,
                    int depth, Surface &out);
    void paintSprite(const Sprite &sprite, const Moving &moving, const Cast *own, const Placing *placing, int depth,
                     Surface &out);
    const Loop &loop(const Movie::Found &found);

    Find _find;
    Pictures _pictures;
    std::unordered_map<const Member *, Loop> _loops;
    std::vector<Undrawn> _undrawn;
};

} // namespace reluva::director
