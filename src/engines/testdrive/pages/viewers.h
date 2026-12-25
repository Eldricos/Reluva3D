// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "engines/testdrive/game_data.h"
#include "graphics/draw.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Test Drive's data viewer, in reluva-viewer. Each page draws into the
// viewer's RGBA32 screen, its keys on the bottom line.

namespace reluva::testdrive {

/** The viewer's screen, in pixels: the game's 320 by 200 twice as large, a line above it and one below. */
///@{
constexpr int kViewerLine = 16;
constexpr int kViewerWidth = 640;
constexpr int kViewerHeight = 400 + 2 * kViewerLine;
///@}

/** One page of the viewer: a list of things, one shown at a time (Left/Right, PageUp/PageDown, Home/End). */
class ViewerPage {
public:
    /** @param data Has to outlive the page. */
    explicit ViewerPage(const GameData &data) : _data(data) {}
    virtual ~ViewerPage() = default;

    /** How many things it has. */
    virtual size_t count() const = 0;
    /** Draws one, at a time in milliseconds. */
    virtual void draw(Surface &screen, size_t shown, uint64_t now) = 0;
    /**
     * A key of its own.
     * @return The thing to show from here on.
     */
    virtual size_t handleKey(uint32_t /*key*/, size_t shown) { return shown; }

protected:
    const GameData &_data;
};

/** Every shape in the picture files, at its place on the screen or in the middle. Up/Down: the file before, the next. */
class PicturePage : public ViewerPage {
public:
    /** Those of every file in `data`, which has to outlive the page. */
    explicit PicturePage(const GameData &data);
    size_t count() const override { return _places.size(); }
    void draw(Surface &screen, size_t shown, uint64_t now) override;
    size_t handleKey(uint32_t key, size_t shown) override;

private:
    struct Place {
        size_t file;
        size_t shape;
    };
    std::vector<Place> _places;
};

/** The cars, from inside with their figures. Up/Down: the needles; G: the gear; P: the page it's chosen on, moving. */
class CarPage : public ViewerPage {
public:
    using ViewerPage::ViewerPage;
    size_t count() const override { return _data.cars.size(); }
    void draw(Surface &screen, size_t shown, uint64_t now) override;
    size_t handleKey(uint32_t key, size_t shown) override;

private:
    void drawInside(Surface &screen, const GameData::Car &car) const;
    void drawChoice(Surface &screen, const GameData::Car &car, uint64_t now) const;

    size_t _needles = 0; // both needles' position
    size_t _gear = 0;
    bool _choice = false;
};

/** The stages' roads: from above, their height, and each stretch around one. Up/Down: along the road. */
class RoadPage : public ViewerPage {
public:
    using ViewerPage::ViewerPage;
    size_t count() const override { return _data.program.roads.size(); }
    void draw(Surface &screen, size_t shown, uint64_t now) override;
    size_t handleKey(uint32_t key, size_t shown) override;

private:
    size_t _at = 0;
};

/** The tunes, as notes across the screen. Nothing plays them yet. */
class TunePage : public ViewerPage {
public:
    using ViewerPage::ViewerPage;
    size_t count() const override { return _data.tunes.size(); }
    void draw(Surface &screen, size_t shown, uint64_t now) override;
};

/** The letters and the colours, then the scores. */
class TablePage : public ViewerPage {
public:
    using ViewerPage::ViewerPage;
    size_t count() const override { return 2; }
    void draw(Surface &screen, size_t shown, uint64_t now) override;
};

/** The game's screen, 320 by 200 of its 16 colours, to put shapes together on. */
class GameScreen {
public:
    GameScreen();
    /** Draws a shape with its top left corner at `at`; what's off the screen is left out. */
    void draw(const Shape &shape, Point at) { put(shape, at, Way::kWhole); }
    /** Draws an outline (Shape::pixels). */
    void drawOutline(const Shape &shape, Point at) { put(shape, at, Way::kOutline); }
    /** Draws what goes inside one: all of it but the black. */
    void drawInto(const Shape &shape, Point at) { put(shape, at, Way::kInside); }
    /** A straight line, both ends drawn. */
    void line(Point from, Point to, uint8_t color);
    /** Shows it twice as large between the viewer's two lines, what nothing was drawn on in a colour of its own. */
    void show(Surface &screen, const GameData &data) const;

private:
    enum class Way { kWhole, kOutline, kInside };
    void put(const Shape &shape, Point at, Way way);
    void set(int x, int y, uint8_t color);

    std::vector<uint8_t> _pixels;
};

/** Fills a rectangle of the viewer's screen. */
void fillBox(Surface &screen, const Rect &box, Color color);
/** Writes text on the viewer's screen, in the viewer's own letters. */
void write(Surface &screen, int x, int y, const std::string &text);
/** The line at the top, and the one at the bottom with a page's own keys. */
///@{
void drawHeading(Surface &screen, size_t shown, size_t count, const std::string &text);
void drawKeys(Surface &screen, const std::string &text);
///@}

} // namespace reluva::testdrive
