// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tile Puzzle's files: levels, a game's list of them, its own tiles and a
// player's progress; and finding a game in a folder.

#include "engines/registry.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/render/art.h"
#include "engines/tilepuzzle/ui/progress.h"
#include "tests/engines/tilepuzzle/pictures.h"
#include "tests/support/verify.h"

#include <fstream>
#include <random>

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
    for (Direction d : kDirections)
        level.setThing(1 + int(d), 3, {ThingKind::kSpider, d});
    level.setThing(6, 3, {ThingKind::kSnake, Direction::kLeft});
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

std::string levelError(const std::string &text) {
    Level level;
    const Error err = parseLevel(text, level);
    return err ? err.message : "";
}

void testLevelErrors() {
    const std::string start = "tilepuzzle level 1\n";
    const std::string whole = start + "size: 3 3\nground:\n###\n#.#\n###\nthings:\n...\n...\n...\n";
    CHECK(levelError(whole).empty());
    CHECK(levelError(whole + "\n// a note\nspider 1 1 up\n").empty());
    CHECK(levelError("") == "line 0: a level file starts with \"tilepuzzle level 1\"");
    CHECK(levelError("tilepuzzle level 2\n").starts_with("line 1:"));
    CHECK(levelError(start + "size: 3 129\n").starts_with("line 2: \"size:\""));
    CHECK(levelError(start + "size: 2 3\n").starts_with("line 2: \"size:\""));
    CHECK(levelError(start + "ground:\n").starts_with("line 2: \"size:\" has to come"));
    CHECK(levelError(start + "size: 3 3\nground:\n###\n#.\n").starts_with("line 5: ground: this row has 2"));
    CHECK(levelError(start + "size: 3 3\nground:\n###\n").ends_with("ground has too few rows"));
    CHECK(levelError(start + "size: 3 3\nground:\n###\n#$#\n###\n").ends_with("unknown code '$' at column 1"));
    CHECK(levelError(start + "size: 3 3\nground:\n###\n#.#\n###\n").ends_with("no \"things:\" grid"));
    CHECK(levelError(start + "colour: red\n").ends_with("unknown name \"colour\""));
    CHECK(levelError(start + "gems: some\n").ends_with("\"all\" or a number"));
    CHECK(levelError(whole + "ghost 1 1 up\n").ends_with("unknown creature \"ghost\""));
    CHECK(levelError(whole + "spider 3 1 up\n").ends_with("outside the level"));
    CHECK(levelError(whole + "spider 1 1 up\nbeetle 1 1 up\n").ends_with("on another thing"));
    CHECK(levelError(whole + "snake 1 1 up\n").ends_with("a snake looks left or right"));
    CHECK(levelError(whole + "spider 1 1\n").starts_with("line 11: a creature is written"));
}

// Whatever a file holds, reading it ends in a level or an error.
void testDamagedLevels() {
    Level level = test::levelOf({"#######", "#@.S*X#", "#######"});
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
    pack.levels.push_back({file, Level(5, 4)});
    pack.author = "Me";
    CHECK(!pack.saveLevel(1) && !pack.saveList());
    Pack again;
    CHECK(!Pack::load(dir, again));
    CHECK(again.author == "Me" && again.levels.size() == 2 && again.levels[1].level == pack.levels[1].level);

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

    CHECK(!createPack(tmp / "broken", "Broken"));
    Pack pack;
    CHECK(!Pack::load(tmp / "broken", pack));
    pack.levels.push_back({pack.freeFileName(), startingLevel()});
    CHECK(!pack.saveLevel(1) && !pack.saveList());
    test::checkVerifyGameFiles("tilepuzzle", "tilepuzzle", tmp / "broken", pack.levels[0].file);
}

void testTiles(const fs::path &tmp) {
    const Art art;
    image::Image sheet = art.sheet();
    CHECK(sheet.w == 256 && sheet.h == 64);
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

    sheet = image::Image{16, 16, std::vector<uint8_t>(16 * 16 * 4)};
    write();
    CHECK(own.loadSheet(tmp / kTilesFile).message == "tiles.png has to be 256 by 64 pixels");
}

void testProgress(const fs::path &tmp) {
    Pack pack;
    pack.levels = {{"a.txt", Level()}, {"with a space.txt", Level()}, {"c.txt", Level()}};
    Progress progress(tmp / "saves");
    CHECK(progress.next(pack) == 0 && progress.best("a.txt") == -1);
    CHECK(!progress.won("a.txt", 600) && !progress.won("a.txt", 700) && !progress.won("with a space.txt", 90));
    Progress again(tmp / "saves");
    CHECK(again.best("a.txt") == 600 && again.best("with a space.txt") == 90 && again.next(pack) == 2);
    CHECK(timeText(600) == "0:10" && timeText(65 * 60) == "1:05");
}

} // namespace

static const reluva::test::Suite kSuite("tilepuzzle.unit.formats",
                                        {
                                            {"level", [](const auto &) { testLevelRoundTrip(); }},
                                            {"level errors", [](const auto &) { testLevelErrors(); }},
                                            {"damaged levels", [](const auto &) { testDamagedLevels(); }},
                                            {"pack", [](const auto &tmp) { testPack(tmp); }},
                                            {"detection", [](const auto &tmp) { testDetection(tmp); }},
                                            {"tiles", [](const auto &tmp) { testTiles(tmp); }},
                                            {"progress", [](const auto &tmp) { testProgress(tmp); }},
                                        });
