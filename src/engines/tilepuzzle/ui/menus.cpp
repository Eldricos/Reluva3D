// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/menus.h"

#include "engines/tilepuzzle/editor/editor_screen.h"
#include "engines/tilepuzzle/game/medals.h"
#include "engines/tilepuzzle/render/text.h"
#include "engines/tilepuzzle/ui/play_screen.h"

#include <algorithm>
#include <iterator>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

constexpr int kRowHeight = 13;

// A temple's wall all around the screen, torches in it.
void drawFrame(const Art &art, Surface &out, int clock) {
    draw::fill(out, ega::kBlack);
    const int columns = out.w / kTileSize;
    const int rows = (out.h + kTileSize - 1) / kTileSize;
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x) {
            if (x > 0 && y > 0 && x < columns - 1 && y < rows - 1)
                continue;
            Tile tile = Tile::kWall;
            if (y == 0 && (x == 4 || x == columns - 5))
                tile = (clock / 12 + x) % 2 ? Tile::kTorch1 : Tile::kTorch2;
            else if ((x == 0 || x == columns - 1) && (y == 0 || y == rows - 1))
                tile = Tile::kIdol;
            art.draw(out, tile, x * kTileSize, y * kTileSize);
        }
}

// A list with one row picked, by the controls or the mouse.
class Menu {
public:
    Menu(const Rect &area, int rowHeight) : _area(area), _rowHeight(rowHeight) {}
    int picked() const { return _picked; }
    void setCount(int count) { _count = count; }
    void pick(int row) {
        _picked = std::clamp(row, 0, std::max(0, _count - 1));
        _first = std::clamp(_first, std::max(0, _picked - rows() + 1), _picked);
    }
    void scroll(int by) { _first = std::clamp(_first + by, 0, std::max(0, _count - rows())); }
    int first() const { return _first; }
    int last() const { return std::min(_count, _first + rows()); }
    Rect row(int i) const {
        const int top = _area.top + (i - _first) * _rowHeight;
        return {_area.left, top, _area.right, top + _rowHeight};
    }
    // The row under the mouse; -1 for none.
    int at(int x, int y) const {
        for (int i = _first; i < last(); ++i)
            if (row(i).contains(x, y))
                return i;
        return -1;
    }
    // Whether the event chose the row picked.
    bool event(const Event &ev) {
        if (ev.type == EventType::kMouseWheel)
            scroll(-ev.wheelY);
        const bool click = ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft;
        if (!click && ev.type != EventType::kMouseMove)
            return false;
        const int row = at(ev.mouseX, ev.mouseY);
        if (row >= 0)
            _picked = row;
        return click && row >= 0;
    }
    void update(Context &ctx, const Controls &controls) {
        const int by = stepY(controls.repeated());
        if (by == 0 || _count == 0)
            return;
        pick((_picked + by + _count) % _count);
        ctx.sounds.tick();
    }
    // Beside a list that's too long, shows which part of it is on the screen.
    void drawBar(Surface &out) const {
        if (_count <= rows())
            return;
        const int height = rows() * _rowHeight;
        const int top = height * _first / _count;
        const int bottom = height * last() / _count;
        draw::fillRect(out, _area.right + 2, _area.top, 3, height, ega::kDarkGrey);
        draw::fillRect(out, _area.right + 2, _area.top + top, 3, bottom - top, ega::kLightCyan);
    }

private:
    int rows() const { return _area.height() / _rowHeight; }

    Rect _area;
    int _rowHeight;
    int _count = 0;
    int _picked = 0;
    int _first = 0;
};

class LevelScreen : public Screen {
public:
    std::optional<std::string> tune(const Context &ctx) const override { return ctx.pack.titleTune(); }

    void shown(Context &ctx) override {
        if (_medals.empty())
            for (const Pack::Entry &e : ctx.pack.levels)
                _medals.push_back(medalMoves(e.level));
        _menu.setCount(int(ctx.pack.levels.size()));
        _menu.pick(int(ctx.progress.next(ctx.pack)));
    }

    void event(Context &ctx, const Event &event) override {
        if (_menu.event(event))
            play(ctx);
    }

    void update(Context &ctx, const Controls &controls, int ticks) override {
        _clock += ticks;
        _menu.update(ctx, controls);
        if (controls.select())
            play(ctx);
        else if (controls.menu())
            ctx.pop();
    }

