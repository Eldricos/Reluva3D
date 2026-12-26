// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/world/mission.h"

#include <vector>

namespace reluva::jedi {

/**
 * The map that's drawn over the mission: what the player has seen of the
 * level, a layer at a time
 * (docs/engines/jedi/games/darkforces/systems/display.md#the-map).
 */
class Automap {
public:
    /** What the player's keys do to it, for as long as each is held. */
    struct Controls {
        /** Whether the arrows are the map's, which then doesn't follow the player till they move. */
        bool isLoose = false;
        bool up = false;
        bool down = false;
        bool left = false;
        bool right = false;
        bool zoomIn = false;
        bool zoomOut = false;
        /** Twice as fast, or half. */
        ///@{
        bool run = false;
        bool slow = false;
        ///@}
    };

    /** Forgets the last mission's level; how the map was looked at stays. */
    void begin(const Mission &mission);

    bool isShown() const { return _isShown; }
    /** Shows it, from where the player is, or takes it away. */
    void toggle(const Mission &mission);
    /** Goes some layers up or down. @return The message that says which it is, in TEXT.MSG. */
    int changeLayer(int by);
    /** Shows all layers at once, or one again. @return The message that says so. */
    int toggleLayers();
    int layer() const { return _layer; }
    bool showsAllLayers() const { return _showsAll; }
    Level::Vertex middle() const { return {_middle.x, _middle.y}; }

    /** How the data pad's buttons and keys change it, a step to each press (0x1c2b3). */
    ///@{
    /** Goes to where the player is. */
    void goTo(const Mission &mission);
    /** Moves it by steps to the right and up. */
    void shift(int right, int up);
    void zoom(bool in);
    ///@}

    /** One frame's turn, whether it's shown or not. @param seen The walls drawn. */
    void run(const Mission &mission, const Controls &controls, const std::vector<WallPlace> &seen);
    /** Draws it, if it's shown, on a screen of the frame's size. */
    void draw(const Mission &mission, const Frame &frame, Surface &screen) const;
    /** Draws it on a picture of its own, all of which it has. */
    void drawAlone(const Mission &mission, Surface &picture) const;

private:
    struct Point {
        Fixed x = 0;
        Fixed y = 0;
    };
    /** The most that's shown, as places in the level or as pixels. */
    struct Bounds {
        Point least;
        Point most;
    };

    /** What it's drawn on. */
    struct Paper {
        Surface &picture;
        Bounds within; // the first and the last pixels it may have
        Point middle;
        Fixed cutRow;  // the row its middle is taken to be on when lines are cut
        int scale = 1; // how large each of its dots is
    };

    void drawOn(const Paper &paper, const Mission &mission) const;
    /** A place in the level as pixels (0x1d555). */
    Point onPaper(const Paper &paper, Point place) const;
    Bounds shownPart(const Paper &paper) const;
    void drawWalls(const Paper &paper, const Mission &mission) const;
    void drawObject(const Paper &paper, const SceneObject &object) const;
    void drawPlayer(const Paper &paper, const Mission &mission) const;
    static uint8_t colorOf(const Mission &mission, const WallPlace &place);
    static bool cut(Point &a, Point &b, const Bounds &to, bool isWhole);
    static void drawLine(const Paper &paper, Point a, Point b, uint8_t color);
    static void drawCircle(const Paper &paper, Point middle, Fixed radius, uint8_t color);
    static void drawDot(const Paper &paper, Point at, uint8_t color);
    static void drawLargeDot(const Paper &paper, int x, int y, uint8_t color);

    std::vector<std::vector<bool>> _seen; // by sector, its walls
    bool _isShown = false;
    bool _follows = true;
    bool _showsAll = false;
    Fixed _scale = 0xc000; // pixels to a unit of the level
    Point _middle;
    int _layer = 0;
    int _leastLayer = 0;
    int _mostLayer = 0;
    int _playersLayer = 0;
    Point _playerAt; // when they last moved
};

} // namespace reluva::jedi
