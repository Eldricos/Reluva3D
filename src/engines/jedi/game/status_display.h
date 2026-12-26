// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/formats/bitmap.h"
#include "engines/jedi/formats/font.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/screen.h"
#include "engines/jedi/world/mission.h"

#include <array>
#include <string_view>

namespace reluva::jedi {

/**
 * What the player has left, in the screen's two lower corners
 * (docs/engines/jedi/games/darkforces/systems/display.md#the-status-display).
 */
class StatusDisplay {
public:
    /** Its lamps are the palette's colours from here on. */
    static constexpr int kFirstLamp = 24;
    static constexpr int kLamps = 8;

    Error open(const GameFiles &files);

    /** Shows it or takes it away: at once, or a step a frame. */
    ///@{
    void show(bool shown);
    void slide(bool shown) { _isShown = shown; }
    ///@}
    bool isShown() const { return _isShown; }

    /** Draws it as it is in this frame. */
    /** Slides it, and takes on how things are, once for each frame of the mission. */
    void run(const Mission &mission);
    /** Draws it in the screen's corners. */
    void draw(const ScreenSize &size, Surface &screen) const;
    /** Its lamps' colours, of 6 bits a channel. */
    static std::array<Color, kLamps> lamps(const Mission &mission);

private:
    /** What a weapon uses, in the display's two places; -1 for nothing. */
    struct Ammunition {
        int first = -1;
        int second = -1;
    };
    static Ammunition ammunitionOf(const Mission &mission);

    /** What's written on it. */
    struct Shown {
        int shields = kNothing;
        int health = kNothing;
        int lives = kNothing;
        int first = kNothing;
        int second = kNothing;
        bool isCharged = false;
        bool hasLight = false;

        static constexpr int kNothing = -2;
    };
    /** Writes what has changed over what was there: see-through parts of it stay, as in the original. */
    void update(const Mission &mission);

    static void put(const Picture &picture, Picture &on, int x, int y);
    static void write(std::string_view text, const Font &font, Picture &on, int x, int y);
    static void putOnScreen(const Picture &picture, int scale, Surface &screen, int x, int y);

    Picture _left; // with what's written on them
    Picture _right;
    Picture _lightOn;
    Picture _lightOff;
    Font _ammunition;
    Font _charged; // the same while the super charge lasts
    Font _small;
    Font _health;
    Shown _shown;
    bool _isShown = true;
    int _step = 0; // of kSteps, away from where it's shown
};

} // namespace reluva::jedi
