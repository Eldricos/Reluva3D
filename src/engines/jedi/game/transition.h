// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::jedi {

/** The screen the game draws on. */
///@{
constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 200;
///@}

/** A palette's 256 colours, red, green and blue each of the VGA's 6 bits; the fades are worked out in them. */
using Colors = std::array<uint8_t, 768>;

/** Part of the screen, up to but not including `right` and `bottom`. */
struct Area {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

/** What the screen is to show. */
struct Picture {
    std::vector<uint8_t> pixels = std::vector<uint8_t>(size_t(kScreenWidth) * kScreenHeight);
    Colors colors{};
    std::vector<Area> drawn; // where, one after another; it may be past the screen's edges
};

/** What the screen shows. */
struct Screen {
    std::vector<uint8_t> pixels = std::vector<uint8_t>(size_t(kScreenWidth) * kScreenHeight);
    Colors colors{};
    /**
     * Where something was drawn that isn't on the screen yet. Without a cut
     * nothing else of a picture is brought there, so that what was there
     * before stays.
     */
    std::vector<Area> drawn;
    /**
     * What the original takes the screen to show. Without a cut it writes
     * only what is to differ from this, so that where it's wrong, too, what
     * was there before stays.
     */
    std::vector<uint8_t> assumed = std::vector<uint8_t>(size_t(kScreenWidth) * kScreenHeight);
    /** Whether it does so; not right after a cut that brings the picture whole. */
    bool compares = false;

    /** Adds to `drawn`, clipped to the screen, making one of areas that largely overlap. */
    void add(Area area);
};

/** How a new picture takes the place of the last one, by the numbers in a film's CUT. */
struct Cut {
    int picture = 0; // which part of it is shown at each step (transition.cpp)
    int colors = 0;  // how its colours come: 1 at once, 2 through black, 3 go to black, 4 from black, 5 blend

    explicit operator bool() const { return picture != 0 || colors != 0; }
};

/**
 * A picture taking the place of the last one, in steps
 * (docs/engines/jedi/games/darkforces/systems/cut-scenes.md).
 */
class Transition {
public:
    /** From the colours on the screen to a picture; without a cut, at once. Both have to outlive it. */
    Transition(const Colors &from, const Picture &to, Cut cut);

    bool done() const { return _step > _steps; }
    /** Takes a step on the screen. Whether its colours changed, for which the original waits for the display. */
    bool step(Screen &screen);

private:
    Colors colorsAt(int step) const;
    void showDrawn(Screen &screen) const;
    void showPart(Screen &screen) const;

    Colors _from;
    const Picture &_to;
    Cut _cut;
    int _steps = 0; // there is one more
    int _step = 0;
};

} // namespace reluva::jedi
