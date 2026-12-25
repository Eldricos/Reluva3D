// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game in play, a frame at a time (docs/engines/noid/systems/player.md).
// So far the building is empty, and its doors all stand open.

#pragma once

#include "engines/noid/formats/picture.h"
#include "engines/noid/formats/program.h"
#include "engines/noid/game/command.h"
#include "engines/noid/game/status_bar.h"

#include <span>

namespace reluva::noid {

struct GameData;

/** The player's animations, by their row in the program's table: facing right; the one after faces left. */
enum PlayerAnimation {
    kStanding = 0,
    kRunning = 2,
    kWalking = 4,
    kJumping = 6,
    kRolling = 8,
    kKnockedDown = 10,
    kUnlocking = 16,
    kTurningAway = 18, ///< From a wall with nothing on it to use.
};

/** Someone in the building: where they are, and what they're doing (56 bytes from DS:78ac). */
struct Figure {
    int x = 0; ///< The sprite's left, and y its top.
    int y = 0;
    int vx = 0; ///< In pixels a frame, as vy.
    int vy = 0;
    int facing = 1; ///< 1 right, -1 left.
    int storey = 1; ///< 1 to 3 from the bottom.
    int animation = kStanding;
    int step = 0;   ///< In the animation, from 1.
    int sprite = 0; ///< What the step shows.
    int drop = 0;   ///< How far below the others' tops a lower sprite's is, so that all stand on the floor.
};

/** A game in play. It knows nothing of keys, clocks or windows. */
class Game {
public:
    /** `data` has to outlast it. */
    explicit Game(const GameData &data) : _data(data) {}

    /** Starts a new game: on the street, or to look at another floor, there. */
    void start(int floor = kStreet);

    /**
     * Lets a frame pass, with the keys that came since the last one. True
     * if the player came to another floor, whose picture is to fade in.
     */
    bool step(std::span<const Command> commands);

    /** The floor the player came to last, as it fades in: with nobody on it, and the score as it was. */
    const Picture &arrival() const { return _arrival; }
    /** The screen as it is now, or without the player. */
    Picture picture(bool withPlayer = true) const;

    int floor() const { return _floor; }
    const Status &status() const { return _status; }
    const Figure &player() const { return _player; }
    /** To put the player somewhere, or shut a door: for the tests, and for looking at things. */
    ///@{
    Figure &player() { return _player; }
    Doors &doors() { return _doors; }
    ///@}

private:
    bool indoors() const { return _floor != kStreet && _floor != kRoof; }
    bool free() const;
    void chain();
    void obey(Command command);
    void speedUp(int by);
    void turn(int facing);
    void leap(PlayerAnimation animation, int facing);
    void use();

    void move();
    void stopAtDoor();
    void stand();
    void animate();
    void showStep();

    void enter();
    Picture empty() const;
    void drawMarks(Picture &screen) const;

    const GameData &_data;
    int _floor = kStreet;
    int _highestFloor = 1;
    Doors _doors;
    Figure _player;
    Picture _arrival;
    Status _status; ///< Its score is the one shown, which climbs to the player's.
    int _score = 0;
    bool _jumpNext = false; ///< Straight out of the roll that's under way.
    bool _rollNext = false; ///< The same out of a jump.
};

} // namespace reluva::noid
