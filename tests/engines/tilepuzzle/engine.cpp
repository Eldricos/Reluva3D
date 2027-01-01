// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tile Puzzle as a whole: a new game is made, a level drawn in the editor
// with the mouse, played there, saved, and played again from the title, all
// by the keys and clicks a person would use. What happens goes into a
// record (tests/support/record.h), compared with
// tests/engines/tilepuzzle/data/engine-record.txt.
//
//   reluva-tests tilepuzzle.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/formats/packed_game.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/game/solution.h"
#include "engines/tilepuzzle/ui/progress.h"
#include "engines/tilepuzzle/ui/unfinished.h"
#include "graphics/draw.h"
#include "image/image.h"

#include "tests/engines/tilepuzzle/pictures.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <deque>
#include <fstream>
#include <functional>

using namespace reluva;
using namespace reluva::tilepuzzle;

namespace {

// Plays a list of steps, each once the time the last one took has passed;
// after the last, the window is closed.
class Player : public HeadlessSystem {
public:
    Player(test::Record &record) : _record(record) {}

    void press(uint32_t key, int ms = 40, uint16_t mods = 0) {
        step(0, [=, this] { send(EventType::kKeyDown, key, mods); });
        if (ms > 0)
            step(ms, [] {});
        step(20, [=, this] { send(EventType::kKeyUp, key, mods); });
    }
    void mouse(EventType type, int x, int y, MouseButton button = MouseButton::kLeft) {
        step(5, [=, this] {
            Event ev;
            ev.type = type;
            ev.mouseX = x;
            ev.mouseY = y;
            ev.button = type == EventType::kMouseMove ? MouseButton::kNone : button;
            ev.clicks = 1;
            _events.push_back(ev);
        });
    }
    void click(int x, int y) {
        mouse(EventType::kMouseDown, x, y);
        mouse(EventType::kMouseUp, x, y);
    }
    void type(const std::string &text) {
        for (char c : text)
            step(5, [=, this] {
                Event ev;
                ev.type = EventType::kTextInput;
                ev.text[0] = c;
                _events.push_back(ev);
            });
    }
    // Notes the picture on the screen.
    void look(const std::string &name) {
        step(30, [] {});
        step(0, [=, this] {
            _record.add("screen." + name, std::to_string(_screen.w) + "x" + std::to_string(_screen.h) + " " +
                                              test::Hash().bytes(_screen.pixels).hex());
        });
    }

    bool pollEvent(Event &event) override {
        while (_events.empty() && getMillis() >= _due) {
            if (_steps.empty()) {
                send(EventType::kQuit, 0, 0);
                break;
            }
            const auto [ms, what] = std::move(_steps.front());
            _steps.pop_front();
            what();
            _due = getMillis() + uint64_t(ms);
        }
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }
    void updateScreen(const Surface &surface) override {
        _screen = surface;
        HeadlessSystem::updateScreen(surface);
    }
    bool confirmQuit(const std::string &, bool, const std::string &) override {
        ++questions;
        return true;
    }

    int questions = 0;

private:
    void step(int ms, std::function<void()> what) { _steps.emplace_back(ms, std::move(what)); }
    void send(EventType type, uint32_t key, uint16_t mods) {
        Event ev;
        ev.type = type;
        ev.key = key;
        ev.mods = mods;
        _events.push_back(ev);
    }

