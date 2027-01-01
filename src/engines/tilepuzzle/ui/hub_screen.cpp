// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/hub_screen.h"

#include "engines/tilepuzzle/render/text.h"
#include "engines/tilepuzzle/render/view.h"
#include "engines/tilepuzzle/ui/map_screen.h"
#include "engines/tilepuzzle/ui/menu.h"
#include "engines/tilepuzzle/ui/menus.h"
#include "engines/tilepuzzle/ui/play_screen.h"
#include "engines/tilepuzzle/ui/standing.h"
#include "graphics/draw.h"

#include <iterator>
#include <optional>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

constexpr int kStatusHeight = 24;
constexpr int kRowHeight = 13;

enum class Choice { kGoOn, kMap, kLists, kRestart, kLeave };
constexpr std::pair<Choice, const char *> kChoices[] = {{Choice::kGoOn, "Go on"},
                                                        {Choice::kMap, "Look at the map"},
                                                        {Choice::kLists, "List of levels"},
                                                        {Choice::kRestart, "Back to the start"},
                                                        {Choice::kLeave, "Leave"}};
constexpr Rect kCard{70, 44, 250, 44 + 26 + int(std::size(kChoices)) * kRowHeight + 8};

// The hub with its player on the door to that level, if there is one.
Level startingAt(Level hub, const std::string &file) {
    std::optional<Cell> door;
    for (int y = 0; y < hub.height() && !file.empty(); ++y)
        for (int x = 0; x < hub.width() && !door; ++x)
            if (hub.door(x, y) == file)
                door = Cell{x, y};
    if (!door)
        return hub;
    for (int y = 0; y < hub.height(); ++y)
        for (int x = 0; x < hub.width(); ++x)
            if (hub.thing(x, y).kind == ThingKind::kPlayer)
                hub.setThing(x, y, {});
    hub.setThing(door->x, door->y, defaultThing(ThingKind::kPlayer));
    return hub;
}

// Nobody is hurried on the way to a level.
Level withoutTime(Level hub) {
    hub.timeLimit = 0;
    return hub;
}

class HubScreen : public Screen {
public:
    HubScreen(const Level &hub, std::string tune, std::string door, bool test)
        : _hub(withoutTime(hub)), _tune(std::move(tune)), _test(test), _door(std::move(door)),
          _world(startingAt(_hub, _door)) {
        _menu.setCount(int(std::size(kChoices)));
    }

    std::optional<std::string> tune(const Context &) const override { return _tune; }
    bool isPlay() const override { return !_paused; }

    void shown(Context &ctx) override {
        _chapters = standing(ctx.pack, ctx.progress);
        // The last life may have shut the chapter the player was in, with them behind its gates.
        const std::optional<size_t> level = ctx.pack.levelIn(_door);
        if (!_test && level && !_chapters[chapterOf(_chapters, *level)].open)
            return begin(ctx, _door = {});
        look(ctx);
    }

    void event(Context &ctx, const Event &event) override {
        if (_paused) {
            if (_menu.event(event))
                choose(ctx);
        } else if (event.type == EventType::kFocusLost) {
            pause();
        } else if (event.type == EventType::kMouseDown && event.button == MouseButton::kLeft) {
            goIn(ctx);
        }
    }

