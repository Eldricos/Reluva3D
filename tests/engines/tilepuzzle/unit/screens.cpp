// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Single screens and what they do with a game, where getting there in
// tilepuzzle.engine would take a whole game played through.

#include "audio/mixer.h"
#include "common/headless_system.h"
#include "engines/tilepuzzle/audio/music.h"
#include "engines/tilepuzzle/audio/sounds.h"
#include "engines/tilepuzzle/editor/dialogs.h"
#include "engines/tilepuzzle/editor/game_list.h"
#include "engines/tilepuzzle/editor/game_screen.h"
#include "engines/tilepuzzle/editor/solution_screen.h"
#include "engines/tilepuzzle/editor/story_editor.h"
#include "engines/tilepuzzle/editor/tile_painter.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/ui/hub_screen.h"
#include "engines/tilepuzzle/ui/menus.h"
#include "engines/tilepuzzle/ui/play_screen.h"
#include "engines/tilepuzzle/ui/screen.h"
#include "engines/tilepuzzle/ui/story_screen.h"
#include "graphics/draw.h"
#include "engines/tilepuzzle/render/view.h"
#include "tests/engines/tilepuzzle/pictures.h"
#include "tests/support/test.h"

#include <cstring>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace reluva;
using namespace reluva::tilepuzzle;

namespace {

// A game and its screens, as the engine keeps them.
class Stage {
public:
    explicit Stage(const fs::path &folder)
        : _sounds(_mixer, folder), _music(_sys, nullptr, folder, {}),
          ctx{{}, {}, Progress(folder / "saves"), Unfinished(folder / "saves"), _sounds, _music, _sys, {}, {}, {}, 0},
          saved(ctx.pack) {
        ctx.pack.folder = folder;
    }

private:
    HeadlessSystem _sys;
    Controls _controls{{}};
    audio::Mixer _mixer{22050};
    Sounds _sounds;
    Music _music;

public:
    Context ctx;
    Pack saved; // what the game screen takes for the game's files
    std::string takenOff;

    void open(std::unique_ptr<Screen> screen) {
        ctx.push(std::move(screen));
        settle();
    }
    void send(const Event &ev) {
        _screens.back()->event(ctx, ev);
        settle();
    }
    void press(uint32_t key, bool repeat = false, uint16_t mods = 0) {
        Event ev;
        ev.type = EventType::kKeyDown;
        ev.key = key;
        ev.mods = mods;
        ev.repeat = repeat;
        send(ev);
    }
    // A key that's still down, and the letter it types.
    void hold(uint32_t key, const char *text) {
        press(key, true);
        type(text);
    }
    void type(const char *text) {
        Event ev;
        ev.type = EventType::kTextInput;
        std::strncpy(ev.text, text, sizeof ev.text - 1);
        send(ev);
    }
    // Holds a key for the game's controls.
    void play(uint32_t key, int ticks) {
        Event ev;
        ev.key = key;
        for (int i = 0; i <= ticks; ++i) {
            _controls.beginFrame();
            ev.type = i == 0 ? EventType::kKeyDown : i == ticks ? EventType::kKeyUp : EventType::kNone;
            _controls.event(ev);
            _controls.endFrame(_sys, 1);
            if (_screens.empty())
                continue;
            _screens.back()->update(ctx, _controls, 1);
            settle();
        }
    }
    void click(int x, int y) {
        Event ev;
        ev.type = EventType::kMouseDown;
        ev.button = MouseButton::kLeft;
        ev.mouseX = x;
        ev.mouseY = y;
        ev.clicks = 1;
        send(ev);
    }
    // Presses a button, goes to another place and lets go there.
    void drag(MouseButton button, Point from, Point to) {
        Event ev;
        ev.button = button;
        for (const auto &[type, at] : {std::pair(EventType::kMouseDown, from), std::pair(EventType::kMouseMove, to),
                                       std::pair(EventType::kMouseUp, to)}) {
            ev.type = type;
            ev.mouseX = at.x;
            ev.mouseY = at.y;
            send(ev);
        }
    }
    size_t open() const { return _screens.size(); }
    bool unsaved() const { return _screens.back()->unsaved(ctx); }
    std::vector<uint8_t> picture() const {
        const Screen &screen = *_screens.back();
        Surface out;
        out.create(screen.width(), screen.height(), PixelFormat::kCLUT8);
        screen.draw(ctx, out);
        return out.pixels;
    }
    EditorCalls calls() {
        return {[](Context &, size_t) {},
                [](Context &) { return std::string(); },
                [](const Context &) { return false; },
                [this]() -> const Pack & { return saved; },
                [](Context &c) { c.pack.rereadTales(); },
                [this](const std::string &file) { takenOff += file; }};
    }

private:
    void settle() {
        while (ctx.popped > 0 || !ctx.pushed.empty()) {
            for (; ctx.popped > 0; --ctx.popped)
                _screens.pop_back();
            for (auto &screen : std::exchange(ctx.pushed, {}))
                _screens.push_back(std::move(screen));
            if (!_screens.empty())
                _screens.back()->shown(ctx);
        }
    }

