// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tile Puzzle's files: levels, a game's list of them, its own tiles, a
// player's progress and the games they left; and finding a game in a folder.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/render/art.h"
#include "engines/tilepuzzle/ui/pace.h"
#include "engines/tilepuzzle/ui/progress.h"
#include "engines/tilepuzzle/ui/unfinished.h"
#include "tests/engines/tilepuzzle/pictures.h"
#include "tests/support/verify.h"

#include <fstream>
#include <random>
#include <set>

using namespace reluva;
using namespace reluva::tilepuzzle;
namespace fs = std::filesystem;

namespace {

void testLevelRoundTrip() {
    Level level(130 - 2, 5);
    level.title = "Every tile: a \"test\"";
    level.hint = "gems: 3";
    level.gemsNeeded = 3;
    level.timeLimit = 90;
    level.solution = std::string(350, 'x');
    for (int i = 0; i < int(Ground::kCount); ++i)
        level.setGround(1 + i, 1, Ground(i));
    for (int i = 0; i < int(ThingKind::kCount); ++i)
        level.setThing(1 + i, 2, defaultThing(ThingKind(i)));
    for (int c = 0; c < kLinkColors; ++c)
        level.setGround(70 + c, 1, Ground::kPlate, c);
    level.medals = {30, 36, 45};
    level.dark = true;
    level.setThing(40, 2, {ThingKind::kGolem, Direction::kLeft, 4});
    level.setGround(80, 1, Ground::kSign);
    level.setGround(81, 1, Ground::kSign);
    level.setMessage(80, 1, "  gems: 3 of them, // and more ");
    CHECK(level.signText(80, 1) == "gems: 3 of them, // and more" && level.signText(81, 1) == "gems: 3");
    level.setGround(82, 1, Ground::kGemGate);
    level.setGround(83, 1, Ground::kGemGate);
    level.setGateGems(82, 1, 12);
    CHECK(level.gateGems(82, 1) == 12 && level.gateGems(83, 1) == level.gemsToOpen());
    level.setGround(84, 1, Ground::kLever, 2);
    level.setGround(85, 1, Ground::kLever);
    level.setLeverTurn(84, 1, 4);
    CHECK(level.leverTurn(84, 1) == 4 && level.leverTurn(85, 1) == 1 && level.leverTurn(80, 1) == 1);
    for (Direction d : kDirections)
        level.setThing(1 + int(d), 3, {ThingKind::kSpider, d});
    level.setThing(6, 3, {ThingKind::kSnake, Direction::kLeft});
    for (int sides = 0; sides < 16; ++sides)
        level.setThinWalls(20 + 2 * sides, 3, uint8_t(sides));
    const std::string text = writeLevel(level);
    Level read;
    const Error err = parseLevel(text, read);
    CHECK(!err);
    CHECK(read == level);
    // As an editor on Windows would save it.
    std::string crlf;
    for (char c : text)
        crlf += c == '\n' ? std::string("\r\n") : std::string(1, c);
    CHECK(!parseLevel(crlf, read) && read == level);
}

// A cell keeps only what its ground can have, so that levels that look the
// same are the same.
void testCells() {
    Level level(6, 5);
    level.setGround(2, 2, Ground::kFloor, 3);
    CHECK(level == Level(6, 5));
    level.setThing(2, 2, {ThingKind::kBeetle, Direction::kUp, 3});
    CHECK(level.thing(2, 2) == Thing({ThingKind::kBeetle, Direction::kUp}));
    level.setThing(2, 2, {});
    level.setMessage(2, 2, "nowhere to be read");
    CHECK(level == Level(6, 5));
    level.setGround(2, 2, Ground::kSign);
    level.setMessage(2, 2, "   ");
    CHECK(level.message(2, 2).empty());
    level.setMessage(2, 2, "Beware");
    level.rearrange(9, 9, 3, 1);
    CHECK(level.message(5, 3) == "Beware" && level.message(2, 2).empty());
    level.setGround(5, 3, Ground::kFloor);
    level.setGround(5, 3, Ground::kSign);
    CHECK(level.message(5, 3).empty());
}

// Levels from before gates had colours: one switch works them all.
void testOldLevels() {
    Level level;
    CHECK(!parseLevel("tilepuzzle level 1\nhint: Hello\nsize: 5 3\nground:\n#####\n#s?|#\n#####\n"
                      "things:\n.....\n.@...\n.....\n",
                      level));
    CHECK(level.linkColor(1, 1) == 0 && level.linkColor(3, 1) == 0 && level.signText(2, 1) == "Hello");
    CHECK(writeLevel(level).starts_with("tilepuzzle level 2\n"));
}

std::string levelError(const std::string &text) {
    Level level;
    const Error err = parseLevel(text, level);
    return err ? err.message : "";
}

void testLevelErrors() {
    const std::string start = "tilepuzzle level 2\n";
    const std::string whole = start + "size: 3 3\nground:\n###\n#.#\n###\nthings:\n...\n...\n...\n";
    CHECK(levelError(whole).empty());
    CHECK(levelError(whole + "\n// a note\nspider 1 1 up\n").empty());
    CHECK(levelError("") == "line 0: a level file starts with \"tilepuzzle level 2\"");
    CHECK(levelError("tilepuzzle level 3\n").starts_with("line 1:"));
    CHECK(levelError(start + "size: 3 129\n").starts_with("line 2: \"size:\""));
    CHECK(levelError(start + "size: 2 3\n").starts_with("line 2: \"size:\""));
    CHECK(levelError(start + "ground:\n").starts_with("line 2: \"size:\" has to come"));
    CHECK(levelError(start + "size: 3 3\nground:\n###\n#.\n").starts_with("line 5: ground: this row has 2"));
    CHECK(levelError(start + "size: 3 3\nground:\n###\n").ends_with("ground has too few rows"));
    CHECK(levelError(start + "size: 3 3\nground:\n###\n#@#\n###\n").ends_with("unknown code '@' at column 1"));
    CHECK(levelError(start + "size: 3 3\nground:\n###\n#.#\n###\n").ends_with("no \"things:\" grid"));
    CHECK(levelError(start + "colour: red\n").ends_with("unknown name \"colour\""));
    CHECK(levelError(start + "gems: some\n").ends_with("\"all\" or a number"));
    CHECK(levelError(whole + "ghost 1 1 up\n").ends_with("unknown creature \"ghost\""));
    CHECK(levelError(whole + "spider 3 1 up\n").ends_with("outside the level"));
    CHECK(levelError(whole + "spider 1 1 up\nbeetle 1 1 up\n").ends_with("on another thing"));
    CHECK(levelError(whole + "spider 1 1\n").starts_with("line 11: a creature is written"));

    CHECK(levelError(start + "dark: yes\n" + whole.substr(start.size())).empty());
    CHECK(levelError(start + "dark: very\n").starts_with("line 2: \"dark:\""));
    CHECK(levelError(start + "medals: 3 4 4\n" + whole.substr(start.size())).empty());
    for (const char *bad : {"3 4", "3 4 5 6", "0 4 5", "4 3 5", "a b c", ""})
        CHECK(levelError(start + "medals: " + bad + "\n").starts_with("line 2: \"medals:\" is the most moves"));

    CHECK(levelError(whole + "golem 1 1 up cyan\n").empty());
    CHECK(levelError(whole + "golem 1 1 up pink\n").starts_with("line 11: only a golem has a colour"));
    CHECK(levelError(whole + "spider 1 1 up red\n").starts_with("line 11: only a golem has a colour"));

    const std::string linked = start + "size: 4 3\nground:\n####\n#s?#\n####\n";
    const std::string rest = "things:\n....\n....\n....\n";
    CHECK(levelError(linked + "colors:\n....\n.c..\n....\n" + rest).empty());
    CHECK(levelError(linked + rest + "   \nsign 2 1 Hello: you\n").empty());
    CHECK(levelError(linked + "colors:\n....\n.x..\n....\n" + rest).ends_with("unknown code 'x' at column 1"));
    CHECK(levelError(linked + "colors:\n....\n..r.\n....\n" + rest).ends_with("unknown code 'r' at column 2"));
    CHECK(levelError(start + "size: 4 3\ncolors:\n").ends_with("has to come before \"colors:\""));
    // One of the two cells a thin wall is between is enough to say so.
    Level divided;
    CHECK(!parseLevel(linked + "edges:\n....\n.2..\n....\n" + rest, divided));
    CHECK(divided.thinWalls(1, 1) == 2 && divided.thinWalls(2, 1) == 8);
    CHECK(levelError(linked + "edges:\n....\n.g..\n....\n" + rest).ends_with("unknown code 'g' at column 1"));
    CHECK(levelError(linked + rest + "sign 1 1 Hello\n").ends_with("there's no sign in that cell"));
    CHECK(levelError(linked + rest + "sign 9 1 Hello\n").ends_with("there's no sign in that cell"));
    CHECK(levelError(linked + rest + "sign 2 1 Hello\nsign 2 1 Bye\n").ends_with("has a message already"));
    const std::string gate = start + "size: 3 3\nground:\n###\n#$#\n###\nthings:\n...\n...\n...\n";
    CHECK(levelError(gate + "gate 1 1 999\n").empty());
    for (const char *bad : {"1 1", "1 1 0", "1 1 1000", "1 1 -2", "1 1 all", "1 1 2 3"})
        CHECK(levelError(gate + "gate " + bad + "\n").starts_with("line 11: a gem gate's gems are written as"));
    CHECK(levelError(gate + "gate 0 1 2\n").ends_with("there's no gem gate in that cell"));
    CHECK(levelError(gate + "gate 1 1 2\ngate 1 1 3\n").ends_with("has a number already"));
    const std::string lever = start + "size: 3 3\nground:\n###\n#e#\n###\nthings:\n...\n...\n...\n";
    CHECK(levelError(lever + "lever 1 1 9\n").empty());
    for (const char *bad : {"1 1", "1 1 0", "1 1 10", "1 1 last", "1 1 2 3"})
        CHECK(levelError(lever + "lever " + bad + "\n").starts_with("line 11: a lever's turn is written as"));
    CHECK(levelError(lever + "lever 0 1 2\n").ends_with("there's no lever in that cell"));
    CHECK(levelError(lever + "lever 1 1 2\nlever 1 1 3\n").ends_with("has a turn already"));
    CHECK(levelError(linked + rest + "sign 2 1\n").ends_with("sign <column> <row> <message>"));
}

// Whatever a file holds, reading it ends in a level or an error.
void testDamagedLevels() {
    Level level = test::levelOf({"########", "#@.S*X?#", "#s|/p...#", "########"});
    level.setMessage(6, 1, "Beware of the spider.");
    level.solution = "R40";
    const std::string text = writeLevel(level);
    std::mt19937 random(1);
    for (int i = 0; i < 2000; ++i) {
        std::string damaged = text;
        for (int n = 0; n < 3; ++n) {
            const size_t at = random() % damaged.size();
            damaged[at] = char(random() % 256);
        }
        damaged.resize(damaged.size() - random() % 20);
        Level read;
        if (!parseLevel(damaged, read))
            CHECK(!writeLevel(read).empty());
    }
}

void testPack(const fs::path &tmp) {
    const fs::path dir = tmp / "game";
    CHECK(!createPack(dir, "My Game"));
    CHECK(createPack(dir, "Another"));
    CHECK(Pack::readTitle(dir) == "My Game");
    Pack pack;
    CHECK(!Pack::load(dir, pack));
    CHECK(pack.levels.size() == 1 && pack.levels[0].level == startingLevel());
    const std::string file = pack.freeFileName();
    CHECK(file != pack.levels[0].file);
    pack.levels.push_back({file, Level(5, 4), {}});
    pack.author = "Me";
    CHECK(!pack.saveLevel(1) && !pack.saveList());
    Pack again;
    CHECK(!Pack::load(dir, again));
    CHECK(again.author == "Me" && again.levels.size() == 2 && again.levels[1].level == pack.levels[1].level);
    // Its hub is a level like the others, but not one of them.
    pack.hub = {pack.freeFileName("hub"), Level(9, 5), {}, {}, {}};
    pack.hub.level.setGround(3, 2, Ground::kLevelDoor);
    pack.hub.level.setDoor(3, 2, file);
    pack.hub.music = "Hub.mid";
    CHECK(!pack.saveLevel(Pack::kHub) && !pack.saveList() && !Pack::load(dir, again));
    CHECK(again.hub.file == "levels/hub.txt" && again.hub.level == pack.hub.level && again.levels.size() == 2);
    CHECK(again.hub.music == "Hub.mid" && again.music.empty() && again.levels[1].music.empty());
    CHECK(again.levelIn("LEVELS" + file.substr(6)) == 1 && !again.levelIn("levels/hub.txt") && !again.levelIn(""));
    pack.hub = {};
    // One with a folder in its place, under a name that isn't in every Windows' code page.
    pack.levels[1].file = "\xd0\x9d\xd0\xbe\xd1\x87\xd1\x8c.txt";
    fs::create_directories(dir / u8"\u041d\u043e\u0447\u044c.txt");
    CHECK(pack.saveLevel(1).message == pack.levels[1].file + " can't be written");

    const auto listError = [&](const std::string &list) {
        std::ofstream(dir / kPackFile, std::ios::binary) << list;
        Pack read;
        const Error err = Pack::load(dir, read);
        return err ? err.message : "";
    };
    const std::string start = "tilepuzzle pack 1\n";
    CHECK(listError(start).ends_with("the game has no levels"));
    for (const char *outside : {"../level.txt", "/etc/passwd", "levels/../../x", "c:x", "a\\b"})
        CHECK(listError(start + "level: " + outside + "\n").ends_with("has to be in the game's folder"));
    CHECK(listError(start + "level: missing.txt\n") == "missing.txt: can't be read");
    CHECK(listError(start + "level: " + file + "\nlevel: " + file + "\n").ends_with("listed twice"));
    CHECK(listError(start + "level: a.txt\nlevel: A.txt\n").ends_with("A.txt is listed twice"));
    CHECK(listError(start + "hub: a.txt\nlevel: A.txt\n").ends_with("A.txt is listed twice"));
    CHECK(listError(start + "hub: a.txt\nhub: b.txt\n").ends_with("a game has one hub"));
    CHECK(listError(start + "hub: ../a.txt\n").ends_with("has to be in the game's folder"));
    CHECK(listError(start + "level: " + file + "\nhub: missing.txt\n") == "missing.txt: can't be read");
}

void testPace() {
    // A second is a second however often it's asked, and half as long at half speed.
    for (const int step : {1, 7, 16, 17, 100}) {
        Pace pace(500);
        int ticks = 0;
        for (int now = 500 + step; now <= 500 + 100 * step; now += step)
            ticks += pace.ticks(uint64_t(now), 100);
        CHECK(ticks == 100 * step * kTicksPerSecond / 1000);
    }
    Pace slow(0);
    int ticks = 0;
    for (int now = 10; now <= 2000; now += 10)
        ticks += slow.ticks(uint64_t(now), 50);
    CHECK(ticks == kTicksPerSecond);
    // It doesn't rush to catch up after a wait.
    CHECK(slow.ticks(60000, 100) == 8 && slow.ticks(60001, 100) == 0);
}

void testDetection(const fs::path &tmp) {
    const MetaEngine *engine = findEngine("tilepuzzle");
    CHECK(engine != nullptr);
    if (!engine)
        return;
    CHECK(engine->detect(tmp).empty());
    CHECK(engine->titleInfo("tilepuzzle", tmp).name == "Tile Puzzle");
    CHECK(!createPack(tmp / "game", "My Game"));
    const auto found = engine->detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].gameId == "tilepuzzle" && found[0].description == "My Game");
    CHECK(engine->titleInfo("tilepuzzle", tmp / "game").name == "My Game");
    CHECK(engine->verifyGameFiles("tilepuzzle", tmp / "game").ok);
    std::ofstream(tmp / "game" / kTilesFile) << "not a picture";
    CHECK(!engine->verifyGameFiles("tilepuzzle", tmp / "game").ok);
    fs::remove(tmp / "game" / kTilesFile);

    // The starter game: as it is, or under a name of its own.
    const std::vector<IncludedGame> included = engine->includedGames();
    CHECK(included.size() == 1 && included[0].title == "The Sunken Temple");
    CHECK(!engine->copyIncludedGame(0, tmp / "starter", "The Sunken Temple"));
    CHECK(!engine->copyIncludedGame(0, tmp / "mine", "Mine: a \"copy\""));
    CHECK(!engine->copyIncludedGame(0, tmp / "mine", "Mine").ok);
    const fs::path source = RELUVA_SOURCE_DIR "/src/engines/tilepuzzle/starter";
    size_t files = 0;
    for (const auto &entry : fs::recursive_directory_iterator(source)) {
        if (!entry.is_regular_file())
            continue;
        ++files;
        std::vector<uint8_t> original;
        std::vector<uint8_t> copy;
        const fs::path name = fs::relative(entry.path(), source);
        CHECK(!readGameFile(entry.path(), 1 << 20, original) && !readGameFile(tmp / "starter" / name, 1 << 20, copy));
        CHECK(!original.empty() && original == copy);
    }
    CHECK(files > 30);
    Pack starter;
    Pack mine;
    CHECK(!Pack::load(tmp / "starter", starter) && !Pack::load(tmp / "mine", mine));
    CHECK(mine.title == "Mine: a \"copy\"" && mine.levels.size() == starter.levels.size());
    CHECK(mine.chapters == starter.chapters && mine.hub.file == starter.hub.file &&
          Pack::missingFiles(tmp / "mine").empty());

    CHECK(!createPack(tmp / "broken", "Broken"));
    Pack pack;
    CHECK(!Pack::load(tmp / "broken", pack));
    pack.levels.push_back({pack.freeFileName(), startingLevel(), {}});
    CHECK(!pack.saveLevel(1) && !pack.saveList());
    test::checkVerifyGameFiles("tilepuzzle", "tilepuzzle", tmp / "broken", pack.levels[0].file);
}

