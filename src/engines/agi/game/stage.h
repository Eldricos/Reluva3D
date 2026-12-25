// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/agi/formats/save.h"
#include "engines/agi/formats/view.h"
#include "engines/agi/game/state.h"
#include "engines/agi/graphics/canvas.h"
#include "engines/agi/graphics/screen.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace reluva::agi {

/** How a figure's cels follow each other. */
enum class Cycling : uint8_t { kForward, kToLast, kToFirst, kBackward };

/** A figure: the player, or anything else that a room's scripts can move. */
struct Figure {
    uint8_t number = 0; ///< 0 is the player.
    /** Its left edge and its lowest row, in a picture's pixels; and where it was before its last step. */
    ///@{
    int x = 0;
    int y = 0;
    int lastX = 0;
    int lastY = 0;
    ///@}
    uint8_t view = 0;
    uint8_t loop = 0;
    uint8_t cel = 0;
    std::shared_ptr<const View> drawings; ///< Its view; null until it's given one.
    std::shared_ptr<const Cel> drawn;     ///< Its cel, and the one it had when it was last shown.
    std::shared_ptr<const Cel> lastDrawn;
    int width = 0; ///< Its cel's; kept from the last one while it has none.
    int height = 0;
    uint8_t priority = 0;
    uint8_t direction = 0; ///< 0 standing still; 1 up, and on clockwise to 8, up and left.
    Motion motion = Motion::kNormal;
    Cycling cycling = Cycling::kForward;
    uint8_t stepSize = 0;
    /** Cycles from one step, or cel, to the next, and how many are left. */
    ///@{
    uint8_t stepTime = 0;
    uint8_t stepsLeft = 0;
    uint8_t celTime = 0;
    uint8_t celsLeft = 0;
    ///@}
    uint16_t flags = 0; ///< Bits as in save.h.
    /**
     * What it was told, by a command that gives it something to do. As in
     * the original they share these bytes, so that one can spoil another's:
     * - end.of.loop, reverse.loop: the flag to set at the end.
     * - move.obj: x, y, the step size to go back to, the flag to set there.
     * - follow.ego: how near to come, the flag to set there, and how far
     *   it still goes another way, having been in something's way.
     * - wander: how many steps it still goes this way.
     */
    std::array<uint8_t, 4> told{};

    /** Whether it has every one of some flags. */
    bool has(uint16_t bits) const { return (flags & bits) == bits; }
};

/**
 * The picture and the figures on it: moves them, animates them, and draws
 * them (docs/engines/agi/games/mumg/systems/figures.md).
 *
 * Figures are of two kinds. Those being updated can move, and are drawn
 * again each cycle. Those that aren't (`stop.update`) are drawn under them,
 * and only when something makes the whole stage be drawn again.
 */
class Stage {
public:
    /** Moves the player by the state's variables, and shows itself on a screen. */
    Stage(State &state, Dice &dice, Screen &screen) : _state(state), _dice(dice), _screen(screen) {}

    /** Sets how many figures there are, the player with them. */
    void setFigures(size_t count);
    /** How many there are. */
    size_t figures() const { return _figures.size(); }
    /** A figure by its number; the game stops at one that isn't there. */
    Figure &figure(uint8_t number);

    /** Takes every figure off, for a new room. */
    void clear();
    /** Puts the player at the edge opposite the one they left the last room by. */
    void enter(uint8_t edgeLeft);

    /** The picture, with all that's drawn on it. */
    const Canvas &canvas() const { return _canvas; }
    /** Draws a picture; it's seen when it's shown. */
    void drawPicture(const Picture &picture);
    /** Shows the picture and all on it. */
    void showPicture();
    /** Makes a cel a part of the picture (`add.to.pic`). A priority of 0 is that of its row. */
    void addToPicture(const Cel &cel, int x, int y, uint8_t priority, uint8_t margin);
    /** Draws every figure again, though only to be seen where it's next shown, as the original does at each load. */
    void redraw();

    /** Sets the row that figures' feet stay under. */
    void setHorizon(int row) { _horizon = row; }
    /** Sets the block: a part of the picture that figures don't walk into, or out of; none for an empty one. */
    void setBlock(const Rect &block) { _block = block; }

    /** What the commands of these names do with a figure. */
    ///@{
    void animate(Figure &figure);
    void unanimateAll();
    void draw(Figure &figure);
    void erase(Figure &figure);
    void position(Figure &figure, int x, int y);
    void reposition(Figure &figure, int x, int y);
    void setView(Figure &figure, uint8_t number, const std::shared_ptr<const View> &view);
    void setLoop(Figure &figure, uint8_t loop);
    void setCel(Figure &figure, uint8_t cel);
    void setUpdated(Figure &figure, bool on);
    void forceUpdate();
    /** @param end Where to stop: kToLast or kToFirst. */
    void playLoop(Figure &figure, Cycling end, uint8_t doneFlag);
    /** @param step How far each step goes; 0 for as far as it already does. */
    void moveTo(Figure &figure, uint8_t x, uint8_t y, uint8_t step, uint8_t doneFlag);
    void follow(Figure &figure, uint8_t near, uint8_t doneFlag);
    void wander(Figure &figure);
    void stopMoving(Figure &figure);
    void startMoving(Figure &figure);
    ///@}
    /** How far apart two figures are, 0-254; 255 if either isn't drawn. */
    uint8_t distance(const Figure &a, const Figure &b) const;

    /** Chooses where each figure goes, before the scripts run. */
    void steer();
    /** Animates, moves and shows the figures, after them. */
    void step();

private:
    bool isPlayer(const Figure &figure) const { return figure.number == 0; }
    std::vector<Figure *> inOrder(uint16_t flags);
    void drawAll(Canvas &canvas, uint16_t flags);
    void drawUpdated();
    void show(const Rect &part);
    void show(Figure &figure);
    void showSteps(uint16_t flags);

    void chooseLoop(Figure &figure);
    void nextCel(Figure &figure);
    void move(Figure &figure);
    bool bumps(const Figure &figure) const;
    bool canStand(Figure &figure);
    bool isOnPicture(const Figure &figure) const;
    void findPlace(Figure &figure);

    void steerWanderer(Figure &figure);
    void steerFollower(Figure &figure);
    void steerToPlace(Figure &figure);
    void arrive(Figure &figure);
    void stopAtBlock(Figure &figure);

    State &_state;
    Dice &_dice;
    Screen &_screen;
    std::vector<Figure> _figures;
    Figure _nobody;  // for a number there's none of
    Canvas _picture; // as drawn, with what add.to.pic added
    Canvas _still;   // and the figures that aren't updated, as they were when last drawn
    Canvas _canvas;  // and those that are
    bool _shown = false;
    int _horizon = 0;
    Rect _block;
};

} // namespace reluva::agi