    test::Record &_record;
    std::deque<std::pair<int, std::function<void()>>> _steps;
    std::deque<Event> _events;
    uint64_t _due = 0;
    Surface _screen;
};

// Picks a tile in the editor's palettes, which are eight to a row; of the grounds, a tab is shown at a time.
void clickSwatch(Player &player, int top, int i) {
    player.click(501 + i % 8 * 17 + 8, top + i / 8 * 17 + 8);
}
void pick(Player &player, Ground ground) {
    const auto tabOf = [](Ground g) {
        return g < Ground::kDoorRed ? 0 : g <= Ground::kGemGate || g >= Ground::kSign ? 1 : 2;
    };
    constexpr int kTabs[] = {510, 560, 605};
    player.click(kTabs[tabOf(ground)], 40);
    int before = 0;
    for (int i = 0; i < int(ground); ++i)
        before += tabOf(Ground(i)) == tabOf(ground) ? 1 : 0;
    clickSwatch(player, 49, before);
}
void pick(Player &player, ThingKind kind) {
    clickSwatch(player, 49 + 5 * 17 + 4, int(kind));
}

// The middle of a level's cell in the editor, with the view at the level's top left.
Point cell(int x, int y) {
    return {x * 16 + 8, 18 + y * 16 + 8};
}

// A game of two chapters made in the editor's list, the second shut until the first is beaten.
void chaptersTest(const MetaEngine &engine, const std::filesystem::path &tmp, test::Record &rec) {
    GameTarget target;
    target.path = tmp / "chapters";
    target.savePath = tmp / "chapters saves";
    Pack pack;
    if (createPack(target.path, "Two Chapters") || Pack::load(target.path, pack))
        return test::fail("the game can't be made");
    pack.levels[0].level = test::levelOf({"######", "#@..X#", "#....#", "######"});
    pack.levels[0].level.title = "Small";
    pack.levels[0].level.medals = {3, 4, 5};
    if (pack.saveLevel(0))
        return test::fail("the game can't be saved");
    {
        Player player(rec);
        player.press(key::kDown);
        player.press(key::kReturn);
        player.press(key::kF1 + 2);
        player.press('d');
        player.press('c');
        for (int i = 0; i < 9; ++i)
            player.press(key::kBackspace);
        player.type("The Vault");
        player.press(key::kTab);
        player.type("1 brass");
        player.press(key::kReturn);
        player.look("chapter's form");
        for (int i = 0; i < 5; ++i)
            player.press(key::kBackspace);
        player.type("silver");
        player.press(key::kReturn);
        player.press(key::kUp);
        player.press('c');
        player.press(key::kReturn);
        // Over the other chapter with its level, where it would always be open, and back.
        player.press(key::kDown);
        player.press(key::kDown);
        player.press(key::kUp, 40, keymod::kCtrl);
        player.look("the game");
        player.press(key::kDown, 40, keymod::kCtrl);
        player.press('s', 40, keymod::kCtrl);
        player.look("the game saved");
        player.press(key::kDown);
        player.press(key::kDelete);
        player.look("taken off?");
        player.press(key::kReturn);
        player.look("without its level");
        // Left without saving, it has it again.
        player.press(key::kEscape);
        player.press(key::kEscape);
        player.press(key::kDown);
        player.press(key::kReturn);
        (void)engine.create(player, target)->run();
        std::string list;
        rec.add("chapters.list", readTextFile(target.path / kPackFile, list) ? "none" : test::Hash().text(list).hex());
    }
    Player player(rec);
    player.press(key::kReturn);
    player.look("chapters");
    player.press(key::kDown);
    player.press(key::kReturn); // it's shut
    player.press(key::kUp);
    player.press(key::kReturn);
    player.look("a chapter's levels");
    player.press(key::kReturn);
    player.press(key::kRight, 2000);
    player.look("a chapter opened");
    player.press(key::kReturn);
    player.press(key::kEscape);
    player.look("the next chapter's levels");
    player.press(key::kEscape);
    player.look("chapters again");
    (void)engine.create(player, target)->run();
}

// Stories written in the editor, and told: before a level, after it, and at the end.
void storiesTest(const MetaEngine &engine, const std::filesystem::path &tmp, test::Record &rec) {
    GameTarget target;
    target.path = tmp / "stories";
    target.savePath = tmp / "stories saves";
    Pack pack;
    if (createPack(target.path, "Two Tales") || Pack::load(target.path, pack))
        return test::fail("the game can't be made");
    pack.levels[0].level = test::levelOf({"######", "#@..X#", "#....#", "######"});
    pack.levels[0].level.title = "Small";
    pack.levels[0].level.medals = {3, 4, 5};
    image::Image picture;
    picture.w = 64;
    picture.h = 40;
    for (int i = 0; i < picture.w * picture.h; ++i) {
        const auto shade = uint8_t(i / picture.w * 6);
        picture.rgba.insert(picture.rgba.end(), {shade, uint8_t(i % picture.w * 4), 0, 255});
    }
    const std::vector<uint8_t> png = image::encodePng(picture);
    std::ofstream(target.path / "gate.png", std::ios::binary)
        .write(reinterpret_cast<const char *>(png.data()), std::ptrdiff_t(png.size()));
    if (pack.saveLevel(0))
        return test::fail("the game can't be saved");
    {
        Player player(rec);
        player.press(key::kDown);
        player.press(key::kReturn);
        player.press(key::kF1 + 2);
        player.press('b');
        player.look("a new story");
        player.type("The gate falls shut behind you, and the torches go out one after the other.");
        player.press(key::kReturn);
        player.press(key::kReturn);
        player.type("Who built this?");
        player.press(key::kF1 + 1);
        player.press(key::kRight);
        player.look("a story's picture");
        player.press(key::kReturn);
        player.press('n', 40, keymod::kCtrl);
        for (int i = 0; i < 16; ++i) {
            player.type(std::to_string(i + 1));
            player.press(key::kReturn);
        }
        player.press(key::kBackspace);
        player.look("a page of two screens");
        player.press(key::kPageUp);
        player.click(200, 300);
        player.look("a story written");
        player.press(key::kF1 + 4, 600);
        player.look("a story seen from the editor");
        player.press(key::kEscape);
        player.press(key::kEscape);
        player.press('a');
        player.type("Daylight!");
        player.press(key::kEscape);
        player.press(key::kDown);
        player.press(key::kReturn);
        player.type("The end.");
        player.press('s', 40, keymod::kCtrl);
        player.press(key::kEscape);
        player.look("the game with stories");
        player.press(key::kEscape);
        player.press(key::kEscape);
        (void)engine.create(player, target)->run();
        std::string all;
        for (const char *file :
             {kPackFile, "stories/level-01-before.txt", "stories/level-01-after.txt", "stories/ending.txt"}) {
            std::string text;
            all += readTextFile(target.path / file, text) ? std::string("no ") + file : text;
        }
        rec.add("stories.files", test::Hash().text(all).hex());
    }
    {
        Player player(rec);
        player.press(key::kReturn);
        player.press(key::kReturn, 600);
        player.look("told before");
        player.press(key::kReturn);
        player.look("its second page");
        player.press(key::kRight);
        player.look("the rest of it");
        player.press(key::kLeft);
        player.press(key::kRight);
        player.press(key::kRight, 600);
        player.look("then the level");
        player.press(key::kReturn);
        player.press(key::kRight, 2000);
        player.look("told after");
        player.press(key::kReturn, 600);
        player.press(key::kReturn, 600);
        player.look("won and told");
        player.press(key::kReturn);
        player.look("levels and the ending");
        player.press(key::kDown);
        player.press(key::kReturn, 600);
        player.look("the ending again");
        player.press(key::kEscape);
        player.press(key::kUp);
        player.press(key::kReturn, 600);
        player.look("a level with a story");
        (void)engine.create(player, target)->run();
    }
}

// A piece of one level kept, and put into another: turned, mirrored and in another colour.
void piecesTest(const MetaEngine &engine, const std::filesystem::path &tmp, test::Record &rec) {
    GameTarget target;
    target.path = tmp / "pieces";
    target.savePath = tmp / "pieces saves";
    Pack pack;
    if (createPack(target.path, "Rooms") || Pack::load(target.path, pack))
        return test::fail("the game can't be made");
    Level &first = pack.levels[0].level;
    first.setGround(6, 5, Ground::kSwitch, 1);
    first.setGround(7, 5, Ground::kGateShut, 1);
    first.setGround(8, 5, Ground::kRollerRight);
    first.setThing(6, 6, defaultThing(ThingKind::kSpider));
    pack.levels.push_back({pack.freeFileName(), startingLevel(), {}});
    if (pack.saveLevel(0) || pack.saveLevel(1) || pack.saveList())
        return test::fail("the levels can't be written");

    Player player(rec);
    player.press(key::kDown);
    player.press(key::kReturn);
    player.press('c');
    player.mouse(EventType::kMouseDown, cell(6, 5).x, cell(6, 5).y);
    player.mouse(EventType::kMouseMove, cell(8, 6).x, cell(8, 6).y);
    player.mouse(EventType::kMouseUp, cell(8, 6).x, cell(8, 6).y);
    player.press('p');
    player.look("no pieces yet");
    player.press('k');
    player.type("Gate room");
    player.press(key::kReturn);
    player.look("a piece kept");
    player.press(key::kEscape);
    player.press(key::kPageDown);
    player.press('p');
    player.press(key::kReturn);
    player.press('t');
    player.press('x');
    player.press('4');
    player.mouse(EventType::kMouseMove, cell(12, 9).x, cell(12, 9).y);
    player.look("a piece about to be put down");
    player.click(cell(12, 9).x, cell(12, 9).y);
    player.press('p');
    player.press(key::kDelete);
    player.look("deleted?");
    player.press(key::kDown);
    player.press(key::kReturn);
    player.look("no pieces any more");
    player.press(key::kEscape);
    player.press('s', 40, keymod::kCtrl);
    player.press(key::kEscape);
    rec.add("pieces.ended", engine.create(player, target)->run().ok ? "well" : "badly");
    if (Pack::load(target.path, pack))
        return test::fail("the game isn't there any more");
    const Level &level = pack.levels[1].level;
    CHECK(level.ground(12, 9) == Ground::kSwitch && level.linkColor(12, 9) == 3);
    CHECK(level.ground(12, 10) == Ground::kGateShut && level.linkColor(12, 10) == 3);
    CHECK(level.ground(12, 11) == Ground::kRollerDown);
    CHECK(level.thing(13, 9) == Thing({ThingKind::kScorpion, Direction::kDown}));
}

// The wall drawn anew in the editor, and seen there and in the game.
void tilesTest(const MetaEngine &engine, const std::filesystem::path &tmp, test::Record &rec) {
    GameTarget target;
    target.path = tmp / "tiles";
    target.savePath = tmp / "tiles saves";
    if (createPack(target.path, "Painted"))
        return test::fail("the game can't be made");
    Player player(rec);
    player.press(key::kDown);
    player.press(key::kReturn);
    pick(player, Ground::kWall);
    player.press(key::kF1 + 8);
    player.look("the engine's wall");
    player.press(key::kDelete);
    player.press('l');
    player.mouse(EventType::kMouseDown, 50, 80);
    player.mouse(EventType::kMouseMove, 290, 320);
    player.mouse(EventType::kMouseUp, 290, 320);
    player.look("a wall of the game's own");
    player.press(key::kEscape);
    player.look("pictures not saved");
    player.press(key::kReturn);
    player.look("a level drawn with it");
    player.press(key::kEscape);
    player.press(key::kUp);
    player.press(key::kReturn);
    player.press(key::kReturn);
    player.press(key::kReturn, 300);
    player.look("played with it");
    rec.add("tiles.ended", engine.create(player, target)->run().ok ? "well" : "badly");
    rec.add("tiles.file", std::filesystem::exists(target.path / kTilesFile) ? "there" : "none");
}

// Thin walls drawn along the sides of cells and around them, one taken down again, and a maker beside them.
void thinWallsTest(const MetaEngine &engine, const std::filesystem::path &tmp, test::Record &rec) {
    GameTarget target;
    target.path = tmp / "thin walls";
    target.savePath = tmp / "thin walls saves";
    if (createPack(target.path, "Divided"))
        return test::fail("the game can't be made");
    Player player(rec);
    player.press(key::kDown);
    player.press(key::kReturn);
    // After the last of the first tab's grounds.
    pick(player, Ground::kOneWayLeft);
    clickSwatch(player, 49, int(Ground::kOneWayLeft) + 1);
    player.mouse(EventType::kMouseDown, cell(4, 2).x + 6, cell(4, 2).y);
    player.mouse(EventType::kMouseMove, cell(6, 5).x, cell(6, 5).y); // not quite straight down
    player.mouse(EventType::kMouseUp, cell(6, 5).x, cell(6, 5).y);
    player.mouse(EventType::kMouseDown, cell(5, 4).x - 6, cell(5, 4).y, MouseButton::kRight);
    player.mouse(EventType::kMouseUp, cell(5, 4).x - 6, cell(5, 4).y, MouseButton::kRight);
    player.press('r');
    player.mouse(EventType::kMouseDown, cell(8, 2).x, cell(8, 2).y);
    player.mouse(EventType::kMouseMove, cell(10, 3).x, cell(10, 3).y);
    player.mouse(EventType::kMouseUp, cell(10, 3).x, cell(10, 3).y);
    pick(player, Ground::kMakerRight);
    player.press('b');
    player.click(cell(9, 2).x, cell(9, 2).y);
    // Picked up again, by its edge.
    player.press('i');
    player.click(cell(4, 3).x + 7, cell(4, 3).y);
    player.mouse(EventType::kMouseMove, cell(4, 7).x, cell(4, 7).y + 6);
    player.look("thin walls");
    player.press('s', 40, keymod::kCtrl);
    player.press(key::kEscape);
    rec.add("thin walls.ended", engine.create(player, target)->run().ok ? "well" : "badly");
    Pack after;
    if (Pack::load(target.path, after))
        return test::fail("the game can't be read again");
    const Level &level = after.levels[0].level;
    std::string sides;
    for (int y = 2; y < 6; ++y) {
        for (int x = 4; x < 11; ++x)
            sides += "0123456789abcdef"[level.thinWalls(x, y)];
        sides += ' ';
    }
    rec.add("thin walls.file", sides);
    CHECK(level.ground(9, 2) == Ground::kMakerRight);
}

// Levels added and taken off in the editor's list: one that was never saved gives its file's name back.
void levelsTest(const MetaEngine &engine, const std::filesystem::path &tmp, test::Record &rec) {
    GameTarget target;
    target.path = tmp / "levels";
    target.savePath = tmp / "levels saves";
    if (createPack(target.path, "Many"))
        return test::fail("the game can't be made");
    Player player(rec);
    player.press(key::kDown);
    player.press(key::kReturn);
    player.press(key::kF1 + 2);
    player.press('n');
    player.press(key::kReturn);
    player.click(cell(3, 6).x, cell(3, 6).y); // a wall in it
    player.press(key::kF1 + 2);
    player.press(key::kDelete);
    player.look("taken off unsaved?");
    player.press(key::kReturn);
    player.press('n');
    player.press(key::kReturn);
    player.press('s', 40, keymod::kCtrl);
    player.look("another in its place");
    // The tune is taken back with the rest of F2's.
    player.press(key::kF1 + 1);
    player.press(key::kUp);
    player.press(key::kRight);
    player.press(key::kReturn);
    player.press('z', 40, keymod::kCtrl);
    // Nor has one that's as empty the tune of the one before it.
    player.press(key::kF1 + 2);
    player.press('n');
    player.press(key::kReturn);
    player.press(key::kF1 + 1);
    player.press(key::kUp);
    player.press(key::kRight);
    player.press(key::kReturn);
    player.press(key::kF1 + 2);
    player.press(key::kDelete);
    player.press(key::kReturn);
    player.press('n');
    player.press(key::kReturn);
    player.click(cell(3, 6).x, cell(3, 6).y);
    player.press(key::kF1 + 2);
    player.press('p');
    player.look("not packed unsaved");
    player.press('s', 40, keymod::kCtrl);
    player.press('p');
    player.look("packed");
    (void)engine.create(player, target)->run();
    rec.add("levels.questions", player.questions);
    Pack pack;
    if (Error err = Pack::load(target.path, pack))
        return test::fail(err.message);
    Pack sent;
    CHECK(!unpackGame(target.path / "levels.tilepuzzle", tmp / "levels sent"));
    CHECK(!Pack::load(tmp / "levels sent", sent) && sent.levels.size() == pack.levels.size());
    rec.add("levels.second",
            pack.levels.size() == 3 && pack.levels[1].level == startingLevel() ? "new" : "the old one");
    rec.add("levels.third",
            pack.levels.back().music.empty() && pack.levels.back().level != startingLevel() ? "new" : "the old one");
}

// A hub made in the editor's list, tried out there, and played to its only level and back.
void hubTest(const MetaEngine &engine, const std::filesystem::path &tmp, test::Record &rec) {
    GameTarget target;
    target.path = tmp / "hub";
    target.savePath = tmp / "hub saves";
    Pack pack;
    if (createPack(target.path, "Halls") || Pack::load(target.path, pack))
        return test::fail("the game can't be made");
    pack.levels[0].level = test::levelOf({"######", "#@..X#", "#....#", "######"});
    pack.levels[0].level.title = "Small";
    pack.levels[0].level.medals = {3, 4, 5};
    if (pack.saveLevel(0))
        return test::fail("the game can't be saved");
    {
        Player player(rec);
        player.press(key::kDown);
        player.press(key::kReturn);
        player.press(key::kF1 + 2);
        player.press(key::kUp);
        player.press(key::kReturn);
        player.look("a hub?");
        player.press(key::kReturn);
        player.look("the game with a hub");
        player.press(key::kReturn);
        // Another door, by a click, which asks where it leads.
        pick(player, Ground::kLevelDoor);
        player.click(cell(5, 1).x, cell(5, 1).y);
        player.look("a level door's form");
        player.press(key::kRight);
        player.press(key::kReturn);
        player.look("the hub in the editor");
        player.press(key::kF1 + 1);
        player.look("the hub's form");
        player.press(key::kEscape);
        player.press(key::kF1 + 4);
        player.press(key::kRight, 100);
        player.press(key::kDown, 100);
        player.press(key::kLShift, 200);
        player.look("the hub tried out");
        player.press(key::kEscape);
        player.press(key::kUp);
        player.press(key::kReturn);
        player.press('s', 40, keymod::kCtrl);
        player.press(key::kEscape);
        rec.add("hub.ended", engine.create(player, target)->run().ok ? "well" : "badly");
        rec.add("hub.questions", player.questions);
    }
    if (Error err = Pack::load(target.path, pack))
        return test::fail(err.message);
    rec.add("hub.file", pack.hub.file + " " + test::Hash().text(writeLevel(pack.hub.level)).hex());
    Player player(rec);
    player.press(key::kReturn);
    player.look("the hub");
    player.press(key::kRight, 100);
    player.press(key::kDown, 100);
    player.press(key::kLShift, 200);
    player.look("at a level's door");
    player.press(key::kReturn);
    player.press(key::kReturn);
    player.press(key::kRight, 2000);
    player.look("won from the hub");
    player.press(key::kReturn);
    player.look("back in the hub");
    player.press(key::kTab);
    player.look("the hub's map");
    player.press(key::kTab);
    player.press(key::kEscape);
    player.look("the hub paused");
    (void)engine.create(player, target)->run();
}

// The game's speed is the player's to set, and doesn't change what a key does otherwise.
void speedTest(const MetaEngine &engine, const std::filesystem::path &tmp) {
    GameTarget target;
    target.path = tmp / "speed";
    CHECK(!createPack(target.path, "Speed"));
    Pack pack;
    CHECK(!Pack::load(target.path, pack));
    pack.levels[0].level = test::levelOf({"####################", "#@...............*X#", "####################"});
    pack.levels[0].level.title = "Long";
    CHECK(!pack.saveLevel(0));
    const std::pair<const char *, const char *> speeds[] = {
        {"100", "Long, 6 moves"}, {"50", "Long, 3 moves"}, {"none", "Long, 6 moves"}};
    for (const auto &[speed, left] : speeds) {
        target.savePath = tmp / "speed saves" / speed;
        target.settings["game_speed"] = speed;
        test::Record unused;
        Player player(unused);
        for (int i = 0; i < 3; ++i)
            player.press(key::kReturn, 600);
        player.press(key::kRight, 950);
        CHECK(!engine.create(player, target)->run());
        const std::vector<SavedGameInfo> games = engine.savedGames(target);
        CHECK(games.size() == 1 && games[0].label == left);
        if (games.size() == 1 && games[0].label != left)
            test::fail(std::string(speed) + ": " + games[0].label);
    }
}

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("tilepuzzle");
    if (!engine)
        return test::fail("tilepuzzle isn't registered");
    GameTarget target;
    target.path = tmp / "game";
    target.savePath = tmp / "saves";
    if (createPack(target.path, "Test Game"))
        return test::fail("the game can't be made");