void testTiles(const fs::path &tmp) {
    const Art art;
    image::Image sheet = art.sheet();
    CHECK(sheet.w == 256 && sheet.h == 160);
    const auto write = [&] {
        const std::vector<uint8_t> png = image::encodePng(sheet);
        std::ofstream(tmp / kTilesFile, std::ios::binary)
            .write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    };
    write();
    Art same;
    CHECK(!same.loadSheet(tmp / kTilesFile));
    CHECK(same.sheet().rgba == sheet.rgba);

    // Any colour becomes the palette's nearest.
    uint8_t *p = sheet.pixel(0, 0);
    p[0] = 250;
    p[1] = 90;
    p[2] = 80;
    write();
    Art own;
    CHECK(!own.loadSheet(tmp / kTilesFile));
    const image::Image back = own.sheet();
    CHECK(back.pixel(0, 0)[0] == 0xff && back.pixel(0, 0)[1] == 0x55 && back.pixel(0, 0)[2] == 0x55);

    // One row, all but its second tile left empty: the rest stay the engine's.
    sheet = image::Image{256, 16, std::vector<uint8_t>(256 * 16 * 4)};
    std::fill_n(sheet.pixel(16, 0), 4, uint8_t(255));
    write();
    Art some;
    CHECK(!some.loadSheet(tmp / kTilesFile));
    image::Image mixed = art.sheet();
    for (int y = 0; y < 16; ++y)
        std::fill_n(mixed.pixel(16, y), 16 * 4, uint8_t(0));
    std::fill_n(mixed.pixel(16, 0), 4, uint8_t(255));
    CHECK(some.sheet().rgba == mixed.rgba);

    for (const auto &[w, h] : {std::pair(16, 16), std::pair(256, 60)}) {
        sheet = image::Image{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4)};
        write();
        CHECK(own.loadSheet(tmp / kTilesFile).message ==
              "tiles.png has to be 256 pixels wide, and a multiple of 16 high");
    }
}

