// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/awe/formats/ac2.h"

#include <array>
#include <string>
#include <vector>

// Evil Under the Sun's puzzle screens: what each keeps while it's open.
// ScenePage's puzzle hooks run them (euts/puzzles.cpp). See
// docs/engines/awe/games/euts/systems/fingerboard.md.

namespace reluva::awe::euts {

/**
 * The Finger of Suspicion (euts.exe 0x40e100; the scene's PUZZ "finger"):
 * the suspects' cards in two piles, a dish whose finger spins to the
 * action to take with the one put in it, and a magnet that turns it.
 * Angles are in degrees, 0 pointing right, growing clockwise.
 */
struct FingerBoard {
    static constexpr int kCards = 21;

    std::array<const Ac2Record *, kCards> cards{}; ///< by the fixed order of names
    const Ac2Record *dish = nullptr;
    const Ac2Record *magnet = nullptr;     ///< magnet01, on the desk
    const Ac2Record *magnetHeld = nullptr; ///< magnet02, drawn while dragged
    std::array<std::vector<int>, 2> piles; ///< A (lower) and B (upper), the top last
    int onDish = -1;                       ///< the card in the dish, or -1
    int held = -1;                         ///< the card under the mouse, or -1
    int from = 0;                          ///< the pile the card last lifted came from
    float grabX = 0;                       ///< the mouse from the held thing's corner
    float grabY = 0;

    /** A card sliding to a pile or the dish, or the magnet back. */
    struct Move {
        int card = -1; ///< -1: nothing moving
        int to = 0;    ///< 0 pile A, 1 pile B, 2 the dish
        float fromX = 0;
        float fromY = 0;
        float toX = 0;
        float toY = 0;
        float t = 0;     ///< 1 at the start, down to 0
        float speed = 0; ///< t per second
        float turn = 0;  ///< degrees turned on arrival
    };
    Move move;

    int spin = 0;      ///< 0 still, 1 spinning, 2 pointing (a click takes the card back)
    float angle = 0;   ///< the finger's
    float target = 0;  ///< where this swing stops
    float steps = 0;   ///< whole degrees owed to the next one
    float speed = 0;   ///< degrees per second
    int swings = 0;    ///< left before the answer's
    int clockwise = 0; ///< 1: the angle grows
    int length = 0;    ///< this swing's degrees
    int done = 0;      ///< of them
    float fade = 0;    ///< 255 down to 0: the dish's card crossfading to its pile

    int magnetState = 0; ///< 0 on the desk, 1 held, 2 flying back
    Move magnetMove;
};

/**
 * The chemist's bench (euts.exe 0x407610; PUZZ "chemistry"): the scene's
 * scripts fill the tubes and run the tests; the puzzle keeps the tube
 * taken up, to be put to a chapter of the book.
 */
struct ChemistrySet {
    int tube = 0; ///< 1..10, 0 for none
};

/**
 * Poirot's telephone (euts.exe 0x434c50; PUZZ "phone"): the code dialled
 * a digit at a time, the dial's film turning for each right one.
 */
struct Phone {
    int right = 0;                   ///< digits right so far, 0..6
    bool turning = false;            ///< the dial's film playing: dialling waits
    const Ac2Record *dial = nullptr; ///< the scene's phonedial Bink
};

/**
 * The map in Poirot's flat (euts.exe 0x425fd0; PUZZ "map"): the
 * suspects' pins where each was at one of Timeline.txt's times, the
 * clock's hands at it, keys stepping it back or on.
 */
struct Timeline {
    static constexpr int kTimes = 21;
    static constexpr int kRows = 20;

    struct Row {
        std::string name;
        std::string condition; ///< the pin moves only while it holds
        std::array<float, kTimes> x{};
        std::array<float, kTimes> y{};
        const Ac2Record *pin = nullptr; ///< the scene's pin_<colour>, or null
        int card = 0;                   ///< 0 hidden, 1 growing, 2 shown, 3 shrinking
        float scale = 0;                ///< the card's, 0..0.5
    };
    std::vector<Row> rows;
    std::array<int, kTimes> hours{};
    std::array<int, kTimes> minutes{};
    int now = 0;       ///< the time shown, its column; tag map_time
    int target = 0;    ///< the time being wound to
    int selected = -1; ///< the row whose card shows
    float timer = 0;   ///< the winding's, 1 down to 0 over a second
    const Ac2Record *minuteHand = nullptr;
    const Ac2Record *hourHand = nullptr;
    const Ac2Record *leftKey = nullptr;
    const Ac2Record *rightKey = nullptr;
};

/**
 * The torn letter from the gardener's bin (euts.exe 0x43fff0; PUZZ
 * "letter"): its 35 pieces in a five by seven grid, put right by swapping
 * two at a time.
 */
struct Letter {
    static constexpr int kPieces = 35;

    std::array<const Ac2Record *, kPieces> pieces{}; ///< paper01..35
    std::array<int, kPieces> cell{};                 ///< the piece in each cell; tags tornletter_01..35
    int selected = -1;                               ///< the cell clicked first, or -1
    int other = -1;                                  ///< the cell it's swapping with
    float t = 0;                                     ///< the swap's, 1 down to 0 over 0.8 seconds
    bool solved = false;
};

/**
 * Linda's puzzle box (euts.exe 0x434e70; PUZZ "puzzlebox"): four rings
 * of the zodiac, each turned a sign a click, one way only.
 */
struct RingBox {
    static constexpr int kRings = 4;

    std::array<const Ac2Record *, kRings> rings{}; ///< ring01..04, the inner first
    std::array<int, kRings> pos{};                 ///< signs turned, 0..11; tags puzzlering0..3
    int turning = -1;                              ///< the ring turning, or -1
    float from = 0;                                ///< its turn's angles, in degrees
    float to = 0;
    float t = 0; ///< 1 down to 0 over half a second
    bool solved = false;
};

} // namespace reluva::awe::euts
