// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: scores, their labels, and a movie with its casts.

#include "engines/director/formats/movie.h"
#include "engines/director/formats/score.h"

#include "tests/engines/director/install.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

using namespace reluva;
using director::test::Bytes;
using director::test::joined;
using director::test::longs;
using director::test::makeScore;
using director::test::makeSprite;
using director::test::makeTempo;
using director::test::spriteAt;
using director::test::words;

namespace {

void testFrames() {
    const Bytes frame = joined({words({2, 5}), longs({2}), Bytes(16), // the script
                                makeTempo(-1, 1), Bytes(16), words({1, 71}), Bytes(20), words({1, 8}), Bytes(20),
                                words({1, 9}), Bytes(20), words({-1, -102})});
    director::Score score;
    CHECK(!score.read(makeScore({{{0, frame}, {spriteAt(126), makeSprite(-1, 12, -5, 300, 40, 30, 0x40 | 32, 200)}},
                                 {},
                                 {{spriteAt(126) + 6, words({0})}, {24, makeTempo(15)}}})));
    CHECK(score.frames().size() == 3);
    if (score.frames().size() != 3)
        return;
    const director::Frame &first = score.frames()[0];
    CHECK(first.script.cast == 2 && first.script.member == 5 && first.scriptAttached == 2);
    CHECK(first.tempo == 0 && describe(first.wait) == "the next cue point in channel 1" &&
          first.transition.member == 71);
    // The second sound channel comes first.
    CHECK(first.sounds[0].member == 9 && first.sounds[1].member == 8 && first.palette.member == -102);
    CHECK(first.sprites.size() == 126 && first.sprites[0].empty());
    const director::Sprite &sprite = first.sprites[125];
    CHECK(sprite.what.cast == -1 && sprite.what.member == 12 && sprite.ink == director::kInkBlend &&
          sprite.blend == 200 && sprite.blends());
    CHECK(sprite.x == -5 && sprite.y == 300 && sprite.width == 40 && sprite.height == 30 && sprite.foreground == 255);
    // A frame is what changes from the one before.
    CHECK(!score.frames()[1].sprites[125].empty() && score.frames()[1].wait.channel == 1);
    CHECK(score.frames()[2].sprites[125].empty() && score.frames()[2].tempo == 15 &&
          score.frames()[2].wait.what == director::Wait::For::kNothing);
}

void testTempos() {
    director::Score score;
    CHECK(!score.read(makeScore({{{24, makeTempo(5, -9)}},
                                 {{24, makeTempo(0, -8)}},
                                 {{24, makeTempo(-2, -1)}},
                                 {{24, makeTempo(3, -2)}},
                                 {{24, makeTempo(0, 0)}}})));
    if (score.frames().size() != 5)
        return test::fail("the frames aren't read");
    CHECK(score.frames()[0].tempo == 0 && describe(score.frames()[0].wait) == "5 seconds");
    CHECK(describe(score.frames()[1].wait) == "a click or a key");
    CHECK(describe(score.frames()[2].wait) == "the end of sound 1");
    CHECK(describe(score.frames()[3].wait) == "cue point 3 of sound 2");
    CHECK(describe(score.frames()[4].wait).empty());
    // A blend counts for an ink other than Blend only where the sprite is marked as mixed.
    Bytes marked = makeSprite(1, 1, 0, 0, 1, 1, director::kInkMatte, 100);
    Bytes unmarked = marked;
    unmarked[22] = 0;
    CHECK(!score.read(makeScore({{{spriteAt(1), marked}, {spriteAt(2), unmarked}}})));
    CHECK(score.frames().at(0).sprites.at(0).blends() && !score.frames().at(0).sprites.at(1).blends());
    // One member for another, in one channel.
    score.replace(2, {1, 1}, {3, 4});
    score.replace(1, {1, 2}, {3, 4});
    score.replace(0, {1, 1}, {3, 4});
    CHECK(score.frames()[0].sprites[0].what.member == 1 && score.frames()[0].sprites[1].what.cast == 3 &&
          score.frames()[0].sprites[1].what.member == 4);
}

void testBehaviors() {
    // The settings can be followed by more than one zero.
    const std::vector<Bytes> items = {longs({1, 4, 0, 0, 6}),
                                      joined({words({2, 5}), longs({4}), words({1, 7}), longs({0})}),
                                      joined({test::toBytes("[#a: 1]"), Bytes(4)}),
                                      longs({2, 2, 0, 0, 0}),
                                      {}};
    director::Score score;
    CHECK(!score.read(makeScore({{}}, {2, 5}, items)));
    const director::Span *span = score.span(2);
    if (!span || !score.span(5))
        return test::fail("a span isn't found");
    CHECK(span->first == 1 && span->last == 4 && span->channel == 6 && span->behaviors.size() == 2);
    CHECK(span->behaviors.at(0).script.member == 5 && span->behaviors.at(0).settings == "[#a: 1]");
    CHECK(span->behaviors.at(1).script.cast == 1 && span->behaviors.at(1).settings.empty());
    CHECK(score.span(5)->behaviors.empty() && !score.span(0) && !score.span(3));

    CHECK(score.read(makeScore({{}}, {99}, items)).message == "has a damaged list of sprites");
    CHECK(score.read(makeScore({{}}, {4}, items)).message == "has a damaged list of sprites");
    CHECK(score.read(makeScore({{}}, {2}, {items[0], joined({words({2, 5}), longs({99})})})).message ==
          "has a damaged list of behaviours");
}

void testDamagedScores() {
    director::Score score;
    const Bytes whole = makeScore({{{spriteAt(1), makeSprite(1, 1, 0, 0, 1, 1)}}});
    CHECK(!score.read(whole));
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(score.read(std::span(whole).first(size)));
    // More than the table holds, by one byte.
    CHECK(!score.read(makeScore({{{spriteAt(127) - 2, words({1})}}})));
    CHECK(score.read(makeScore({{}, {{spriteAt(127) - 1, words({1})}}})).message == "has a damaged frame, number 2");
    // Records of another size, as other versions have.
    Bytes other = whole;
    other[24 + 5 * 4 + 15] = 48;
    CHECK(score.read(other).message == "has a score of another version of Director");
}

void testLabels() {
    std::vector<director::Label> labels;
    const Bytes data = director::test::makeLabels({{16, "Start"}, {236, "gameQuit"}});
    CHECK(!director::readLabels(data, labels) && labels.size() == 2);
    CHECK(labels.at(0).frame == 16 && labels.at(0).name == "Start" && labels.at(1).name == "gameQuit");
    for (size_t size = 0; size < data.size(); ++size)
        CHECK(director::readLabels(std::span(data).first(size), labels));
    director::LoopArea area;
    CHECK(!director::readLoopArea(words({7, 6, 9, 22, 0, 14, 0}), area) && area.left == 6 && area.top == 7 &&
          area.width == 16 && area.height == 2);
    CHECK(director::readLoopArea(words({7, 6, 9}), area));
}

void testMovie(const std::filesystem::path &tmp) {
    director::test::writeCd(tmp);
    director::Movie movie;
    CHECK(!movie.open(tmp / "Battlegammon.dxr"));
    CHECK(movie.stage().width == 64 && movie.stage().height == 48 && movie.stage().color == 255);
    CHECK(movie.casts().size() == 11 && movie.labels().size() == 1 && movie.score().frames().size() == 3);
    if (movie.casts().size() != 11)
        return;
    CHECK(movie.casts()[9].name == "Dice");
    const director::Movie::Found dice = movie.find({10, 2});
    CHECK(dice.member && dice.member->kind == director::MemberKind::kFilmLoop &&
          dice.cast == movie.casts()[9].cast.get());
    CHECK(movie.find({1, 1}).member->name == "board" && !movie.find({1, 99}).member && !movie.find({12, 1}).member);
    // A film loop's own cast; without one, and by 0, there is nothing to find.
    CHECK(movie.find({-1, 1}, dice.cast).member->name == "piece");
    CHECK(!movie.find({-1, 1}).member && !movie.find({0, 1}, dice.cast).member);

    // From 0 they are the casts that the loop's own links, whether the movie has them or not.
    test::writeFile(tmp / "dCAC.cxt", director::test::makeMovieFile(
                                          "MC95", director::test::makeCast(
                                                      {{1, 1, "one", {}, {}}},
                                                      {{"ccl ", director::test::makeLinks({"Elsewhere", "dice"})}})));
    CHECK(!movie.open(tmp / "Battlegammon.dxr"));
    const director::Movie::Found one = movie.find({4, 1});
    CHECK(one.member && one.member->name == "one" && one.cast->linked().size() == 2);
    CHECK(movie.find({1, 1}, one.cast).cast == movie.casts()[9].cast.get());
    CHECK(!movie.find({0, 1}, one.cast).member && !movie.find({2, 1}, one.cast).member &&
          movie.find({-1, 1}, one.cast).cast == one.cast);

    std::filesystem::remove(tmp / "Dice.cxt");
    CHECK(movie.open(tmp / "Battlegammon.dxr").message == "needs the cast Dice, which isn't there");
    test::writeFile(tmp / "Dice.cxt", {1, 2});
    CHECK(movie.open(tmp / "Battlegammon.dxr").message == "needs the cast Dice, which isn't a Director movie or cast");
    CHECK(movie.open(tmp / "dCAC.cxt").message == "is a cast, not a movie");
}

} // namespace

static const reluva::test::Suite kSuite("director.unit.score",
                                        {
                                            {"frames", [](const std::filesystem::path &) { testFrames(); }},
                                            {"tempos", [](const std::filesystem::path &) { testTempos(); }},
                                            {"behaviours", [](const std::filesystem::path &) { testBehaviors(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamagedScores(); }},
                                            {"labels", [](const std::filesystem::path &) { testLabels(); }},
                                            {"movie", testMovie},
                                        });