    std::vector<std::unique_ptr<Screen>> _screens;
};

Level smallLevel(const std::string &title) {
    Level level = test::levelOf({"#####", "#@.X#", "#####"});
    level.title = title;
    return level;
}

// The middle of a row of the list of chapters.
Point chapterRow(int row) {
    return {160, 38 + row * 26 + 12};
}

void testLists(const fs::path &tmp) {
    Stage stage(tmp);
    Pack &pack = stage.ctx.pack;
    for (int i = 0; i < 19; ++i)
        pack.levels.push_back({std::to_string(i) + ".txt", smallLevel("Level"), {}});
    pack.chapters = {{"Long", {}, {}, 0}, {"Short", {}, {}, 14}};
    stage.open(makePickScreen(stage.ctx));
    // The last of a list that has to be scrolled to it.
    stage.ctx.last = {"13.txt", false};
    stage.click(chapterRow(0).x, chapterRow(0).y);
    CHECK(stage.open() == 2);
    // From there "Next level" went on into the short chapter: it's seen whole.
    stage.ctx.last = {"17.txt", false};
    Stage other(tmp);
    other.ctx.pack = pack;
    other.open(makePickScreen(other.ctx));
    other.ctx.last = stage.ctx.last;
    other.click(chapterRow(1).x, chapterRow(1).y);
    Event back;
    back.type = EventType::kNone;
    stage.ctx.push(makeStoryScreen({})); // comes and goes, as a level does
    stage.send(back);
    CHECK(stage.open() == 2 && stage.picture() == other.picture());

    // Back from a chapter with nothing played there, it's still the one picked.
    Stage looking(tmp);
    looking.ctx.pack = pack;
    looking.open(makePickScreen(looking.ctx));
    const std::vector<uint8_t> first = looking.picture();
    Event over;
    over.type = EventType::kMouseMove;
    over.mouseX = chapterRow(1).x;
    over.mouseY = chapterRow(1).y;
    looking.send(over);
    const std::vector<uint8_t> second = looking.picture();
    CHECK(first != second);
    looking.click(chapterRow(1).x, chapterRow(1).y);
    looking.ctx.pop();
    looking.send(back);
    CHECK(looking.open() == 1 && looking.picture() == second);
    // And with a level of the first played since, that is.
    looking.click(chapterRow(1).x, chapterRow(1).y);
    looking.ctx.last = {"3.txt", false, 1};
    looking.ctx.pop();
    looking.send(back);
    CHECK(looking.picture() == first);
    // The same one, once others have been.
    looking.click(chapterRow(1).x, chapterRow(1).y);
    looking.ctx.last.count = 3;
    looking.ctx.pop();
    looking.send(back);
    CHECK(looking.picture() == first);
}

// The card of a win that opens a chapter says as well what the one in the way needs.
void testCard(const fs::path &tmp) {
    std::vector<std::vector<uint8_t>> cards;
    for (const int needs : {0, 2}) {
        Stage stage(tmp / std::to_string(needs));
        Pack &pack = stage.ctx.pack;
        for (const char *file : {"a.txt", "b.txt", "c.txt"})
            pack.levels.push_back({file, smallLevel("Level"), {}});
        pack.chapters = {
            {"One", {}, {}, 0}, {"Two", {needs, &Winnings::levels}, {}, 1}, {"Three", {1, &Winnings::levels}, {}, 2}};
        stage.open(makePlayScreen(stage.ctx, 0));
        stage.play(key::kReturn, 40);
        stage.play(key::kRight, 60);
        CHECK(stage.ctx.last.beaten && stage.ctx.last.count == 1);
        cards.push_back(stage.picture());
    }
    CHECK(cards[0] != cards[1]);
}

// Once lost, a level can be started again at once, while its card still waits to be answered.
void testLosing(const fs::path &tmp) {
    std::vector<std::vector<uint8_t>> pictures;
    for (const uint32_t way : {key::kRight, key::kLeft}) { // into the water, or against the wall
        Stage stage(tmp);
        Level level = test::levelOf({"#####", "#@~X#", "#####"});
        stage.ctx.pack.levels.push_back({"a.txt", level, {}});
        stage.open(makePlayScreen(stage.ctx, 0));
        stage.play(key::kReturn, 40);
        stage.play(way, 15);
        pictures.push_back(stage.picture());
        stage.play('r', 1);
        pictures.push_back(stage.picture());
    }
    CHECK(pictures[0] != pictures[2] && pictures[1] == pictures[3]);
}

// In a game with lives there's no going back: losing a level costs one, and the last one what was won in the chapter.
void testLives(const fs::path &tmp) {
    const Level water = test::levelOf({"######", "#.@~X#", "######"});
    const auto open = [&](Stage &stage, size_t level) {
        Pack &pack = stage.ctx.pack;
        pack.lives = 3;
        if (pack.levels.empty())
            pack.levels = {{"a.txt", smallLevel("One"), {}}, {"b.txt", smallLevel("Two"), {}}, {"c.txt", water, {}}};
        pack.chapters = {{"First", {}, {}, 0}, {"Second", {}, {}, 1}};
        stage.open(makePlayScreen(stage.ctx, level));
        stage.play(key::kReturn, 40);
    };
    const auto lives = [](const Stage &stage) { return stage.ctx.progress.lives(3); };
    const auto leave = [](Stage &stage) {
        stage.play(key::kLShift, 40);
        stage.play(key::kEscape, 1);
        CHECK(stage.open() == 0);
    };
    Stage stage(tmp);
    for (const size_t level : {0, 1}) {
        open(stage, level);
        stage.play(key::kRight, 60);
        CHECK(stage.ctx.progress.best(level == 0 ? "a.txt" : "b.txt").ticks > 0);
        stage.play(key::kEscape, 1);
    }
    open(stage, 2);
    stage.play(key::kRight, 15);
    CHECK(lives(stage) == 2);
    const std::vector<uint8_t> lost = stage.picture();
    stage.play(key::kBackspace, 1);
    CHECK(stage.picture() == lost);
    // It's been paid for. One that's lost isn't kept, and a move made is what costs.
    stage.play('r', 1);
    stage.play('r', 1);
    CHECK(lives(stage) == 2);
    stage.play(key::kLeft, 15);
    stage.play('r', 1);
    CHECK(lives(stage) == 2); // it asks first
    stage.play(key::kEscape, 1);
    stage.play(key::kEscape, 1);
    stage.play(key::kUp, 1);
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 0 && stage.ctx.unfinished.last() == "c.txt");

