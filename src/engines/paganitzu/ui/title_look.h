// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/draw.h"

#include <vector>

namespace reluva::paganitzu {

/** One of the story's pictures, and what's told over it. */
struct StoryPicture {
    const char *name;
    Point at;
    Rect onPage;    ///< What's left of the picture, on the screen, once there's text on it.
    Rect turned;    ///< What's drawn anew for each message, of the page the picture and text are on,
    Point turnedAt; ///< and where on the screen.
    std::vector<int> messages;
};

/** One picture of the gleam that runs over the part's name. */
struct GleamStep {
    const char *picture;
    Point at;
};

/** One of the pages on ordering that the picture of the cards is on. */
struct OrderPage {
    std::vector<int> messages;
    bool hasLastTitle; ///< The top line is the page's before.
};

/**
 * What the parts' title programs show, where they differ
 * (docs/engines/paganitzu/systems/title.md). Numbers are messages'.
 */
struct TitleLook {
    std::vector<StoryPicture> story;

    const char *title;
    int makers;
    std::vector<GleamStep> gleam;
    bool gleamRests; ///< Clears its star away after the last step, and starts again only now and then.

    const char *besideText; ///< What's beside the pages about the game and a new score.
    Point besideTextAt;     ///< Where it slides in to from the right,
    int besideTextMovesTo;  ///< and the x it goes on to from there.
    std::vector<int> about;
    int newScore;

    int cheats; ///< The first page on ordering, and the others.
    std::vector<OrderPage> order;
    int pressAKey;
};

/** The look of Part `part`, 1 or 2. */
const TitleLook &titleLook(int part);

} // namespace reluva::paganitzu
