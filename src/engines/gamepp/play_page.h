// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/engine.h"
#include "engines/gamepp/controls.h"
#include "engines/gamepp/native_game.h"

#include <filesystem>

namespace reluva::gamepp {

/** The game as the player sees it: its picture and sound, and their mouse and keyboard. */
class PlayPage {
public:
    /** @param system Outlives this. @param masterVolume On the Mixer's scale. */
    /** @param target Its saved game to go on with, if it names one. */
    PlayPage(System &system, const GameTarget &target);

    /** Until the player leaves. */
    Error run();

private:
    /** @return Whether to go on. */
    bool handle(const Event &event);
    /** Gives the game what the player's actions press, and moves the pointer that a controller pushes. */
    void act();
    void pushPointer(uint32_t milliseconds);

    System &_system;
    std::filesystem::path _folder;
    std::filesystem::path _saves;
    std::string _resume; ///< A saved game's id, or empty.
    int _masterVolume;   ///< On the Mixer's scale.
    GameFiles _files;
    NativeGame _game{_files};
    Controls _controls;
    NativeGame::Modifiers _with;     ///< The keys held that change what another does.
    std::array<float, 2> _pointer{}; ///< In the window's pixels.
    bool _turning = false;           ///< The right button is held, and the mouse by the window.
};

} // namespace reluva::gamepp
