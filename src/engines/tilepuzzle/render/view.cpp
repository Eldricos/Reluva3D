// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/render/view.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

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

constexpr int kGateNumberY = 11; // of a gem gate's number, its middle
constexpr int kTurnY = 12;       // of a lever's

// Two pictures in turn, each for `ticks`.
bool second(int clock, int ticks) {
    return clock / ticks % 2 != 0;
}

void drawGround(Surface &out, const Art &art, const World &world, int x, int y, int px, int py, int clock) {
    const Ground g = world.looksLike(x, y);
    if (const Direction way = rollerDirection(g); way != Direction::kNone) {
        art.drawRolling(out, Tile::kRollerUp, way, clock / 6 % 8, px, py);
        return;
    }
    Tile tile = Art::groundTile(g);
    if (g == Ground::kBrazier && !world.dark())
        tile = second(clock + x * 5, 9) ? Tile::kBrazierLit2 : Tile::kBrazierLit1;
    else if (g == Ground::kWater && second(clock, 40))
        tile = Tile::kWater2;
    else if (g == Ground::kFire && second(clock + (x * 5 + y * 3), 8))
        tile = Tile::kFire2;
    else if (g == Ground::kMine && second(clock + (x + y) * 7, 30))
        tile = Tile::kMine2;
    else if (isTrap(g))
        tile = world.holds(x, y) ? Tile::kTrapSet : Tile::kTrapOpen;
    else if (isJets(g))
        tile = !world.burning(x, y) ? Tile::kJetsOff : second(clock + x * 3, 6) ? Tile::kJetsOn2 : Tile::kJetsOn1;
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
    else if (g == Ground::kLever && world.pulled(x, y))
        tile = Tile::kLeverPulled;
    else if (world.lit(x, y))
        tile = Tile::kCrystalLit;
    if (g == Ground::kGemGate) {
        const int left = world.gateGemsLeft(x, y);
        art.draw(out, left > 0 ? Tile::kGemGateShut : Tile::kGemGateOpen, px, py);
        if (left > 0)
            drawSmallNumber(out, left, px + kTileSize / 2, py + kGateNumberY, ega::kWhite);
        return;
    }
    if (g == Ground::kLevelDoor) {
        const LevelDoor door = world.levelDoor(x, y);
        art.draw(out, !door.open ? Tile::kLevelDoorShut : door.beaten ? Tile::kLevelDoorBeaten : tile, px, py);
        drawMedal(out, door.medal, px + (kTileSize - kMedalSize) / 2, py + kTileSize - kMedalSize - 1);
        return;
    }
    if (isLinked(g))
        art.drawLinked(out, tile, world.linkColor(x, y), px, py);
    else if (doorColor(g) >= 0)
        art.drawKeyed(out, tile, doorColor(g), px, py);
    else
        art.draw(out, tile, px, py);
}

// What's over the ground in a cell, and under what moves: running water and light.
void drawFlow(Surface &out, const Art &art, const World &world, int x, int y, int px, int py, int clock) {
    if (const Direction way = world.flow(x, y); way != Direction::kNone)
        art.drawRolling(out, Tile::kFlowUp, way, clock / 2 % kTileSize, px, py);
}
void drawBeams(Surface &out, const Art &art, const World &world, int x, int y, int px, int py) {
    if (isWall(world.ground(x, y)))
        return;
    for (const Direction side : kDirections)
        if ((world.beams(x, y) >> int(side) & 1) != 0)
            art.draw(out, Tile(int(Tile::kBeamUp) + int(side)), px, py);
}

