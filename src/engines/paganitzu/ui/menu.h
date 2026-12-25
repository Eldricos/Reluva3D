// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/part_state.h"
#include "engines/paganitzu/game/save_slots.h"
#include "engines/paganitzu/render/painter.h"
#include "engines/paganitzu/ui/console.h"

#include <cstdint>
#include <optional>
#include <random>

namespace reluva::paganitzu {

/** What the player left the menu with. */
struct MenuChoice {
    enum class Kind {
        kGoOn,
        kLoaded, ///< A saved game is now the state.
        kNewGame,
        kQuit,
        kCode,
    };
    Kind kind = Kind::kGoOn;
    int code = 0; ///< As typed.
};

struct MenuTexts;

/**
 * A part's menu (docs/engines/paganitzu/systems/menu.md), over the room,
 * which it leaves to be drawn again. All it's given must outlive it.
 */
class Menu {
public:
    /** @param seed For which of its two pictures shows. */
    Menu(Painter &painter, Console &console, const SaveSlots &slots, PartState &state, uint32_t seed);

    MenuChoice run();
    /** Shows that the game is over, for a while or until a key. */
    void gameOver();

private:
    /** Some lines to point at one of. */
    struct List {
        int first;
        int last;
        int top; ///< What a line's number, eight pixels each, is added to.
    };
    enum class Answer { kFirst, kSecond, kNone };

    void openPage();
    void clear();
    std::optional<int> choose(List list, int item);
    Answer ask(int firstTile, int secondTile);
    Point writeFile(int slot, uint8_t color);
    void showFiles(int message);
    std::optional<int> chooseFile(int item, int message);
    void sayBeside(int message);
    void save();
    bool load();
    void help();
    std::optional<int> typeCode();

    Painter &_painter;
    Console &_console;
    const SaveSlots &_slots;
    PartState &_state;
    const MenuTexts &_texts;
    std::mt19937 _random;
};

} // namespace reluva::paganitzu
