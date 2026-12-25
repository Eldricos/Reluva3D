// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/scene.h"

#include "engines/keen/vorticons/objects.h"

#include <algorithm>
#include <cstddef>

namespace reluva::keen::vorticons {

namespace {

constexpr int kTilePixels = kTile / kPixel;
// Sprites further out than this aren't drawn (0x02c5).
constexpr int kFurthestLeft = -32;
constexpr int kFurthestRight = 336;
constexpr int kFurthestDown = 199;

// A tile in front of sprites, by its behaviour: any below 0. This one lets
// what's under it through where the next tile, its mask, says.
constexpr int kInFrontMasked = -2;

// Pixels from the first tile in view to a place.
int pixelsFrom(int32_t view, int32_t place) {
    return (place / kPixel) - (view / kPixel & ~(kTilePixels - 1));
}

} // namespace

Scene::Scene(const Graphics &graphics, const std::vector<TileInfo> &tiles) : _graphics(graphics), _info(tiles) {
    for (auto &shown : _shown)
        shown.resize(tiles.size());
    // Tiles that change into each other are next to each other (0x13c2).
    for (size_t first = 0; first < tiles.size();) {
        const size_t frames =
            std::clamp<size_t>(size_t(std::max<int>(tiles[first].frames, 1)), 1, tiles.size() - first);
        for (size_t i = 0; i < frames; ++i)
            for (size_t quarter = 0; quarter < _shown.size(); ++quarter)
                _shown[quarter][first + i] = uint16_t(first + (i + quarter) % frames);
        first += frames;
    }
}

uint16_t Scene::tileAt(int column, int row) const {
    const size_t at = size_t(tileOf(_viewY) + row) * size_t(_level->width) + size_t(tileOf(_viewX)) + size_t(column);
    return at < _level->tiles.size() && _level->tiles[at] < _info.size() ? _level->tiles[at] : 0;
}

void Scene::setView(int32_t x, int32_t y) {
    _viewX = x;
    _viewY = y;
}

void Scene::addSprite(int32_t x, int32_t y, int picture) {
    if (picture < 0 || size_t(picture) >= _graphics.sprites.size())
        return;
    // There are copies of each only every other pixel.
    const int left = pixelsFrom(_viewX, x) & ~1;
    const int top = pixelsFrom(_viewY, y);
    if (left < kFurthestLeft || left > kFurthestRight || top < kFurthestLeft || top > kFurthestDown)
        return;
    _sprites.push_back({left, top, uint16_t(picture), false});
    const Picture &drawn = _graphics.sprites[size_t(picture)].picture;
    const int lastColumn = std::min((left + drawn.width - 1) >> 4, kColumns - 1);
    const int lastRow = std::min((top + drawn.height - 1) >> 4, kRows - 1);
    for (int row = std::max(top >> 4, 0); row <= lastRow; ++row) {
        for (int column = std::max(left >> 4, 0); column <= lastColumn; ++column) {
            const uint16_t number = tileAt(column, row);
            const int behaviour = _info[number].behaviour;
            if (behaviour < 0)
                _front.push_back({column * kTilePixels, row * kTilePixels, number, behaviour == kInFrontMasked});
        }
    }
}

void Scene::addTile(int32_t x, int32_t y, uint16_t tile) {
    const int left = pixelsFrom(_viewX, x) & ~7;
    const int top = pixelsFrom(_viewY, y);
    if (left < kFurthestLeft || top < kFurthestLeft || left >= (kColumns + 1) * kTilePixels ||
        top >= kRows * kTilePixels)
        return;
    _front.push_back({left, top, tile, false});
}

void Scene::clear() {
    _sprites.clear();
    _front.clear();
}

void Scene::draw(Page &page, uint32_t clock, int pace, const std::function<void()> &over) {
    page.setPan(_viewX / kPixel & (kTilePixels - 1), _viewY / kPixel & (kTilePixels - 1));
    const std::vector<uint16_t> &shown = _shown[(clock >> pace) % _shown.size()];
    for (int row = 0; row < kRows; ++row) {
        for (int column = 0; column < kColumns; ++column) {
            const uint16_t number = shown[tileAt(column, row)];
            if (number < _graphics.tiles.size())
                page.draw(_graphics.tiles[number], column * kTilePixels, row * kTilePixels);
        }
    }
    if (over)
        over();
    for (const Placed &sprite : _sprites)
        page.draw(_graphics.sprites[sprite.number].picture, sprite.x, sprite.y);
    for (const Placed &tile : _front) {
        const auto &tiles = _graphics.tiles;
        if (tile.masked && size_t(tile.number) + 1 < tiles.size())
            page.drawMasked(tiles[tile.number], tiles[size_t(tile.number) + 1], tile.x, tile.y);
        else if (tile.number < tiles.size())
            page.draw(tiles[tile.number], tile.x, tile.y);
    }
    clear();
}

} // namespace reluva::keen::vorticons
