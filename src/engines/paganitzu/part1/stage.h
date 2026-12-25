// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/part1/show.h"
#include "engines/paganitzu/part1/state.h"
#include "engines/paganitzu/ui/part_stage.h"

#include <cstdint>

namespace reluva::paganitzu::part1 {

/** Shows what only Part 1's play has. */
class Stage : public PartStage, public Show {
public:
    /** All must outlive it; for the seed, see PartStage. */
    Stage(Painter &painter, Console &console, const State &state, uint32_t seed);

    void stateLoaded() override;
    void endPass() override;
    void lieDead() override;
    int deadHalfTicks() const override { return _turnedToStone ? 1 : 2; }

    void roomWarmsUp() override;
    void alAppears() override;
    void wallBreaks(int cell) override;
    void boulderMoves(int from, int to) override;
    void boulderSinks(int from, int to) override;
    void padMovesAl(int from) override;
    void wigFlies(int cell) override;
    void alLooksBack() override;
    void alLeaves() override;
    void alVanishes(int cell) override { puff(cell); }
    void creaturesTurn() override;
    void spiderSetsOff(const Creature &spider, int from) override;
    void spiderArrives(const Creature &spider) override;
    void gemAppears(int cell) override;
    void snakeSways(int cell, bool looksRight) override;
    void snakeSpits(int cell, bool looksRight) override;
    void spearRises(int cell) override;
    void spearLiftsAl(int from) override;
    void alDies(Death death) override;
    void pipeBreaks() override;
    void wallCrushesAl() override;
    void wallsOpen() override;
    void message(int number) override;
    void message(ProgramText text) override;
    void messageInMiddle(int number) override;
    void inscriptionFound(int number) override;
    void inscriptionRead() override;

protected:
    void drawCell(int cell) override;
    int alsTile() const override;
    int remainsTile() const override;
    bool isFlowing(int what) const override;

private:
    /** A spear's shaft, in the rows from `top` to `bottom`. */
    void drawShaft(int cell, int top, int bottom);
    void puff(int cell);
    void crumble(int firstTile, int count);
    void turnToStone();
    void bleed(int left, int width, int top, int rows, int drops);
    void slideRight(Rect wall, int steps, int right, int dragged = 0);

    Painter &_painter;
    Console &_console;
    const State &_state;
    int _creatureStep = 0;
    bool _turnedToStone = false;
    int _smokeAt = 0; // where in Al's cell the smoke from what's left of him starts, and which way that moves
    int _smokeStep = 1;
};

} // namespace reluva::paganitzu::part1
