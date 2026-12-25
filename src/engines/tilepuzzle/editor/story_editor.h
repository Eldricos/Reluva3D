// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "engines/tilepuzzle/editor/game_screen.h"
#include "engines/tilepuzzle/ui/screen.h"

#include <functional>
#include <memory>
#include <string>

namespace reluva::tilepuzzle {

/** Which story is written, and what it's called. */
struct StoryPlace {
    std::string name;                   // "Before level 3"
    std::string file;                   // the story's, there already or not
    std::string tune;                   // what's heard when it has none of its own
    std::function<Tale &(Pack &)> tale; // where it goes: nothing there means it has none yet
};

/**
 * Writes a story on its pages as players see them, twice the size. Each
 * change goes into Context::pack at once; a story with nothing in it is
 * taken off the game's list.
 */
std::unique_ptr<Screen> makeStoryEditor(const Story &story, StoryPlace place, const EditorCalls &calls);

} // namespace reluva::tilepuzzle
