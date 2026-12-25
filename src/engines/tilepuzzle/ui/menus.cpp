// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/menus.h"

#include "engines/tilepuzzle/editor/editor_screen.h"
#include "engines/tilepuzzle/game/medals.h"
#include "engines/tilepuzzle/render/text.h"
#include "engines/tilepuzzle/ui/play_screen.h"
#include "engines/tilepuzzle/ui/standing.h"
#include "engines/tilepuzzle/ui/story_screen.h"

#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

constexpr const char *kEnding = "The ending";
constexpr int kRowHeight = 13;
constexpr int kChapterHeight = 27; // two lines, and a tile beside them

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
        // With no room left below the last, where there are more above.
        _first = std::clamp(_first, std::max(0, _picked - rows() + 1), std::min(_picked, std::max(0, _count - rows())));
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
    explicit LevelScreen(size_t chapter) : _chapter(chapter) {}

    std::optional<std::string> tune(const Context &ctx) const override {
        return ctx.pack.chapterTune(ctx.pack.chapterOf(chapter().first));
    }

    void shown(Context &ctx) override {
        if (std::exchange(_telling, false))
            return;
        const bool fromLevel = !_chapters.empty();
        _chapters = standing(ctx.pack, ctx.progress);
        size_t level = levelToShow(_chapters, ctx);
        if (fromLevel) {
            _chapter = chapterOf(_chapters, level); // "Next level" may have led into another
        } else if (chapterOf(_chapters, level) != _chapter) {
            level = chapter().first;
            for (size_t i = chapter().end; i-- > chapter().first;)
                if (ctx.progress.best(ctx.pack.levels[i].file).ticks < 0)
                    level = i;
        }
        if (_medals.empty())
            for (const Pack::Entry &e : ctx.pack.levels)
                _medals.push_back(medalMoves(e.level));
        _left.clear();
        for (const Pack::Entry &e : ctx.pack.levels)
            _left.push_back(ctx.unfinished.find(e.file, e.level) != nullptr);
        _ending = _chapters.size() == 1 && isFinished(_chapters) && ctx.pack.ending.ready();
        _menu.setCount(levels() + (_ending ? 1 : 0));
        _menu.pick(int(level - chapter().first));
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
        const std::string heading = _chapters.size() > 1 ? chapter().title : "Choose a level";
        text::drawCentred(out, out.w / 2, 22, text::fitted(heading, 250), ega::kYellow);
        _menu.drawBar(out);
        if (_ending && _menu.last() > levels()) {
            const Rect r = _menu.row(levels());
            const bool picked = _menu.picked() == levels();
            if (picked)
                draw::fillRect(out, r.left, r.top, r.width(), r.height(), ega::kBlue);
            text::draw(out, r.left + 30, r.top + 1, kEnding, picked ? ega::kWhite : ega::kYellow);
        }
        for (int i = _menu.first(); i < std::min(_menu.last(), levels()); ++i) {
            const size_t level = chapter().first + size_t(i);
            const Pack::Entry &e = ctx.pack.levels[level];
            const Rect r = _menu.row(i);
            const bool picked = i == _menu.picked();
            const Progress::Best best = ctx.progress.best(e.file);
            if (picked)
                draw::fillRect(out, r.left, r.top, r.width(), r.height(), ega::kBlue);
            const uint8_t color = picked ? ega::kWhite : best.ticks >= 0 ? ega::kGrey : ega::kLightCyan;
            text::draw(out, r.left + 4, r.top + 1, std::to_string(level + 1), color);
            if (_left[level])
                for (int x = 0; x < 4; ++x)
                    draw::fillRect(out, r.left + 23 + x, r.top + 2 + x, 1, 7 - 2 * x, ega::kYellow);
            text::draw(out, r.left + 30, r.top + 1, text::fitted(e.level.title, r.width() - 132), color);
            if (best.ticks < 0)
                continue;
            const std::string time = timeText(best.ticks);
            text::draw(out, r.right - 6 - text::width(time), r.top + 1, time, ega::kLightGreen);
            drawMedal(out, medalFor(_medals[level], best.moves), r.right - 84, r.top + 1);
            if (best.moves >= 0) {
                const std::string moves = std::to_string(best.moves);
                text::draw(out, r.right - 46 - text::width(moves), r.top + 1, moves, ega::kLightGreen);
            }
        }
    }

private:
    const ChapterStanding &chapter() const { return _chapters[_chapter]; }
    int levels() const { return int(chapter().end - chapter().first); }
    void play(Context &ctx) {
        _telling = _menu.picked() == levels();
        ctx.push(_telling ? makeStoryScreen(ctx.pack.ending.story)
                          : makePlayScreen(ctx, chapter().first + size_t(_menu.picked())));
    }

    std::vector<ChapterStanding> _chapters;
    size_t _chapter;       // the one whose levels are shown
    bool _ending = false;  // it's the last row, in a game with no list of chapters
    bool _telling = false; // it's over this screen
    Menu _menu{{24, 38, 296, 38 + 11 * kRowHeight}, kRowHeight};
    std::vector<MedalMoves> _medals; // each level's
    std::vector<bool> _left;         // whether each has a game to go on with
    int _clock = 0;
};

