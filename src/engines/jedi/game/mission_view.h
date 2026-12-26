// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/formats/bitmap.h"
#include "engines/jedi/formats/palettes.h"
#include "engines/jedi/formats/settings.h"
#include "engines/jedi/game/automap.h"
#include "engines/jedi/game/in_between.h"
#include "engines/jedi/game/mission_words.h"
#include "engines/jedi/game/status_display.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/world/mission.h"
#include "engines/jedi/world/renderer.h"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace reluva::jedi {

/**
 * All that a mission shows: the level, the weapon in the player's hand, the
 * map, the status display and the messages, and the colours for them
 * (docs/engines/jedi/games/darkforces/systems/display.md).
 */
class MissionView {
public:
    /** @param size The screen's, which its pictures are made for. */
    Error open(const GameFiles &files, const ScreenSize &size = {});

    /** Starts on a mission, which has to outlive its pictures. */
    void begin(const Mission &mission, const GameSettings &settings, bool isSmooth = false);
    /** Takes on how large and how detailed the picture is to be, and how bright. */
    void set(const GameSettings &settings);
    /** Makes the picture of the frame just played, and tells the mission what was in sight. */
    void draw(Mission &mission, const Automap::Controls &controls);

    /**
     * Instead of draw(), for more pictures than the mission has frames, once
     * begin() was told so: takes on the frame just played, then draws as
     * often as is wanted.
     */
    ///@{
    void take(const Mission &mission, const Automap::Controls &controls);
    /** @param part How far from the frame before to that one, from 0 to 1. */
    void drawBetween(Mission &mission, double part);
    ///@}

    const Surface &picture() const { return _picture; }
    /** The palette for it. */
    const PartialPalette &colors() const { return _colors; }
    /** Whether it isn't the last one's. */
    bool hasNewColors() const { return _hasNewColors; }

    Automap &map() { return _map; }
    StatusDisplay &status() { return _status; }
    MissionWords &words() { return _words; }

private:
    /** A picture before the player's eyes, where it is on the screen, in the original's pixels. */
    struct InFront {
        const Picture *picture = nullptr; // for none
        Fixed x = 0;
        Fixed y = 0;
    };
    /** The weapon's pictures, and the mask as it's seen from within. */
    struct Worn {
        InFront weapon;
        InFront mask;
    };

    Worn wornOf(const Mission &mission) const;
    void drawWorn(const Worn &worn);
    /** What's over the level and the weapon. */
    void drawDisplays(const Mission &mission);
    void turnGreen(const Mission &mission);
    void writePlace(const Mission &mission);
    /** Flashes for what hurts or is found, and all green through the goggles (0x5d070). */
    void mixColors(const Mission &mission);

    std::vector<std::vector<Picture>> _weapons; // by Weapon's number, each as Weapon::picture counts them
    Picture _mask;
    std::optional<InBetween> _between; // for more pictures than frames
    Worn _wornBefore;
    Worn _worn;
    std::optional<SceneRenderer> _renderer;
    std::array<uint8_t, 64> _brighter{}; // what each strength of a channel is shown as
    Automap _map;
    StatusDisplay _status;
    MissionWords _words;
    ScreenSize _size;
    Surface _picture;
    PartialPalette _colors;
    bool _hasNewColors = false;
    bool _isGreen = false;
    int _unlikeGoggles = 0; // how many frames the colours have not been as the goggles are
};

} // namespace reluva::jedi
