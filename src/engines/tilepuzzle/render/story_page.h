// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/formats/story.h"
#include "graphics/draw.h"

#include <cstddef>
#include <filesystem>
#include <vector>

namespace reluva::tilepuzzle {

/** Reads a PNG of at most 320 by 200, in the palette's colours; its see-through parts are black. */
Error loadPicture(const std::filesystem::path &file, Surface &out);

/** A line of a page as it's shown: a part of one of its lines, in bytes. */
struct StoryRow {
    size_t line = 0;
    size_t begin = 0;
    size_t end = 0;
};
/** The page's lines wrapped to the screen's width. */
std::vector<StoryRow> storyRows(const StoryPage &page);
/** How many rows a screen has room for; the page goes on to another when it has more. */
size_t storyRoom(bool picture);

/**
 * Draws one screen of a page: its picture, if it has one, and its rows from
 * `first` on, as many as there's room for.
 * @return Where the first of them is.
 */
Point drawStory(Surface &out, const StoryPage &page, const std::vector<StoryRow> &rows, size_t first,
                const Surface *picture);

} // namespace reluva::tilepuzzle