void testProgress(const fs::path &tmp) {
    // Straight on, or by a longer way.
    const Level level = test::levelOf({"######", "#@..X#", "#....#", "######"});
    const std::string direct = "R30";
    const std::string late = "W60R30";
    const std::string round = "D10R30U10";
    Progress progress(tmp / "saves");
    CHECK(progress.best("a.txt").ticks == -1 && progress.best("a.txt").moves == -1);
    CHECK(!progress.won("a.txt", level, late) && !progress.won("a.txt", level, round));
    CHECK(!progress.won("with a space.txt", level, direct));
    CHECK(!progress.won("c.txt", level, "R20") && progress.best("c.txt").ticks == -1); // no win at all

    // The fastest win and the one with the fewest moves are kept apart; the run is the latter's.
    Progress again(tmp / "saves");
    const Progress::Best best = again.best("a.txt");
    CHECK(best.ticks == 50 && best.moves == 3 && best.run == late);
    CHECK(again.best("with a space.txt").run == direct);
    CHECK(!again.won("a.txt", level, direct));
    CHECK(again.best("a.txt").ticks == 30 && again.best("a.txt").moves == 3 && again.best("a.txt").run == direct);
    CHECK(!again.won("a.txt", level, late) && again.best("a.txt").run == direct);

    // The level has changed since, and the way that was the best is shut.
    Level changed = level;
    changed.setGround(2, 1, Ground::kWall);
    CHECK(!again.won("a.txt", changed, round));
    CHECK(again.best("a.txt").ticks == 50 && again.best("a.txt").moves == 5 && again.best("a.txt").run == round);

    // From before moves were kept; what makes no sense is left out.
    CHECK(!writeTextFile(tmp / "saves" / "progress.txt", "600 a.txt\nnonsense\n90 with a space.txt\n"));
    Progress old(tmp / "saves");
    CHECK(old.best("a.txt").ticks == 600 && old.best("a.txt").moves == -1 && old.best("a.txt").run.empty());
    CHECK(old.best("with a space.txt").ticks == 90);
    CHECK(!old.won("a.txt", level, late));
    const Progress updated(tmp / "saves");
    CHECK(updated.best("a.txt").ticks == 90 && updated.best("a.txt").moves == 3);
    CHECK(updated.best("with a space.txt").ticks == 90 && updated.best("with a space.txt").moves == -1);

    // The most treasures of any win, whichever is the best run.
    const Level rich = test::levelOf({"######", "#@..X#", "#V.V.#", "######"});
    Progress finder(tmp / "saves");
    CHECK(!finder.won("d.txt", rich, "D10R30U10") && finder.best("d.txt").treasures == 2);
    CHECK(!finder.won("d.txt", rich, direct) && finder.best("d.txt").run == direct);
    CHECK(Progress(tmp / "saves").best("d.txt").treasures == 2 && Progress(tmp / "saves").best("d.txt").moves == 3);
    CHECK(treasuresText(1, rich) == "1 of 2 treasures" && treasuresText(5, rich) == "2 of 2 treasures");
    // From before treasures were kept.
    CHECK(!writeTextFile(tmp / "saves" / "progress.txt", "tilepuzzle progress 2\n30 3 R30 a.txt\n"));
    const Progress second(tmp / "saves");
    CHECK(second.best("a.txt").run == "R30" && second.best("a.txt").treasures == 0);

    CHECK(timeText(600) == "0:10" && timeText(65 * 60) == "1:05");
    CHECK(movesText(1) == "1 move" && movesText(12) == "12 moves");
}

