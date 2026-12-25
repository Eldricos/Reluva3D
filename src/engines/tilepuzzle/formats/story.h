// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "common/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::tilepuzzle {

/** How many pages a story has at most. */
constexpr size_t kMostPages = 200;

/** A page of a story: a picture, text under it, or either alone. */
struct StoryPage {
    std::string picture;            // a PNG file of the game's; empty: none
    std::vector<std::string> lines; // as written, but for spaces they end in: each is wrapped where it's shown

    /** Whether there's nothing to see on it. */
    bool empty() const;
    /** Equal when both are. */
    bool operator==(const StoryPage &) const = default;
};

/** What's told before or after a level, or at the end of a game: docs/engines/tilepuzzle/formats/story.md. */
struct Story {
    std::string music;                   // as Pack::Entry's; empty: what's playing goes on
    std::vector<StoryPage> pages = {{}}; // at least one

    /** Whether there's nothing to see in it. */
    bool empty() const;
    /** Equal when their files would be. */
    bool operator==(const Story &) const = default;
};

/** Reads a story's file; an error says in which line. */
Error parseStory(std::string_view text, Story &out);
/** A story as its file has it. */
std::string writeStory(const Story &story);

} // namespace reluva::tilepuzzle