    // Kept for the next session, as the place is; starting that again costs as well.
    Stage later(tmp);
    later.ctx.pack = stage.ctx.pack;
    CHECK(lives(later) == 2);
    later.open(makePlayScreen(later.ctx, 2));
    later.play(key::kDown, 1);
    later.play(key::kReturn, 1);
    CHECK(lives(later) == 1 && later.ctx.unfinished.last().empty());
    later.play(key::kRight, 15);
    CHECK(lives(later) == 3 && later.ctx.progress.best("b.txt").ticks < 0 &&
          later.ctx.progress.best("a.txt").ticks > 0);
    const std::vector<uint8_t> over = later.picture();
    later.play('r', 1);
    CHECK(later.picture() == over);
    leave(later);
    CHECK(later.ctx.unfinished.last().empty());

    // The last life can be given up, too.
    later.ctx.pack.lives = 1;
    CHECK(!later.ctx.progress.setLives(1));
    later.open(makePlayScreen(later.ctx, 2));
    later.play(key::kReturn, 40);
    later.play(key::kLeft, 15);
    later.play('r', 1);
    later.play(key::kReturn, 1);
    leave(later);
    CHECK(later.ctx.unfinished.last().empty());

    // A beaten level costs nothing; treasure not found in it before is worth a life.
    Stage rich(tmp / "rich");
    rich.ctx.pack.levels = {{"a.txt", test::levelOf({"#####", "#.~.#", "#V@X#", "#####"}), {}}};
    rich.ctx.pack.lives = 3;
    const auto again = [&] {
        rich.open(makePlayScreen(rich.ctx, 0));
        rich.play(key::kReturn, 40);
    };
    again();
    rich.play(key::kRight, 60);
    CHECK(lives(rich) == 3);
    rich.play(key::kEscape, 1);
    again();
    rich.play(key::kLeft, 15);
    rich.play(key::kEscape, 1); // which keeps it
    CHECK(rich.ctx.unfinished.last() == "a.txt");
    rich.play(key::kEscape, 1);
    rich.play(key::kRight, 1);
    rich.play(key::kLShift, 15);
    rich.play(key::kUp, 15);
    CHECK(lives(rich) == 3 && rich.ctx.unfinished.last().empty());
    leave(rich);
    for (int i = 0; i < 2; ++i) {
        again();
        rich.play(key::kLeft, 15);
        rich.play(key::kRight, 60);
        CHECK(lives(rich) == 4);
        rich.play(key::kEscape, 1);
    }
}

