// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Stories: their files, how a game names them, their pictures, and writing one.

#include "engines/tilepuzzle/editor/game_list.h"
#include "engines/tilepuzzle/editor/story_edit.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/formats/story.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/render/art.h"
#include "engines/tilepuzzle/render/story_page.h"
#include "image/image.h"
#include "tests/engines/tilepuzzle/pictures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;
using namespace reluva;
using namespace reluva::tilepuzzle;

namespace {

using Move = StoryEdit::Move;

constexpr std::string_view kStory = "tilepuzzle story 1\n"
                                    "music: music/tale.mid\n"
                                    "picture: art/gate.png\n"
                                    "text: The gate falls shut.\n"
                                    "text:\n"
                                    "text:   \"Who's there?\"\n"
                                    "page:\n"
                                    "page:\n"
                                    "text: text: nobody.\n";

void testFile() {
    Story story;
    CHECK(!parseStory(kStory, story));
    CHECK(story.music == "music/tale.mid" && story.pages.size() == 3 && !story.empty());
    CHECK(story.pages[0].picture == "art/gate.png" && story.pages[0].lines.size() == 3);
    CHECK(story.pages[0].lines[1].empty() && story.pages[0].lines[2] == "  \"Who's there?\"");
    CHECK(story.pages[1].empty() && story.pages[2].lines[0] == "text: nobody.");
    CHECK(writeStory(story) == kStory);

    // One without anything to see is read, and is empty.
    CHECK(!parseStory("tilepuzzle story 1\r\n// Nothing yet.\r\nmusic: a.mid\r\npage:\r\ntext:  \r\n", story));
    CHECK(story.empty() && story.music == "a.mid" && story.pages.size() == 2);

    const auto problem = [&story](const std::string &lines) {
        const Story before = story;
        const Error err = parseStory(lines, story);
        CHECK(story == before);
        return err.message;
    };
    CHECK(problem("").starts_with("line 0: a story starts with") ||
          problem("").find("a story starts with") != std::string::npos);
    CHECK(problem("tilepuzzle story 1\ntext: a\nThe gate falls shut.\n").starts_with("line 3: expected"));
    CHECK(problem("tilepuzzle story 1\nvoice: a\n") == "line 2: unknown name \"voice\"");
    CHECK(problem("tilepuzzle story 1\npicture: ../a.png\n").starts_with("line 2: a picture has to be"));
    CHECK(problem("tilepuzzle story 1\nmusic: /a.mid\n").starts_with("line 2: a tune has to be"));
    std::string many = "tilepuzzle story 1\n";
    for (int i = 1; i < 200; ++i)
        many += "page:\n";
    CHECK(!parseStory(many, story) && story.pages.size() == 200);
    CHECK(problem(many + "page:\n") == "line 201: a story has 200 pages at most");

    // A row that's full to its last letter stays one, whatever space comes after it.
    const std::string full(48, 'a');
    CHECK(!parseStory("tilepuzzle story 1\ntext: " + full + " \ntext:   \n", story));
    CHECK(story.pages[0].lines == (std::vector<std::string>{full, ""}) && storyRows(story.pages[0]).size() == 2);
}

Level smallLevel() {
    return test::levelOf({"#####", "#@.X#", "#####"});
}

// The game's list names them; one that can't be read is left out, and nothing else.
void testInGame(const fs::path &tmp) {
    for (const char *file : {"a.txt", "b.txt"})
        CHECK(!writeTextFile(tmp / file, writeLevel(smallLevel())));
    CHECK(!writeTextFile(tmp / "gate.txt", std::string(kStory)));
    CHECK(!writeTextFile(tmp / "broken.txt", "tilepuzzle story 1\nvoice: a\n"));
    const std::string list = "tilepuzzle pack 1\n"
                             "title: Tales\n"
                             "ending: gone.txt\n"
                             "level: a.txt\n"
                             "before: GATE.txt\n"
                             "after: broken.txt\n"
                             "level: b.txt\n";
    CHECK(!writeTextFile(tmp / kPackFile, list));
    Pack pack;
    CHECK(!Pack::load(tmp, pack));
    CHECK(pack.levels[0].before.ready() && pack.levels[0].before.story.pages.size() == 3);
    CHECK(!pack.levels[0].after.ready() && pack.levels[0].after.problem == "line 2: unknown name \"voice\"");
    CHECK(!pack.ending.ready() && pack.ending.problem == "it isn't there");
    CHECK(pack.levels[1].before.file.empty() && !pack.levels[1].before.ready());
    CHECK(pack.tales().size() == 3 && Pack::missingFiles(tmp) == std::vector<std::string>{"gone.txt"});

    const std::vector<GameProblem> problems = checkGame(pack);
    CHECK(problems.size() == 4); // two stories, and the tune and the picture of the first
    CHECK(problems.back().row.kind == GameRow::Kind::kEnding &&
          problems.back().text == "The story in gone.txt can't be told: it isn't there.");

    // Read again, one that's been put right is told; what has been written meanwhile stays.
    pack.levels[0].before.story.pages[0].lines = {"Mine."};
    CHECK(!writeTextFile(tmp / "broken.txt", "tilepuzzle story 1\ntext: Mended.\n"));
    pack.rereadTales();
    CHECK(pack.levels[0].after.ready() && pack.levels[0].after.story.pages[0].lines[0] == "Mended.");
    CHECK(pack.levels[0].before.story.pages[0].lines[0] == "Mine." && pack.ending.problem == "it isn't there");

    // Their lines stay in the list.
    pack.title = "Told";
    CHECK(!pack.saveList());
    CHECK(!Pack::load(tmp, pack) && pack.title == "Told" && pack.tales().size() == 3);

    // A new one, in a folder that isn't there yet.
    Tale &tale = pack.levels[1].before;
    tale.file = pack.freeStoryName("b-before");
    CHECK(tale.file == "stories/b-before.txt" && pack.freeStoryName("b-before") == "stories/b-before-2.txt");
    tale.story.pages[0].lines = {"Once more."};
    CHECK(!pack.saveTale(tale) && !pack.saveList());
    CHECK(!Pack::load(tmp, pack) && pack.levels[1].before.ready());
    CHECK(pack.levels[1].before.story.pages[0].lines == std::vector<std::string>{"Once more."});

    // Two lines can't write the same file, and a story goes with a level.
    const auto problem = [&tmp](const std::string &lines) {
        CHECK(!writeTextFile(tmp / kPackFile, "tilepuzzle pack 1\n" + lines));
        Pack read;
        return Pack::load(tmp, read).message;
    };
    CHECK(problem("level: a.txt\nbefore: s.txt\nafter: S.txt\n").ends_with("line 4: S.txt is listed twice"));
    CHECK(problem("level: a.txt\nbefore: a.txt\n").ends_with("line 3: a.txt is listed twice"));
    CHECK(problem("level: a.txt\nbefore: game.pack\n").ends_with("line 3: game.pack is listed twice"));
    CHECK(problem("before: s.txt\nlevel: a.txt\n").ends_with("line 2: a story before or after a level goes under it"));
    CHECK(problem("level: a.txt\nchapter: B\nafter: s.txt\n").ends_with("goes under it"));
    CHECK(problem("level: a.txt\nafter: ../s.txt\n").ends_with("has to be in the game's folder"));
}

void writePicture(const fs::path &file, int w, int h) {
    image::Image img;
    img.w = w;
    img.h = h;
    for (int i = 0; i < w * h; ++i)
        for (const int v : {250, 80, 80, i == 1 ? 0 : 255})
            img.rgba.push_back(uint8_t(v));
    const std::vector<uint8_t> png = image::encodePng(img);
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char *>(png.data()), std::ptrdiff_t(png.size()));
}