void testUnfinished(const fs::path &tmp) {
    const Level level = test::levelOf({"######", "#@..X#", "#....#", "######"});
    const fs::path file = tmp / "saves" / "unfinished.txt";
    const auto played = [&level](Direction way, int ticks) {
        Playthrough game(level);
        for (int i = 0; i < ticks; ++i)
            game.tick(way);
        return game;
    };
    Unfinished games(tmp / "saves");
    CHECK(games.last().empty() && games.find("a.txt", level) == nullptr);
    // Without a move, or won, there's nothing to go on with.
    CHECK(!games.keep("a.txt", level, played(Direction::kNone, 50), 1) && games.last().empty());
    CHECK(!games.keep("a.txt", level, played(Direction::kRight, 40), 1) && games.last().empty());
    CHECK(!games.keep("with a space.txt", level, played(Direction::kRight, 15), 5000000000));
    CHECK(!games.keep("a.txt", level, played(Direction::kDown, 7), 100));
    CHECK(games.last() == "with a space.txt");

    Unfinished again(tmp / "saves");
    CHECK(again.last() == "with a space.txt" && again.find("with a space.txt", level)->left == 5000000000);
    const Unfinished::Game *left = again.find("a.txt", level);
    CHECK(left != nullptr && left->moves == 1 && left->run == "D7");
    std::optional<Playthrough> on = resumed(level, *left);
    CHECK(on && on->world().ticks() == 7 && on->world().player().left == 3 && on->rewind());
    CHECK(on->world().ticks() == 0);
    // One whose moves lead elsewhere isn't gone on with.
    CHECK(!resumed(level, {0, 0, 2, "D7"}) && !resumed(level, {0, 0, 3, "R40"}) && !resumed(level, {0, 0, 1, "Q"}));

    // What the level is called or what solves it doesn't matter, what's in it does.
    Level changed = level;
    changed.title = "Another";
    changed.solution = "R30";
    changed.medals = {3, 4, 5};
    CHECK(again.find("a.txt", changed) != nullptr);
    changed.setGround(2, 2, Ground::kWall);
    CHECK(again.find("a.txt", changed) == nullptr);

    CHECK(!again.drop("with a space.txt") && Unfinished(tmp / "saves").last() == "a.txt");
    // What makes no sense is left out, and a file of another kind is none.
    std::string text;
    CHECK(!readTextFile(file, text));
    CHECK(!writeTextFile(file, text + "nonsense\n5 zz 1 R5 b.txt\n5 1f 1 R5\n"));
    CHECK(Unfinished(tmp / "saves").last() == "a.txt");
    CHECK(!writeTextFile(file, "something else\n" + text) && Unfinished(tmp / "saves").last().empty());
}

