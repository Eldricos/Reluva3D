// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The view of a level or the map, as episodes 1 to 3 draw it. See
// docs/engines/keen/systems/vorticons-screen.md.

#include "engines/keen/vorticons/graphics.h"
#include "engines/keen/vorticons/level.h"
#include "engines/keen/vorticons/page.h"
#include "engines/keen/vorticons/program.h"

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::keen::vorticons {

/** Gathers what's to be drawn over a level's tiles, then draws all of it at once. */
class Scene {
public:
    /** Both have to outlive it. */
    Scene(const Graphics &graphics, const std::vector<TileInfo> &tiles);

    /** The level that's seen, which has to outlive its being drawn. */
    void setLevel(const Level &level) { _level = &level; }
    /** Where the view's top left is, in the units of Object's places. */
    ///@{
    void setView(int32_t x, int32_t y);
    int32_t viewX() const { return _viewX; }
    int32_t viewY() const { return _viewY; }
    ///@}

    /** A sprite, over those added before it. Tiles that are in front of sprites cover it. */
    void addSprite(int32_t x, int32_t y, int picture);
    /** A tile that moves, over all the sprites. */
    void addTile(int32_t x, int32_t y, uint16_t tile);
    /** Forgets what was added, as each step does. */
    void clear();
    /**
     * Draws the view and what was added, as often as it's asked to.
     * @param clock In ticks.
     * @param pace  A tile's next picture comes every 1 << pace ticks.
     * @param over  Draws what lies over the level's tiles, but not over what was added.
     */
    void draw(Page &page, uint32_t clock, int pace, const std::function<void()> &over = {});

private:
    /** How many tiles across and down are drawn. */
    ///@{
    static constexpr int kColumns = 21;
    static constexpr int kRows = 14;
    ///@}
    struct Placed {
        int x;
        int y;
        uint16_t number;
        bool masked;
    };
    uint16_t tileAt(int column, int row) const;

    const Graphics &_graphics;
    const std::vector<TileInfo> &_info;
    std::array<std::vector<uint16_t>, 4> _shown; // each tile's picture, at each quarter of its turn
    const Level *_level = nullptr;
    int32_t _viewX = 0;
    int32_t _viewY = 0;
    std::vector<Placed> _sprites;
    std::vector<Placed> _front;
};

} // namespace reluva::keen::vorticons
