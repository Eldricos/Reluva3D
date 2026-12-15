// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "common/types.h"
#include "engines/sparkal/formats/max.h"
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

/** Fills a rectangle of an RGBA32 surface, cut to its edges. */
void fillRect(Surface &s, int x, int y, int w, int h, Color c);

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

/**
 * The game's models, one at a time: their faces filled with the
 * palette's colour where they're drawn flat, grey where a texture would
 * go, lit by how squarely they face the viewer; the farthest first, as
 * there's no depth buffer.
 *   Up/Down: previous/next model   PageUp/PageDown: jump 10   Home/End: first/last
 *   Left/Right: turn it   W: faces or wires
 */
class ModelPage : public ViewerPage {
public:
    /** `files` are the `.MAX` files to show, each read as the page is made. */
    ModelPage(Surface &screen, const std::vector<std::filesystem::path> &files);
    size_t count() const override { return _models.size(); }
    void activate() override { redraw(); }
    void handleEvent(const Event &ev) override;

private:
    struct Model {
        size_t file;
        size_t object;
    };
    void redraw();
    void drawModel(const MaxFile &file, const MaxObject &object);

    Surface &_screen;
    std::vector<MaxFile> _files;
    std::vector<std::string> _errors; // a file that didn't read, and why
    std::vector<Model> _models;
    size_t _current = 0;
    int _turn = 30; // degrees about the up axis
    bool _wires = false;
};

} // namespace reluva::sparkal
