// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/part2/show.h"
#include "engines/paganitzu/part2/state.h"
#include "engines/paganitzu/ui/part_stage.h"

#include <cstdint>
#include <functional>
#include <span>

namespace reluva::paganitzu::part2 {

/** Shows what only Part 2's play has. */
class Stage : public PartStage, public Show {
public:
    /** All must outlive it; for the seed, see PartStage. */
    Stage(Painter &painter, Console &console, const State &state, uint32_t seed);

    uint64_t tick() const override { return _console.tick(); }

    void alAppears() override;
    void alLeaves() override;
    void alVanishes(int cell) override;
    void alDies() override;
    void alWithstands() override { alStands(_state.al); }
    void wallBreaks(int cell) override;
    void cellsTurn(std::span<const int> cells) override;
    void leverMoves(int cell) override;
    void creaturesTurn() override { _flicker = !_flicker; }
    void burnerFlames(int cell, bool up) override;
    void burnerGoesOut(int cell) override;
    void amuletLies(int cell, bool soon) override;
    void creatureSetsOff(const Creature &creature, int from) override;
    void creatureArrives(const Creature &creature) override;
    void crawlerWriggles(const Creature &crawler) override;
    void message(ProgramText text) override;
    void hintFound(int room) override;
    void roomVanishes() override;
    void wallCloses(int cell) override;
    void wallsSlide() override;
    void alDreams(const std::function<bool()> &half) override;
    void wayOutMoves() override;

protected:
    void drawNumbers() override;
    void drawCell(int cell) override;
    void drawNewCell(int cell) override { PartStage::drawCell(cell); }
    int remainsTile() const override;
    bool isFlowing(int what) const override;

private:
    void drawAmulets();
    /** Six pictures of sparks in each of the cells at once. */
    void sparks(std::span<const int> cells, bool crackle);
    void drawTail(const Creature &crawler);

    Painter &_painter;
    Console &_console;
    const State &_state;
    bool _flicker = false; // between the two pictures of a flame, or of an amulet about to go off
    int _wriggles = 0;
};

} // namespace reluva::paganitzu::part2
