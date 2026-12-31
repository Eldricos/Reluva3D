// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the engine's own words and their translations
// (docs/engines/platformer/formats/lang.md): the strings file read, its
// placeholders checked, English where it has nothing or gets a line wrong,
// a game's files over the engine's, and what Check says of them.

#include "common/text.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/formats/words.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"
#include "graphics/font.h"

#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;

namespace {

bool mentions(const std::vector<std::string> &problems, const std::string &part) {
    return std::ranges::any_of(problems, [&](const std::string &p) { return p.find(part) != std::string::npos; });
}

void writeLang(const std::filesystem::path &dir, const std::string &file, const std::string &text) {
    std::filesystem::create_directories(dir / kLangFolder);
    CHECK(!writeText(dir / kLangFolder / file, text));
}

// Every key once; its English fits its room, is drawn as it is, and reads back from the file written to translate.
void testEnglish() {
    std::set<std::string> keys;
    for (const WordSpec &spec : wordSpecs()) {
        CHECK(keys.insert(spec.key).second);
        std::string words = spec.english;
        for (const std::string &name : placeholders(words))
            words = text::trim(words.replace(words.find("{" + name + "}"), name.size() + 2, ""));
        CHECK(spec.room == 0 || font::length(words) <= size_t(spec.room));
        for (const char c : std::string(spec.english))
            CHECK(font::drawnAs(uint8_t(c)) == uint8_t(c));
    }
    CHECK((placeholders("{a} {b_2} {} {Up} {c") == std::vector<std::string>{"a", "b_2"}));
    const Words &english = Words::english();
    CHECK(english.code() == "en" && english.name() == "English" && english.say("menu.main") == "Main Menu");
    CHECK(english.say("status.in", {{"level", "Caves"}}) == "In Caves");
    CHECK(english.say("no.such.key") == "no.such.key");
    Words again;
    CHECK(again.read(englishWordsFile(), "en.txt", "en").empty());
    for (const WordSpec &spec : wordSpecs())
        CHECK(again.say(spec.key) == spec.english);
}

// A language's words over English, its placeholders filled in any order; what it leaves out, or gets wrong, English.
void testRead() {
    Words xx;
    const std::vector<std::string> problems = xx.read("# a test language\n"
                                                      "[words]\n"
                                                      "language = Xx\n"
                                                      "menu.main = Xx Menu\n"
                                                      "status.in = {level} xx\n"
                                                      "died.title = Xx {lvl}\n"
                                                      "value.of = {count} {count} {total}\n"
                                                      "menu.quti = Xx Quit\n"
                                                      "menu.yes\n"
                                                      "menu.no = Xx No\n"
                                                      "menu.no = Xx No Again\n"
                                                      "[other]\n"
                                                      "menu.save = Xx Save\n",
                                                      "lang/xx.txt", "xx");
    CHECK(xx.code() == "xx" && xx.name() == "Xx");
    CHECK(xx.say("menu.main") == "Xx Menu" && xx.say("status.in", {{"level", "Caves"}}) == "Caves xx");
    CHECK(xx.say("menu.load") == "Load Game" && xx.say("menu.save") == "Save Game");
    CHECK(xx.say("died.title") == "You didn't make it past {level}" && xx.say("value.of") == "{count} of {total}");
    CHECK(xx.say("menu.no") == "Xx No Again" && xx.say("menu.yes") == "Yes");
    CHECK(mentions(problems, "lang/xx.txt line 6: died.title has to have {level}"));
    CHECK(mentions(problems, "line 7: value.of has to have {count}, {total}"));
    CHECK(mentions(problems, "line 8: menu.quti isn't one of the engine's words; did you mean menu.quit?"));
    CHECK(mentions(problems, "line 9: not a \"key = words\" line"));
    CHECK(mentions(problems, "line 11: menu.no is given again"));
    CHECK(mentions(problems, "line 12: the section [other] isn't one"));
    CHECK(problems.size() == 6);

    // A file that can't be split into sections is left out whole.
    Words bad;
    const std::vector<std::string> said =
        bad.read("menu.main = Xx Menu\n[words]\nmenu.quit = Xx\n", "lang/xx.txt", "xx");
    CHECK(said.size() == 1 && mentions(said, "lang/xx.txt can't be read, so it's left out"));
    CHECK(bad.say("menu.main") == "Main Menu" && bad.say("menu.quit") == "Quit");
}

// The languages a game offers, and their words: the game's lang/ files over the engine's own, its en.txt under any;
// a file that can't be read offers nothing, and Check says what's wrong with each.
void testGameFiles(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    std::filesystem::create_directories(dir);
    CHECK(gameLanguages(dir).size() == 1 && gameLanguages(dir)[0].code == "en");
    CHECK(loadWords(dir, "fr").say("menu.main") == "Main Menu");

    const BuiltInLanguage engine[] = {{"yy", "[words]\nlanguage = Yy\nmenu.main = Yy Menu\nmenu.quit = Yy Quit\n"}};
    writeLang(dir, "en.txt", "[words]\nmenu.scores = Hall of Fame\n");
    writeLang(dir, "XX.TXT", "[words]\nlanguage = Xx\nmenu.main = Xx Menu\n");
    writeLang(dir, "yy.txt", "[words]\nmenu.quit = Game's Yy Quit\n");
    writeLang(dir, "zz.txt", "menu.main = before any section\n");
    writeLang(dir, "not a code.txt", "[words]\n");
    writeLang(dir, "notes.md", "");
    const std::vector<Language> languages = gameLanguages(dir, engine);
    CHECK(languages.size() == 3 && languages[0].code == "en" && languages[0].name == "English");
    CHECK(languages.size() == 3 && languages[1].code == "xx" && languages[1].name == "Xx");
    CHECK(languages.size() == 3 && languages[2].code == "yy" && languages[2].name == "Yy");

    const Words en = loadWords(dir, "en", engine);
    CHECK(en.say("menu.scores") == "Hall of Fame" && en.say("menu.main") == "Main Menu");
    std::vector<std::string> problems;
    const Words yy = loadWords(dir, "yy", engine, &problems);
    CHECK(problems.empty() && yy.code() == "yy" && yy.name() == "Yy");
    CHECK(yy.say("menu.main") == "Yy Menu" && yy.say("menu.quit") == "Game's Yy Quit");
    CHECK(yy.say("menu.scores") == "Hall of Fame" && yy.say("menu.load") == "Load Game");
    // One no longer there is English; one that can't be read, English but named by its code.
    CHECK(loadWords(dir, "qq", engine).code() == "en");
    const Words zz = loadWords(dir, "zz", engine, &problems);
    CHECK(zz.say("menu.main") == "Main Menu" && zz.name() == "zz" && mentions(problems, "lang/zz.txt can't be read"));

    const std::vector<std::string> check = languageProblems(dir);
    CHECK(mentions(check, "lang/zz.txt can't be read"));
    CHECK(mentions(check, "lang/not a code.txt isn't used") && mentions(check, "lang/notes.md isn't used"));
    CHECK(check.size() == 3);
}

// Check says which words have characters the font draws otherwise, and which are too long for their place;
// checkGameFolder has them with the rest.
void testCheck(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    writeLang(dir, "xx.txt",
              "[words]\n"
              "language = Xx\n"
              "menu.main = Menu główne\n"                      // ł has no glyph, ó has
              "menu.quit = Quit \xe2\x80\x9cnow\xe2\x80\x9d\n" // curly quotes drawn as straight ones
              "hud.player1 = PLAYER1\n"                        // 7 where 6 fit
              "died.title = A very long title before {level} that goes on\n"
              "message.changed = " +
                  std::string(200, 'x') + "\n"); // wraps, so any length fits
    const std::vector<std::string> problems = languageProblems(dir);
    CHECK(mentions(problems, "line 3: menu.main has characters the engine's font hasn't, drawn otherwise: "
                             "U+0142 as '?'"));
    CHECK(mentions(problems, "line 4: menu.quit has characters the engine's font hasn't, drawn otherwise: U+201C as "
                             "'\"', U+201D as '\"'"));
    CHECK(mentions(problems, "line 5: hud.player1 is too long for its place: 7 characters, without its placeholders, "
                             "where 6 fit"));
    CHECK(mentions(problems, "line 6: died.title is too long for its place: 38 characters"));
    CHECK(problems.size() == 4);

    Project project;
    project.start = "one.lvl";
    TileSet tiles;
    tiles.info.resize(16);
    const std::vector<Problem> all = checkGameFolder(dir, project, tiles);
    CHECK(std::ranges::any_of(all, [](const Problem &p) {
        return p.level.empty() && p.text.find("hud.player1 is too long") != std::string::npos;
    }));
}

// What's said with the words: a saved game's summary, its place shortened as the language's rest leaves room for.
void testSaid() {
    Words xx;
    CHECK(xx.read("[words]\nsave.summary = Score {score} ({difficulty}) at {place}\nskill.hard = Xx Hard\n", "xx", "xx")
              .empty());
    Progress p;
    p.level = "caves.lvl";
    p.place = "The Very Long Caves";
    p.skill = 2;
    p.score = 120;
    CHECK(progressSummary(p) == "The Very Long Caves, Hard, score 120");
    CHECK(progressSummary(p, 0, xx) == "Score 120 (Xx Hard) at The Very Long Caves");
    CHECK(progressSummary(p, 30, xx) == "Score 120 (Xx Hard) at The ...");
}

// The score box's two players in a language's words: as English where they're the same, else drawn otherwise.
void testScoreBox() {
    Level level;
    level.create(30, 16);
    level.objects.push_back({"start", 3, 11, 1, 1, {}});
    const Project project;
    const World world(level, "test.lvl", builtinTiles(), project, kNormal, Carried{}, {}, {}, 2);
    Art art;
    const auto drawn = [&](const Words &words) {
        Surface s;
        s.create(320, 200, PixelFormat::kRGBA32);
        drawScoreBox(s, world, art, words);
        return s.pixels;
    };
    Words same;
    Words other;
    CHECK(same.read("[words]\nhud.player1 = 1UP\nmenu.main = Xx\n", "xx", "xx").empty());
    CHECK(other.read("[words]\nhud.player1 = J1\n", "xx", "xx").empty());
    CHECK(drawn(same) == drawn(Words::english()) && drawn(other) != drawn(Words::english()));
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.words", {
                                        {"english", [](const std::filesystem::path &) { testEnglish(); }},
                                        {"read", [](const std::filesystem::path &) { testRead(); }},
                                        {"game files", [](const std::filesystem::path &tmp) { testGameFiles(tmp); }},
                                        {"check", [](const std::filesystem::path &tmp) { testCheck(tmp); }},
                                        {"said", [](const std::filesystem::path &) { testSaid(); }},
                                        {"score box", [](const std::filesystem::path &) { testScoreBox(); }},
                                    });
