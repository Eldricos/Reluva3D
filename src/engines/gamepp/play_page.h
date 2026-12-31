// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/gamepp/native_game.h"

#include <filesystem>

namespace reluva::gamepp {

/** The game as the player sees it: its picture, and their mouse and keyboard. */
class PlayPage {
public:
    /** @param system Outlives this. */
    PlayPage(System &system, std::filesystem::path game, std::filesystem::path saves)
        : _system(system), _folder(std::move(game)), _saves(std::move(saves)) {}

    /** Until the player leaves; fails when they start a mission, which can't be played yet. */
    Error run();

private:
    /** @return Whether to go on. */
    bool handle(const Event &event);

    System &_system;
    std::filesystem::path _folder;
    std::filesystem::path _saves;
    GameFiles _files;
    NativeGame _game{_files};
};

} // namespace reluva::gamepp
