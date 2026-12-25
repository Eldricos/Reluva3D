// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** Where a story page's picture is drawn. */
enum class PicturePlace {
    kAbove, // over the text, in the middle
    kLeft,  // beside it, on the left
    kRight,
    kFull, // the whole screen behind it, the text in a window at the foot
};

/** One page of a game's story.txt or ending.txt, as the game shows it. */
struct StoryPage {
    std::string picture; // a PNG in the game's folder; empty for none
    PicturePlace place = PicturePlace::kAbove;
    std::string text; // its lines, each ending in a new line but the last

    /** Equal when every field is. */
    bool operator==(const StoryPage &) const = default;
};

/**
 * A story.txt or ending.txt split into its pages
 * (docs/engines/platformer/formats/game-ini.md#story-and-ending): a line
 * `[page]` starts a new one, and `[picture <file>]` starts one with a
 * picture, with `above`, `left`, `right` or `full` after it for where (it
 * is the page's own if nothing is on the page yet). Every other line is
 * text. A file without those lines is one page of its text, as it always was.
 * @param problems Where to say what's wrong with a line, as "line 3: ..."; null for nowhere.
 * @param starts Where to put the line each page begins on, from 1: its
 *        `[page]` or `[picture]` line, or the file's first; null for nowhere.
 */
std::vector<StoryPage> parseStory(std::string_view text, std::vector<std::string> *problems = nullptr,
                                  std::vector<int> *starts = nullptr);

} // namespace reluva::platformer