// The last life may shut the chapter the player was in: they're at the start of the hub then, or back at
// the list of chapters.
void testShutBehind(const fs::path &tmp) {
    Stage stage(tmp);
    Pack &pack = stage.ctx.pack;
    pack.lives = 3;
    pack.levels = {{"a.txt", smallLevel("One"), {}}, {"b.txt", smallLevel("Two"), {}}};
    pack.chapters = {{"First", {}, {}, 0}, {"Second", {1, &Winnings::levels}, {}, 1}};
    pack.hub.file = "hub.txt";
    pack.hub.level = startingHub(pack);
    stage.open(makeHubScreen(stage.ctx));
    const std::vector<uint8_t> start = stage.picture();
    CHECK(!stage.ctx.progress.setLastDoor("b.txt"));
    Stage later(tmp);
    later.ctx.pack = pack;
    later.open(makeHubScreen(later.ctx));
    CHECK(later.picture() == start);

    Stage listed(tmp);
    listed.ctx.pack = pack;
    listed.ctx.pack.hub = {};
    CHECK(!listed.ctx.progress.won("b.txt", pack.levels[1].level, "R20"));
    CHECK(listed.ctx.progress.best("b.txt").ticks > 0);
    listed.open(makePickScreen(listed.ctx));
    listed.click(chapterRow(1).x, chapterRow(1).y);
    CHECK(listed.open() == 2 && !listed.ctx.progress.forget({"b.txt"}));
    listed.ctx.push(makeStoryScreen({})); // comes and goes, as a level does
    listed.click(0, 0);
    listed.ctx.pop();
    listed.click(0, 0);
    CHECK(listed.open() == 1);
}

// A game that's left is gone on with as it was, can still go back, and is forgotten once it's won.
void testLeaving(const fs::path &tmp) {
    const Level level = test::levelOf({"########", "#@.*...#", "#.~...X#", "########"});
    const auto open = [&](Stage &stage) {
        stage.ctx.pack.levels.push_back({"a.txt", level, {}});
        stage.open(makePlayScreen(stage.ctx, 0));
    };
    Stage stage(tmp);
    open(stage);
    const std::vector<uint8_t> afresh = stage.picture();
    // Looked at and left, there's nothing to keep.
    stage.play(key::kReturn, 40);
    stage.play(key::kEscape, 1);
    stage.play(key::kUp, 1);
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 0 && stage.ctx.unfinished.last().empty());

    stage.open(makePlayScreen(stage.ctx, 0));
    stage.play(key::kReturn, 40);
    stage.play(key::kRight, 25);
    stage.play(key::kLShift, 20);
    stage.play(key::kEscape, 1); // which keeps it, should the program not end well
    const Unfinished unfinished(tmp / "saves");
    const Unfinished::Game *left = unfinished.find("a.txt", level);
    CHECK(left == nullptr || left->moves == 3);
    CHECK(stage.ctx.unfinished.find("a.txt", level) != nullptr);
    stage.play(key::kUp, 1);
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 0);

    // In another session; the time stands still until a key.
    Stage later(tmp);
    open(later);
    CHECK(later.picture() != afresh);
    later.play(key::kReturn, 1);
    const std::vector<uint8_t> back = later.picture();
    later.play(key::kLShift, 200);
    later.play(key::kEscape, 1);
    later.play(key::kEscape, 1);
    Stage direct(tmp);
    direct.ctx.pack = later.ctx.pack;
    direct.open(makeResumedScreen(direct.ctx, "a.txt"));
    CHECK(direct.picture() == back);
    // Lost in the water, and left: it's kept as it was before that move.
    direct.play(key::kBackspace, 1);
    direct.play(key::kBackspace, 1);
    direct.play(key::kDown, 15);
    CHECK(direct.ctx.unfinished.find("a.txt", level)->moves == 3);
    direct.play(key::kEscape, 1);
    CHECK(direct.open() == 0 && direct.ctx.unfinished.find("a.txt", level)->moves == 1);

    // Started again instead, and won.
    Stage winning(tmp);
    open(winning);
    winning.play(key::kDown, 1);
    winning.play(key::kReturn, 1);
    winning.play(key::kRight, 52);
    winning.play(key::kDown, 60);
    CHECK(winning.ctx.progress.best("a.txt").moves == 6);
    CHECK(winning.ctx.unfinished.last().empty() && Unfinished(tmp / "saves").last().empty());
    CHECK(makeResumedScreen(winning.ctx, "a.txt") == nullptr && makeResumedScreen(winning.ctx, "b.txt") == nullptr);
}

// The map stops the game, at whatever size its level is drawn.
void testMap(const fs::path &tmp) {
    for (const auto &[w, h] : {std::pair(20, 12), std::pair(60, 40), std::pair(kMaxLevelSize, kMaxLevelSize)}) {
        Stage stage(tmp / std::to_string(w));
        Level level(w, h);
        level.setThing(1, 1, {ThingKind::kPlayer, Direction::kDown});
        level.setThing(w - 2, h - 2, {ThingKind::kGem, Direction::kNone});
        level.setThing(1, 6, {ThingKind::kBeetle, Direction::kRight});
        level.setGround(w - 1, h - 1, Ground::kExit);
        stage.ctx.pack.levels.push_back({"a.txt", level, {}});
        stage.open(makePlayScreen(stage.ctx, 0));
        stage.play(key::kReturn, 40);
        stage.play('m', 1);
        CHECK(stage.open() == 2 && stage.picture().size() == size_t(640) * 400);
        const std::vector<uint8_t> map = stage.picture();
        CHECK(std::set<uint8_t>(map.begin(), map.end()).size() > 4);
        stage.play(key::kLShift, 119); // to the same moment of all that flashes
        CHECK(stage.picture() == map);
        stage.play('m', 1);
        CHECK(stage.open() == 1);
        stage.play(key::kLShift, 100);
        stage.play('m', 1);
        CHECK(stage.picture() == map);
        stage.click(5, 5);
        CHECK(stage.open() == 1);
        // It goes on with the first move.
        stage.play(key::kRight, 60);
        stage.play('m', 1);
        CHECK(stage.picture() != map);
    }
}

