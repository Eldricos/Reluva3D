// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/part3/show.h"
#include "engines/paganitzu/part3/state.h"
#include "engines/paganitzu/ui/part_stage.h"

#include <cstdint>
#include <span>

namespace reluva::paganitzu::part3 {

/** Shows what only Part 3's play has. */
class Stage : public PartStage, public Show {
public:
    /** All must outlive it; for the seed, see PartStage. */
    Stage(Painter &painter, Console &console, const State &state, uint32_t seed);

    void stateLoaded() override;
    void linger(bool second) override;
    void sparkle(bool another) override;

    void alAppears() override;
    void alLeaves() override;
    void alVanishes(int cell) override;
    void alDies() override;
    void alShoved(int from) override;
    void alJumps(int from) override;
    void alFlickers() override { drawAl(); }
    void curseTurns() override;
    void ballTaken(int cell) override;
    void oozeGoes(int cell) override;
    void oneWayTurns(int cell) override;
    void oneWayShows(const OneWay &passage) override { drawCell(passage.cell); }
    void statueMoves(int from, int to) override;
    void statuesBreak(std::span<const int> cells) override;
    void doorMoves(int was) override;
    void flows(int first, int second) override;
    void creaturesTurn() override;
    void creatureSetsOff(const Creature &creature, int from) override;
    void creatureArrives(const Creature &creature) override;
    void wormWriggles(const Creature &worm) override;
    void shooterMoves(int cell) override;
    void shooterFires(int cell) override;
    void worldTurns() override;
    void worldSettles() override;
    void worldWon() override { _painter.showOtherTiles(false); }
    void message(ProgramText text) override;
    void message(int number) override;
    void messagesEnd() override;
    void wallsVanish(std::span<const int> cells) override;
    void oozeDrains() override;
    void doorHops(int from) override;
    void blocksMove(int step) override;

protected:
    void drawNumbers() override;
    void drawCell(int cell) override;
    void drawAl() override;
    int remainsTile() const override;
    bool isFlowing(int what) const override { return thing::isOoze(what); }
    bool vanishes() const override;
    ProgramText pointsTitle() const override;

private:
    void flicker();
    void drawBall();
    void drawTail(const Creature &worm);
    /** Waits so many seconds at most for a message to be read, while the statue in `cell`, if any, speaks it. */
    void waitForReader(int seconds, int cell = 0, int tile = 0, int otherTile = 0);

    Painter &_painter;
    Console &_console;
    const State &_state;
    int _shooterPicture = 1; // of five, back and forth
    int _shooterStep = 1;
    int _glint = 0; // the statue whose ball is lit; 0 for none
    int _wriggles = 0;
    bool _secondOozeTile = false;
};

} // namespace reluva::paganitzu::part3