// The launcher's Continue Game: what it's told of, and going on with it.
void testContinuing(const fs::path &tmp) {
    const MetaEngine *engine = findEngine("tilepuzzle");
    GameTarget target;
    target.path = tmp / "game";
    target.savePath = tmp / "saves";
    CHECK(engine->gameplayCapabilities("tilepuzzle").resume);
    CHECK(!createPack(target.path, "Game") && engine->savedGames(target).empty());
    Pack pack;
    CHECK(!Pack::load(target.path, pack));
    pack.levels[0].level = test::levelOf({"######", "#@..X#", "######"});
    pack.levels[0].level.title = "Small";
    CHECK(!pack.saveLevel(0));
    Playthrough game(pack.levels[0].level);
    for (int i = 0; i < 12; ++i)
        game.tick(Direction::kRight);
    CHECK(!Unfinished(target.savePath).keep(pack.levels[0].file, pack.levels[0].level, game, 1234));
    const std::vector<SavedGameInfo> saves = engine->savedGames(target);
    CHECK(saves.size() == 1 && saves[0].label == "Small, 2 moves" && saves[0].modified == 1234);

    // Closed from there it's kept, and what isn't there any more is an error.
    class Closing : public HeadlessSystem {
        bool pollEvent(Event &event) override {
            event.type = EventType::kQuit;
            return true;
        }
    } sys;
    target.resumeSave = saves[0].id;
    CHECK(engine->create(sys, target)->run().ok);
    CHECK(engine->savedGames(target).size() == 1 && engine->savedGames(target)[0].modified > 1234);
    target.resumeSave = "gone.txt";
    CHECK(!engine->create(sys, target)->run().ok);
}

