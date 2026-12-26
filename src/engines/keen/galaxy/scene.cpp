// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/scene.h"

#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/world.h"

#include <algorithm>
#include <string>

namespace reluva::keen::galaxy {

namespace {

constexpr int kTileSize = 16;
// A front tile's bit that has it drawn over what moves.
constexpr int kHides = 0x80;

// What the score box shows, written on its picture.
void drawNumbers(const World &world, int left, int top, Page &page) {
    constexpr int kGlyph = 8;
    constexpr int kBlank = 41;
    constexpr int kZero = 42;
    constexpr int kMostSmall = 99;
    const Progress &progress = world.game.progress;
    const auto put = [&](int number, int column, int y, int digits) {
        const std::string text = std::to_string(number);
        for (int i = 0; i < std::max(digits, int(text.size())); ++i) {
            const int at = i - std::max(digits - int(text.size()), 0);
            const int glyph = at < 0 ? kBlank : text[size_t(at)] - '0' + kZero;
            page.draw(world.game.data.graphics.glyphs[size_t(glyph)], left + (column + i) * kGlyph, top + y);
        }
    };
    put(progress.score, 1, 4, 9);
    put(std::min(progress.shots, kMostSmall), 8, 20, 2);
    put(std::min(progress.lives, kMostSmall), 3, 20, 2);
}

} // namespace

void drawLevel(const World &world, Page &page) {
    const Level &level = world.level;
    const Graphics &graphics = world.game.data.graphics;
    const std::vector<Picture> &frontTiles = world.markedTiles.empty() ? graphics.maskedTiles : world.markedTiles;
    const int left = level.viewLeft();
    const int top = level.viewTop();
    const auto draw = [&](const std::vector<Picture> &tiles, int number, int x, int y) {
        if (size_t(number) < tiles.size())
            page.draw(tiles[size_t(number)], (x - left) * kTileSize, (y - top) * kTileSize);
    };
    const auto eachPlace = [&](auto place) {
        for (int y = top; y <= level.viewBottom(); ++y)
            for (int x = left; x <= level.viewRight(); ++x)
                place(x, y);
    };
    eachPlace([&](int x, int y) {
        draw(graphics.tiles, level.back(x, y), x, y);
        if (const int front = level.front(x, y))
            draw(frontTiles, front, x, y);
    });
    // Two pixels are the least it scrolls by sideways.
    page.setPan((level.viewX() >> 4) & 0xe, (level.viewY() >> 4) & 0xf);
    if (world.game.showsScores) {
        // They're written on the tiles.
        Canvas canvas(world.game.console, graphics, page);
        drawScores(world.game, canvas);
    }
    for (const Layer layer : {Layer::kBack, Layer::kMiddle, Layer::kFront, Layer::kTop}) {
        if (layer == Layer::kTop)
            eachPlace([&](int x, int y) {
                if (const int front = level.front(x, y); front && (level.tile(front).behaviour & kHides))
                    draw(frontTiles, front, x, y);
            });
        for (const Sprites::Shown *shown : world.sprites.in(layer)) {
            const int x = shown->x - left * kTileSize;
            const int y = shown->y - top * kTileSize;
            page.draw(world.game.sprite(shown->picture).picture, x, y);
            if (shown->picture == world.game.episode.scoreBoxPicture)
                drawNumbers(world, x, y, page);
        }
    }
}

} // namespace reluva::keen::galaxy
