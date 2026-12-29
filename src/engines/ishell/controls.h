// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "common/system.h"
#include "common/text.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace reluva::ishell {

/**
 * Every control The Crystal Key reads, for Game Controls
 * (docs/engines/ishell/games/crystalkey/systems/controls.md).
 */
std::vector<input::Action> playActions();

/**
 * The player's controls, as Game Controls binds them, turned into what a
 * title reads: the pointer, its button, characters typed, and a panorama's
 * zoom. Fed every event and, each turn, the controllers. A key bound to
 * none of the actions still types its character.
 */
class Controls {
public:
    /** With the bindings kept in the settings given, or the defaults where there are none; the screen's size. */
    Controls(const std::map<std::string, std::string> &settings, int width, int height);

    /** While a field is typed in, letters bound to actions only type. */
    void setTyping(bool on) { _typing = on; }
    /** What typed letters are given as: their bytes in the code page, as Windows typed them (Windows-1252 until told). */
    void setCodePage(text::CodePage codePage) { _codePage = codePage; }
    /** A key, text, mouse or focus event, as it comes. */
    void event(const Event &ev);
    /** The controllers' state now, `seconds` after the last; null for one not there. */
    void step(const std::array<const GamepadState *, 2> &pads, float seconds);

    /** The pointer's place on the screen. */
    ///@{
    int x() const { return int(_x); }
    int y() const { return int(_y); }
    ///@}
    /** The changes of the click since the last call, in order: whether pressed, or let go. */
    std::vector<bool> takeClicks();
    /** Characters typed since the last call. */
    std::string takeKeys();
    /** 1 while zooming in, -1 out, 0 neither. */
    int zoom() const;

private:
    void sample();

    input::Resolver _resolver;
    std::vector<std::string> _reserved;
    std::array<bool, 6> _held{};
    std::vector<bool> _clicks;
    std::string _keys;
    bool _typing = false;
    text::CodePage _codePage = text::CodePage::kWindows1252;
    int _width;
    int _height;
    float _x;
    float _y;
};

} // namespace reluva::ishell