// What goes by its colour has a symbol of its own for each, if they're wanted.
void testColorSymbols() {
    const auto drawn = [](const Art &art, Ground ground, int color) {
        Surface out;
        out.create(kTileSize, kTileSize, PixelFormat::kCLUT8);
        art.drawGround(out, ground, color, 0, 0);
        return out.pixels;
    };
    Art art;
    const std::vector<uint8_t> plain = drawn(art, Ground::kPlate, 0);
    const std::vector<uint8_t> wall = drawn(art, Ground::kWall, 0);
    art.setSymbols(true);
    CHECK(drawn(art, Ground::kPlate, 0) != plain && drawn(art, Ground::kWall, 0) == wall);
    std::set<std::string> symbols;
    for (int c = 0; c < kLinkColors; ++c) {
        Surface out;
        out.create(kColorSymbolSize, kColorSymbolSize, PixelFormat::kCLUT8);
        drawColorSymbol(out, c, 0, 0);
        symbols.emplace(out.pixels.begin(), out.pixels.end());
    }
    CHECK(symbols.size() == size_t(kLinkColors));
}

} // namespace

static const reluva::test::Suite kSuite("tilepuzzle.unit.formats",
                                        {
                                            {"level", [](const auto &) { testLevelRoundTrip(); }},
                                            {"cells", [](const auto &) { testCells(); }},
                                            {"old levels", [](const auto &) { testOldLevels(); }},
                                            {"level errors", [](const auto &) { testLevelErrors(); }},
                                            {"damaged levels", [](const auto &) { testDamagedLevels(); }},
                                            {"pack", [](const auto &tmp) { testPack(tmp); }},
                                            {"pace", [](const auto &) { testPace(); }},
                                            {"detection", [](const auto &tmp) { testDetection(tmp); }},
                                            {"tiles", [](const auto &tmp) { testTiles(tmp); }},
                                            {"progress", [](const auto &tmp) { testProgress(tmp); }},
                                            {"unfinished games", [](const auto &tmp) { testUnfinished(tmp); }},
                                            {"continuing", [](const auto &tmp) { testContinuing(tmp); }},
                                            {"colour symbols", [](const auto &) { testColorSymbols(); }},
                                        });