// The hub: into a level and back, a chapter opened, a fall, and the way out.
void testHub(const fs::path &tmp) {
    Stage stage(tmp);
    Pack &pack = stage.ctx.pack;
    pack.levels = {{"a.txt", smallLevel("One"), {}}, {"b.txt", smallLevel("Two"), {}}};
    pack.chapters = {{"Inner", {1, &Winnings::levels}, {}, 1}};
    pack.hub = {"hub.txt", test::levelOf({"########", "#_@L|L.#", "########"}), {}, {}, {}};
    pack.hub.level.setDoor(3, 1, "a.txt");
    pack.hub.level.setDoor(5, 1, "b.txt");
    pack.hub.level.timeLimit = 1;
    stage.open(makePickScreen(stage.ctx));
    const std::vector<uint8_t> atFirst = stage.picture();
    // Nothing happens but on a door.
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 1);
    stage.play(key::kRight, 60);
    CHECK(stage.picture() != atFirst); // it stands at the gate, on the door
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 2);
    // Won, the card leads back and not on, and the gate is open.
    stage.play(key::kReturn, 40);
    stage.play(key::kRight, 120);
    CHECK(stage.ctx.progress.best("a.txt").ticks > 0 && stage.ctx.progress.lastDoor() == "a.txt");
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 1);
    stage.play(key::kRight, 15);
    stage.play(key::kLShift, 20);
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 2 && stage.ctx.progress.lastDoor() == "b.txt");
    stage.play(key::kEscape, 1);
    CHECK(stage.open() == 1);

    // However long it takes, nobody runs out of time; and a fall ends at the last door.
    stage.play(key::kLShift, 200);
    stage.play(key::kLeft, 60);
    stage.play(key::kLShift, 200);
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 2);
    stage.play(key::kEscape, 1);

    // The lists are still there, and Leave leaves.
    stage.play(key::kEscape, 1);
    stage.play(key::kDown, 1);
    stage.play(key::kDown, 1);
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 2);
    stage.play(key::kEscape, 1);
    CHECK(stage.open() == 1);
    stage.play('m', 1);
    CHECK(stage.open() == 2 && stage.picture().size() == size_t(640) * 400);
    stage.play('m', 1);
    stage.play(key::kEscape, 1);
    stage.play(key::kUp, 1);
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 0);

    // The place is kept for the next time the game is started.
    CHECK(Progress(tmp / "saves").lastDoor() == "b.txt");
    stage.open(makePickScreen(stage.ctx));
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 2);
}

// A solution played on from a place in it: left, lost, started again and won.
// In a dark level, what's drawn is near the player, or a light, or the eyes of a creature.
void testDarkShown() {
    const Art art;
    Level level =
        test::levelOf({"####################", "#@................E#", "#..................#", "####################"});
    level.dark = true;
    const auto lit = [&](const Level &shown, Rect area, bool map) {
        const World world(shown);
        Surface out;
        out.create(world.width() * kTileSize, world.height() * kTileSize, PixelFormat::kCLUT8);
        const Rect all(0, 0, out.w, out.h);
        if (map) {
            drawMap(out, art, world, all, kTicksPerSecond / 3);
        } else {
            drawWorld(out, art, world, {all, {0, 0}}, 0);
            drawDark(out, world, {all, {0, 0}}, 0);
        }
        int count = 0;
        for (int y = area.top * kTileSize; y < area.bottom * kTileSize; ++y)
            for (int x = area.left * kTileSize; x < area.right * kTileSize; ++x)
                count += out.row(y)[x] != ega::kBlack ? 1 : 0;
        return count;
    };
    CHECK(lit(level, {1, 1, 2, 2}, false) > 50 && lit(level, {6, 0, 18, 4}, false) == 0);
    CHECK(lit(level, {18, 1, 19, 2}, false) == 4);
    CHECK(lit(level, {1, 1, 2, 2}, true) > 50 && lit(level, {6, 0, 20, 4}, true) == 0);
    level.setGround(12, 0, Ground::kTorch);
    level.setGround(9, 2, Ground::kFire);
    CHECK(lit(level, {12, 0, 13, 1}, false) > 50 && lit(level, {9, 2, 10, 3}, false) > 50);
    CHECK(lit(level, {12, 0, 13, 1}, true) == 0);
    level.dark = false;
    CHECK(lit(level, {18, 1, 19, 2}, true) > 50);
}