    // The editor: a small level with a gem, a wall across it and a sign, saved.
    {
        Player player(rec);
        player.look("title");
        player.press(key::kDown);
        player.press(key::kReturn);
        player.look("editor");
        player.press(key::kF1 + 1);
        player.type(" One");
        for (int i = 0; i < 5; ++i)
            player.press(key::kTab);
        for (int i = 0; i < 2; ++i)
            player.press(key::kBackspace);
        player.type("12");
        player.press(key::kTab);
        for (int i = 0; i < 2; ++i)
            player.press(key::kBackspace);
        player.type("8");
        player.look("setup");
        player.press(key::kReturn);
        // The gem is the third of the things, the exit the last of the grounds.
        pick(player, ThingKind::kGem);
        player.click(cell(5, 2).x, cell(5, 2).y);
        pick(player, Ground::kExit);
        player.click(cell(9, 2).x, cell(9, 2).y);
        // A line of wall, dragged.
        pick(player, Ground::kWall);
        player.press('l');
        player.mouse(EventType::kMouseDown, cell(2, 4).x, cell(2, 4).y);
        player.mouse(EventType::kMouseMove, cell(6, 4).x, cell(6, 4).y);
        player.mouse(EventType::kMouseMove, cell(9, 4).x, cell(9, 4).y);
        player.mouse(EventType::kMouseUp, cell(9, 4).x, cell(9, 4).y);
        // A sign, which asks what it says.
        pick(player, Ground::kSign);
        player.press('b');
        player.click(cell(3, 6).x, cell(3, 6).y);
        player.type("To the right!");
        player.press(key::kReturn);
        player.look("drawn");
        // A solution is looked for, watched and kept.
        player.press(key::kF1 + 7);
        player.look("found");
        player.press(key::kReturn, 300);
        player.look("found and watched");
        player.press(key::kEscape);
        player.press(key::kDown);
        player.press(key::kReturn);
        player.look("found and kept");
        // Beaten by walking right, which becomes its solution instead.
        player.press(key::kF1 + 4);
        player.press(key::kRight, 2000);
        player.look("beaten");
        player.press(key::kReturn);
        player.look("proven");
        // A door in the way, with no key, and what's said of it.
        pick(player, Ground::kDoorBlue);
        player.click(cell(5, 5).x, cell(5, 5).y);
        player.press(key::kF1 + 3);
        player.look("problems");
        player.press(key::kEscape);
        player.press('z', 40, keymod::kCtrl);
        // A gem gate, which asks for its gems: more than it can take, then fewer.
        pick(player, Ground::kGemGate);
        player.click(cell(5, 5).x, cell(5, 5).y);
        player.type("1000");
        player.press(key::kReturn);
        player.look("too many gems");
        for (int i = 0; i < 2; ++i)
            player.press(key::kBackspace);
        player.press(key::kReturn);
        player.look("a gem gate");
        player.press('z', 40, keymod::kCtrl);
        player.press('z', 40, keymod::kCtrl);
        // Watched to its end, a move at a time and from a place on the line.
        player.press(key::kF1 + 6, 500);
        player.press(key::kSpace);
        player.look("watched");
        player.press(key::kRight);
        player.look("a move on");
        player.click(400, 436);
        player.press(key::kLeft);
        player.look("back by the mouse");
        player.press(key::kEnd);
        player.look("watched to the end");
        player.press(key::kEscape);
        // With a wall in its way, it stops where that is.
        pick(player, Ground::kWall);
        player.click(cell(7, 2).x, cell(7, 2).y);
        player.look("solution broken");
        player.press(key::kF1 + 6);
        player.look("where it breaks");
        // Played on from there, around the wall, which mends it.
        player.press('p');
        player.look("played on");
        player.press(key::kDown, 100);
        player.press(key::kRight, 500);
        player.press(key::kUp, 1000);
        player.look("beaten from there");
        player.press(key::kReturn);
        player.look("mended");
        player.press('z', 40, keymod::kCtrl);
        player.press('s', 40, keymod::kCtrl);
        // Escape leaves the editor, but not the title behind it.
        player.press(key::kEscape);
        player.look("title again");
        rec.add("editor.ended", engine->create(player, target)->run().ok ? "well" : "badly");
        rec.add("editor.questions", player.questions);
        rec.add("editor.title", player.title());
    }
    Pack pack;
    if (Error err = Pack::load(target.path, pack))
        return test::fail(err.message);
    const Level &level = pack.levels[0].level;
    rec.add("level.title", level.title);
    rec.add("level.size", std::to_string(level.width()) + "x" + std::to_string(level.height()));
    rec.add("level.file", test::Hash().text(writeLevel(level)).hex());
    rec.add("level.sign", level.signText(3, 6));
    rec.add("level.solution", level.solution);
    rec.add("level.solved", prove(level).solved ? "yes" : "no");