void testPictures(const fs::path &tmp) {
    Surface picture;
    writePicture(tmp / "a.png", 320, 200);
    CHECK(!loadPicture(tmp / "a.png", picture) && picture.w == 320 && picture.h == 200);
    CHECK(picture.row(0)[0] == ega::kLightRed && picture.row(0)[1] == ega::kBlack);
    writePicture(tmp / "wide.png", 321, 1);
    CHECK(loadPicture(tmp / "wide.png", picture).message == "it's 321 x 1, and 320 x 200 is the most");
    writePicture(tmp / "tall.png", 1, 201);
    CHECK(loadPicture(tmp / "tall.png", picture).message == "it's 1 x 201, and 320 x 200 is the most");
    CHECK(!writeTextFile(tmp / "text.png", "a picture of a gate, in words alone"));
    CHECK(loadPicture(tmp / "text.png", picture).message == "it isn't a PNG picture");
    CHECK(loadPicture(tmp / "none.png", picture));
    // One that hides its size behind another chunk, which the decoder would skip.
    std::string hidden;
    writePicture(tmp / "large.png", 400, 300);
    CHECK(!readTextFile(tmp / "large.png", hidden));
    hidden.insert(8, std::string("\0\0\0\x08CgBI\0\0\0\x40\0\0\0\x40\0\0\0\0", 20));
    CHECK(!writeTextFile(tmp / "hidden.png", hidden));
    CHECK(loadPicture(tmp / "hidden.png", picture).message == "it isn't a PNG picture");
    // One of 8 by 8 whose rows go on for a megabyte: a 0, and that copied 258 bytes at a time.
    std::string rows(2, '\0');
    int bits = 0;
    const auto add = [&rows, &bits](uint32_t code, int width) { // a code goes in from its highest bit
        while (width-- > 0) {
            if (bits++ % 8 == 0)
                rows += '\0';
            rows.back() = char(uint8_t(rows.back()) | (code >> width & 1) << (bits - 1) % 8);
        }
    };
    add(0b110, 3); // the last block, with the codes of the format itself
    add(0b00110000, 8);
    for (int i = 0; i < (1 << 20) / 258 + 1; ++i)
        add(0b1100010100000, 13);
    add(0, 7);
    std::string bomb("\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR\0\0\0\x08\0\0\0\x08\x08\0\0\0\0\0\0\0\0", 33);
    bomb += std::string("\0\0", 2) + char(rows.size() >> 8) + char(rows.size() & 255) + "IDAT" + rows;
    bomb += std::string("\0\0\0\0\0\0\0\0IEND\0\0\0\0", 16);
    CHECK(!writeTextFile(tmp / "bomb.png", bomb));
    CHECK(loadPicture(tmp / "bomb.png", picture).message == "it's damaged");
    // Cut short anywhere, it's an error or a picture of the right size, never more.
    std::string data;
    CHECK(!readTextFile(tmp / "a.png", data));
    for (size_t size = 0; size < data.size(); size += size < 60 ? 1 : data.size() / 60) {
        CHECK(!writeTextFile(tmp / "cut.png", data.substr(0, size)));
        if (!loadPicture(tmp / "cut.png", picture))
            CHECK(picture.w == 320 && picture.h == 200);
    }
}

