// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/game/world.h"
#include "engines/tilepuzzle/render/art.h"
#include "graphics/draw.h"

namespace reluva::tilepuzzle {

/**
 * The part of a level shown in an area of the screen. Tiles at its edges
 * are drawn whole, so what's around it has to be drawn after it.
 */
struct View {
    Rect area;
    Point origin; // of the level's top left cell, in screen pixels

    /** The view of a level of that many cells with a point of it (in pixels) as near the middle as its edges allow. */
    static View around(const Rect &area, int width, int height, Point focus);
};

/** Where a mover is drawn, in pixels from the level's top left. */
Point placeOf(const Mover &mover);
/** The game as it stands; `clock` (in ticks) moves the water and the like. */
void drawWorld(Surface &out, const Art &art, const World &world, const View &view, int clock);
/**
 * The dark, over a dark level that's been drawn: all but what's near the player and what gives light is black.
 * The eyes of creatures are seen in it.
 */
void drawDark(Surface &out, const World &world, const View &view, int clock);
/** Another run's player, over the game: thin and pale. */
void drawGhost(Surface &out, const Art &art, const Mover &player, const View &view);
/**
 * All of a level as it stands, as large as it fits: its tiles, or with less
 * room half of each, or a plain colour for each cell. The player has a frame. Of a dark one
 * there's only what the player has seen, and the creatures they see now.
 */
void drawMap(Surface &out, const Art &art, const World &world, const Rect &area, int clock);
/** The colour of a cell that's too small to be more, where a thing goes before the ground. */
uint8_t mapColor(Ground ground, ThingKind thing);
/** A level as it's designed. */
void drawLevel(Surface &out, const Art &art, const Level &level, const View &view);
/** A piece of a level, as large as it fits, as drawMap has it. */
void drawPiece(Surface &out, const Art &art, const Level &piece, const Rect &area);

} // namespace reluva::tilepuzzle
