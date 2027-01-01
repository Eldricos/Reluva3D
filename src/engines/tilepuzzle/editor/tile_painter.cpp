// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/tile_painter.h"

#include "engines/tilepuzzle/editor/dialogs.h"
#include "engines/tilepuzzle/editor/tile_edit.h"
#include "engines/tilepuzzle/render/text.h"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <optional>
#include <string>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr int kZoom = 16; // the canvas's screen pixels to one of the picture's
constexpr Rect kCanvas{44, 72, 44 + kTileSize *kZoom + 1, 72 + kTileSize *kZoom + 1};

constexpr int kRight = 324; // where all beside the canvas starts
constexpr int kTiles = int(Tile::kCount);
constexpr int kTileColumns = 16;
constexpr int kTileRows = 10; // that there's room for
static_assert(kTiles <= kTileRows * kTileColumns);
constexpr int kTileCell = kTileSize + 1;
constexpr int kTilesTop = kCanvas.top - 2 * kTileCell;
constexpr int kNameTop = kTilesTop + kTileRows * kTileCell + 5;

constexpr int kColorsTop = kNameTop + 36;
constexpr int kColorSize = 18;
constexpr Rect kNoColor{kRight + 8 * kColorSize + 4, kColorsTop, kRight + 9 * kColorSize + 4,
                        kColorsTop + 2 * kColorSize};

constexpr int kButtonsTop = kNoColor.bottom + 4;
constexpr int kButtonColumns = 3;
constexpr int kButtonWidth = 55;

constexpr int kPreviewZoom = 2;
constexpr int kPreviewSize = 3 * kTileSize * kPreviewZoom;
constexpr Rect kPreview{500, kColorsTop, 500 + kPreviewSize, kColorsTop + kPreviewSize};
constexpr int kFrameTicks = kTicksPerSecond / 4;

enum class Tool { kDraw, kLine, kFill, kPick, kCount };
struct Button {
    const char *label;
    uint32_t key;
};
// The tools first, in Tool's order.
constexpr Button kButtons[] = {{"Draw", 'b'},           {"Line", 'l'},   {"Fill", 'f'},    {"Pick", 'i'},
                               {"Turn", 't'},           {"Mirror", 'x'}, {"Copy", 'c'},    {"Paste", 'v'},
                               {"Clear", key::kDelete}, {"Ways", 'm'},   {"Engine's", 'e'}};

Rect buttonArea(int i) {
    const int x = kRight + i % kButtonColumns * (kButtonWidth + 1);
    const int y = kButtonsTop + i / kButtonColumns * 15;
    return {x, y, x + kButtonWidth, y + 14};
}

Rect tileArea(int i) {
    const int x = kRight + i % kTileColumns * kTileCell;
    const int y = kTilesTop + i / kTileColumns * kTileCell;
    return {x, y, x + kTileSize, y + kTileSize};
}

Rect colorArea(int i) {
    const int x = kRight + i % 8 * kColorSize;
    const int y = kColorsTop + i / 8 * kColorSize;
    return {x, y, x + kColorSize, y + kColorSize};
}

// Where nothing is drawn: two greys, as paint programs show it.
void drawNothing(Surface &out, const Rect &r) {
    draw::fillRect(out, r.left, r.top, r.width(), r.height(), ega::kBlack);
    const int w = r.width() / 2;
    const int h = r.height() / 2;
    draw::fillRect(out, r.left, r.top, w, h, ega::kDarkGrey);
    draw::fillRect(out, r.left + w, r.top + h, r.width() - w, r.height() - h, ega::kDarkGrey);
}

class TilePainter : public Dialog {
public:
    explicit TilePainter(Tile tile) : _tile(tile) {}

    bool unsaved(const Context &) const override { return _edit.isUnsaved(); }

    void shown(Context &ctx) override { reread(ctx); }

    void update(Context &, const Controls &, int ticks) override { _clock += ticks; }

    void event(Context &ctx, const Event &ev) override {
        switch (ev.type) {
        case EventType::kFocusGained:
            reread(ctx);
            break;
        case EventType::kKeyDown:
            // A change in the middle of a stroke would end up inside it.
            if (!_drawing)
                key(ctx, ev);
            break;
        case EventType::kMouseDown:
            _mouse = {ev.mouseX, ev.mouseY};
            if (!_drawing)
                press(ctx, ev.button);
            break;
        case EventType::kMouseMove:
            _mouse = {ev.mouseX, ev.mouseY};
            if (_drawing)
                drawTo(pixelAt(_mouse));
            break;
        case EventType::kMouseUp:
        case EventType::kFocusLost:
            release();
            break;
        default:
            break;
        }
    }