// The hole goes over the spear, for what isn't out of it yet.
void drawSpear(Surface &out, const Art &art, const World &world, const Spear &spear, const View &view, int clock) {
    if (spear.out == 0)
        return;
    const int x = view.origin.x + spear.x * kTileSize;
    const int y = view.origin.y + spear.y * kTileSize;
    const int length = spear.out * kTileSize / kSpearTicks;
    const Tile shaft = stepX(spear.way) == 0 ? Tile::kSpearUpright : Tile::kSpearLevel;
    for (int at = length; at > 0; at -= kTileSize)
        art.draw(out, at == length ? Tile(int(Tile::kSpearTipUp) + int(spear.way)) : shaft, x + at * stepX(spear.way),
                 y + at * stepY(spear.way));
    drawGround(out, art, world, spear.x, spear.y, x, y, clock);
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

// Whether a creature can't be seen on the map: it's in the dark, wherever it's gone since the player saw it.
bool isLost(const World &world, const Mover &m) {
    return isCreature(m.kind) && !world.sees(m.x, m.y);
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

namespace {

// With `map`, without the creatures that are lost.
void drawAll(Surface &out, const Art &art, const World &world, const View &view, int clock, bool map) {
    eachCell(view, world.width(), world.height(), [&](int x, int y, int px, int py) {
        drawGround(out, art, world, x, y, px, py, clock);
        drawFlow(out, art, world, x, y, px, py, clock);
        const ThingKind item = world.item(x, y);
        if (item == ThingKind::kGem && second(clock + (x + y) * 7, 30))
            art.draw(out, Tile::kGem2, px, py);
        else if (item == ThingKind::kTreasure && second(clock + (x + y) * 11, 40))
            art.draw(out, Tile::kTreasure2, px, py);
        else if (item != ThingKind::kNone)
            art.drawThing(out, {item, Direction::kNone}, px, py);
        drawBeams(out, art, world, x, y, px, py);
    });
    eachCell(view, world.width(), world.height(),
             [&](int x, int y, int px, int py) { art.drawThinWalls(out, world.thinWalls(x, y), px, py); });
    for (const Spear &s : world.spears())
        drawSpear(out, art, world, s, view, clock);
    const auto drawMover = [&](const Mover &m, Tile tile) {
        const Point at = placeOf(m);
        art.draw(out, tile, view.origin.x + at.x, view.origin.y + at.y);
    };
    const Mover &p = world.player();
    const Point at = placeOf(p);
    const Tile player = world.status() == Status::kDied ? Tile::kPlayerDead : playerTile(p);
    // Under water from the waist down, in the cell that's drawn nearest.
    const bool halfway = p.left * 2 > p.total;
    const Point near = halfway ? Point{p.fromX, p.fromY} : Point{p.x, p.y};
    if ((world.ground(near.x, near.y) == Ground::kWater || world.flow(near.x, near.y) != Direction::kNone) &&
        world.wears(ThingKind::kFlippers))
        art.drawSunk(out, player, 11, view.origin.x + at.x, view.origin.y + at.y);
    else if (world.death() != Death::kDrowned && world.death() != Death::kFell)
        drawMover(p, player);
    for (const Mover &m : world.movers()) {
        if (m.gone || (map && isLost(world, m)))
            continue;
        if (m.kind == ThingKind::kGolem) {
            const Tile first = m.left > 0 || world.worked(m.linkColor) ? Tile::kGolemUp : Tile::kGolemRestUp;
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
        else if (m.kind == ThingKind::kBoulder && m.left == 0 && world.ground(m.x, m.y) == Ground::kGoal)
            tile = Tile::kBoulderPlaced;
        else if (m.kind == ThingKind::kKeg && m.rest > 0)
            tile = second(clock, 4) ? Tile::kKegLit2 : Tile::kKegLit1;
        drawMover(m, tile);
    }
    for (const Mover &v : world.shots())
        drawMover(v, v.kind == ThingKind::kStatue ? Tile(int(Tile::kDartUp) + int(v.facing)) : Tile::kVenom);
    for (const Blast &b : world.blasts())
        for (int y = b.y - b.reach; y <= b.y + b.reach; ++y)
            for (int x = b.x - b.reach; x <= b.x + b.reach; ++x)
                if (world.inside(x, y))
                    art.draw(out, b.left * 2 > kBlastTicks ? Tile::kBlast1 : Tile::kBlast2,
                             view.origin.x + x * kTileSize, view.origin.y + y * kTileSize);
}

// How far light reaches from the middle of a cell, in pixels.
int lightOf(const World &world, int x, int y) {
    const Ground g = world.ground(x, y);
    if (g == Ground::kTorch)
        return 28;
    if (world.burning(x, y))
        return 24;
    if (lampDirection(g) != Direction::kNone || world.lit(x, y))
        return 20;
    if (world.beams(x, y) != 0)
        return 14;
    if (g == Ground::kExit && world.exitOpen())
        return 20;
    return g == Ground::kBrazier ? 10 : 0; // its embers
}

} // namespace

void drawWorld(Surface &out, const Art &art, const World &world, const View &view, int clock) {
    drawAll(out, art, world, view, clock, false);
}

void drawDark(Surface &out, const World &world, const View &view, int clock) {
    constexpr int kDim = 8;      // how wide the edge of a light is, where every second pixel is seen
    constexpr int kFarthest = 2; // cells from a light to what it shows
    const Rect &area = view.area;
    enum : uint8_t { kUnlit, kDimmed, kLit };
    std::vector<uint8_t> light(size_t(area.width()) * size_t(area.height()));
    const auto lightAt = [&](int x, int y) -> uint8_t & {
        return light[size_t(y - area.top) * size_t(area.width()) + size_t(x - area.left)];
    };
    // Around the middle of the tile at (x, y) in the level, in pixels.
    const auto shine = [&](Point tile, int reach) {
        const int midX = view.origin.x + tile.x + kTileSize / 2;
        const int midY = view.origin.y + tile.y + kTileSize / 2;
        const int bright = std::max(0, reach - kDim);
        for (int y = std::max(area.top, midY - reach); y < std::min(area.bottom, midY + reach); ++y)
            for (int x = std::max(area.left, midX - reach); x < std::min(area.right, midX + reach); ++x) {
                const int far = (x - midX) * (x - midX) + (y - midY) * (y - midY);
                const uint8_t here = far < bright * bright ? kLit : far < reach * reach ? kDimmed : kUnlit;
                lightAt(x, y) = std::max(lightAt(x, y), here);
            }
    };
    shine(placeOf(world.player()), world.sight() * kTileSize / 2);
    const Rect cells{(area.left - view.origin.x) / kTileSize - kFarthest,
                     (area.top - view.origin.y) / kTileSize - kFarthest,
                     (area.right - view.origin.x) / kTileSize + kFarthest + 1,
                     (area.bottom - view.origin.y) / kTileSize + kFarthest + 1};
    for (int y = std::max(0, cells.top); y < std::min(world.height(), cells.bottom); ++y)
        for (int x = std::max(0, cells.left); x < std::min(world.width(), cells.right); ++x)
            if (const int reach = lightOf(world, x, y); reach > 0)
                shine({x * kTileSize, y * kTileSize}, reach);
    for (const Mover &m : world.movers())
        if (!m.gone && m.kind == ThingKind::kKeg && m.rest > 0)
            shine(placeOf(m), 24);
    for (const Blast &b : world.blasts())
        shine({b.x * kTileSize, b.y * kTileSize}, (b.reach + 1) * kTileSize);
    for (int y = area.top; y < area.bottom; ++y)
        for (int x = area.left; x < area.right; ++x)
            // By the level's pixels, so that the edge doesn't flicker as the view moves.
            if (const uint8_t here = lightAt(x, y);
                here == kUnlit || (here == kDimmed && ((x - view.origin.x + y - view.origin.y) & 1) != 0))
                out.row(y)[x] = ega::kBlack;

    int which = 0;
    for (const Mover &m : world.movers()) {
        const bool blinks = (clock + ++which * 37) % 150 < 8;
        if (m.gone || blinks || !isCreature(m.kind) || (m.kind == ThingKind::kGolem && !world.worked(m.linkColor)))
            continue;
        const Point at = placeOf(m);
        const bool isStone = m.kind == ThingKind::kGolem || m.kind == ThingKind::kStatue;
        const int eyesY = view.origin.y + at.y + 6;
        for (const int side : {5, 9})
            for (int x = view.origin.x + at.x + side; x < view.origin.x + at.x + side + 2; ++x)
                if (area.contains(x, eyesY) && lightAt(x, eyesY) == kUnlit)
                    out.row(eyesY)[x] = isStone ? ega::kLightRed : ega::kYellow;
    }
}

void drawGhost(Surface &out, const Art &art, const Mover &player, const View &view) {
    const Point at = placeOf(player);
    art.drawGhost(out, playerTile(player), view.origin.x + at.x, view.origin.y + at.y);
}

namespace {

// Where cells are drawn: how large each is, and the top left one.
struct Fit {
    int scale;
    int left;
    int top;
};

// Draws that many cells as large as they fit into the area: with `whole`, at half its size, or as plain colours.
template<typename Whole, typename Color>
Fit drawFitted(Surface &out, const Rect &area, int w, int h, const Whole &whole, const Color &color) {
    const int most = std::min(area.width() / w, area.height() / h);
    const int scale = most >= kTileSize ? kTileSize : most >= kTileSize / 2 ? kTileSize / 2 : most;
    const int left = area.left + (area.width() - w * scale) / 2;
    const int top = area.top + (area.height() - h * scale) / 2;
    if (scale == kTileSize) {
        whole(out, {area, {left, top}});
    } else if (scale == kTileSize / 2) {
        Surface large;
        large.create(w * kTileSize, h * kTileSize, PixelFormat::kCLUT8);
        whole(large, {{0, 0, large.w, large.h}, {0, 0}});
        for (int y = 0; y < h * scale; ++y)
            for (int x = 0; x < w * scale; ++x)
                out.row(top + y)[left + x] = large.row(y * 2 + 1)[x * 2 + 1];
    } else {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                draw::fillRect(out, left + x * scale, top + y * scale, scale, scale, color(x, y));
    }
    return {scale, left, top};
}

} // namespace

void drawMap(Surface &out, const Art &art, const World &world, const Rect &area, int clock) {
    const auto [scale, left, top] = drawFitted(
        out, area, world.width(), world.height(),
        [&](Surface &to, const View &view) {
            drawAll(to, art, world, view, clock, true);
            eachCell(view, world.width(), world.height(), [&](int x, int y, int px, int py) {
                if (!world.hasSeen(x, y))
                    draw::fillRect(to, px, py, kTileSize, kTileSize, ega::kBlack);
            });
        },
        [&world](int x, int y) {
            if (!world.hasSeen(x, y))
                return ega::kBlack;
            const Ground g = world.looksLike(x, y);
            if (world.flow(x, y) != Direction::kNone)
                return ega::kBlue;
            return isLinked(g) ? linkBright(world.linkColor(x, y)) : mapColor(g, world.item(x, y));
        });
    if (scale < kTileSize / 2) {
        // A cell has those above and on its left; its neighbours have the others.
        for (int y = 0; y < world.height(); ++y)
            for (int x = 0; x < world.width(); ++x) {
                if (!world.hasSeen(x, y))
                    continue;
                if ((world.thinWalls(x, y) >> int(Direction::kUp) & 1) != 0)
                    draw::fillRect(out, left + x * scale, top + y * scale, scale, 1, ega::kBrown);
                if ((world.thinWalls(x, y) >> int(Direction::kLeft) & 1) != 0)
                    draw::fillRect(out, left + x * scale, top + y * scale, 1, scale, ega::kBrown);
            }
        for (const Mover &m : world.movers())
            if (!m.gone && world.hasSeen(m.x, m.y) && !isLost(world, m))
                draw::fillRect(out, left + m.x * scale, top + m.y * scale, scale, scale,
                               mapColor(Ground::kFloor, m.kind));
        draw::fillRect(out, left + world.player().x * scale, top + world.player().y * scale, scale, scale, ega::kWhite);
    }
    if (second(clock, kTicksPerSecond / 3))
        return;
    const Point at = placeOf(world.player());
    for (int edge = 2; edge <= 3; ++edge)
        draw::frameRect(out, left + at.x * scale / kTileSize - edge, top + at.y * scale / kTileSize - edge,
                        scale + 2 * edge, scale + 2 * edge, edge == 2 ? ega::kYellow : ega::kLightRed);
}

uint8_t mapColor(Ground ground, ThingKind thing) {
    if (thing == ThingKind::kPlayer)
        return ega::kWhite;
    if (isCreature(thing))
        return ega::kLightRed;
    if (thing == ThingKind::kGem)
        return ega::kLightCyan;
    if (isPushed(thing))
        return ega::kGrey;
    if (thing != ThingKind::kNone || doorColor(ground) >= 0)
        return ega::kYellow;
    if (isWall(ground) || ground == Ground::kFakeWall)
        return ega::kBrown;
    if (isLinked(ground))
        return ega::kMagenta;
    switch (ground) {
    case Ground::kWater:
        return ega::kBlue;
    case Ground::kFire:
    case Ground::kMine:
        return ega::kRed;
    case Ground::kGemGate:
        return ega::kLightBlue;
    case Ground::kIce:
    case Ground::kIceCornerUpLeft:
    case Ground::kIceCornerUpRight:
    case Ground::kIceCornerDownRight:
    case Ground::kIceCornerDownLeft:
        return ega::kCyan;
    case Ground::kExit:
        return ega::kLightGreen;
    case Ground::kGoal:
        return ega::kGreen;
    case Ground::kLevelDoor:
        return ega::kPink;
    case Ground::kFloor:
    case Ground::kFlagstones:
        return ega::kBlack;
    default:
        return ega::kDarkGrey;
    }
}

namespace {

bool hasWaterOrLight(const Level &level) {
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x)
            if (const Ground g = level.ground(x, y);
                pipeDirection(g) != Direction::kNone || lampDirection(g) != Direction::kNone)
                return true;
    return false;
}

} // namespace

void drawLevel(Surface &out, const Art &art, const Level &level, const View &view) {
    std::optional<World> start; // for where its water runs and its light goes
    if (hasWaterOrLight(level))
        start.emplace(level);
    eachCell(view, level.width(), level.height(), [&](int x, int y, int px, int py) {
        art.drawGround(out, level.ground(x, y), level.linkColor(x, y), px, py);
        if (level.ground(x, y) == Ground::kGemGate)
            drawSmallNumber(out, level.gateGems(x, y), px + kTileSize / 2, py + kGateNumberY, ega::kWhite);
        else if (level.ground(x, y) == Ground::kLever)
            drawSmallNumber(out, level.leverTurn(x, y), px + kTileSize / 2, py + kTurnY, ega::kWhite);
        if (start) {
            drawFlow(out, art, *start, x, y, px, py, 0);
            drawBeams(out, art, *start, x, y, px, py);
        }
        const Thing t = level.thing(x, y);
        if (t.kind == ThingKind::kBoulder && level.ground(x, y) == Ground::kGoal)
            art.draw(out, Tile::kBoulderPlaced, px, py);
        else if (t.kind != ThingKind::kNone)
            art.drawThing(out, t, px, py);
    });
    eachCell(view, level.width(), level.height(),
             [&](int x, int y, int px, int py) { art.drawThinWalls(out, level.thinWalls(x, y), px, py); });
}

void drawPiece(Surface &out, const Art &art, const Level &piece, const Rect &area) {
    drawFitted(
        out, area, piece.width(), piece.height(),
        [&](Surface &to, const View &view) { drawLevel(to, art, piece, view); },
        [&piece](int x, int y) { return mapColor(piece.ground(x, y), piece.thing(x, y).kind); });
}

} // namespace reluva::tilepuzzle
