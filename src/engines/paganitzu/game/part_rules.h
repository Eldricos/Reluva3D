// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/game/part_show.h"
#include "engines/paganitzu/game/part_state.h"

namespace reluva::paganitzu {

/** What came of a part of a pass. */
enum class Outcome {
    kGoesOn,
    kRoomStarts,  ///< A room has started; the pass is over.
    kDied,        ///< The pass is over.
    kMiddleScene, ///< Al has left a room, and startAfterScene() goes on after it.
    kWon,         ///< Al has left the last room.
};

/** What differs between the parts in what they do alike. */
struct PartNumbers {
    int al;       ///< What a cell holds as he comes to it,
    int alStands; ///< and as the creatures move.
    int lives;    ///< As a game starts.
    int boulder;
    int firstFlowing; ///< What a boulder sinks in: water or lava.
    int lastFlowing;
    bool lastCellFirst; ///< A room appears against the rooms file's order, and its lists are in that order too.
    int middleScene;    ///< The room that a scene is shown before; 0 for none.
    int firstCode;      ///< Of those the menu takes, room 1's; the others are as far from it in every part, but for
    int singleCode;     ///< the one that ends double points.
};

/**
 * What the parts' rules have alike: a room's start and end, Al's steps, the
 * score and lives, and the order of a pass (docs/engines/paganitzu/systems/).
 * Each half step changes a PartState and is told to a PartShow as it
 * happens. It knows nothing of time: whoever calls it waits between them.
 */
class PartRules {
public:
    PartRules(const PartRules &) = delete;
    PartRules &operator=(const PartRules &) = delete;
    virtual ~PartRules() = default;

    void startGame();
    void startRoom();
    /** Goes on with a saved game, just read into the state. */
    virtual void resume();

    /**
     * A pass: its start, its two halves, and what follows them.
     * @param step What Al's to do if he's not half way: kStepUp and the like, or 0.
     */
    ///@{
    void beginPass();
    Outcome firstHalf(int step);
    Outcome secondHalf(int step);
    Outcome endPass();
    ///@}
    /** Whether Al's in the middle of a step, which he'll end whatever he's told. */
    bool alIsHalfWay() const { return _halfWay; }
    /** What the part has a key for: in Part 2 Al puts an amulet down. False if he hasn't. */
    virtual bool useThing() { return false; }
    /** What follows the middle scene: the next room, in a program that has started again. */
    void startAfterScene();
    /** Two cells of the room's water or lava move on; as often as whoever plays likes. */
    void flow();
    /** Whether passes go on as before while Al is dead; else only deadHalf() does. */
    virtual bool playsOnDead() const { return false; }
    /** The creatures' half step while Al is dead. */
    void deadHalf();
    /** Al, dead or not, gives up a life and starts the room again; false when he has none left. */
    virtual bool startAgain();
    /**
     * A code typed in the menu.
     * @return kRoomStarts or kWon for a code that leads there; an unknown one does nothing.
     */
    Outcome enterCode(int code);

protected:
    /** All must outlive it. */
    PartRules(PartState &state, const Rooms &rooms, PartShow &show, const PartNumbers &numbers)
        : _state(state), _rooms(rooms), _show(show), _numbers(numbers) {}

    /** What a part does of its own, where the parts differ. */
    ///@{
    /** A new game starts. */
    virtual void prepareGame() {}
    /** The next room's cells are set, and nothing in them yet. */
    virtual void prepareRoom() = 0;
    /** One of the room's cells appears. */
    virtual void placeThing(int cell, int what) = 0;
    /** The whole room has, and Al hasn't. */
    virtual void warmUp() {}
    /** Al leaves the room for another. */
    virtual void leaveThingsBehind() {}
    /** The last room is behind him. */
    virtual void leaveLastRoom() {}
    /** Whether the way out stands open in a cell that holds this. */
    virtual bool isOpenDoor(int what) const { return what == thing::kOpenDoor; }
    /** Al's step leads to a cell with something in it, neither a boulder nor the open door. */
    virtual Outcome meet(int cell, int what) = 0;
    /**
     * Al's step leads against a boulder, which he may push.
     * @return Whether he goes on into its cell.
     */
    virtual bool pushBoulder(int from);
    /** Whether a creature is there, though the cell itself may be empty. */
    virtual bool hasCreature(int cell) const = 0;
    /** What becomes of the water or lava, and tells the show; only for a part whose boulders sink. */
    virtual void sinkBoulder(int /*from*/, int /*to*/) {}
    virtual Outcome creaturesTurn() = 0;
    virtual Outcome roomEvent() = 0;
    ///@}

    virtual Outcome alTurn(int step);
    /** Al's cell is closed to the creatures; in Parts 1 and 2 even once he's dead. */
    virtual void closeAlsCell();
    virtual void setOff();
    void finishStep();
    /**
     * Which way a creature that keeps to one side goes from its cell: to that
     * side, straight on, or to the other, the first of them that's floor.
     * @param way,side Steps, changed to those it goes on with.
     * @return False when none is.
     */
    bool findWay(int cell, int &way, int &side) const;
    void addGem(int cell);
    void addFlow(int cell);
    void takeGem();
    void takeKey();
    void hint(ProgramText text);

    /** Points as many times as a code makes them. */
    ///@{
    void addScore(int points);
    void countPoints(int points);
    ///@}
    void addLife();

    bool isUnkillable() const { return _unkillable; }
    bool isDouble() const { return _worth == 2; }
    /** Points as they are, a few at a time, into the score. */
    void count(int points);

    static constexpr int kLastRoom = 20;

private:
    Outcome leaveRoom();
    void add(int points);

    PartState &_state;
    const Rooms &_rooms;
    PartShow &_show;
    const PartNumbers &_numbers;
    bool _halfWay = false;
    bool _unkillable = false; // by a code
    int _worth = 1;           // 2 when a code doubles points
};

} // namespace reluva::paganitzu
