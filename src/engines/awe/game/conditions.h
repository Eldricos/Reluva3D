// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <functional>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engines/awe/game/name_list.h"

// The conditions the game's scenes and tables test: when a scene's object
// is shown ("moving >0"), which of an object's scripts runs ("act 04a,
// !tag micheladmonish"), which music plays. See docs/engines/awe/games/motoe/formats/ac2.md.
//
// The game's evaluator (motoe.exe 0x407ae0, a clause 0x407cb0):
//
//   condition := [prefix '(' condition ')'] clauses
//   clauses := clause ((',' | '|') clause)*
//   clause := ['!'] word [argument...]
//
// A part in brackets is worked out first and stands as "1" or "0" (what
// follows its ')' is dropped). Then, if a '|' is anywhere, any clause
// holding will do; else they must all hold.
//
// Words: act, action, beenhere/beenthere, cantalk, chapter, has, lastscene,
// location, master, moving, rand, scene, tag, talk, time, timer, use, used,
// wearing, weather; "1" holds; "0", debug, demo and words it doesn't know
// don't. "talk <name> <act> <code>" asks a conversation's progress: three
// letters (part, thread, line), whether the thread got past that line;
// two, whether it was heard to its end; one, whether the part was
// (0x439f60). A number argument may start with '<' or '>'; without either
// it must be equal. "tag <name> [n]" and "timer <name> [n]" compare a tag
// or timer (-99 if there's none; without a number, whether there is one);
// "tag <name> nouse" holds if it's there and no item is in hand.
// "beenhere"/"beenthere <scene|this> [act|ever]" ask whether a scene was
// visited in this act (or that act, or ever); "lastscene", "scene" and
// "location <name>" whether the scene left last, the scene or the
// location has the name in it. "has <item> [available]" whether the item
// is in the inventory (and not used up or given away: state 1 or 2);
// "has all passport|fingerprint" whether every passport or fingerprint
// card is; "used <item>" whether it's used up (state 4); "use <item>"
// whether it's the item in hand.

namespace reluva::awe {

/**
 * Where a conversation's thread got to (the story state's list at
 * +0x2b8, saved with the game): heard to its end, and the line it
 * stopped before (-1 none).
 */
struct TalkProgress {
    int status = 0;
    int nest = -1;
};

struct GameInfo;

/** The story as it stands: what the conditions test and the scripts change. */
struct GameState {
    const GameInfo *game = nullptr;    // its game's own condition words and verbs (games.h)
    std::string act;                   // "06a"; empty before the first
    std::map<std::string, int> values; // moving, weather, master...
    NameList<int> tags;                // story tags: numbers set by scripts ("tag name 1")
    /**
     * An item of the inventory (0x49881c, its list at +0x38), which holds
     * every item Poirot has, whatever its state, in the order taken; "take"
     * adds one each time, so there can be two of a name (the five water
     * glasses). Its state (+0x1620): 1 just taken, 2 in the bag, 3 in hand,
     * 4 used up (kept for "restore"), 5 a passport, 6 a fingerprint card, 7
     * taken away by "remove all"; its slot in the inventory window
     * (+0x1622, 16 to a page).
     */
    struct Item {
        std::string name;
        int state = 2;
        int slot = 0;
    };
    std::vector<Item> items;
    // The item in hand (the cursor), the page shown, and the item just
    // taken that blinks there (one at a time).
    std::string held;
    int itemPage = 0;
    std::string fresh;
    // Timers (story state +0x1c): seconds since "timer <name>", plus what
    // "time <n>" added. In order; a name may be there twice (the first
    // counts).
    std::vector<std::pair<std::string, int>> timers;
    // And Then There Were None's one timer instead (GameInfo::clock): the
    // seconds since "timer" (ac.exe [0x485f2c]).
    float clock = 0;
    // Text tags: "savedscene" ("Calais.1-4_1-2.02.ac2 -1 0"), and a tag
    // per scene visited, by its file name, holding the acts it was
    // visited in ("02a 06b"); each set again goes to the end (0x413740).
    NameList<std::string> texts;
    std::string scene;     // the scene shown, by its file name ("salon_01_06a.ac2")
    std::string lastScene; // the one before ("lastscene")
    // Conversations' progress, by talkKey(). Only lettered parts.
    // Each set again goes to the end (euts.exe 0x413ab0).
    NameList<TalkProgress> talks;
    // "talk <name> <act> <part>": whether every line of the part not
    // marked Optional was said (the dialogue's own test, 0x439e40).
    std::function<bool(const std::string &name, const std::string &act, int part)> partTold;
    // "action <word>": what the save or load screen allows (up, down...).
    std::function<bool(const std::string &word)> action;
    // "cantalk <name> <code> [options]": whether that "talk" would start
    // (the dialogue's dry run, 0x407f24).
    std::function<bool(const std::vector<std::string> &words)> canTalk;
    // "eventsleft": how many of the act's Completion Conditions don't
    // hold yet (Story::conditionsLeft).
    std::function<int()> eventsLeft;
    // "notevalid": whether an instruction in the notebook is shown and not
    // ticked (ScenePage::instructionsLeft).
    std::function<bool()> notesLeft;
    // "fosvalid": whether a row of the act's Finger of Suspicion table
    // holds (ScenePage::fingerHints).
    std::function<bool()> fingerHints;
    std::string location; // the location's folder ("calais.hall"), for "location"
    // Each clause tested and whether it held, for a tool that follows what
    // the game looks at (reluva-tool awe game-run -solve).
    std::function<void(std::string_view clause, bool holds)> onTest;

    /**
     * The first item of that name in one of `states` (any if empty), as
     * the game looks them up (0x41b9b0, 0x41ba20, 0x41c160); null if none.
     */
    ///@{
    Item *findItem(const std::string &name, std::initializer_list<int> states = {});
    const Item *findItem(const std::string &name, std::initializer_list<int> states = {}) const;
    ///@}
    /**
     * A number tag set by the story: in its place, or for a game that
     * sets them as its text tags (GameFlow::tagsToEnd) at the end.
     */
    void setTag(std::string_view name, int value);
    /** The first one's state: 0 if there's none ("has `<x>`"). */
    int itemState(const std::string &item) const;
    /** Whether one is in the bag or just taken (1, 2): "has `<x>` available". */
    bool itemAvailable(const std::string &item) const;
    /** The lowest slot no item in the bag, just taken or in hand has (0x41bfb0). */
    int freeSlot() const;
};

/**
 * The act as a scene's visit tag holds it: its name ("06a"), or with acts
 * by number alone (GameFlow::actLetters false) its two digits ("06", as
 * euts.exe 0x43f520 writes it).
 */
std::string visitAct(const GameState &state);

/** The key of a thread's progress in GameState::talks, the name and act as given. */
std::string talkKey(std::string_view name, std::string_view act, int part, int thread);

/**
 * Whether `condition` holds. An empty one does, and "1"; "0" never does.
 * "tag name" holds if the tag exists (whatever its value); with a number,
 * by its value (0x408557).
 */
bool testCondition(std::string_view condition, const GameState &state);

} // namespace reluva::awe
