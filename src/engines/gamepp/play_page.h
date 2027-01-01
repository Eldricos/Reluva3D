// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/gamepp/native_game.h"

#include <filesystem>

namespace reluva::gamepp {

/** The game as the player sees it: its picture and sound, and their mouse and keyboard. */
class PlayPage {
public:
    /** @param system Outlives this. @param masterVolume On the Mixer's scale. */
    PlayPage(System &system, std::filesystem::path game, std::filesystem::path saves, int masterVolume)
        : _system(system), _folder(std::move(game)), _saves(std::move(saves)), _masterVolume(masterVolume) {}

    /** Until the player leaves. */
    Error run();

private:
    /** @return Whether to go on. */
    bool handle(const Event &event);

    System &_system;
    std::filesystem::path _folder;
    std::filesystem::path _saves;
    int _masterVolume; ///< On the Mixer's scale.
    GameFiles _files;
    NativeGame _game{_files};
    bool _turning = false; ///< The right button is held, and the mouse by the window.
};

} // namespace reluva::gamepp
