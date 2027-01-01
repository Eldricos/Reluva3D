// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: drawing a frame, and playing a score.

#include "engines/director/stage/text_painter.h"
#include "engines/director/stage/dissolve.h"
#include "engines/director/stage/painter.h"
#include "engines/director/stage/score_player.h"

#include "tests/engines/director/install.h"
#include "tests/support/test.h"

#include <utility>
#include <algorithm>
#include <array>
#include <string>

using namespace reluva;
using director::Painter;
using director::ScorePlayer;
using director::test::Bytes;
using director::test::Change;
using director::test::joined;
using director::test::longs;
using director::test::makeScore;
using director::test::makeSprite;
using director::test::makeTempo;
using director::test::spriteAt;
using director::test::words;

namespace {

constexpr int kSize = 16;

/** A row of the red parts, in hex: every colour used is told by it. */
std::string row(const Surface &screen, int y, int from, int count) {
    std::string out;
    for (int x = from; x < from + count; ++x) {
        char text[4];
        std::snprintf(text, sizeof text, "%02x", int(screen.row(y)[ptrdiff_t(x) * 4]));
        out += text;
    }
    return out;
}

/** A bitmap of 32 bits, of greys given by their bytes. */
director::test::MadeMember picture(int number, int width, const Bytes &greys) {
    Bytes bits;
    for (const uint8_t grey : greys)
        bits.insert(bits.end(), {0, grey, grey, grey});
    return {number,
            1,
            "",
            director::test::bitmapDetails(width, int(greys.size()) / width, 32, width * 4),
            {{"BITD", bits}}};
}

/** A movie of these members and frames, written into a folder. Its stage is 64 by 48, and black. */
std::filesystem::path writeMovie(const std::filesystem::path &dir,
                                 const std::vector<director::test::MadeMember> &members,
                                 const std::vector<std::vector<Change>> &frames,
                                 const std::vector<std::pair<int, std::string>> &labels = {}) {
    const std::filesystem::path file = dir / "made.dxr";
    test::writeFile(file,
                    director::test::makeMovieFile(
                        "MV93", director::test::makeCast(members, {{"VWSC", makeScore(frames)},
                                                                   {"VWLB", director::test::makeLabels(labels)}})));
    return file;
}

// A 5 by 5 picture: white, a black ring, and white again within it.
Bytes ring() {
    constexpr uint8_t kWhite = 255;
    Bytes greys(25, kWhite);
    for (const int at : {6, 7, 8, 11, 13, 16, 17, 18})
        greys[size_t(at)] = 0x40;
    return greys;
}

void testInks(const std::filesystem::path &tmp) {
    const auto sprite = [](int ink, int blend) { return makeSprite(1, 1, 4, 4, 5, 5, ink, blend); };
    Bytes unmarked = sprite(director::kInkMatte, 128);
    unmarked[22] = 0;
    director::Movie movie;
    const Error err = movie.open(writeMovie(tmp, {picture(1, 5, ring())},
                                            {{{spriteAt(1), sprite(director::kInkCopy, 0)}},
                                             {{spriteAt(1), sprite(director::kInkMatte, 0)}},
                                             {{spriteAt(1), sprite(director::kInkBackgroundTransparent, 0)}},
                                             {{spriteAt(1), sprite(director::kInkBlend, 128)}},
                                             {{spriteAt(1), sprite(director::kInkBackgroundTransparent, 128)}},
                                             {{spriteAt(1), unmarked}}}));
    if (err)
        return test::fail(err.message);
    Painter painter([&](director::MemberRef what, const director::Cast *own) { return movie.find(what, own); });
    // Across the ring's middle, over a grey of 10.
    const auto drawn = [&](size_t frame) {
        Surface out;
        out.create(kSize, kSize, PixelFormat::kRGBA32);
        std::fill(out.pixels.begin(), out.pixels.end(), uint8_t{0x10});
        CHECK(painter.paint(movie.score().frames()[frame], {}, out).empty());
        return row(out, 4, 1, 7);
    };
    CHECK(drawn(0) == "10ff40ff40ff10");
    CHECK(drawn(1) == "101040ff401010");
    CHECK(drawn(2) == "10104010401010");
    // 127 parts of 255 of the picture. Blend clears what Matte does.
    CHECK(drawn(3) == "10102887281010");
    CHECK(drawn(4) == "10102810281010");
    CHECK(drawn(5) == drawn(1));
}

void testPlacing(const std::filesystem::path &tmp) {
    // Stretched to twice its size about its registration point, and partly off each edge.
    const Bytes greys = {1, 2, 3, 4};
    Bytes unstretched = makeSprite(1, 1, 8, 8, 4, 4);
    unstretched[1] = director::kInkCopy;
    const std::vector<std::vector<Change>> frames = {
        {{spriteAt(1), makeSprite(1, 1, 8, 8, 4, 4)}},
        {{spriteAt(1), makeSprite(1, 1, 0, 0, 4, 4)}, {spriteAt(2), makeSprite(1, 1, 16, 16, 4, 4)}},
        {{spriteAt(1), Bytes(48)}, {spriteAt(3), makeSprite(1, 2, 8, 8, 4, 4)}},
        {{spriteAt(3), makeSprite(1, 9, 8, 8, 2, 2)}, {spriteAt(4), makeSprite(1, 3, 2, 3, 4, 5)}},
        {{spriteAt(3), Bytes(48)}, {spriteAt(1), unstretched}}};
    // A loop of two frames in a space of 2 by 2 at 100,50: the picture in it, then nothing.
    const Bytes loop = makeScore({{{spriteAt(1), makeSprite(-1, 1, 101, 51, 2, 2)}}, {{spriteAt(1), Bytes(24)}}});
    director::Movie movie;
    const Error err = movie.open(writeMovie(
        tmp,
        {picture(1, 2, greys), {2, 2, "", words({50, 100, 52, 102, 0, 14, 0}), {{"SCVW", loop}}}, {3, 3, "", {}, {}}},
        frames));
    if (err)
        return test::fail(err.message);
    Painter painter([&](director::MemberRef what, const director::Cast *own) { return movie.find(what, own); });
    Surface out;
    const auto paint = [&](size_t frame, std::vector<director::Moving> moving = {}) {
        out.create(kSize, kSize, PixelFormat::kRGBA32);
        return painter.paint(movie.score().frames()[frame], moving, out);
    };
    CHECK(paint(0).empty() && row(out, 6, 5, 6) == "000101020200" && row(out, 7, 5, 6) == "000101020200" &&
          row(out, 8, 5, 6) == "000303040400" && row(out, 5, 5, 6) == "000000000000");
    CHECK(paint(1).empty() && row(out, 0, 0, 3) == "040400" && row(out, 15, 13, 3) == "000101");
    // The loop's picture comes out as the first frame's did.
    CHECK(paint(2).empty() && row(out, 6, 5, 6) == "000101020200" && row(out, 9, 5, 6) == "000303040400");
    CHECK(paint(2, {{}, {}, {1, nullptr}}).empty() && row(out, 6, 5, 6) == "000000000000");
    CHECK(paint(2, {{}, {}, {2, nullptr}}).empty() && row(out, 6, 5, 6) == "000101020200");
    const std::vector<director::Undrawn> undrawn = paint(3);
    if (undrawn.size() != 1)
        return test::fail("one sprite can't be drawn");
    CHECK(undrawn[0].what.member == 9 && undrawn[0].why == "isn't there" && undrawn[0].left == 7 &&
          undrawn[0].width == 2);
    CHECK(paint(4).empty() && row(out, 7, 6, 4) == "00010200" && row(out, 8, 6, 4) == "00030400" &&
          row(out, 9, 6, 4) == "00000000");
}

void testLoopInItself(const std::filesystem::path &tmp) {
    const Bytes loop = makeScore({{{spriteAt(1), makeSprite(-1, 1, 1, 1, 2, 2)}}});
    director::Movie movie;
    CHECK(!movie.open(writeMovie(tmp, {{1, 2, "", words({0, 0, 2, 2, 0, 14, 0}), {{"SCVW", loop}}}},
                                 {{{spriteAt(1), makeSprite(1, 1, 8, 8, 2, 2)}}})));
    Painter painter([&](director::MemberRef what, const director::Cast *own) { return movie.find(what, own); });
    Surface out;
    out.create(kSize, kSize, PixelFormat::kRGBA32);
    const std::vector<director::Undrawn> undrawn = painter.paint(movie.score().frames().at(0), {}, out);
    CHECK(undrawn.size() == 1 && undrawn.at(0).why == "is a film loop in too many others");
}

void testDissolve() {
    Surface before;
    before.create(kSize, 8, PixelFormat::kRGBA32);
    Surface after = before;
    std::fill(after.pixels.begin(), after.pixels.end(), uint8_t{1});
    Surface out;
    int last = 0;
    for (int step = 0; step <= director::kDissolveSteps; ++step) {
        director::dissolve(before, after, step, out);
        int come = 0;
        for (const uint8_t byte : out.pixels)
            come += byte;
        // One pixel more in each of the two 8 by 8 squares.
        CHECK(come == step * 2 * 4 && come >= last);
        last = come;
    }
    director::dissolve(before, after, 2, out);
    CHECK(row(out, 0, 0, 8) == "0100000000000000" && row(out, 4, 0, 8) == "0000000001000000");
}

/** A score that waits in each way, with a tempo of 10 from its second frame on. */
std::filesystem::path writeWaiting(const std::filesystem::path &dir) {
    test::writeFile(dir / "a.avi", director::test::makeFilm());
    const std::vector<director::test::MadeMember> members = {
        picture(1, 2, {9, 9, 9, 9}),
        {2, 6, "half a second", {}, {{"sndH", director::test::soundHeader(8, 8, 1, 4)}, {"sndS", {1, 2, 3, 4}}}},
        {3, 14, "", {0, 1, 26, 2, 0x01, 0x2c}, {}},
        {4, 10, "", {}, {}, 0, "a.avi"},
        {5, 14, "", {0, 1, 3, 2, 0x01, 0x2c}, {}}};
    const Change noTempo = {24, Bytes(24)};
    return writeMovie(dir, members,
                      {{},
                       {{24, makeTempo(10)}},
                       {noTempo, {48, words({1, 3})}, {spriteAt(1), makeSprite(1, 1, 8, 8, 16, 16)}},
                       {{48, words({0, 0})}, {24, makeTempo(-2, -1)}, {96, words({1, 2})}},
                       {{24, makeTempo(1, -9)}},
                       {{24, makeTempo(-1, 1)}, {spriteAt(1), makeSprite(1, 4, 8, 8, 16, 16)}},
                       {{24, makeTempo(-1, 2)}, {48, words({1, 5})}},
                       {{24, makeTempo(0, -8)}, {48, words({0, 0})}}},
                      {{8, "Last"}});
}

void testPlaying(const std::filesystem::path &tmp) {
    ScorePlayer player;
    CHECK(!player.open(writeWaiting(tmp), tmp));
    CHECK(player.labelled("last") == 8 && !player.labelled("first"));
    player.start(1000);
    std::vector<uint64_t> entered = {0};
    std::string halfway;
    for (uint64_t now = 1000; now < 5000; ++now) {
        player.goOn(now);
        if (size_t(player.frame()) != entered.size())
            entered.push_back(now - 1000);
        if (player.frame() == 3 && now - 1000 == entered[2] + 150)
            halfway = row(player.screen(), 0, 0, 8);
    }
    // 15 frames a second until one sets it; the transition's 300 ms are the third frame's time; half a second of
    // sound; one second; the film's one frame, shorter than the frame's own time; and nothing to wait for in channel 2.
    const std::vector<uint64_t> expected = {0, 66, 166, 466, 966, 1966, 2066, 2166};
    CHECK(entered == expected);
    CHECK(halfway == "0900090009000900");
    CHECK(player.frame() == 8 && !player.ended() && row(player.screen(), 8, 0, 2) == "4040");
    const std::vector<std::string> reports = player.takeReports();
    CHECK(reports.size() == 1 && reports.at(0) == "transition 3 isn't done yet" && player.takeReports().empty());
}

void testGoing(const std::filesystem::path &tmp) {
    const Bytes loop =
        makeScore({{{spriteAt(1), makeSprite(-1, 1, 1, 1, 2, 2)}}, {{spriteAt(1) + 14, words({2})}}, {}});
    ScorePlayer player;
    CHECK(!player.open(writeMovie(tmp,
                                  {picture(1, 2, {9, 9, 9, 9}),
                                   {2, 2, "", words({0, 0, 2, 2, 0, 14, 0}), {{"SCVW", loop}}},
                                   {3, 10, "", {}, {}, 0, "gone.avi"}},
                                  {{{spriteAt(1), makeSprite(1, 2, 8, 8, 2, 2)}},
                                   {{spriteAt(2), makeSprite(1, 3, 8, 8, 2, 2)}, {96, words({1, 9})}}}),
                       tmp));
    player.start(0);
    CHECK(row(player.screen(), 7, 6, 4) == "00090900");
    // Gone to again, a frame's film loop goes on.
    player.goTo(1);
    player.goOn(66);
    CHECK(player.frame() == 1 && player.entered() == 2 && row(player.screen(), 7, 6, 4) == "00000909");
    // Late by many frames, it goes on from where it is.
    player.goOn(10000);
    CHECK(player.frame() == 2 && !player.ended());
    player.goOn(10066);
    CHECK(player.frame() == 2 && player.ended());
    const std::vector<std::string> reports = player.takeReports();
    CHECK(reports.size() == 3 && reports.at(0) == "the film gone.avi isn't there" &&
          reports.at(1) == "member 3 of cast 1, in frame 2, is a film that isn't playing" &&
          reports.at(2) == "the sound member 9 of cast 1 isn't there");
}

void testFieldBox() {
    director::Field field;
    field.text = "Ig";
    field.styles.push_back({0, 0, 24, 30, 22, true, false, false, Color{0, 0, 0}});
    director::TextPainter painter;
    // The first column and the last row of 60 that the text is in, drawn from 10,10.
    const auto drawn = [&] {
        Surface out;
        out.create(100, 60, PixelFormat::kRGBA32);
        std::fill(out.pixels.begin(), out.pixels.end(), uint8_t(255));
        CHECK(painter.draw(field, {10, 10, 80, painter.height(field, 80)}, out).empty());
        int first = out.w;
        int last = 0;
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x)
                if (out.row(y)[size_t(x) * 4] < 128) {
                    first = std::min(first, x);
                    last = y;
                }
        return std::pair(first, last);
    };
    CHECK(painter.height(field, 80) == 30);
    const auto [first, last] = drawn();
    CHECK(last > 32 && last < 40);
    field.height = 20; // less than the letters need
    CHECK(painter.height(field, 80) == 20 && drawn().second == 29);
    // The spaces it begins with move it along.
    field.text = "  Ig";
    CHECK(drawn().first > first + 10);
}

} // namespace

static const reluva::test::Suite kSuite("director.unit.stage",
                                        {
                                            {"field box", [](const std::filesystem::path &) { testFieldBox(); }},
                                            {"inks", testInks},
                                            {"placing", testPlacing},
                                            {"loop in itself", testLoopInItself},
                                            {"dissolve", [](const std::filesystem::path &) { testDissolve(); }},
                                            {"playing", testPlaying},
                                            {"going", testGoing},
                                        });