void testGroundsShown() {
    const Art art;
    const auto shown = [&art](const World &world, int clock) {
        Surface out;
        out.create(world.width() * kTileSize, world.height() * kTileSize, PixelFormat::kCLUT8);
        drawWorld(out, art, world, {{0, 0, out.w, out.h}, {0, 0}}, clock);
        return out.pixels;
    };
    World off(test::levelOf({"###", "#@#", "#j#", "###"}));
    const World lit(test::levelOf({"###", "#@#", "#J#", "###"}));
    const World fire(test::levelOf({"###", "#@#", "#f#", "###"}));
    CHECK(shown(off, 0) == shown(off, 8) && shown(off, 0) != shown(lit, 0));
    CHECK(shown(lit, 0) != shown(lit, 6) && shown(fire, 0) != shown(fire, 8));
    const World mine(test::levelOf({"###", "#@#", "#x#", "###"}));
    CHECK(shown(mine, 0) != shown(mine, 30));
    off.setOpened(1);
    CHECK(shown(off, 0) == shown(lit, 0));
    World open(test::levelOf({"###", "#@#", "#l#", "###"}));
    const World set(test::levelOf({"###", "#@#", "#T#", "###"}));
    CHECK(shown(open, 0) != shown(set, 0));
    open.setOpened(1);
    CHECK(shown(open, 0) == shown(set, 0));
    Level two = test::levelOf({"####", "#@$#", "#**#", "####"});
    const Level one = test::levelOf({"####", "#@$#", "#*.#", "####"});
    CHECK(shown(World(two), 0) != shown(World(one), 0));
    two.setGateGems(2, 1, 1);
    two.setThing(2, 2, {});
    CHECK(shown(World(two), 0) == shown(World(one), 0));
    CHECK(shown(World(test::levelOf({"####", "#@D#", "#iW#", "####"})), 0) ==
          shown(World(test::levelOf({"####", "#@##", "#.##", "####"})), 0));
}

void testPlayingOn(const fs::path &tmp) {
    Stage stage(tmp);
    const Level level = test::levelOf({"#######", "#@.~.X#", "#.....#", "#######"});
    std::string kept;
    const auto won = [&kept](const std::string &run) { kept = run; };
    const Breakage breakage = findBreakage(level, "R50", nullptr);
    CHECK(breakage.kind == Breakage::Kind::kDied);
    stage.open(makeSolutionScreen(level, "R50", breakage, {}, won));
    const std::vector<uint8_t> atBreak = stage.picture();
    stage.press('p');
    CHECK(stage.open() == 2);
    // The player died there: it's from before that move. Time stands still.
    const std::vector<uint8_t> start = stage.picture();
    stage.play(key::kLShift, 159); // to the same moment of all that moves
    CHECK(stage.picture() == start);
    // Into the water again, and again from the same place.
    stage.play(key::kRight, 59);
    CHECK(stage.picture() != start);
    stage.play('r', 1);
    stage.play(key::kLShift, 17);
    CHECK(stage.picture() == start);
    // Left without a win, the solution is where it was, and nothing is kept.
    stage.play(key::kEscape, 1);
    stage.play(key::kUp, 1);
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 1 && kept.empty() && stage.picture() == atBreak);

    // Won, the editor is next.
    stage.press('p');
    stage.play(key::kDown, 5);
    stage.play(key::kLShift, 5);
    stage.play(key::kRight, 35);
    stage.play(key::kUp, 60);
    CHECK(!kept.empty() && proveRun(level, kept).solved);
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 0);

    // One that's only looked at can't be.
    stage.open(makeSolutionScreen(level, "R50", {}, {}, nullptr));
    stage.press('p');
    CHECK(stage.open() == 1);
}

// Tried out from the editor, everything is open and nothing is kept.
void testHubTest(const fs::path &tmp) {
    Stage stage(tmp);
    Pack &pack = stage.ctx.pack;
    pack.levels = {{"a.txt", smallLevel("One"), {}}, {"b.txt", smallLevel("Two"), {}}};
    pack.chapters = {{"Outer", {}, {}, 0}, {"Inner", {1, &Winnings::levels}, {}, 1}};
    Level hub = test::levelOf({"######", "#@|L.#", "######"});
    hub.setGround(2, 1, Ground::kGateShut, 1);
    hub.setDoor(3, 1, "b.txt");
    stage.open(makeHubTest(hub, {}));
    stage.play(key::kRight, 12);
    stage.play(key::kLShift, 20);
    stage.play(key::kReturn, 1);
    CHECK(stage.open() == 2);
    stage.play(key::kRight, 120);
    CHECK(stage.ctx.progress.best("b.txt").ticks < 0 && stage.ctx.progress.lastDoor().empty());
}