    void update(Context &ctx, const Controls &controls, int ticks) override {
        _clock += ticks;
        if (_paused) {
            _menu.update(ctx, controls);
            if (controls.select())
                choose(ctx);
            else if (controls.menu())
                _paused = false;
            return;
        }
        if (controls.menu())
            return pause();
        if (controls.map())
            return map(ctx);
        if (controls.restart())
            return begin(ctx, {});
        if (controls.select())
            return goIn(ctx);
        walk(ctx, controls, ticks);
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        const Rect area(0, 0, out.w, out.h - kStatusHeight);
        const Point at = placeOf(_world.player());
        const View view =
            View::around(area, _world.width(), _world.height(), {at.x + kTileSize / 2, at.y + kTileSize / 2});
        drawWorld(out, ctx.art, _world, view, _clock);
        if (_world.dark())
            drawDark(out, _world, view, _clock);
        drawStatus(ctx, out);
        const Mover &p = _world.player();
        const bool low = view.origin.y + at.y < area.height() / 2;
        if (_paused)
            drawCard(out);
        else if (p.left > 0)
            return;
        else if (_world.ground(p.x, p.y) == Ground::kSign)
            text::message(out, area, low, text::wrapped(signText(), text::kMessageColumns), ega::kBrown, ega::kYellow);
        else if (_world.ground(p.x, p.y) == Ground::kLevelDoor)
            text::message(out, area, low, doorText(ctx), ega::kBlue, ega::kLightCyan);
    }

private:
    // Has the doors and gates as the player's progress leaves them.
    void look(const Context &ctx) {
        _world.setOpened(_test ? uint8_t((1 << std::min(ctx.pack.chapters.size(), size_t(kLinkColors))) - 1)
                               : openedColors(ctx.pack, _chapters));
        for (int y = 0; y < _hub.height(); ++y)
            for (int x = 0; x < _hub.width(); ++x) {
                if (_hub.ground(x, y) != Ground::kLevelDoor)
                    continue;
                const std::optional<size_t> level = ctx.pack.levelIn(_hub.door(x, y));
                LevelDoor door;
                door.open = level && (_test || _chapters[chapterOf(_chapters, *level)].open);
                if (level && !_test) {
                    const Pack::Entry &e = ctx.pack.levels[*level];
                    const Progress::Best best = ctx.progress.best(e.file);
                    door.beaten = best.ticks >= 0;
                    door.medal = medalFor(medalMoves(e.level), best.moves);
                }
                _world.setLevelDoor(x, y, door);
            }
    }

    void begin(const Context &ctx, const std::string &door) {
        _world = World(startingAt(_hub, door));
        _tapped = Direction::kNone;
        look(ctx);
    }

    void walk(Context &ctx, const Controls &controls, int ticks) {
        if (controls.pressed() != Direction::kNone)
            _tapped = controls.pressed();
        for (int i = 0; i < ticks && _world.status() == Status::kPlaying; ++i) {
            Direction way = controls.held();
            // A tap during a step counts for the next one, however short it was.
            if (_world.ready() && _tapped != Direction::kNone)
                way = std::exchange(_tapped, Direction::kNone);
            _world.tick(way);
            ctx.sounds.play(_world.happened());
        }
        if (_world.status() == Status::kPlaying)
            _over = 0;
        else if ((_over += ticks) >= 2 * kTicksBeforeNext)
            _world.status() == Status::kWon ? ctx.pop() : begin(ctx, _door);
    }

    std::optional<size_t> levelHere(const Context &ctx) const {
        const Mover &p = _world.player();
        return p.left > 0 ? std::nullopt : ctx.pack.levelIn(_hub.door(p.x, p.y));
    }

    void goIn(Context &ctx) {
        const std::optional<size_t> level = levelHere(ctx);
        if (!level || _world.status() != Status::kPlaying ||
            !_world.levelDoor(_world.player().x, _world.player().y).open)
            return;
        const Pack::Entry &e = ctx.pack.levels[*level];
        if (_test)
            return ctx.push(makeTestScreen(e.level, ctx.pack.levelTune(*level), nullptr));
        _door = _hub.door(_world.player().x, _world.player().y);
        _kept = ctx.progress.setLastDoor(_door);
        ctx.push(makePlayScreen(ctx, *level));
    }

    void pause() {
        _paused = true;
        _menu.pick(0);
    }

    void map(Context &ctx) { ctx.push(makeMapScreen(_world, _hub.title, beatenText())); }

    void choose(Context &ctx) {
        _paused = false;
        switch (kChoices[_menu.picked()].first) {
        case Choice::kMap:
            return map(ctx);
        case Choice::kLists:
            return ctx.push(makeListScreen(ctx));
        case Choice::kRestart:
            return begin(ctx, {});
        case Choice::kLeave:
            return ctx.pop();
        default:
            return;
        }
    }

    std::string beatenText() const {
        int beaten = 0;
        for (const ChapterStanding &chapter : _chapters)
            beaten += chapter.beaten;
        return std::to_string(beaten) + " of " + std::to_string(_chapters.back().end) + " beaten";
    }

