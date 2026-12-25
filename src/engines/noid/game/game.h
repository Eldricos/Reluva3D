// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game in play, a frame at a time (docs/engines/noid/systems/). Its
// parts are in files of their own: player.cpp, noids.cpp, and building.cpp
// for the doors, phones and keys.

#pragma once

#include "engines/noid/formats/picture.h"
#include "engines/noid/formats/program.h"
#include "engines/noid/game/command.h"
#include "engines/noid/game/figure.h"
#include "engines/noid/game/host.h"
#include "engines/noid/game/screens.h"
#include "engines/noid/game/status_bar.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::noid {

struct GameData;

/** The most Noids and rockets there can be at once. */
constexpr size_t kMostFigures = 20;

/** A game in play. It knows nothing of keys, clocks or windows, but by its Host. A copy goes its own way. */
class Game {
public:
    /** `data` has to outlast it. `seed` starts its random numbers. */
    Game(const GameData &data, uint32_t seed) : _data(data), _random(seed) {}

    /** Starts a new game: on the street, or to look at another floor, there. */
    void start(Host &host, int floor = kStreet);
    /** Lets a frame pass; false once the game is over. */
    bool step(Host &host);

    /** The screen as the player sees it, which its host may draw on. */
    ///@{
    const Picture &screen() const { return _screens.shown(); }
    Picture &screen() { return _screens.shown(); }
    ///@}
    /** The one generator of random numbers, for the fades too. */
    uint32_t &random() { return _random; }

    int floor() const { return _floor; }
    const Status &status() const { return _status; }
    const Figure &player() const { return _player; }
    const std::array<Noid, kMostFigures> &noids() const { return _noids; }
    /** What stands on the player's floor, as it is by now: keys taken are gone, and doors unlocked open. */
    const Floor &here() const { return _floors[size_t(_floor)]; }
    /** To put things where they're wanted: for the tests, and for looking at them. */
    ///@{
    Status &status() { return _status; }
    Figure &player() { return _player; }
    std::array<Noid, kMostFigures> &noids() { return _noids; }
    Floor &here() { return _floors[size_t(_floor)]; }
    ///@}

private:
    // A door by its place: the storey counts from 0.
    struct Doorway {
        bool passing = false; // a Noid is in it, this frame
        bool held = false;    // it's locked, but shown open for one
    };
    using Doorways = std::array<Doorway, kStoreys>;

    // An open trap door, and the floor under it.
    struct Hole {
        TrapDoor door;
        Picture under;
    };

    // How a phone is ringing (14 bytes from DS:7ade).
    struct Ringing {
        bool active = false;
        bool second = false; // which of its two rings it's at
        bool moved = true;   // whether it was last drawn ringing
        int count = 0;       // frames into a ring; below 0, before it
    };

    // The player's storey once a pizza is lost. Above and below the floor's own are 0 and -1.
    static constexpr int kLost = -5;

    bool indoors() const { return _floor != kStreet && _floor != kRoof; }
    int storeyY(int storey) const;

    // game.cpp
    void tick();
    void leaveFloor(Host &host);
    void enter(Host &host, bool another);
    void keep(Figure &figure) const;
    void lineUp(Figure &figure, bool level) const;
    void draw();
    void drawMarks();
    void showPossessions();
    void showBox(Host &host, const Picture &picture);
    void showBox(Host &host, const char *file);
    void showStep(Figure &figure) const;
    bool advance(Figure &figure) const;
    const Animation &stepsOf(const Figure &figure) const;
    const Sprite *spriteOf(const Figure &figure, int sprite) const;

    // player.cpp
    bool free() const;
    void chain();
    void obey(Host &host, Command command);
    void speedUp(int by);
    void turn(int facing);
    void leap(FigureAnimation animation, int facing);
    void use(Host &host);
    void useAvoider(Host &host);
    void move();
    void stopAtDoor();
    void stand();
    void animate(Host &host);
    void land();

    // noids.cpp
    Noid *findRoom(int most);
    void bringNoids();
    void clearNoids();
    void remove(Noid &noid);
    bool fire(const Noid &from);
    void act(Noid &noid);
    void pounce(Noid &noid);
    void hit(Noid &rocket);
    int overlap(const Figure &rocket);
    void move(Noid &noid);
    void stand(Noid &noid) const;
    void animate(Noid &noid);

    // building.cpp
    void drawDoors(Picture &screen, Picture &shown);
    void unlock();
    void layKeys();
    void takeKeys();
    void openTrapDoors();
    void closeTrapDoors();
    void drawHoles();
    void ring();
    bool answer(Host &host);
    Picture clue() const;
    void setOffBomb(Host &host, const Phone &phone, int rounds);

    const GameData &_data;
    uint32_t _random;
    Screens _screens;
    Status _status; // its score is the one shown, which climbs to the player's
    int _score = 0;
    int _untilSecond = 0; // frames
    int _code = 0;        // floor 29's access code
    int _floor = kStreet;
    int _highestFloor = 1;
    std::array<Floor, kFloors> _floors; // as they are by now

    Figure _player;
    bool _jumpNext = false; // straight out of the roll that's under way
    bool _rollNext = false; // the same out of a jump
    std::array<Noid, kMostFigures> _noids;

    Doorways _left; // by storey, from the bottom
    Doorways _right;
    int _lockPicture = 0; // which of its two the locked door shows next
    std::vector<Picture> _underKeys;
    std::vector<Hole> _holes;
    std::vector<Ringing> _ringing; // one for each of the floor's phones
};

} // namespace reluva::noid
