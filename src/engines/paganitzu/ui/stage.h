// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/show.h"
#include "engines/paganitzu/game/state.h"
#include "engines/paganitzu/render/painter.h"
#include "engines/paganitzu/ui/console.h"

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace reluva::paganitzu {

/**
 * Shows Part 1's play as the original does: each thing the rules have
 * happen is drawn and heard at once, and holds the game for as long as it
 * takes. All it's given must outlive it.
 */
class Stage : public Show {
public:
    /** @param seed For what's random only to look at: the gems' sparkling and drops of blood. */
    Stage(Painter &painter, Console &console, const State &state, uint32_t seed);

    /** Another game is the state now: how Al looked in the last one is forgotten. */
    void stateLoaded();
    /** An empty screen with the panel on it. */
    void openPanel();
    /** The whole room as it stands, and the numbers. */
    void redraw();
    /** One half step of the gems' sparkling, a new one of them starting if `another`. */
    void sparkle(bool another);
    /** What's drawn once at the end of each pass: room 1's arrow to the open way out. */
    void endPass();
    /** What still moves while Al is dead, but for creatures and water: one half step of it, and its ticks. */
    ///@{
    void lieDead();
    int deadHalfTicks() const { return _look.turnedToStone ? 1 : 2; }
    ///@}

    void sound(SoundEffect effect) override { _console.play(effect); }
    void panelChanged() override { _painter.numbers(_state); }
    void roomVanishes() override;
    void cellAppears(int cell) override;
    void roomWarmsUp() override;
    void alAppears() override;
    void cellChanged(int cell) override { _painter.cell(_state, cell); }
    void roomChanged() override { _painter.room(_state, _look); }
    void waterFlows(int first, int second) override;
    void alSetsOff(int from) override;
    void alArrives() override;
    void wallBreaks(int cell) override;
    void boulderMoves(int from, int to) override;
    void boulderSinks(int from, int to) override;
    void doorOpens() override;
    void padMovesAl(int from) override;
    void wigFlies(int cell) override;
    void alLooksBack() override;
    void alLeaves() override;
    void alVanishes(int cell) override { puff(cell); }
    void pointsWon(int points) override;
    void pointsLeft(int points) override;
    void pointsCounted() override;
    void lifeWon() override;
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
    void messagesEnd() override;
    void inscriptionFound(int number) override;
    void inscriptionRead() override;

private:
    struct Sparkle {
        int cell;
        int step = 0;
    };

    void puff(int cell);
    void crumble(int firstTile, int count);
    void alStands(int cell);
    void turnToStone();
    void bleed(int left, int width, int top, int rows, int drops);
    void slideRight(Rect wall, int steps, int right, int dragged = 0);
    void openMessage(int first, int last);

    Painter &_painter;
    Console &_console;
    const State &_state;
    std::mt19937 _random;
    AlsLook _look;
    int _creatureStep = 0;
    int _appeared = 0;             // cells of the room that's appearing
    bool _secondWaterTile = false; // of water's two, the next to show
    std::vector<Sparkle> _sparkles;
    int _boxFirst = 0; // the cells the last message was over
    int _boxLast = 0;
    int _smokeAt = 0; // where in Al's cell the smoke from what's left of him starts, and which way that moves
    int _smokeStep = 1;
};

} // namespace reluva::paganitzu