// A page with nothing left on it once its picture can't be shown is passed over.
void testTelling(const fs::path &tmp) {
    Stage stage(tmp);
    Story story;
    story.pages = {{"gone.png", {}}, {"gone.png", {" "}}, {"", {"Dark."}}};
    stage.open(makeStoryScreen(story));
    Stage plain(tmp);
    Story dark;
    dark.pages = {{"", {"Dark."}}};
    plain.open(makeStoryScreen(dark));
    CHECK(stage.open() == 1 && stage.picture() == plain.picture());
    story.pages.pop_back();
    stage.open(makeStoryScreen(story));
    CHECK(stage.open() == 1);
}

void testStoryEditor(const fs::path &tmp) {
    Stage stage(tmp);
    Tale &ending = stage.ctx.pack.ending;
    ending = {"dawn.txt", {}, "line 2: unknown name \"voice\""};
    const auto edit = [&] {
        stage.open(makeStoryEditor(
            ending.story, {"The ending", "dawn.txt", {}, [](Pack &p) -> Tale & { return p.ending; }}, stage.calls()));
    };
    edit();
    // Turning a page changes nothing, nor does the key that opened it.
    const Tale before = ending;
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = 1;
    stage.send(wheel);
    stage.press(key::kReturn, true);
    stage.hold('b', "b");
    stage.press(key::kLShift);
    stage.hold('b', "B");
    CHECK(ending == before);
    stage.press('l');
    stage.type("Light");
    CHECK(ending.ready() && ending.story.pages[0].lines == std::vector<std::string>{"Light"});
    stage.press(key::kReturn);
    stage.press(key::kReturn, true);
    stage.type("ens");
    CHECK(ending.story.pages[0].lines.size() == 3);
    // Nor is the one that closed what was over it.
    const Tale written = ending;
    stage.press(key::kHome);
    stage.press(key::kF1 + 1);
    CHECK(stage.open() == 2);
    stage.press(key::kReturn);
    stage.press(key::kReturn, true);
    CHECK(stage.open() == 1 && ending == written);
}

void testGameScreen(const fs::path &tmp) {
    Stage stage(tmp);
    Pack &pack = stage.ctx.pack;
    pack.levels = {{"a.txt", smallLevel("One"), {}}, {"b.txt", smallLevel("Two"), {}}};
    CHECK(!writeTextFile(tmp / "dawn.txt", "tilepuzzle story 1\nvoice: a\n"));
    pack.ending.file = "dawn.txt";
    pack.ending.problem = "it isn't there";
    stage.saved = pack;
    stage.open(makeGameScreen(1, stage.calls()));
    // What was put right is seen as soon as the window is gone back to.
    CHECK(pack.ending.problem == "line 2: unknown name \"voice\"");
    CHECK(!writeTextFile(tmp / "dawn.txt", "tilepuzzle story 1\ntext: Dawn.\n"));
    Event focus;
    focus.type = EventType::kFocusGained;
    stage.send(focus);
    CHECK(pack.ending.ready());

    // Lives are a number from 1, or nothing.
    for (int i = 0; i < 3; ++i)
        stage.press(key::kUp);
    stage.press(key::kReturn);
    for (int i = 0; i < 3; ++i)
        stage.press(key::kTab);
    stage.type("0");
    stage.press(key::kReturn);
    CHECK(stage.open() == 2);
    stage.press(key::kBackspace);
    stage.type("7");
    stage.press(key::kReturn);
    CHECK(stage.open() == 1 && pack.lives == 7);
    for (int i = 0; i < 3; ++i)
        stage.press(key::kDown);

    // A chapter is made once its form is accepted, not before.
    stage.press('c');
    CHECK(stage.open() == 2);
    stage.press(key::kEscape);
    CHECK(stage.open() == 1 && pack.chapters.empty());
    stage.press('c');
    stage.hold('c', "c");
    stage.press(key::kReturn, true);
    CHECK(stage.open() == 2);
    stage.press(key::kReturn);
    CHECK(stage.open() == 1 && pack.chapters.size() == 1 && pack.chapters[0].title == "Chapter 1" &&
          pack.chapters[0].first == 1);

    // A key that's still held answers no question.
    stage.press(key::kDown);
    stage.press(key::kDelete);
    CHECK(stage.open() == 2);
    stage.press(key::kReturn, true);
    CHECK(stage.open() == 2 && pack.levels.size() == 2);
    stage.press(key::kReturn);
    CHECK(stage.open() == 1 && pack.levels.size() == 1 && stage.takenOff == "b.txt");
}

