// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "common/types.h"
#include "engines/sparkal/formats/sc2.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// The Sparkal engine's data viewer, until its games run. Its pages draw
// into a 1024x768 RGBA32 screen; Tab goes to the next page.

namespace reluva::sparkal {

/** The viewer's screen, in pixels. */
///@{
constexpr int kViewerW = 1024;
constexpr int kViewerH = 768;
///@}

/** A page of the viewer: what it shows, and the keys and mouse on it. */
class ViewerPage {
public:
    virtual ~ViewerPage() = default;
    /** How many things it shows; the viewer skips a page with none. */
    virtual size_t count() const = 0;
    /** Draws the page as it's shown. */
    virtual void activate() = 0;
    /** A key pressed or the mouse used on the page. */
    virtual void handleEvent(const Event &ev) = 0;
};

/**
 * The game's cities, each drawn from above, a tile a square: the ground
 * by its height, water, and what's built or zoned; the tile under the
 * mouse said in full.
 *   Up/Down: previous/next city   PageUp/PageDown: jump 10   Home/End: first/last
 *   L: the next layer (ground, buildings, zones)
 */
class CityPage : public ViewerPage {
public:
    /** `files` are the `.sc2` files to show. */
    CityPage(Surface &screen, std::vector<std::filesystem::path> files);
    size_t count() const override { return _files.size(); }
    void activate() override;
    void handleEvent(const Event &ev) override;

private:
    enum class Layer { kGround, kBuildings, kZones };
    void open(size_t index);
    void redraw();
    void drawMap();
    void drawTile();

    Surface &_screen;
    std::vector<std::filesystem::path> _files;
    size_t _current = 0;
    Sc2City _city;
    std::string _error;
    Layer _layer = Layer::kGround;
    int _row = -1; // the tile under the mouse, or -1
    int _column = -1;
};

} // namespace reluva::sparkal
