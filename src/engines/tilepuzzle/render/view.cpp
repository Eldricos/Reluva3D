// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/render/view.h"

#include <algorithm>

namespace reluva::tilepuzzle {

namespace {

// Where the level starts along one axis: centred if it's smaller than the area.
int originAlong(int from, int room, int size, int focus) {
    if (size <= room)
        return from + (room - size) / 2;
    return from - std::clamp(focus - room / 2, 0, size - room);
}

template<typename DrawCell>
void eachCell(const View &view, int width, int height, const DrawCell &drawCell) {
    const int firstX = std::max(0, (view.area.left - view.origin.x) / kTileSize);
    const int firstY = std::max(0, (view.area.top - view.origin.y) / kTileSize);
    for (int y = firstY; y < height && view.origin.y + y * kTileSize < view.area.bottom; ++y)
        for (int x = firstX; x < width && view.origin.x + x * kTileSize < view.area.right; ++x)
            drawCell(x, y, view.origin.x + x * kTileSize, view.origin.y + y * kTileSize);
}

// Two pictures in turn, each for `ticks`.
bool second(int clock, int ticks) {
    return clock / ticks % 2 != 0;
}

void drawGround(Surface &out, const Art &art, const World &world, int x, int y, int px, int py, int clock) {
    const Ground g = world.ground(x, y);
    if (const Direction way = rollerDirection(g); way != Direction::kNone) {
        art.drawRolling(out, way, clock / 6 % 8, px, py);
        return;
    }
    Tile tile = Art::groundTile(g);
    if (g == Ground::kWater && second(clock, 40))
        tile = Tile::kWater2;
    else if (g == Ground::kTorch && second(clock + x * 5, 12))
        tile = Tile::kTorch2;
    else if (g == Ground::kGateShut || g == Ground::kGateOpen)
        tile = world.gateOpen(x, y) ? Tile::kGateOpen : Tile::kGateShut;
    else if (isBurrow(g))
        tile = world.gateOpen(x, y) ? Tile::kBurrowOpen : Tile::kBurrowShut;
    else if (g == Ground::kPlate && world.pressed(x, y))
        tile = Tile::kPlateDown;
    else if (g == Ground::kTeleporter && second(clock, 15))
        tile = Tile::kTeleporter2;
    else if (g == Ground::kExit && world.exitOpen())
        tile = Tile::kExitOpen;
    if (isLinked(g))
        art.drawLinked(out, tile, world.linkColor(x, y), px, py);
    else if (doorColor(g) >= 0)
        art.drawKeyed(out, tile, doorColor(g), px, py);
    else
        art.draw(out, tile, px, py);
}

Tile playerTile(const Mover &p) {
    // A foot forward for the first half of each step, the other every second cell.
    const bool stride = p.left > p.total / 2;
    const bool other = p.facing == Direction::kLeft || p.facing == Direction::kRight ? stride : ((p.x + p.y) % 2) != 0;
    Tile first = Tile::kPlayerDown1;
    if (p.facing == Direction::kUp)
        first = Tile::kPlayerUp1;
    else if (p.facing == Direction::kRight)
        first = Tile::kPlayerRight1;
    else if (p.facing == Direction::kLeft)
        first = Tile::kPlayerLeft1;
    return Tile(int(first) + (other ? 1 : 0));
}

} // namespace

View View::around(const Rect &area, int width, int height, Point focus) {
    return {area,
            {originAlong(area.left, area.width(), width * kTileSize, focus.x),
             originAlong(area.top, area.height(), height * kTileSize, focus.y)}};
}

Point placeOf(const Mover &mover) {
    const auto along = [&mover](int from, int to) {
        return to * kTileSize - (to - from) * kTileSize * mover.left / mover.total;
    };
    return {along(mover.fromX, mover.x), along(mover.fromY, mover.y)};
}

void drawWorld(Surface &out, const Art &art, const World &world, const View &view, int clock) {
    eachCell(view, world.width(), world.height(), [&](int x, int y, int px, int py) {
        drawGround(out, art, world, x, y, px, py, clock);
        const ThingKind item = world.item(x, y);
        if (item == ThingKind::kGem && second(clock + (x + y) * 7, 30))
            art.draw(out, Tile::kGem2, px, py);
        else if (item != ThingKind::kNone)
            art.drawThing(out, {item, Direction::kNone}, px, py);
    });
    const auto drawMover = [&](const Mover &m, Tile tile) {
        const Point at = placeOf(m);
        art.draw(out, tile, view.origin.x + at.x, view.origin.y + at.y);
    };
    const Mover &p = world.player();
    const Point at = placeOf(p);
    const Tile player = world.status() == Status::kDied ? Tile::kPlayerDead : playerTile(p);
    // Under water from the waist down, in the cell that's drawn nearest.
    const bool halfway = p.left * 2 > p.total;
    if (world.ground(halfway ? p.fromX : p.x, halfway ? p.fromY : p.y) == Ground::kWater &&
        world.wears(ThingKind::kFlippers))
        art.drawSunk(out, player, 11, view.origin.x + at.x, view.origin.y + at.y);
    else if (world.death() != Death::kDrowned && world.death() != Death::kFell)
        drawMover(p, player);
    for (const Mover &m : world.movers()) {
        if (m.gone)
            continue;
        if (m.kind == ThingKind::kGolem) {
            const Tile first = m.left > 0 || world.worked(m.linkColor) ? Tile::kGolemUp : Tile::kStatueUp;
            const Point at = placeOf(m);
            art.drawLinked(out, Tile(int(first) + int(m.facing)), m.linkColor, view.origin.x + at.x,
                           view.origin.y + at.y);
            continue;
        }
        Tile tile = Art::thingTile({m.kind, m.facing});
        if (m.kind == ThingKind::kSpider && second(clock, 7))
            tile = Tile::kSpider2;
        else if (m.kind == ThingKind::kMummy && second(clock, kMummyTicks))
            tile = Tile::kMummy2;
        else if (m.kind == ThingKind::kKeg && m.rest > 0)
            tile = second(clock, 4) ? Tile::kKegLit2 : Tile::kKegLit1;
        drawMover(m, tile);
    }
    for (const Mover &v : world.venom())
        drawMover(v, Tile::kVenom);
    for (const Blast &b : world.blasts())
        for (int y = b.y - 1; y <= b.y + 1; ++y)
            for (int x = b.x - 1; x <= b.x + 1; ++x)
                if (world.inside(x, y))
                    art.draw(out, b.left * 2 > kBlastTicks ? Tile::kBlast1 : Tile::kBlast2,
                             view.origin.x + x * kTileSize, view.origin.y + y * kTileSize);
}

void drawGhost(Surface &out, const Art &art, const Mover &player, const View &view) {
    const Point at = placeOf(player);
    art.drawGhost(out, playerTile(player), view.origin.x + at.x, view.origin.y + at.y);
}

void drawLevel(Surface &out, const Art &art, const Level &level, const View &view) {
    eachCell(view, level.width(), level.height(), [&](int x, int y, int px, int py) {
        art.drawGround(out, level.ground(x, y), level.linkColor(x, y), px, py);
        if (const Thing t = level.thing(x, y); t.kind != ThingKind::kNone)
            art.drawThing(out, t, px, py);
    });
}

} // namespace reluva::tilepuzzle