// The case of a file's name matters no more to a form than to the game.
void testPicking(const fs::path &tmp) {
    Stage stage(tmp);
    CHECK(!writeTextFile(tmp / "A.mid", "a") && !writeTextFile(tmp / "B.mid", "b"));
    std::string kept;
    const auto picked = [&](const std::string &file, uint32_t key) {
        stage.open(makeForm("Form", {{"Tune", file, "", Field::Kind::kTune}},
                            [&kept](Context &, const std::vector<Field> &fields) {
                                kept = fields[0].text;
                                return std::string();
                            }));
        stage.press(key);
        stage.press(key::kReturn);
        return kept;
    };
    CHECK(picked("a.MID", key::kRight) == "B.mid" && picked("a.mid", key::kLeft) == kNoMusic);
    CHECK(picked("gone.mid", key::kRight).empty() && picked("gone.mid", key::kLeft) == "B.mid");
}

// The middle of a pixel on the tile painter's canvas.
Point canvas(int x, int y) {
    return {44 + x * 16 + 8, 72 + y * 16 + 8};
}

void testTilePainter(const fs::path &tmp) {
    Stage stage(tmp);
    stage.open(makeTilePainter(Tile::kSand));
    // In light red; then a corner made see-through.
    stage.click(324 + 4 * 18 + 9, 28 + 11 * 17 + 5 + 36 + 27);
    stage.drag(MouseButton::kLeft, canvas(2, 3), canvas(6, 3));
    stage.drag(MouseButton::kRight, canvas(0, 0), canvas(-3, 0));
    CHECK(stage.unsaved() && stage.ctx.art.looksAs(Art()));
    stage.press('s', false, keymod::kCtrl);
    CHECK(!stage.unsaved() && fs::exists(tmp / kTilesFile));
    TilePixels wanted = Art().pixels(Tile::kSand);
    std::fill_n(wanted.begin() + 3 * 16 + 2, 5, ega::kLightRed);
    wanted[0] = kClear;
    CHECK(stage.ctx.art.pixels(Tile::kSand) == wanted);

    // A line on the tile beside it, taken off and brought back.
    stage.press(key::kRight);
    stage.press('l');
    stage.drag(MouseButton::kLeft, canvas(0, 0), canvas(15, 15));
    stage.press('e');
    stage.press('z', false, keymod::kCtrl);
    stage.press(key::kEscape);
    CHECK(stage.open() == 2);
    stage.press(key::kEscape); // goes on drawing
    CHECK(stage.open() == 1 && stage.unsaved());

    // Nothing unsaved is lost to a file changed outside; once there's nothing, it's taken as it is.
    Event focus;
    focus.type = EventType::kFocusGained;
    fs::remove(tmp / kTilesFile);
    stage.send(focus);
    CHECK(stage.unsaved());
    stage.press('z', false, keymod::kCtrl);
    CHECK(!stage.unsaved());
    stage.send(focus);
    CHECK(stage.ctx.art.looksAs(Art()));

    // Left without saving, the game keeps the pictures it had.
    stage.press('f');
    stage.click(canvas(8, 8).x, canvas(8, 8).y);
    CHECK(stage.unsaved());
    stage.press(key::kEscape);
    stage.press(key::kDown);
    stage.press(key::kReturn);
    CHECK(stage.open() == 0 && stage.ctx.art.looksAs(Art()) && !fs::exists(tmp / kTilesFile));

    // A sheet that can't be read is said so, and not written over.
    CHECK(!writeTextFile(tmp / kTilesFile, "a letter"));
    stage.open(makeTilePainter(Tile::kIce));
    stage.press(key::kDelete);
    stage.press('s', false, keymod::kCtrl);
    std::string text;
    CHECK(stage.unsaved() && !readTextFile(tmp / kTilesFile, text) && text == "a letter");
}

} // namespace

static const reluva::test::Suite
    kSuite("tilepuzzle.unit.screens",
           {
               {"the lists", [](const auto &tmp) { testLists(tmp); }},
               {"the card", [](const auto &tmp) { testCard(tmp); }},
               {"losing", [](const auto &tmp) { testLosing(tmp); }},
               {"lives", [](const auto &tmp) { testLives(tmp); }},
               {"a chapter shut behind the player", [](const auto &tmp) { testShutBehind(tmp); }},
               {"leaving a level", [](const auto &tmp) { testLeaving(tmp); }},
               {"the map", [](const auto &tmp) { testMap(tmp); }},
               {"telling a story", [](const auto &tmp) { testTelling(tmp); }},
               {"the story editor", [](const auto &tmp) { testStoryEditor(tmp); }},
               {"the whole game's", [](const auto &tmp) { testGameScreen(tmp); }},
               {"picking a file", [](const auto &tmp) { testPicking(tmp); }},
               {"the tile painter", [](const auto &tmp) { testTilePainter(tmp); }},
               {"the hub", [](const auto &tmp) { testHub(tmp); }},
               {"the dark", [](const auto &) { testDarkShown(); }},
               {"grounds that change", [](const auto &) { testGroundsShown(); }},
               {"playing on from a place", [](const auto &tmp) { testPlayingOn(tmp); }},
               {"the hub tried out", [](const auto &tmp) { testHubTest(tmp); }},
           });
