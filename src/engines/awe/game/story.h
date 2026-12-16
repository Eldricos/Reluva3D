// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/awe/game/conditions.h"
#include "engines/awe/game/script.h"
#include "engines/awe/formats/tables.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The game's acts (motoe.exe's game object, 0x422580..0x423070): the
// rows of Text/acts.txt, and how an act starts: its PreLoad script, its
// location loaded once that has run, its Post Load script (which shows
// the first scene); its time of day, weather and the train's moving,
// taking effect when a scene is left; its Completion Conditions, checked
// whenever the main runner's queue runs dry, and its Event then. Timers
// tick here too. See docs/engines/awe/games/motoe/systems/acts.md.

namespace reluva::awe {

struct GameFlow;

/** A row of text/acts.txt: an act's scripts, place, conditions and state. */
struct ActRow {
    std::string act; // "01a"
    std::string preLoad;
    std::string location;
    std::string postLoad;
    std::string completion;
    std::string completion2; // Evil Under the Sun's two more (GameFlow::countedCompletion)
    std::string completion3;
    std::string event;
    std::string music;
    int time = 0;    // 1: night
    int weather = 0; // 1: snow, 2: blizzard
    int moving = 0;  // 1: the train is moving
    // And Then There Were None's: its characters (whose general dialogue
    // tables it loads); its rows have no place, the start script showing
    // the first scene.
    std::vector<std::string> characters;
};

/**
 * An act's name, as "act" takes it ("06a", "6A"): its number and letter
 * (A = 1), from the name without its last character and that character
 * (0x43e0a0, 0x43e0f0). False if it's shorter than two characters.
 * Without `letters` (GameFlow::actLetters), the number is the first two
 * characters' and the letter 1 ("2", "01B": euts.exe 0x43f4d0, 0x43f510);
 * false only if it's empty.
 */
bool parseActName(std::string_view s, int &major, int &minor, bool letters = true);
/** "%02d%c", lower case: "06a". */
std::string actName(int major, int minor);

/**
 * acts.txt's rows (0x423070): the cells' quotes taken off, Time of Day,
 * Weather and Train Moving read as the game reads them ("night", "snow"
 * or "blizzard", "yes", anywhere in the cell, ignoring case). With
 * `flow`'s countedCompletion, Evil Under the Sun's columns (0x423e50):
 * Music the seventh, then three Completion Conditions, no Train Moving or
 * Event; and of the rows naming one act ("01A", "01B") the first.
 */
std::vector<ActRow> readActs(const Table &table, const GameFlow *flow = nullptr);

/** The acts: which is on, its scripts run, its location loaded, the timers moved on. */
class Story {
public:
    /**
     * @param main The main runner: the act's scripts go there, and its
     *        onEmpty is taken to test the act's Completion Conditions.
     */
    Story(GameState &state, ScriptRunner &main);

    /** The acts' rows, with no act's row taken yet. */
    void setActs(std::vector<ActRow> acts) {
        _acts = std::move(acts);
        _row.reset();
    }
    /** The act's row, as it was read (or saved); null before the first. */
    const ActRow *row() const { return _row ? &*_row : nullptr; }
    /** The act's row in the tables; null if there's none. */
    const ActRow *find(const std::string &act) const {
        for (const ActRow &r : _acts)
            if (r.act == act)
                return &r;
        return nullptr;
    }
    /**
     * A saved game's act (0x422470): its row as saved (acts.txt isn't read
     * again), its location loaded through onLoadLocation, but neither
     * PreLoad nor Post Load run; done() once loaded.
     */
    void restore(const ActRow &row, const std::string &location);

    /**
     * "act [`<act>`]" (0x409eaa -> 0x422580): the act changes (or, with no
     * argument, starts again), its dialogue tables are loaded and, if
     * acts.txt has a row for it, its PreLoad is queued and its location
     * is loaded when the main runner is next idle.
     * @param start False: the row is taken but its PreLoad not run (And
     *        Then There Were None's "act `<act>` 0": 0x40b644).
     * @return False if there's no row (01A's Event, "act 01b": only the
     *         act changes, the last row stays).
     */
    bool startAct(std::string_view arg, bool start = true);
    /** Moves time on: timers, and the act's loading. */
    void update(float seconds);
    /** A scene is being left (0x423390): the act's time of day, weather and moving take effect. */
    void leavingScene();
    /** Whether an act's location is still to be loaded. */
    bool loading() const { return _loading; }

    // The act's dialogue tables are to be loaded (on every act change).
    std::function<void(const std::string &act)> onActTables;
    // The act's location is to be loaded (the scene left first:
    // leavingScene() has been called); `flush` when the scenes kept so far
    // are dropped (a new place: before act 04A and from 08A on). Post Load
    // runs once locationLoaded() is called (at once without a handler).
    std::function<void(const std::string &location, bool flush)> onLoadLocation;
    /** The location onLoadLocation asked for has loaded: Post Load runs, unless it's a saved game's. */
    void locationLoaded();
    /** The act's location, or the place of the scene shown since. */
    const std::string &location() const { return _location; }
    /**
     * A scene in another place is loaded (0x422640: its name up to the
     * '_' becomes the location, the last one kept as before): true if
     * the scenes kept so far are dropped, as for an act's location
     * (0x4229a5). The main menu is a place of its own, so a game left
     * for it starts again with its scenes as in their files.
     */
    bool sceneLocation(const std::string &location);
    /**
     * Evil Under the Sun's: how many of the act's Completion Conditions
     * don't hold yet (euts.exe 0x4251f0); -1 if it has none.
     */
    int conditionsLeft() const;
    /**
     * The act's Completion Conditions as conditionsLeft() takes them: each
     * clause, its leading spaces off, and whether it holds now.
     */
    std::vector<std::pair<std::string, bool>> conditions() const;

private:
    void runnerEmpty();
    void conditionsCounted(int left);

    GameState &_state;
    ScriptRunner &_main;
    std::vector<ActRow> _acts;
    std::optional<ActRow> _row; // the act's row, as it was read (or saved)
    bool _restoring = false;
    std::string _location;
    std::string _previousLocation;
    bool _loading = false;
    bool _waitingLoad = false;
    float _second = 0;
    int _fewestLeft = -1; // the fewest conditions left this act (euts.exe [0x499c68])
};

} // namespace reluva::awe