class ChapterScreen : public Screen {
public:
    std::optional<std::string> tune(const Context &ctx) const override { return ctx.pack.titleTune(); }

    void shown(Context &ctx) override {
        if (std::exchange(_telling, false))
            return;
        _chapters = standing(ctx.pack, ctx.progress);
        _ending = isFinished(_chapters) && ctx.pack.ending.ready();
        _menu.setCount(int(_chapters.size()) + (_ending ? 1 : 0));
        // Nothing played since a chapter was opened, that's still the one picked.
        if (_opened != ctx.last)
            _menu.pick(int(chapterOf(_chapters, levelToShow(_chapters, ctx))));
    }

    void event(Context &ctx, const Event &event) override {
        if (_menu.event(event))
            open(ctx);
    }

    void update(Context &ctx, const Controls &controls, int ticks) override {
        _clock += ticks;
        _menu.update(ctx, controls);
        if (controls.select())
            open(ctx);
        else if (controls.menu())
            ctx.pop();
    }

    void draw(const Context &ctx, Surface &out) const override {
        drawFrame(ctx.art, out, _clock);
        text::drawCentred(out, out.w / 2, 22, "Choose a chapter", ega::kYellow);
        _menu.drawBar(out);
        const int chapters = int(_chapters.size());
        if (_ending && _menu.last() > chapters) {
            const Rect r = _menu.row(chapters);
            const bool picked = _menu.picked() == chapters;
            if (picked)
                draw::fillRect(out, r.left, r.top, r.width(), r.height() - 2, ega::kBlue);
            text::draw(out, r.left + 26, r.top + 8, kEnding, picked ? ega::kWhite : ega::kYellow);
            ctx.art.draw(out, Tile::kIdol, r.left + 4, r.top + 4);
        }
        for (int i = _menu.first(); i < std::min(_menu.last(), chapters); ++i) {
            const ChapterStanding &c = _chapters[size_t(i)];
            const Rect r = _menu.row(i);
            const bool picked = i == _menu.picked();
            const int levels = int(c.end - c.first);
            const bool done = c.beaten == levels;
            if (picked)
                draw::fillRect(out, r.left, r.top, r.width(), r.height() - 2, ega::kBlue);
            const uint8_t color = !c.open ? ega::kGrey : picked ? ega::kWhite : done ? ega::kGrey : ega::kLightCyan;
            text::draw(out, r.left + 26, r.top + 2, text::fitted(c.title, r.width() - 32), color);
            std::string line = std::to_string(c.beaten) + " of " + std::to_string(levels) + " beaten";
            if (c.medals > 0)
                line += ", " + std::to_string(c.medals) + (c.medals == 1 ? " medal" : " medals");
            if (!c.open)
                line = "Needs " + c.missing;
            text::draw(out, r.left + 26, r.top + 13, line, c.open ? ega::kLightGreen : ega::kLightRed);
            const Tile gem = _clock / 20 % 2 ? Tile::kGem1 : Tile::kGem2;
            ctx.art.draw(out, !c.open ? Tile::kDoorRed : done ? gem : Tile::kExitOpen, r.left + 4, r.top + 4);
        }
    }

private:
    void open(Context &ctx) {
        _telling = _menu.picked() == int(_chapters.size());
        if (_telling)
            ctx.push(makeStoryScreen(ctx.pack.ending.story));
        else if (_chapters[size_t(_menu.picked())].open) {
            _opened = ctx.last;
            ctx.push(std::make_unique<LevelScreen>(size_t(_menu.picked())));
        }
    }

    std::vector<ChapterStanding> _chapters;
    std::optional<Context::Last> _opened; // what had been played when a chapter was
    bool _ending = false;                 // it's the last row
    bool _telling = false;                // it's over this screen
    Menu _menu{{24, 38, 296, 38 + 5 * kChapterHeight}, kChapterHeight};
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
            ctx.push(makePickScreen(ctx));
        else if (_menu.picked() == 1) {
            // What's made there is told again, to be seen as a player would.
            ctx.told.clear();
            ctx.push(makeEditorScreen(ctx));
        } else
            ctx.pop();
    }

    Menu _menu{{96, 112, 224, 172}, 20};
    int _clock = 0;
};

} // namespace

std::unique_ptr<Screen> makeTitleScreen() {
    return std::make_unique<TitleScreen>();
}

std::unique_ptr<Screen> makePickScreen(const Context &ctx) {
    if (standing(ctx.pack, ctx.progress).size() > 1)
        return std::make_unique<ChapterScreen>();
    return std::make_unique<LevelScreen>(0);
}

} // namespace reluva::tilepuzzle
