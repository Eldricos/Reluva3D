// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>

namespace reluva::keen {

/** The setting that shows the border, or leaves it out with "0". */
inline constexpr const char *kBorderSetting = "screen_border";

/**
 * A 4:3 monitor on a card in its 320 by 200 mode of 16 colours: the picture,
 * and the border round it that the card fills with one colour. A black border
 * isn't shown, and leaves its room to the picture.
 */
class Monitor {
public:
    static constexpr int kWidth = 320;
    static constexpr int kHeight = 200;
    /** How much border is shown: what a VGA leaves at the sides of its other modes, and as much above and below. */
    ///@{
    static constexpr int kSide = 8;
    static constexpr int kAbove = 6;
    ///@}

    /** @param settings The game's, as GameTarget::settings has them. */
    Monitor(System &system, const std::map<std::string, std::string> &settings);

    /** Sets the screen up, black. */
    Error start();

    /** The picture's row `y`, to be written to; seen from the next update(). */
    uint8_t *row(int y) { return _screen.row(y + (_wide ? kAbove : 0)) + (_wide ? kSide : 0); }
    /** Shows what has been written. */
    void update() { _sys.updateScreen(_screen); }
    /** What each of the 16 colours looks like, as the card's registers have it. */
    void setColors(std::span<const uint8_t> registers);

    /** The border's colour, as its own register has it. */
    ///@{
    void setBorder(uint8_t value);
    uint8_t border() const { return _border; }
    ///@}

private:
    void resize();
    void showColors();

    System &_sys;
    bool _showsBorder = true;
    bool _wide = false; // there's a border round the picture
    uint8_t _border = 0;
    std::array<uint8_t, 16> _registers = {};
    Surface _screen;
};

} // namespace reluva::keen