    void draw(const Context &, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        text::panel(out, {24, 24, out.w - 24, out.h - 24}, ega::kBlue, ega::kLightCyan);
        text::draw(out, 44, 40, std::string("The game's pictures") + (_edit.isUnsaved() ? " *" : ""), ega::kYellow, 2);
        drawCanvas(out);
        drawTiles(out);
        drawColors(out);
        drawButtons(out);
        drawPreview(out);
        drawFoot(out);
    }

private:
    // Takes the pictures as the game's file has them now: another program may have drawn in it.
    void reread(Context &ctx) {
        if (_edit.isUnsaved())
            return;
        Art art;
        const std::filesystem::path file = ctx.pack.folder / kTilesFile;
        std::error_code ec;
        if (std::filesystem::exists(file, ec))
            if (Error err = art.loadSheet(file)) {
                _message = err.message + ".";
                return;
            }
        Art here;
        _edit.showIn(here);
        if (!here.looksAs(art))
            _edit = TileEdit(art);
        _edit.showIn(ctx.art);
        _edit.showIn(_shown);
    }

    static Point pixelAt(Point p) {
        const auto along = [](int v) { return v < 0 ? -1 : v / kZoom; };
        return {along(p.x - kCanvas.left), along(p.y - kCanvas.top)};
    }
    static bool isInside(Point p) { return p.x >= 0 && p.y >= 0 && p.x < kTileSize && p.y < kTileSize; }

    // The mouse

    void press(Context &ctx, MouseButton button) {
        _message.clear();
        const bool left = button == MouseButton::kLeft;
        if (const Point p = pixelAt(_mouse); isInside(p)) {
            if (left || button == MouseButton::kRight)
                pressCanvas(p, left ? _color : kClear);
            return;
        }
        if (!left)
            return;
        for (int i = 0; i < kTiles; ++i)
            if (tileArea(i).contains(_mouse))
                return pick(Tile(i));
        for (int i = 0; i < int(palette().size()); ++i)
            if (colorArea(i).contains(_mouse))
                _color = uint8_t(i);
        if (kNoColor.contains(_mouse))
            _color = kClear;
        for (int i = 0; i < int(std::size(kButtons)); ++i)
            if (buttonArea(i).contains(_mouse)) {
                Event ev;
                ev.key = kButtons[i].key;
                return key(ctx, ev);
            }
    }

    void pressCanvas(Point p, uint8_t color) {
        if (_tool == Tool::kPick) {
            _color = _edit.pixels(_tile)[size_t(p.y * kTileSize + p.x)];
            _tool = Tool::kDraw;
            return;
        }
        if (_tool == Tool::kFill)
            return change([&] { _edit.fill(_tile, p, color); });
        _edit.begin(_tile);
        _drawing = true;
        _stroke = color;
        _from = _last = p;
        drawTo(p);
    }

    void drawTo(Point p) {
        if (_tool == Tool::kLine)
            _edit.restart();
        _edit.line(_tile, _tool == Tool::kLine ? _from : _last, p, _stroke);
        _last = p;
        _edit.showIn(_shown);
    }

    void release() {
        if (std::exchange(_drawing, false))
            _edit.commit();
    }

    // Keys and buttons

    void pick(Tile tile) {
        _tile = tile;
        _clock = 0;
        _message.clear();
    }

    template<typename Change>
    void change(const Change &what) {
        _edit.begin(_tile);
        what();
        _edit.commit();
        _edit.showIn(_shown);
    }

    void key(Context &ctx, const Event &ev) {
        for (const auto &[arrow, way] :
             {std::pair(key::kUp, Direction::kUp), std::pair(key::kRight, Direction::kRight),
              std::pair(key::kDown, Direction::kDown), std::pair(key::kLeft, Direction::kLeft)}) {
            if (ev.key != arrow)
                continue;
            if (ev.mods & keymod::kCtrl)
                return change([&, d = way] { _edit.shift(_tile, d); });
            const int to = int(_tile) + stepX(way) + stepY(way) * kTileColumns;
            return to >= 0 && to < kTiles ? pick(Tile(to)) : void();
        }
        if (ev.repeat && ev.key != 'z' && ev.key != 'y')
            return;
        _message.clear();
        if (ev.mods & keymod::kCtrl)
            return controlKey(ctx, ev.key);
        switch (ev.key) {
        case key::kEscape:
            return leave(ctx);
        case 't':
            return change([&] { _edit.set(_tile, rotated(_edit.pixels(_tile))); });
        case 'x':
            return change([&] { _edit.set(_tile, mirrored(_edit.pixels(_tile))); });
        case 'c':
            _copied = _edit.pixels(_tile);
            _message = "Copied. Go to another tile, and paste it there (V).";
            return;
        case 'v':
            if (_copied)
                change([&] { _edit.set(_tile, *_copied); });
            else
                _message = "There's nothing to paste yet: copy a picture first (C).";
            return;
        case key::kDelete:
        case key::kBackspace:
            return change([&] {
                TilePixels nothing;
                nothing.fill(kClear);
                _edit.set(_tile, nothing);
            });
        case 'e':
            return change([&] { _edit.set(_tile, _edit.own(_tile)); });
        case 'm':
            return makeWays();
        default:
            for (int i = 0; i < int(Tool::kCount); ++i)
                if (kButtons[i].key == ev.key)
                    _tool = Tool(i);
        }
    }