    // What's said on a door: where it leads, how the player has done there, and what to do.
    std::vector<std::string> doorText(const Context &ctx) const {
        const std::optional<size_t> level = levelHere(ctx);
        if (!level)
            return {"There's nothing behind this door."};
        const Pack::Entry &e = ctx.pack.levels[*level];
        std::vector<std::string> lines =
            text::wrapped(std::to_string(*level + 1) + ". " + e.level.title, text::kMessageColumns);
        const ChapterStanding &chapter = _chapters[chapterOf(_chapters, *level)];
        if (!_test && !chapter.open) {
            lines.push_back("Shut. It needs " + chapter.missing + ".");
            return lines;
        }
        const Progress::Best best = _test ? Progress::Best{} : ctx.progress.best(e.file);
        if (best.ticks >= 0) {
            const Medal medal = medalFor(medalMoves(e.level), best.moves);
            lines.push_back(bestText(best) +
                            (medal == Medal::kNone ? "" : ", " + std::string(medalName(medal)) + " medal"));
            if (e.level.count(ThingKind::kTreasure) > 0)
                lines.push_back(treasuresText(best.treasures, e.level) + " found");
        }
        const bool left = !_test && ctx.unfinished.find(e.file, e.level) != nullptr;
        lines.emplace_back(left ? "Select: go on where you left" : "Select: go in");
        return lines;
    }

    std::string signText() const {
        const std::string text = _hub.signText(_world.player().x, _world.player().y);
        return text.empty() ? "The sign is blank." : text;
    }

    void drawStatus(const Context &ctx, Surface &out) const {
        const int top = out.h - kStatusHeight;
        draw::fillRect(out, 0, top, out.w, kStatusHeight, ega::kBlue);
        draw::fillRect(out, 0, top, out.w, 1, ega::kLightBlue);
        const std::string beaten = beatenText();
        text::draw(out, 6, top + 8, beaten, ega::kLightGreen);
        int left = 6 + text::width(beaten) + 10;
        if (!_test && ctx.pack.lives > 0) {
            const std::string lives = std::to_string(ctx.progress.lives(ctx.pack.lives));
            ctx.art.draw(out, Tile::kPlayerDown1, left, top + 5);
            text::draw(out, left + 18, top + 8, lives, ega::kWhite);
            left += 18 + text::width(lives) + 10;
        }
        for (int c = 0; c < kKeyColors; ++c)
            if (_world.keys(c) > 0) {
                ctx.art.drawKeyed(out, Tile(int(Tile::kKeyRed) + c), c, left, top + 5);
                left += 18;
            }
        for (int k = int(ThingKind::kSpikedBoots); k <= int(ThingKind::kLantern); ++k)
            if (_world.wears(ThingKind(k))) {
                ctx.art.draw(out, Art::thingTile({ThingKind(k), Direction::kNone}), left, top + 5);
                left += 18;
            }
        const std::string title = text::fitted(_kept ? "Your place can't be kept" : _hub.title, out.w - 6 - left);
        text::draw(out, out.w - 6 - text::width(title), top + 8, title, _kept ? ega::kLightRed : ega::kLightCyan);
    }

    void drawCard(Surface &out) const {
        text::panel(out, kCard, ega::kBlue, ega::kWhite);
        text::drawCentred(out, out.w / 2, kCard.top + 8, "Paused", ega::kYellow);
        for (int i = 0; i < int(std::size(kChoices)); ++i) {
            const Rect r = _menu.row(i);
            const bool picked = i == _menu.picked();
            if (picked)
                draw::fillRect(out, r.left, r.top - 2, r.width(), r.height() - 1, ega::kBlack);
            text::drawCentred(out, out.w / 2, r.top, kChoices[i].second, picked ? ega::kYellow : ega::kLightCyan);
        }
    }

    const Level _hub;
    const std::string _tune;
    const bool _test;
    std::string _door; // the level gone in to last, by its file: where the player is put after an accident
    World _world;
    std::vector<ChapterStanding> _chapters;
    Error _kept; // the place, as it was gone in
    Direction _tapped = Direction::kNone;
    bool _paused = false;
    Menu _menu{{kCard.left + 6, kCard.top + 26, kCard.right - 6, kCard.bottom}, kRowHeight};
    int _over = 0; // ticks since the player died, or went out by an exit
    int _clock = 0;
};

} // namespace

std::unique_ptr<Screen> makeHubScreen(const Context &ctx) {
    return std::make_unique<HubScreen>(ctx.pack.hub.level, ctx.pack.levelTune(Pack::kHub), ctx.progress.lastDoor(),
                                       false);
}

std::unique_ptr<Screen> makeHubTest(const Level &hub, std::string tune) {
    return std::make_unique<HubScreen>(hub, std::move(tune), std::string(), true);
}

} // namespace reluva::tilepuzzle
