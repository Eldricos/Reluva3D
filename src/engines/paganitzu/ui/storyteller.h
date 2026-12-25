// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/ui/scene.h"

#include <array>
#include <string_view>

namespace reluva::paganitzu {

/**
 * What the parts tell their scenes and endings with: still pictures,
 * messages typed a letter at a time, and lightning
 * (docs/engines/paganitzu/systems/ending.md). The scene must outlive it.
 */
class Storyteller {
protected:
    explicit Storyteller(Scene &scene);

    /** Fades out to an empty screen; on CGA Parts 2 and 3 wipe theirs in lines, and Part 1's goes at once. */
    void clearAway();
    /** The next picture of the ending's library, alone on the screen. */
    void still(std::string_view picture, Point at);
    Surface load(std::string_view picture) const { return _scene.load(_scene.art().ending, picture); }

    void say(int message) { write(message, false); }
    void unsay(int message) { write(message, true); }
    /** Says it and waits. */
    void sayFor(int message, int seconds);
    /** The same, and takes it away. */
    void sayOnce(int message, int seconds);

    /** An `f` of the pattern is a flash, a `t` thunder, and anything else a tick's wait. */
    void lightning(std::string_view pattern);
    /** After two boxes to read, a third that asks whether to see it all again. */
    bool askAgain(std::array<int, 2> toRead, int question);

    static constexpr int kSeenMs = 17; ///< For what's gone at once in the original to be seen at all.

    Scene &_scene;
    Console &_console;
    Painter &_screen;

private:
    void write(int message, bool erases);
    void flash();
    void thunder();
};

} // namespace reluva::paganitzu