    // The same level played from the title: a win is remembered.
    {
        Player player(rec);
        player.press(key::kReturn);
        player.look("levels");
        player.press(key::kReturn);
        player.look("intro");
        player.press(key::kReturn);
        player.press(key::kEscape);
        player.look("paused");
        player.press(key::kEscape);
        player.press(key::kRight, 400);
        player.press(key::kBackspace);
        player.look("rewound");
        player.press(key::kRight, 2000);
        player.look("won");
        // A tap that begins and ends within a frame counts, too.
        player.press(key::kReturn, 0);
        player.look("levels again");
        rec.add("game.ended", engine->create(player, target)->run().ok ? "well" : "badly");
        const Progress::Best best = Progress(target.savePath).best(pack.levels[0].file);
        rec.add("game.best", std::to_string(best.ticks) + " ticks, " + movesText(best.moves) + ", " + best.run);
    }

    // Its best run, watched and raced against.
    {
        Player player(rec);
        player.press(key::kReturn);
        player.press(key::kReturn);
        player.press(key::kDown);
        player.press(key::kDown);
        player.look("best run");
        player.press(key::kReturn, 500);
        player.look("replay");
        player.press(key::kReturn);
        player.press(key::kDown);
        player.press(key::kReturn, 1000);
        player.press(key::kRight, 200);
        player.look("race");
        (void)engine->create(player, target)->run();
    }

