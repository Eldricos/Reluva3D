// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/part_show.h"
#include "engines/paganitzu/game/part_state.h"
#include "engines/paganitzu/render/painter.h"
#include "engines/paganitzu/ui/console.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <span>
#include <vector>

namespace reluva::paganitzu {

/** Al's room tiles, the same in every part: to the right; then half way, and both to the left. */
constexpr int kAlTile = 0;

/** What differs between the parts in how they draw alike: numbers of room tiles, but for `gem`. */
struct PartLook {
    int part;
    PanelLook panel;
    int gem; ///< What a gem is in the room.
    int floor;
    int door;
    int glow; ///< Over each cell as the room gives way to the next.
    int boulder;
    int sunkBoulder;
    std::span<const int> sparkle; ///< A gem's, a half step each.
    int flows;                    ///< How often its water or lava flows in the second half of a pass,
    bool flowsInBothHalves;       ///< and in the first,
    bool flowsWhenDead;           ///< and whether it still does, once a half, as Al lies dead.
};

/**
 * Shows what the parts' play has alike as the originals do: each thing the
 * rules have happen is drawn and heard at once, and holds the game for as
 * long as it takes.
 */
class PartStage : public virtual PartShow {
public:
    PartStage(const PartStage &) = delete;
    PartStage &operator=(const PartStage &) = delete;

    /** Another game is the state now: how things looked in the last one is forgotten. */
    virtual void stateLoaded();
    /** An empty screen with the panel on it. */
    void openPanel();
    /** The whole room as it stands, and the numbers. */
    void redraw();
    /** One half step of the gems' sparkling, a new one of them starting if `another`. */
    virtual void sparkle(bool another);
    /** What's drawn a tick into each half step, as the player sees where everything has come to. */
    virtual void linger(bool /*second*/) {}
    /** What's drawn once at the end of each pass. */
    virtual void endPass() {}
    /** The box that says the game is paused, until a key is pressed. */
    void pause();
    /** What still moves while Al is dead and no pass is played, but for creatures and water: one half step. */
    virtual void lieDead() {}
    const PartLook &look() const { return _look; }
    /** How long that half step is, in ticks. */
    virtual int deadHalfTicks() const { return 2; }

    void sound(SoundEffect effect) override { _console.play(effect); }
    void panelChanged() override { drawNumbers(); }
    void roomVanishes() override;
    void cellAppears(int cell) override;
    void roomChanged() override { drawRoom(); }
    void flows(int first, int second) override;
    void alSetsOff(int from) override;
    void alArrives() override;
    void boulderMoves(int from, int to) override;
    void boulderSinks(int from, int to) override;
    void doorOpens() override;
    void pointsWon(int points) override;
    void pointsLeft(int points) override;
    void pointsCounted() override;
    void lifeWon() override;
    void messagesEnd() override;

protected:
    /**
     * All must outlive it.
     * @param seed For what's random only to look at, the gems' sparkling the first of it.
     */
    PartStage(Painter &painter, Console &console, const PartState &state, const PartLook &look, uint32_t seed);

    virtual void drawNumbers();
    /** The bonus isn't drawn again before it changes. */
    void leaveBonusOut() { _bonusLeftOut = _state.bonus; }
    /** A cell as it stands; not Al, whom the state's cells don't show. */
    virtual void drawCell(int cell);
    /** One that appears as the room starts, before the state has what's in it. */
    virtual void drawNewCell(int cell) { drawCell(cell); }
    /** The first of the four tiles Al is drawn with. */
    virtual int alsTile() const { return kAlTile; }
    /** What's left of Al once he's dead. */
    virtual int remainsTile() const = 0;
    /** Whether the last room gives way to the next as every room does. */
    virtual bool vanishes() const { return true; }
    /** What's written over the points of a room left behind. */
    virtual ProgramText pointsTitle() const { return ProgramText::kBonusPoints; }
    virtual bool isFlowing(int what) const = 0;

    void drawCells(int first, int last);
    virtual void drawAl();
    void drawRoom();
    void alStands(int cell);
    /** A tile half way: short of the cell by nearly half, the way the step comes from. */
    void drawHalfWay(int tile, int cell, int step);
    /** Clears what drawHalfWay() left short of the cell, if it's floor there. */
    void clearHalfWay(int cell, int step);
    /** A message's box over the cells from one corner to the other. */
    void openMessage(int first, int last) { openMessage(first, last, Painter::areaOf(first, last)); }
    /** The same for a box that isn't quite those cells. */
    void openMessage(int first, int last, Rect box);

    Painter &painter() const { return _painter; }
    Console &console() const { return _console; }
    std::mt19937 &generator() { return _random; }
    void setHalfWay(bool on) { _alIsHalfWay = on; }

private:
    struct Sparkle {
        int cell;
        int step = 0;
    };

    Painter &_painter;
    Console &_console;
    const PartState &_state;
    const PartLook &_look;
    std::mt19937 _random;
    bool _alIsHalfWay = false;
    std::optional<int> _bonusLeftOut;
    int _appeared = 0;            // cells of the room that's appearing
    bool _secondFlowTile = false; // of water's or lava's two, the last shown
    std::vector<Sparkle> _sparkles;
    int _boxFirst = 0; // the cells the last message was over
    int _boxLast = 0;
};

} // namespace reluva::paganitzu
