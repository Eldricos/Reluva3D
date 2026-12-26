// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::jedi {

/**
 * What the player has set in the game (JEDI.CFG;
 * docs/engines/jedi/games/darkforces/formats/jedi-cfg.md). As made, it's
 * what the game starts with where there's no file.
 */
struct GameSettings {
    static constexpr size_t kFileSize = 258;
    /** The most each can be; the least is 0. */
    ///@{
    static constexpr int kMaxVolume = 127;
    static constexpr int kMaxScreenSize = 9;
    static constexpr int kMaxGraphicDetail = 2;
    static constexpr int kMaxShipDetail = 3;
    static constexpr int kMaxGamma = 4;
    static constexpr int kMaxMouseSensitivity = 9;
    ///@}

    int screenSize = 4;    // 0 the largest
    int graphicDetail = 0; // 0 the most
    int shipDetail = 0;    // 0 the most
    int gamma = 0;
    int mouseSensitivity = 5; // 0 without the mouse
    bool joystick = false;
    bool statusDisplay = true;
    bool headMoves = true;      // the view, up and down with each step
    bool mountsWeapons = false; // another by itself when one is empty
    bool superShield = false;
    int soundVolume = kMaxVolume;
    int musicVolume = 100;
    int cutSceneSoundVolume = kMaxVolume;
    int cutSceneMusicVolume = kMaxVolume;

    /** The file it came from, for the rest of what's in it: the keys, and what the installer sets. */
    std::array<uint8_t, kFileSize> file = defaultFile();

    /** The file's bytes, with the settings in their places. */
    std::vector<uint8_t> encode() const;

private:
    static std::array<uint8_t, kFileSize> defaultFile();
};

/** A JEDI.CFG; a number past its range is taken as the nearest in it. */
Error parseSettings(const std::vector<uint8_t> &data, GameSettings &out);

} // namespace reluva::jedi
