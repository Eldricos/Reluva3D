// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu's unit tests: its messages, font, saved games, scores and sounds.

#include "engines/paganitzu/formats/font.h"
#include "engines/paganitzu/formats/messages.h"
#include "engines/paganitzu/formats/saves.h"
#include "engines/paganitzu/game/sounds.h"

#include "tests/engines/paganitzu/files.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::paganitzu;

namespace {

std::span<const uint8_t> bytes(std::string_view text) {
    return {reinterpret_cast<const uint8_t *>(text.data()), text.size()};
}

std::vector<uint8_t> makeMessages() {
    test::FileWriter file;
    file.u16(4 + 5).u8(87).u8(10).text("Ap").text("FIRST").text("left over").padTo(56);
    file.u16(4 + 4).u8(200).u8(18).text(";e").text("LAST").padTo(112);
    file.u16(4 + 3).u8(0).u8(199).text("2d").text("ONE");
    return file.data;
}

void testMessages() {
    Messages messages;
    CHECK(!messages.read(makeMessages()));
    CHECK(messages.lines().size() == 3);
    const std::span<const MessageLine> first = messages.message(1);
    CHECK(first.size() == 2 && messages.message(2).size() == 1 && messages.message(3).size() == 1);
    CHECK(messages.message(0).empty() && messages.message(4).empty());
    if (first.size() != 2)
        return;
    CHECK(first[0].text == "FIRST" && first[0].x == 87 && first[0].y == 10 && !first[0].last);
    CHECK(first[0].egaColor == 15 && first[0].cgaColor == 2);
    CHECK(first[1].text == "LAST" && first[1].x == 200 && first[1].egaColor == 9 && first[1].cgaColor == 1);
    CHECK(messages.lines()[2].egaColor == 0 && messages.lines()[2].cgaColor == 0 && messages.lines()[2].last);
}

void testDamagedMessages() {
    Messages messages;
    std::vector<uint8_t> file = makeMessages();
    file.pop_back();
    CHECK(messages.read(file) && messages.lines().empty());
    file.resize(112 + 1);
    CHECK(messages.read(file));
    file.resize(56); // a message without its last line
    CHECK(messages.read(file));
    CHECK(messages.read({}));
    file = makeMessages();
    file[0] = 3;
    CHECK(messages.read(file));
    file = makeMessages();
    file[4] = '1'; // the colour before black
    CHECK(messages.read(file));
    file = makeMessages();
    file[5] = 'h'; // CGA's fifth
    CHECK(messages.read(file));
}

/** What `commands` draw on a surface of 8x8 from (3, 4), a row to a line, and where the pen is left. */
std::string drawn(std::string_view commands, Point &pen) {
    Surface out;
    draw::create(out, 8, 8);
    pen = {3, 4};
    uint8_t color = 1;
    if (const Error err = drawString(out, commands, pen, color))
        return err.message;
    std::string text;
    for (int y = 0; y < out.h; ++y) {
        for (int x = 0; x < out.w; ++x)
            text += *draw::at(out, x, y) ? char('0' + *draw::at(out, x, y)) : '.';
        text += '\n';
    }
    while (text.starts_with("........\n"))
        text.erase(0, 9);
    while (text.ends_with("........\n"))
        text.erase(text.size() - 9);
    return text;
}

void testDrawString() {
    Point pen;
    CHECK(drawn("U2R2D2L1", pen) == "...111..\n...1.1..\n...111..\n" && pen == Point(4, 4));
    CHECK(drawn("e f;g h", pen) == "....1...\n...1.1..\n....1...\n" && pen == Point(3, 4));
    // A move of 0 draws the pixel the pen is on, as a move that comes back does.
    CHECK(drawn("R0", pen) == "...1....\n" && pen == Point(3, 4));
    CHECK(drawn("BR2NR2C2NU1", pen) == ".....2..\n.....211\n" && pen == Point(5, 4));
    CHECK(drawn("BM0,1BM+1,-1M5,0", pen) == ".11111..\n" && pen == Point(5, 0));
    // Slanted lines, the font's D and Z among them: the same pixels whichever end is first.
    CHECK(drawn("M-3,+2", pen) == "..11....\n.1......\n1.......\n");
    CHECK(pen == Point(0, 6));
    CHECK(drawn("BM0,6M3,4", pen) == "..11....\n.1......\n1.......\n" && pen == Point(3, 4));
    CHECK(drawn("BU4M+2,+3", pen) == "...1....\n....1...\n.....1..\n.....1..\n");
    CHECK(drawn("BU4M-3,+4", pen) == "...1....\n...1....\n..1.....\n.1......\n1.......\n");
    // Off the surface, nothing; the pen goes on.
    CHECK(drawn("BR9R3", pen).empty() && pen == Point(15, 4));
    for (const char *bad : {"Q", "M3", "M3,", "C16", "C", "TA90", "BR32767"})
        CHECK(drawn(bad, pen).find("DRAW") != std::string::npos);
}

void testFont() {
    Font font;
    CHECK(!font.read(test::makeFont()));
    CHECK(font.glyph('A') == "U1BR2BD1" && font.glyph('B') == "BR1" && font.glyph('0') == "R1BR1");
    CHECK(font.glyph('9') == "BR35" && font.outlineGlyph('A') == "BR36" && font.outlineGlyph('9') == "BR71");
    CHECK(!font.glyph(' ').empty() && font.glyph('a').empty() && font.glyph('\0').empty());
    Surface out;
    draw::create(out, 16, 4);
    Point pen(1, 2);
    font.write(out, "A A0", pen, 7);
    CHECK(pen == Point(15, 2));
    CHECK(*draw::at(out, 1, 2) == 7 && *draw::at(out, 1, 1) == 7 && *draw::at(out, 11, 1) == 7);
    CHECK(*draw::at(out, 13, 2) == 7 && *draw::at(out, 14, 2) == 7 && *draw::at(out, 13, 1) == 0);
    CHECK(std::ranges::count(out.pixels, 7) == 6);

    std::vector<uint8_t> damaged = test::makeFont();
    damaged.resize(damaged.size() - 12);
    CHECK(font.read(damaged));
    damaged = test::makeFont();
    damaged[1] = 'Q';
    CHECK(font.read(damaged));
    CHECK(font.read({}));
}

void testOutlines() {
    Font font;
    CHECK(!font.read(test::makeFont()));
    Surface out;
    draw::create(out, 24, 8);
    // Its own string for a letter: the font's second one for A, a move that draws nothing.
    font.outline(out, "A", {4, 4}, 7);
    CHECK(std::ranges::count(out.pixels, 0) == int(out.pixels.size()));
    // A sign's is what's next to its pixels: a full stop's one is at (5, 4).
    font.outline(out, ".", {4, 4}, 7);
    CHECK(std::ranges::count(out.pixels, 7) == 4 && *draw::at(out, 5, 4) == 0);
    CHECK(*draw::at(out, 5, 3) == 7 && *draw::at(out, 4, 4) == 7 && *draw::at(out, 6, 4) == 7);
    CHECK(*draw::at(out, 5, 5) == 7);
}

void testSavedGames() {
    for (const auto &[part, words, roomAt] :
         {std::tuple{1, 815, 17}, std::tuple{2, 949, 20}, std::tuple{3, 1487, 20}}) {
        std::vector<int> variables(static_cast<size_t>(words));
        variables[1] = 18;
        variables[2] = 192;
        variables[3] = 12;
        for (size_t digit = 0; digit < 4; ++digit)
            variables[7 + digit] = int(digit) + 1;
        variables[size_t(roomAt)] = 29;
        variables[size_t(roomAt) + 191] = 5;
        const auto file = [&] {
            test::FileWriter memory;
            for (const int v : variables)
                memory.u16(v);
            return test::makeBsave(memory.data);
        };
        SavedGame game;
        CHECK(!readSavedGame(file(), part, game));
        CHECK(game.roomNumber == 12 && game.player == 17 && game.exit == 191 && game.score == 4321);
        CHECK(game.room[0] == 29 && game.room[1] == 0 && game.room[191] == 5);
        CHECK(readSavedGame(file(), part % 3 + 1, game));
        variables[7] = 10;
        CHECK(readSavedGame(file(), part, game));
        variables[7] = 0;
        variables[1] = 0;
        CHECK(readSavedGame(file(), part, game));
        CHECK(game.score == 4321);
        CHECK(readSavedGame({}, part, game));
    }
}

void testHighScores() {
    const std::string_view file = "ANNE\r\n\r\nBO B\r\nCY\r\nDI\r\n 62390 \r\n 5555 \r\n 30 \r\n 2 \r\n 0 \r\n";
    HighScores scores;
    CHECK(!readHighScores(bytes(file), scores));
    CHECK(scores[0].name == "ANNE" && scores[1].name.empty() && scores[2].name == "BO B");
    CHECK(scores[0].score == 62390 && scores[4].score == 0);
    CHECK(readHighScores(bytes(file.substr(0, file.size() - 6)), scores));
    CHECK(readHighScores(bytes("A\r\nB\r\nC\r\nD\r\nE\r\n1x\r\n2\r\n3\r\n4\r\n5\r\n"), scores));
    CHECK(readHighScores({}, scores));
    const std::vector<uint8_t> written = writeHighScores(scores);
    CHECK(std::string_view(reinterpret_cast<const char *>(written.data()), written.size()) == file);
}

void testSounds() {
    CHECK(soundCount(1) == 18 && soundCount(2) == 19 && soundCount(3) == 19 && soundCount(4) == 0);
    for (int part = 1; part <= 3; ++part)
        for (int number = 1; number <= soundCount(part); ++number) {
            // The numbers their programs have no sound for.
            const bool none = (part > 1 && number == 19) || (part == 3 && (number == 8 || number == 9));
            CHECK(makeSound(part, number).samples.empty() == none);
        }
    CHECK(makeSound(1, 0).samples.empty() && makeSound(1, 19).samples.empty() && makeSound(0, 1).samples.empty());
    // The longest: five 20th notes at 150 quarter notes a minute, which is 0.4 seconds.
    const audio::Sound fanfare = makeSound(1, 4);
    CHECK(fanfare.frames() > size_t(fanfare.rate) * 38 / 100 && fanfare.frames() < size_t(fanfare.rate) * 42 / 100);
}

} // namespace

static const reluva::test::Suite
    kSuite("paganitzu.unit.texts",
           {
               {"messages", [](const std::filesystem::path &) { testMessages(); }},
               {"damaged messages", [](const std::filesystem::path &) { testDamagedMessages(); }},
               {"draw", [](const std::filesystem::path &) { testDrawString(); }},
               {"font", [](const std::filesystem::path &) { testFont(); }},
               {"outlines", [](const std::filesystem::path &) { testOutlines(); }},
               {"saved games", [](const std::filesystem::path &) { testSavedGames(); }},
               {"high scores", [](const std::filesystem::path &) { testHighScores(); }},
               {"sounds", [](const std::filesystem::path &) { testSounds(); }},
           });
