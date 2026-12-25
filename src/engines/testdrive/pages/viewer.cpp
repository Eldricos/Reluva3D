// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive's data viewer, in reluva-viewer: the pictures, the cars, the
// roads, the tunes and the tables (see viewers.h for each page's keys). Tab
// moves between the pages, Esc leaves.

#include "engines/viewer.h"

#include "engines/testdrive/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <utility>

namespace reluva {

namespace testdrive {

namespace {

constexpr int kGameWidth = 320;
constexpr int kGameHeight = 200;
// Not one of the 16 colours: nothing was drawn there.
constexpr uint8_t kNothing = 16;

} // namespace

GameScreen::GameScreen() : _pixels(size_t(kGameWidth) * kGameHeight, kNothing) {
}

void GameScreen::set(int x, int y, uint8_t color) {
    if (x >= 0 && x < kGameWidth && y >= 0 && y < kGameHeight)
        _pixels[size_t(y) * kGameWidth + size_t(x)] = color;
}

void GameScreen::put(const Shape &shape, Point at, Way way) {
    // The colour that changes nothing: as an outline is ANDed with what's there, and its inside ORed.
    const int without = way == Way::kOutline ? 15 : way == Way::kInside ? 0 : -1;
    for (int y = 0; y < shape.height; ++y)
        for (int x = 0; x < shape.width; ++x)
            if (const uint8_t color = shape.pixels[size_t(y) * size_t(shape.width) + size_t(x)]; color != without)
                set(at.x + x, at.y + y, color);
}

void GameScreen::line(Point from, Point to, uint8_t color) {
    const int steps = std::max({std::abs(to.x - from.x), std::abs(to.y - from.y), 1});
    for (int i = 0; i <= steps; ++i)
        set(from.x + (to.x - from.x) * i / steps, from.y + (to.y - from.y) * i / steps, color);
}

void GameScreen::show(Surface &screen, const GameData &data) const {
    constexpr Color kBackdrop = {40, 44, 60};
    std::array<Color, kNothing + 1> colors{};
    for (uint8_t i = 0; i < kNothing; ++i)
        colors[i] = data.color(i);
    colors[kNothing] = kBackdrop;
    for (int y = 0; y < kGameHeight; ++y)
        for (int x = 0; x < kGameWidth; ++x)
            fillBox(screen, {x * 2, kViewerLine + y * 2, x * 2 + 2, kViewerLine + y * 2 + 2},
                    colors[_pixels[size_t(y) * kGameWidth + size_t(x)]]);
}

void fillBox(Surface &screen, const Rect &box, Color color) {
    for (int y = std::max(box.top, 0); y < std::min(box.bottom, screen.h); ++y)
        for (int x = std::max(box.left, 0); x < std::min(box.right, screen.w); ++x) {
            uint8_t *pixel = screen.row(y) + ptrdiff_t(x) * 4;
            pixel[0] = color.r;
            pixel[1] = color.g;
            pixel[2] = color.b;
        }
}

void write(Surface &screen, int x, int y, const std::string &text) {
    font::drawText(screen, x, y, text, {230, 230, 230});
}

void drawHeading(Surface &screen, size_t shown, size_t count, const std::string &text) {
    write(screen, 4, 4, std::to_string(shown + 1) + "/" + std::to_string(count) + "  " + text);
}

void drawKeys(Surface &screen, const std::string &text) {
    font::drawText(screen, 4, screen.h - 12, text + "  Tab: next page", {150, 150, 170});
}

} // namespace testdrive

namespace {

using testdrive::kViewerHeight;
using testdrive::kViewerWidth;
using testdrive::ViewerPage;

class TestDriveViewer : public Engine {
public:
    TestDriveViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        testdrive::GameData data;
        if (Error err = data.open(_target.path))
            return err;
        if (Error err = _sys.initGraphics(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32))
            return err;
        testdrive::PicturePage pictures(data);
        testdrive::CarPage cars(data);
        testdrive::RoadPage roads(data);
        testdrive::TunePage tunes(data);
        testdrive::TablePage tables(data);
        const std::array<ViewerPage *, 5> pages = {&pictures, &cars, &roads, &tunes, &tables};
        std::array<size_t, 5> shown{};
        size_t page = 0;

        Surface screen;
        screen.create(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32);
        _sys.setWindowTitle("Reluva - Test Drive Data");
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape))
                    return Error::success();
                if (ev.type != EventType::kKeyDown)
                    continue;
                if (ev.key == key::kTab)
                    page = (page + 1) % pages.size();
                else if (const size_t next = moved(ev.key, shown[page], pages[page]->count()); next != shown[page])
                    shown[page] = next;
                else
                    shown[page] = pages[page]->handleKey(ev.key, shown[page]);
            }
            for (size_t n = 0; n < screen.pixels.size(); n++)
                screen.pixels[n] = n % 4 == 3 ? 255 : 0; // black, and not see-through
            pages[page]->draw(screen, shown[page], _sys.getMillis());
            _sys.updateScreen(screen);
            _sys.delayMillis(10);
        }
    }

private:
    static size_t moved(uint32_t key, size_t at, size_t count) {
        constexpr size_t kJump = 10;
        if (key == key::kRight)
            return (at + 1) % count;
        if (key == key::kLeft)
            return (at + count - 1) % count;
        if (key == key::kPageDown)
            return std::min(at + kJump, count - 1);
        if (key == key::kPageUp)
            return at - std::min(at, kJump);
        if (key == key::kHome)
            return 0;
        return key == key::kEnd ? count - 1 : at;
    }

    System &_sys;
    GameTarget _target;
};

class TestDriveMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "testdrive"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<TestDriveViewer>(system, target);
    }
};

} // namespace

const MetaViewer &testdriveMetaViewer() {
    static const TestDriveMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