// How a page's lines are broken into rows, and the caret's way through them.
void testRows() {
    StoryPage page;
    page.lines = {std::string(48, 'a'), "", std::string(30, 'b') + " " + std::string(30, 'c'), std::string(50, 'd')};
    const std::vector<StoryRow> rows = storyRows(page);
    CHECK(rows.size() == 6);
    CHECK(rows[0].end == 48 && rows[1].line == 1 && rows[1].end == 0);
    CHECK(rows[2].end == 30 && rows[3].begin == 31 && rows[3].end == 61); // the space between is in neither
    CHECK(rows[4].end == 48 && rows[5].begin == 48 && rows[5].end == 50);

    Story story;
    story.pages = {page};
    StoryEdit edit(story);
    const auto at = [&edit](size_t line, size_t byte) { return edit.caret() == StoryEdit::Caret{0, line, byte}; };
    edit.go(Move::kRowEnd);
    CHECK(at(0, 48) && edit.row() == 0);
    edit.go(Move::kDown);
    CHECK(at(1, 0));
    edit.go(Move::kDown); // the column it had, over a shorter row
    CHECK(at(2, 30) && edit.row() == 2);
    edit.go(Move::kRight);
    CHECK(at(2, 31) && edit.row() == 3);
    edit.go(Move::kDown);
    CHECK(at(3, 0));
    edit.go(Move::kRowEnd); // the end of a row broken inside a word is the next one's start
    CHECK(at(3, 47) && edit.row() == 4);
    edit.go(Move::kRight);
    CHECK(at(3, 48) && edit.row() == 5);
    edit.go(Move::kRowStart);
    CHECK(at(3, 48));
    edit.go(Move::kDown);
    CHECK(at(3, 48) && edit.row() == 5);
    edit.place(9, 99);
    CHECK(at(3, 50));
    edit.go(Move::kRight);
    CHECK(at(3, 50));
    edit.place(1, 5);
    edit.go(Move::kLeft);
    CHECK(at(0, 48));
}

