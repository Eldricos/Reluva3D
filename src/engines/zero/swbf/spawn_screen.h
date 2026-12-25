// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/classes.h"
#include "engines/zero/battle/conquest.h"
#include "engines/zero/battle/fixtures.h"
#include "engines/zero/swbf/battle_hud.h"
#include "engines/zero/swbf/shell.h"

#include <string>
#include <vector>

namespace reluva::zero::swbf {

/** The model that shows a side: "com_icon_republic" (0x6d51cc); empty for none. */
std::string iconModelOf(Side side);

/**
 * Where a player chooses their side, class and command post: the game's own
 * screen, filled in as the program does
 * (docs/engines/zero/games/swbf/systems/hud.md).
 */
class SpawnScreen {
public:
    /** All must outlive it. @param file The map's. */
    SpawnScreen(Shell &shell, ClassBook &book, const Conquest &conquest, const Fixtures &fixtures,
                const MissionSetup &setup, const BattleNames &names, size_t file);

    /** Shows it. @param canSwitch Whether the player may choose their side. */
    void open(int team, bool canSwitch);
    void close();
    bool isOpen() const { return _open; }

    /** What the player did, with the map as it's drawn. */
    void handle(const Event &event, const BattleMap &map);
    /** Goes on: keeps a post that can be come from, and shows how long it takes. */
    void update();

    /** What's chosen. */
    ///@{
    int team() const { return _team; }
    int unit() const { return _unit; }
    int post() const { return _post; }
    ///@}
    /** Whether they're to come with the next soldiers. */
    bool isReady() const { return _ready; }

private:
    InterfaceObject *find(const std::string &path) const;
    void setText(const std::string &path, const std::u16string &text) const;
    void playFor(const char *what) const;
    void fill();
    void showUnits() const;
    void showPost() const;
    void chooseTeam(int team);
    void chooseUnit(int unit);
    void choosePost(int post);
    bool isOver(const std::string &path, float x, float y) const;

    Shell &_shell;
    ClassBook &_book;
    const Conquest &_conquest;
    const Fixtures &_fixtures;
    const MissionSetup &_setup;
    const BattleNames &_names;
    size_t _file;
    bool _open = false;
    bool _canSwitch = false;
    bool _ready = false;
    int _team = 1;
    int _unit = 0;
    int _post = -1;
};

} // namespace reluva::zero::swbf