    void controlKey(Context &ctx, uint32_t key) {
        if (key == 's') {
            save(ctx);
        } else if (key == 'z' || key == 'y') {
            if (key == 'z' ? _edit.undo(_tile) : _edit.redo(_tile))
                _edit.showIn(_shown);
            else
                _message = key == 'z' ? "There's nothing to undo." : "There's nothing to redo.";
        }
    }

    void makeWays() {
        const auto others = otherWays(_tile, _edit.pixels(_tile));
        if (others.empty()) {
            _message = "This one has no picture that could be made by turning or mirroring it.";
            return;
        }
        change([&] {
            for (const auto &[tile, picture] : others)
                _edit.set(tile, picture);
        });
        _message = "Made from this one: ";
        for (const auto &[tile, picture] : others)
            _message += std::string(&tile == &others.front().first ? "" : "; ") + tileName(tile);
        _message += ".";
    }

    bool save(Context &ctx) {
        if (Error err = _edit.save(ctx.pack.folder / kTilesFile)) {
            _message = "Not saved: " + err.message + ".";
            return false;
        }
        _edit.showIn(ctx.art);
        _message = "Saved.";
        return true;
    }

    void leave(Context &ctx) {
        if (!_edit.isUnsaved())
            return ctx.pop();
        ctx.push(makeQuestion("The pictures aren't saved.", {"Save and leave", "Leave without saving", "Go on drawing"},
                              [this](Context &c, size_t answer) {
                                  if (answer == 1 || (answer == 0 && save(c)))
                                      c.pop();
                              }));
    }

    // Drawing

    void drawCanvas(Surface &out) const {
        draw::fillRect(out, kCanvas.left, kCanvas.top, kCanvas.width(), kCanvas.height(), ega::kDarkGrey);
        const TilePixels &picture = _edit.pixels(_tile);
        for (int y = 0; y < kTileSize; ++y)
            for (int x = 0; x < kTileSize; ++x) {
                const int left = kCanvas.left + x * kZoom + 1;
                const int top = kCanvas.top + y * kZoom + 1;
                const uint8_t c = picture[size_t(y * kTileSize + x)];
                if (c == kClear)
                    drawNothing(out, {left, top, left + kZoom - 1, top + kZoom - 1});
                else
                    draw::fillRect(out, left, top, kZoom - 1, kZoom - 1, c);
            }
        draw::frameRect(out, kCanvas.left - 1, kCanvas.top - 1, kCanvas.width() + 2, kCanvas.height() + 2,
                        ega::kLightCyan);
        if (const Point p = pixelAt(_mouse); isInside(p)) {
            draw::frameRect(out, kCanvas.left + p.x * kZoom, kCanvas.top + p.y * kZoom, kZoom + 1, kZoom + 1,
                            ega::kWhite);
            draw::frameRect(out, kCanvas.left + p.x * kZoom + 1, kCanvas.top + p.y * kZoom + 1, kZoom - 1, kZoom - 1,
                            ega::kBlack);
        }
    }

    void drawTiles(Surface &out) const {
        draw::fillRect(out, kRight - 1, kTilesTop - 1, kTileColumns * kTileCell + 1, kTileRows * kTileCell + 1,
                       ega::kBlack);
        for (int i = 0; i < kTiles; ++i) {
            const Rect r = tileArea(i);
            _shown.draw(out, Tile(i), r.left, r.top);
            if (_edit.isGames(Tile(i)))
                draw::frameRect(out, r.left - 1, r.top - 1, kTileSize + 2, kTileSize + 2, ega::kLightGreen);
        }
        const Rect r = tileArea(int(_tile));
        draw::frameRect(out, r.left - 1, r.top - 1, kTileSize + 2, kTileSize + 2, ega::kYellow);
        text::draw(out, kRight, kNameTop, tileName(_tile), ega::kYellow);
        const bool empty = !_edit.isGames(_tile) && _edit.pixels(_tile) != _edit.own(_tile);
        text::draw(out, kRight, kNameTop + 12,
                   empty                  ? "Empty: the engine's own is shown."
                   : _edit.isGames(_tile) ? "The game's own."
                                          : "The engine's own.",
                   ega::kGrey);
        if (isLinked(_tile))
            text::draw(out, kRight, kNameTop + 24, "Magenta and pink become its link colour.", ega::kGrey);
    }