    void draw(const Context &ctx, Surface &out) const override {
        drawFrame(ctx.art, out, _clock);
        text::drawCentred(out, out.w / 2, 22, "Choose a level", ega::kYellow);
        _menu.drawBar(out);
        for (int i = _menu.first(); i < _menu.last(); ++i) {
            const Pack::Entry &e = ctx.pack.levels[size_t(i)];
            const Rect r = _menu.row(i);
            const bool picked = i == _menu.picked();
            const Progress::Best best = ctx.progress.best(e.file);
            if (picked)
                draw::fillRect(out, r.left, r.top, r.width(), r.height(), ega::kBlue);
            const uint8_t color = picked ? ega::kWhite : best.ticks >= 0 ? ega::kGrey : ega::kLightCyan;
            text::draw(out, r.left + 4, r.top + 1, std::to_string(i + 1), color);
            text::draw(out, r.left + 28, r.top + 1, text::fitted(e.level.title, r.width() - 130), color);
            if (best.ticks < 0)
                continue;
            const std::string time = timeText(best.ticks);
            text::draw(out, r.right - 6 - text::width(time), r.top + 1, time, ega::kLightGreen);
            drawMedal(out, medalFor(_medals[size_t(i)], best.moves), r.right - 84, r.top + 1);
            if (best.moves >= 0) {
                const std::string moves = std::to_string(best.moves);
                text::draw(out, r.right - 46 - text::width(moves), r.top + 1, moves, ega::kLightGreen);
            }
        }
    }

private:
    void play(Context &ctx) { ctx.push(makePlayScreen(ctx, size_t(_menu.picked()))); }

    Menu _menu{{24, 38, 296, 38 + 11 * kRowHeight}, kRowHeight};
    std::vector<MedalMoves> _medals; // each level's
    int _clock = 0;
};

class TitleScreen : public Screen {
public:
    TitleScreen() { _menu.setCount(int(std::size(kItems))); }

    std::optional<std::string> tune(const Context &ctx) const override { return ctx.pack.titleTune(); }

    void event(Context &ctx, const Event &event) override {
        if (_menu.event(event))
            choose(ctx);
    }

    void update(Context &ctx, const Controls &controls, int ticks) override {
        _clock += ticks;
        _menu.update(ctx, controls);
        if (controls.select())
            choose(ctx);
        else if (controls.menu())
            ctx.pop();
    }

    void draw(const Context &ctx, Surface &out) const override {
        drawFrame(ctx.art, out, _clock);
        const int room = out.w - 2 * kTileSize - 8;
        int scale = 3;
        while (scale > 1 && text::width(ctx.pack.title, scale) > room)
            --scale;
        text::drawCentred(out, out.w / 2, 44, text::fitted(ctx.pack.title, room / scale), ega::kYellow, scale);
        if (!ctx.pack.author.empty())
            text::drawCentred(out, out.w / 2, 82, text::fitted("by " + ctx.pack.author, room), ega::kGrey);
        for (int i = 0; i < int(std::size(kItems)); ++i) {
            const bool picked = i == _menu.picked();
            const Rect r = _menu.row(i);
            text::drawCentred(out, out.w / 2, r.top + 4, kItems[i], picked ? ega::kWhite : ega::kCyan);
            if (picked) {
                const Tile gem = _clock / 20 % 2 ? Tile::kGem1 : Tile::kGem2;
                ctx.art.draw(out, gem, r.left, r.top);
                ctx.art.draw(out, gem, r.right - kTileSize, r.top);
            }
        }
    }

private:
    static constexpr const char *kItems[] = {"Play", "Level Editor", "Quit"};

    void choose(Context &ctx) {
        if (_menu.picked() == 0)
            ctx.push(makeLevelScreen());
        else if (_menu.picked() == 1)
            ctx.push(makeEditorScreen(ctx));
        else
            ctx.pop();
    }

    Menu _menu{{96, 112, 224, 172}, 20};
    int _clock = 0;
};

} // namespace

std::unique_ptr<Screen> makeTitleScreen() {
    return std::make_unique<TitleScreen>();
}

std::unique_ptr<Screen> makeLevelScreen() {
    return std::make_unique<LevelScreen>();
}

} // namespace reluva::tilepuzzle