    // The race ended with the window closed: it's gone on with, looked at from above, and left again.
    {
        Player player(rec);
        player.press(key::kReturn);
        player.look("a level left");
        player.press(key::kReturn);
        player.look("the card of one left");
        player.press(key::kReturn, 300);
        player.look("gone on with");
        player.press(key::kTab);
        player.look("the map");
        player.press(key::kTab);
        player.press(key::kEscape);
        player.press(key::kDown);
        player.press(key::kReturn);
        player.look("the map while paused");
        player.press(key::kReturn);
        player.press(key::kUp);
        player.press(key::kUp);
        player.press(key::kReturn);
        player.look("left again");
        (void)engine->create(player, target)->run();
        const Unfinished unfinished(target.savePath);
        const Unfinished::Game *left = unfinished.find(pack.levels[0].file, level);
        rec.add("left.game", left ? movesText(left->moves) + ", " + left->run : "none");
    }

    // Leaving the editor with a change: it asks, and the answer goes no further than that.
    {
        Player player(rec);
        player.press(key::kDown);
        player.press(key::kReturn);
        player.click(cell(3, 6).x, cell(3, 6).y);
        player.press(key::kEscape);
        player.look("not saved");
        player.press(key::kDown);
        player.press(key::kReturn);
        player.look("title after leaving");
        (void)engine->create(player, target)->run();
        rec.add("left.questions", player.questions);
        Pack after;
        rec.add("left.file", !Pack::load(target.path, after) && after.levels[0].level == level ? "kept" : "changed");
    }

    // Closing the window on a change that isn't saved asks first, and loses it.
    {
        Player player(rec);
        player.press(key::kDown);
        player.press(key::kReturn);
        player.click(cell(3, 6).x, cell(3, 6).y);
        (void)engine->create(player, target)->run();
        rec.add("unsaved.questions", player.questions);
        Pack after;
        rec.add("unsaved.file", !Pack::load(target.path, after) && after.levels[0].level == level ? "kept" : "changed");
    }
    chaptersTest(*engine, tmp, rec);
    storiesTest(*engine, tmp, rec);
    levelsTest(*engine, tmp, rec);
    piecesTest(*engine, tmp, rec);
    tilesTest(*engine, tmp, rec);
    thinWallsTest(*engine, tmp, rec);
    hubTest(*engine, tmp, rec);
    speedTest(*engine, tmp);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/tilepuzzle/data/engine-record.txt", "tilepuzzle.engine",
              "tests/engines/tilepuzzle/engine.cpp");
}

} // namespace

static const reluva::test::Suite
    kSuite("tilepuzzle.engine",
           {
               {"make and play a level", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
           });
