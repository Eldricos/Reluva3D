// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: its files (docs/engines/platformer/formats/),
// written and read back, and damaged ones refused rather than half read.

#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/formats/tileset.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/sample/music.h"
#include "engines/platformer/sample/sample_game.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::platformer;

namespace {

Level smallLevel() {
    Level level;
    level.name = "Test \"Level\" One";
    level.music = "caves.mid";
    level.sky = {1, 2, 3};
    level.next = "two.lvl";
    level.final = true;
    level.create(5, 3);
    level.setTile(kFrontPlane, 0, 2, 1);
    level.setTile(kFrontPlane, 4, 2, 4095);
    level.setTile(kBackPlane, 2, 0, 7);
    level.objects.push_back({"start", 1, 1, 1, 1, {}});
    level.objects.push_back({"sign", 2, 1, 1, 1, {{"text", "Two words, \"quoted\" = here"}}});
    level.objects.push_back({"door", 3, 0, 1, 3, {{"color", "red"}, {"id", "d1"}}});
    return level;
}

void testLevelRoundTrip() {
    const Level level = smallLevel();
    Level back;
    CHECK(!parseLevel(writeLevel(level), back));
    CHECK(back.name == level.name && back.music == level.music && back.next == level.next);
    CHECK(back.final && back.sky.r == 1 && back.sky.g == 2 && back.sky.b == 3);
    CHECK(back.width == 5 && back.height == 3);
    CHECK(back.planes == level.planes);
    CHECK(back.objects == level.objects);
    CHECK(writeLevel(back) == writeLevel(level));
}

void testLevelDamaged() {
    const std::string good = writeLevel(smallLevel());
    Level out;
    // Cut short: the front plane's first row and no more.
    const size_t front = good.find("[foreground]");
    CHECK(parseLevel(good.substr(0, good.find('\n', good.find('\n', front) + 1)), out));
    // A tile past those the tileset has.
    CHECK(parseLevel(good, out, 100));
    // Sizes out of range, and not numbers.
    std::string text = good;
    text.replace(text.find("width=5"), 7, "width=0");
    CHECK(parseLevel(text, out));
    text = good;
    text.replace(text.find("width=5"), 7, "width=x");
    CHECK(parseLevel(text, out));
    // An object outside the level.
    Level outside = smallLevel();
    outside.objects.push_back({"walker", 9, 9, 1, 1, {}});
    CHECK(parseLevel(writeLevel(outside), out));
    // Not a level at all.
    CHECK(parseLevel("", out));
    CHECK(parseLevel("\x00\x01\x02", out));
}

void testLevelResize() {
    Level level = smallLevel();
    level.resize(7, 4, 1, 1);
    CHECK(level.width == 7 && level.height == 4);
    CHECK(level.tile(kFrontPlane, 1, 3) == 1);
    CHECK(level.objects[0].x == 2 && level.objects[0].y == 2);
    // Shrunk from the left, what's off it goes: only the door is left.
    level.resize(3, 4, -4, 0);
    CHECK(level.tile(kFrontPlane, 1, 3) == 4095);
    CHECK(level.objects.size() == 1 && level.objects[0].type == "door" && level.objects[0].x == 0);
}

void testProject() {
    Project p;
    p.title = "A Game";
    p.author = "Someone";
    p.start = "map.lvl";
    p.lives = 5;
    p.goalCount = 3;
    p.goalName = "stars";
    p.editor = false;
    p.tuning.jump = 70;
    const std::string text = writeProject(p);
    CHECK(isProjectText(text));
    Project back;
    CHECK(!parseProject(text, back));
    CHECK(back == p);
    CHECK(!isProjectText("[game]\nengine=other\n"));
    CHECK(parseProject("[game]\nengine=platformer\nlives=500\n", back));
    CHECK(parseProject("[game]\nengine=platformer\njunk\n", back));
    CHECK(parseProject("[player]\njump=0\n[game]\nengine=platformer\n", back));
}

void testProgress() {
    Progress p;
    p.name = "Slot \"one\"";
    p.skill = kHard;
    p.score = 123456789012;
    p.lives = 7;
    p.map = "world.lvl";
    p.mapX = 100;
    p.mapY = 200;
    p.done = {"a.lvl", "b.lvl"};
    p.taken = {"a.lvl#3"};
    Progress back;
    CHECK(!parseProgress(writeProgress(p), back));
    CHECK(back.name == p.name && back.skill == p.skill && back.score == p.score && back.lives == p.lives);
    CHECK(back.map == p.map && back.mapX == 100 && back.mapY == 200);
    CHECK(back.done == p.done && back.taken == p.taken);
    CHECK(parseProgress("[saved game]\nscore=1\n", back)); // nowhere to go on from
    CHECK(parseProgress("garbage", back));
    CHECK(saveFile("/s", 3) == std::filesystem::path("/s") / "saves" / "slot3.sav");
}

void testHighScores() {
    std::vector<HighScore> scores = {{"Ann", 5000, 2}, {"Bob", 1000, 0}};
    const std::vector<HighScore> back = parseHighScores(writeHighScores(scores));
    CHECK(back.size() == 2 && back[0].name == "Ann" && back[0].score == 5000 && back[1].goals == 0);
    CHECK(highScorePlace(scores, 9000) == 0);
    CHECK(highScorePlace(scores, 2000) == 1);
    CHECK(highScorePlace(scores, 10) == 2);
    CHECK(highScorePlace(scores, 0) == -1);
    std::vector<HighScore> full(size_t(kHighScores), {"X", 100, 0});
    CHECK(highScorePlace(full, 50) == -1);
    CHECK(parseHighScores("[scores]\nnot numbers\n").empty());
}

void testTileInfo() {
    std::vector<TileInfo> info(6);
    info[1].solid = side::kAll;
    info[2].solid = side::kTop;
    info[2].slope = Slope::kUpLow;
    info[3].kind = TileKind::kHazard;
    info[3].animNext = 4;
    info[3].animTicks = 12;
    info[5].front = true;
    std::vector<TileInfo> back(6);
    CHECK(!parseTileInfo(writeTileInfo(info), back));
    CHECK(back == info);
    CHECK(parseTileInfo("[tiles]\n9 solid=all\n", back));
    CHECK(parseTileInfo("[tiles]\n1 slope=sideways\n", back));
    // The built-in tiles' own settings write and read back the same.
    std::vector<TileInfo> builtin(builtinTiles().info.size());
    CHECK(!parseTileInfo(writeTileInfo(builtinTiles().info), builtin));
    CHECK(builtin == builtinTiles().info);
    // Slopes: from one side of their tile to the other.
    CHECK(slopeHeight(Slope::kUp, 0) == 15 && slopeHeight(Slope::kUp, 15) == 0);
    CHECK(slopeHeight(Slope::kDown, 0) == 0 && slopeHeight(Slope::kDown, 15) == 15);
    CHECK(slopeHeight(Slope::kNone, 7) == 0);
}

void testSpriteFrames() {
    const SpriteSheet &sprites = builtinSprites();
    std::map<std::string, SpriteFrame> back;
    CHECK(!parseSpriteFrames(writeSpriteFrames(sprites.frames), sprites.image.w, sprites.image.h, back));
    CHECK(back.size() == sprites.frames.size());
    CHECK(back.at("player.stand").w == sprites.frames.at("player.stand").w);
    // Off the picture, refused.
    CHECK(parseSpriteFrames("[frames]\nx 500 0 16 16 8 16\n", 64, 64, back));
    // Each object type's icon is a frame the engine has.
    for (const ObjectSpec &spec : objectSpecs())
        CHECK(!spec.icon[0] || sprites.find(spec.icon) != nullptr);
}

void testTextFile() {
    int n = 0;
    CHECK(parseNumber("42", n, 0, 100) && n == 42);
    CHECK(!parseNumber("101", n, 0, 100));
    CHECK(!parseNumber("4x", n, 0, 100));
    CHECK(!parseNumber("", n, 0, 100));
    Color c;
    CHECK(parseColor("#55aaff", c) && c.r == 0x55 && c.g == 0xaa && c.b == 0xff);
    CHECK(formatColor(c) == "#55aaff");
    CHECK(!parseColor("55aaff", c) && !parseColor("#55aaf", c));
    CHECK(plainFileName("level-1_b.lvl"));
    CHECK(!plainFileName("../x.lvl") && !plainFileName("a/b.lvl") && !plainFileName("") && !plainFileName(".lvl"));
    std::vector<std::string> words;
    CHECK(splitWords("a \"b c\" d", words) && words.size() == 3 && words[1] == "b c");
    CHECK(!splitWords("a \"b", words));
    CHECK(quoteWord("b c") == "\"b c\"");
}

// The sample's levels are fine by checkLevel, and its tunes are MIDI files.
void testSample() {
    const auto levels = sampleLevels();
    CHECK(levels.size() == 5);
    for (const auto &[file, level] : levels) {
        const auto problems = checkLevel(level, [&](const std::string &name) {
            for (const auto &[other, unused] : levels)
                if (other == name)
                    return true;
            return false;
        });
        CHECK(problems.empty());
        Level back;
        CHECK(!parseLevel(writeLevel(level), back, builtinTiles().count()));
    }
    for (const char *tune : {"title", "map", "meadow", "caves"}) {
        std::string error;
        const std::vector<uint8_t> midi = writeMidi(sampleTune(tune), &error);
        CHECK(error.empty() && midi.size() > 100);
        CHECK(midi.size() > 4 && midi[0] == 'M' && midi[1] == 'T' && midi[2] == 'h' && midi[3] == 'd');
    }
    Tune bad;
    bad.parts.push_back({0, 0, 100, "Q9.4"});
    std::string error;
    writeMidi(bad, &error);
    CHECK(!error.empty());
}

// checkLevel names what the game would play around.
void testCheckLevel() {
    Level level;
    level.create(10, 10);
    level.objects.push_back({"switch", 1, 1, 1, 1, {{"target", "nothing"}}});
    level.objects.push_back({"entrance", 2, 2, 1, 1, {{"level", "gone.lvl"}}});
    level.objects.push_back({"wobbler", 3, 3, 1, 1, {}});
    const auto problems = checkLevel(level, [](const std::string &) { return false; });
    // No start, a link to nothing, a map's object in a level, a missing level, an unknown type.
    CHECK(problems.size() >= 5);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.formats",
           {
               {"level round trip", [](const std::filesystem::path &) { testLevelRoundTrip(); }},
               {"level damaged", [](const std::filesystem::path &) { testLevelDamaged(); }},
               {"level resize", [](const std::filesystem::path &) { testLevelResize(); }},
               {"project", [](const std::filesystem::path &) { testProject(); }},
               {"progress", [](const std::filesystem::path &) { testProgress(); }},
               {"high scores", [](const std::filesystem::path &) { testHighScores(); }},
               {"tile info", [](const std::filesystem::path &) { testTileInfo(); }},
               {"sprite frames", [](const std::filesystem::path &) { testSpriteFrames(); }},
               {"text file", [](const std::filesystem::path &) { testTextFile(); }},
               {"sample", [](const std::filesystem::path &) { testSample(); }},
               {"check level", [](const std::filesystem::path &) { testCheckLevel(); }},
           });
