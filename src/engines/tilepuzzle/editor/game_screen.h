// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <functional>
#include <memory>
#include <string>

namespace reluva::tilepuzzle {

/** What the editor does for the screens over it. */
struct EditorCalls {
    /** Shows a level, by its place in the list. */
    std::function<void(Context &, size_t)> open;
    /** Saves the game, and says how that went. */
    std::function<std::string(Context &)> save;
    /** Whether something of the game isn't saved. */
    std::function<bool(const Context &)> unsaved;
    /** The game as its files have it. */
    std::function<const Pack &()> saved;
    /** Reads the stories again that couldn't be: they may have been put right by now. */
    std::function<void(Context &)> reread;
    /** A level has been taken off the list, by its file: another may get that name, and has nothing of it. */
    std::function<void(const std::string &)> takenOff;
};

/**
 * The whole game in the editor: its title, its chapters, their levels and its
 * stories, to add, change, move and take away. Every change is made in Context::pack at once.
 * @param level The one that's open, to go back to.
 */
std::unique_ptr<Screen> makeGameScreen(size_t level, EditorCalls calls);

} // namespace reluva::tilepuzzle
