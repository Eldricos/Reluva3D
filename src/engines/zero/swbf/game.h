// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/events.h"
#include "common/types.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/swbf/battle_game.h"
#include "engines/zero/swbf/loading.h"
#include "engines/zero/swbf/network.h"
#include "engines/zero/swbf/shell.h"

#include <deque>
#include <functional>
#include <memory>
#include <random>

namespace reluva::zero::swbf {

/**
 * The game from its first screen on: its menus, the maps chosen there loaded
 * and fought one after another, and the menus again with how it went
 * (docs/engines/zero/games/swbf/systems/interface.md).
 */
class Game {
public:
    /** Everything given must outlive it. @param network Null to play alone only. */
    Game(gfx::Renderer3D &renderer, audio::Mixer &mixer, const Catalog &catalog, uint32_t seed,
         Network *network = nullptr);
    ~Game();
    Game(const Game &) = delete;
    Game &operator=(const Game &) = delete;

    /** Opens the menus. */
    Error start(ShellState state);
    /** What the player set in Game Controls; before start(). */
    void setBindings(const BindingSettings &bindings);
    void handle(const Event &event);
    /** Takes the controller's state, for as long as it was so; null without one. */
    void take(const GamepadState *pad, float seconds);
    void update(float seconds);
    Error draw();
    /** Goes from the menus to a battle, or back, once they're done. */
    Error goOn();

    /** Whether the player chose to leave it all. */
    bool isLeaving() const { return _shell->isLeaving(); }
    /** Whether the mouse turns the player's soldier. */
    bool turnsByMouse() const { return _battle && _battle->turnsByMouse(); }
    /** Whether the player is in a session, whose others don't wait. */
    bool isTogether() const { return _network && _network->session(); }
    /** The menus, or the screens over the battle. */
    ///@{
    Shell &shell() { return *_shell; }
    const Shell &shell() const { return *_shell; }
    ///@}
    /** The battle; null out of one. */
    ///@{
    BattleGame *battle() { return _battle.get(); }
    const BattleGame *battle() const { return _battle.get(); }
    ///@}
    /** Whether a map is being loaded, or the battle on it caught up with. */
    bool isLoading() const { return _loading != nullptr; }
    /** What's done to each battle before it begins, for tests. */
    void setPrepare(std::function<void(BattleGame &, const Mission &)> prepare) { _prepare = std::move(prepare); }

private:
    void pass(const Event &event);
    Error openMenus(ShellState state);
    void startLoading();
    void openLoading();
    Error startBattle();
    Error leaveBattle();
    Error goOnTogether();
    Error leaveSession();
    // The session that's being played in, or was until just now; null alone.
    Session *session() const { return _isTogether ? _network->session() : nullptr; }

    gfx::Renderer3D &_renderer;
    audio::Mixer &_mixer;
    const Catalog &_catalog;
    std::mt19937 _random;
    std::unique_ptr<Shell> _shell; // the menus', or a battle's
    std::unique_ptr<LoadingScreen> _loading;
    std::unique_ptr<BattleGame> _battle;
    Network *_network;
    bool _isTogether = false; // the battle, loading or being fought, is a session's
    uint8_t _number = 0;      // which of the session's
    BindingSettings _bindings;
    MenuControls _menuControls;
    std::deque<Mission> _missions; // the one played first, and those after it
    std::function<void(BattleGame &, const Mission &)> _prepare;
};

} // namespace reluva::zero::swbf
