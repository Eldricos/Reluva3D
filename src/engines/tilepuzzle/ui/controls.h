// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"
#include "common/system.h"
#include "engines/tilepuzzle/game/tiles.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/** The game's controls, for Game Controls and for Controls. */
std::vector<input::Action> gameActions();

/** What the player is doing with the game's controls, whatever they're bound to. The editor reads its keys itself. */
class Controls {
public:
    /** Takes the player's own bindings from the game's settings. */
    explicit Controls(const std::map<std::string, std::string> &settings);

    /** Takes each frame's events, then the controllers and `ticks` that have passed. */
    ///@{
    void beginFrame();
    void event(const Event &event);
    void endFrame(System &sys, int ticks);
    ///@}

    /** Whether it was pressed this frame: the menu, restart or select control. */
    ///@{
    bool menu() const { return _pressed.count("menu") != 0; }
    bool restart() const { return _pressed.count("restart") != 0; }
    bool select() const { return _pressed.count("select") != 0; }
    ///@}
    /** The way held, the last one pressed first; kNone if none is. */
    Direction held() const { return _held; }
    /** The way pressed this frame; kNone if none was. */
    Direction pressed() const { return _pressedWay; }
    /** As pressed(), and again and again while it's held: for menus. */
    Direction repeated() const { return _repeated; }

private:
    std::vector<input::Action> _actions;
    input::Resolver _resolver;
    input::ActionEdges _edges;
    std::set<std::string> _pressed;
    Direction _held = Direction::kNone;
    Direction _pressedWay = Direction::kNone;
    Direction _repeated = Direction::kNone;
    int _untilRepeat = 0;
};

} // namespace reluva::tilepuzzle