    void drawColors(Surface &out) const {
        const auto chosen = [&out](const Rect &r) {
            draw::frameRect(out, r.left, r.top, r.width(), r.height(), ega::kWhite);
            draw::frameRect(out, r.left + 1, r.top + 1, r.width() - 2, r.height() - 2, ega::kBlack);
        };
        for (int i = 0; i < int(palette().size()); ++i) {
            const Rect r = colorArea(i);
            draw::fillRect(out, r.left, r.top, r.width(), r.height(), uint8_t(i));
            if (_color == i)
                chosen(r);
        }
        drawNothing(out, kNoColor);
        if (_color == kClear)
            chosen(kNoColor);
    }

    void drawButtons(Surface &out) const {
        for (int i = 0; i < int(std::size(kButtons)); ++i) {
            const Rect r = buttonArea(i);
            const bool chosen = _tool == Tool(i);
            draw::fillRect(out, r.left, r.top, r.width(), r.height(), chosen ? ega::kYellow : ega::kCyan);
            text::draw(out, r.left + 4, r.top + 3, kButtons[i].label, chosen ? ega::kBlack : ega::kWhite);
        }
    }

    // The tile as the game shows it: ground beside itself, a thing on the floor, or one in each link colour.
    void drawPreview(Surface &out) const {
        Surface small;
        small.create(3 * kTileSize, 3 * kTileSize, PixelFormat::kCLUT8);
        const Tile tile = _clock / kFrameTicks % 2 ? otherFrame(_tile) : _tile;
        for (int i = 0; i < 9; ++i) {
            const int x = i % 3 * kTileSize;
            const int y = i / 3 * kTileSize;
            if (!isOfGround(tile))
                _shown.draw(small, Tile::kFloor, x, y);
            if (isLinked(tile)) {
                if (i < kLinkColors)
                    _shown.drawLinked(small, tile, i, x, y);
            } else if (isOfGround(tile) || i == 4) {
                _shown.draw(small, tile, x, y);
            }
        }
        for (int y = 0; y < kPreviewSize; ++y)
            for (int x = 0; x < kPreviewSize; ++x)
                out.row(kPreview.top + y)[kPreview.left + x] = small.row(y / kPreviewZoom)[x / kPreviewZoom];
        draw::frameRect(out, kPreview.left - 1, kPreview.top - 1, kPreviewSize + 2, kPreviewSize + 2, ega::kLightCyan);
    }

    void drawFoot(Surface &out) const {
        constexpr std::pair<const char *, const char *> kLines[] = {
            {"Left, right button", "draw with the colour picked; make see-through"},
            {"B  L  F  I", "draw freely, a line, fill an area, pick up a colour"},
            {"T  X  Ctrl+arrows", "turn the picture, mirror it, move it by a pixel"},
            {"C  V  Del", "copy, paste, clear: an empty picture leaves the engine's own"},
            {"M  E", "make the other ways it goes from this one; the engine's own again"},
            {"Arrows", "another tile; a green frame marks those the game has its own of"},
            {"Ctrl+Z  Ctrl+Y  Ctrl+S", "undo, redo, save"},
        };
        int y = kCanvas.bottom + 10;
        text::draw(out, 44, y, text::fitted(_message, out.w - 88), ega::kWhite);
        y += 14;
        for (const auto &[keys, what] : kLines) {
            text::draw(out, 44, y, keys, ega::kLightGreen);
            text::draw(out, 190, y, what, ega::kLightCyan);
            y += 12;
        }
        text::draw(out, 44, y, "Esc", ega::kLightGreen);
        text::draw(out, 190, y, "back to the level", ega::kLightCyan);
    }

    Tile _tile;
    TileEdit _edit{Art()};
    Art _shown; // with the pictures as they are now
    Tool _tool = Tool::kDraw;
    uint8_t _color = ega::kWhite;
    std::optional<TilePixels> _copied;
    std::string _message;
    Point _mouse{-1, -1};
    bool _drawing = false;
    uint8_t _stroke = kClear; // the colour being drawn with
    Point _from;              // the pixel a stroke started on, and the last it came to
    Point _last;
    int _clock = 0;
};

} // namespace

std::unique_ptr<Screen> makeTilePainter(Tile tile) {
    return std::make_unique<TilePainter>(tile);
}

} // namespace reluva::tilepuzzle