void testWriting() {
    StoryEdit edit({});
    CHECK(edit.finished().empty() && edit.story().pages[0].lines.size() == 1);
    CHECK(!edit.undo() && !edit.redo());
    edit.erase(true);
    edit.erase(false);
    CHECK(!edit.undo());
    for (const char *typed : {"C", "a", "f", "é", " ", "n", "o"})
        edit.type(typed);
    CHECK(edit.page().lines[0] == "Café no");
    // A word at a time.
    CHECK(edit.undo() && edit.page().lines[0] == "Café");
    CHECK(edit.undo() && edit.page().lines[0].empty() && !edit.undo());
    CHECK(edit.redo() && edit.page().lines[0] == "Café");
    // A character of two bytes goes as one.
    edit.erase(true);
    CHECK(edit.page().lines[0] == "Caf" && edit.undo());
    edit.go(Move::kLeft);
    CHECK(edit.caret().at == 3);
    edit.breakLine();
    CHECK(edit.page().lines == (std::vector<std::string>{"Caf", "é"}) && edit.caret().line == 1);
    edit.erase(true);
    CHECK(edit.page().lines == std::vector<std::string>{"Café"} && edit.caret().at == 3);
    edit.erase(false);
    CHECK(edit.page().lines == std::vector<std::string>{"Caf"});

    edit.addPage();
    edit.setPicture("a.png");
    edit.setPicture("a.png"); // no change, so no step
    CHECK(edit.caret().page == 1 && edit.page().picture == "a.png");
    CHECK(edit.undo() && edit.page().picture.empty() && edit.redo());
    edit.breakLine();
    edit.type("  ");
    CHECK(edit.finished().pages[1].lines.empty() && edit.page().lines.size() == 2);
    edit.turnPage(true);
    edit.turnPage(true);
    CHECK(edit.caret() == (StoryEdit::Caret{0, 0, 0}));
    edit.removePage();
    CHECK(edit.story().pages.size() == 1 && edit.page().picture == "a.png");
    edit.removePage();
    CHECK(edit.finished().empty() && edit.story().pages.size() == 1);
    // Spaces at the end of a line aren't kept, but those it starts with are.
    edit.type("  a ");
    CHECK(edit.finished().pages[0].lines == std::vector<std::string>{"  a"} && edit.page().lines[0] == "  a ");
    CHECK(edit.undo());
    for (int i = 1; i < 200; ++i)
        CHECK(edit.addPage());
    CHECK(!edit.addPage() && edit.story().pages.size() == 200);
    while (edit.story().pages.size() > 1)
        edit.removePage();
    edit.setMusic("a.mid");
    CHECK(edit.finished().empty() && edit.story().music == "a.mid");
}

// Whatever is done, the caret stays between two characters, the file gives back the story, and undo the start.
void testManyChanges() {
    std::mt19937 random(11);
    constexpr const char *kTyped[] = {"a", "é", " ", "word", "日本", "  ", ":", "text: "};
    Story start;
    CHECK(!parseStory(kStory, start));
    StoryEdit edit(start);
    const Story first = edit.story();
    int steps = 0;
    for (int i = 0; i < 6000; ++i) {
        const uint32_t what = random() % 40;
        const uint32_t which = random();
        if (what < 16)
            edit.type(kTyped[which % std::size(kTyped)]);
        else if (what < 18)
            edit.breakLine();
        else if (what < 25)
            edit.erase(which % 2 == 0);
        else if (what < 33)
            edit.go(Move(which % 6));
        else if (what < 35)
            edit.place(which % 20, which / 20 % 60);
        else if (what < 37)
            edit.turnPage(which % 2 == 0);
        else if (what == 37)
            which % 8 == 0 ? edit.removePage() : which % 8 == 1 ? (void)edit.addPage() : edit.setPicture("a.png");
        else
            (void)(which % 3 ? edit.undo() : edit.redo());
        const StoryEdit::Caret &c = edit.caret();
        CHECK(c.page < edit.story().pages.size() && c.line < edit.page().lines.size());
        const std::string &line = edit.page().lines[c.line];
        CHECK(c.at <= line.size() && (c.at == line.size() || (uint8_t(line[c.at]) & 0xc0) != 0x80));
        const std::vector<StoryRow> rows = storyRows(edit.page());
        CHECK(edit.row() < rows.size() && rows[edit.row()].line == c.line && rows[edit.row()].begin <= c.at);
        // The caret is on the row, but for more spaces than one where it's broken.
        CHECK(c.at <= rows[edit.row()].end || line[rows[edit.row()].end] == ' ');
        const Story finished = edit.finished();
        Story read;
        CHECK(!parseStory(writeStory(finished), read) && read == finished);
    }
    while (edit.undo())
        ++steps;
    CHECK(steps > 100 && (steps == 500 || edit.story() == first));
}

} // namespace

static const reluva::test::Suite kSuite("tilepuzzle.unit.stories",
                                        {
                                            {"a story's file", [](const auto &) { testFile(); }},
                                            {"a game's stories", [](const auto &tmp) { testInGame(tmp); }},
                                            {"pictures", [](const auto &tmp) { testPictures(tmp); }},
                                            {"rows and the caret", [](const auto &) { testRows(); }},
                                            {"writing one", [](const auto &) { testWriting(); }},
                                            {"many changes", [](const auto &) { testManyChanges(); }},
                                        });
