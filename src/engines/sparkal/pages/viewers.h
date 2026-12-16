// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "common/types.h"
#include "engines/sparkal/formats/font.h"
#include "engines/sparkal/formats/max.h"
#include "engines/sparkal/formats/sc2.h"
#include "engines/sparkal/formats/scenario.h"
#include "engines/sparkal/formats/textures.h"
#include "engines/sparkal/formats/tiles.h"
#include "image/bmp.h"

#include <array>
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
 * palette's colour where they're drawn flat, with their texture where
 * they have one (grey without the textures), lit by how squarely they
 * face the viewer; the farthest first, as there's no depth buffer.
 *   Up/Down: previous/next model   PageUp/PageDown: jump 10   Home/End: first/last
 *   Left/Right: turn it   W: faces or wires   T: textures or not
 */
class ModelPage : public ViewerPage {
public:
    /**
     * `files` are the `.MAX` files to show, each read as the page is made;
     * `textures` the texture file their faces' textures are in, if any.
     */
    ModelPage(Surface &screen, const std::vector<std::filesystem::path> &files, const TextureFile *textures);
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
    const TextureFile *_textures;
    size_t _current = 0;
    int _turn = 30; // degrees about the up axis
    bool _wires = false;
    bool _textured = true;
};

/**
 * The game's pictures: its Windows bitmaps, with their own palettes, and
 * its texture files, a picture at a time, with the models' palette.
 * Each is drawn as large as fits.
 *   Up/Down: previous/next file   PageUp/PageDown: jump 10   Home/End: first/last
 *   Left/Right: a texture file's previous/next picture
 */
class BitmapPage : public ViewerPage {
public:
    /** `files` are the `.bmp` files to show; `palette` the one texture files are drawn with. */
    BitmapPage(Surface &screen, std::vector<std::filesystem::path> files, const std::array<Color, 256> &palette);
    size_t count() const override { return _files.size(); }
    void activate() override;
    void handleEvent(const Event &ev) override;

private:
    void open(size_t index);
    void redraw();

    Surface &_screen;
    std::vector<std::filesystem::path> _files;
    std::array<Color, 256> _palette;
    size_t _current = 0;
    bool _opened = false;
    TextureFile _textures; // when the file is one
    image::Bitmap _bitmap; // when it isn't
    size_t _picture = 0;   // of _textures
    std::string _error;
};

/**
 * The game's bitmap fonts: each one's bitmap, its characters' rectangles
 * drawn over it, and lines of text set in it, the bitmap's colour at its
 * top left left out.
 *   Up/Down: previous/next font   R: rectangles or not
 */
class FontPage : public ViewerPage {
public:
    /** `files` are the `.DEF` files to show. */
    FontPage(Surface &screen, std::vector<std::filesystem::path> files);
    size_t count() const override { return _files.size(); }
    void activate() override;
    void handleEvent(const Event &ev) override;

private:
    void open(size_t index);
    void redraw();
    // Draws `text` at x, y; returns how wide it was.
    int drawText(int x, int y, std::string_view text);

    Surface &_screen;
    std::vector<std::filesystem::path> _files;
    size_t _current = 0;
    bool _opened = false;
    bool _rects = true;
    BitmapFont _font;
    std::string _error;
};

/**
 * The careers' scenarios and the cars, every one a MIFF file: a
 * scenario's numbers and texts, its city with its start, checkpoints and
 * events' areas over it, and its events; a car's worth and its chunks.
 *   Up/Down: previous/next file   PageUp/PageDown: jump 10   Home/End: first/last
 */
class MissionPage : public ViewerPage {
public:
    /** `files` are the `.scn` and `.car` files to show; `cities` the folder their cities are in. */
    MissionPage(Surface &screen, std::vector<std::filesystem::path> files, std::filesystem::path cities);
    size_t count() const override { return _files.size(); }
    void activate() override;
    void handleEvent(const Event &ev) override;

private:
    void open(size_t index);
    void redraw();
    void drawScenario();
    void drawCar();

    Surface &_screen;
    std::vector<std::filesystem::path> _files;
    std::filesystem::path _cities;
    size_t _current = 0;
    bool _opened = false;
    MiffFile _file;
    Scenario _scenario; // when the file is one
    CarFile _car;       // when it's one of those
    Sc2City _city;      // the scenario's
    std::string _error;
    std::string _cityError;
};

/**
 * SCURK's tile set: its tiles in the file's order, twice their size, in
 * WinSCURK's palette, as many as fit a screen; the one picked framed and
 * said in full.
 *   Left/Right: previous/next tile   Up/Down (PageUp/PageDown): previous/next screen
 *   Home/End: first/last
 */
class TilePage : public ViewerPage {
public:
    /**
     * Reads `tiles`, the tile set (none if empty), and WinSCURK's palette
     * from `exe`, its program; in greys without it.
     */
    TilePage(Surface &screen, const std::filesystem::path &tiles, const std::filesystem::path &exe);
    size_t count() const override { return _set.tiles().size(); }
    void activate() override { redraw(); }
    void handleEvent(const Event &ev) override;

private:
    void redraw();

    Surface &_screen;
    TileSet _set;
    std::array<Color, 256> _palette{};
    std::vector<size_t> _pageStarts; // the first tile of each screenful
    size_t _current = 0;
    std::string _error;
};

} // namespace reluva::sparkal
