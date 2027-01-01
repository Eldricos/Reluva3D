// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A game's chapters: in its file, as a player finds them, and in the editor's list.

#include "audio/mixer.h"
#include "common/headless_system.h"
#include "engines/tilepuzzle/audio/music.h"
#include "engines/tilepuzzle/audio/sounds.h"
#include "engines/tilepuzzle/editor/game_list.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/ui/standing.h"
#include "tests/engines/tilepuzzle/pictures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;
using namespace reluva;
using namespace reluva::tilepuzzle;

namespace {

using Kind = GameRow::Kind;

// A level that takes three moves for gold, and five for bronze the long way round.
Level smallLevel() {
    Level level = test::levelOf({"######", "#@..X#", "#....#", "######"});
    level.title = "Small";
    level.medals = {3, 4, 5};
    return level;
}
constexpr const char *kGold = "R30";
constexpr const char *kBronze = "D10R30U10";

// A game as one line: a letter for each level, a number for each chapter. The ending isn't in it.
Pack packOf(std::string_view rows) {
    Pack pack;
    pack.title = "Game";
    for (const char c : rows)
        if (c >= 'a')
            pack.levels.push_back({std::string(1, c) + ".txt", smallLevel(), {}});
        else
            pack.chapters.push_back({std::string(1, c), {}, {}, pack.levels.size()});
    return pack;
}
std::string rowsOf(const Pack &pack) {
    std::string rows;
    for (const GameRow &row : gameRows(pack))
        if (row.kind == Kind::kChapter || row.kind == Kind::kLevel)
            rows += row.kind == Kind::kChapter ? pack.chapters[row.index].title[0] : pack.levels[row.index].file[0];
    return rows;
}
// The row of that letter or number.
GameRow rowOf(const Pack &pack, char name) {
    const std::vector<GameRow> rows = gameRows(pack);
    return rows[rowsOf(pack).find(name) + 2]; // after the game's own and the hub's
}

// Whether a change made that row.
bool made(const Pack &pack, const GameRow &row, char name) {
    return row == rowOf(pack, name);
}

void testFile(const fs::path &tmp) {
    for (const char *file : {"a.txt", "b.txt", "c.txt"})
        CHECK(!writeTextFile(tmp / file, writeLevel(smallLevel())));
    const auto read = [&tmp](const std::string &lines, Pack &pack) {
        CHECK(!writeTextFile(tmp / kPackFile, "tilepuzzle pack 1\ntitle: Game\nauthor: \n" + lines));
        return Pack::load(tmp, pack).message;
    };
    const std::string lines =
        "lives: 5\nmusic: title.mid\nlevel: a.txt\nchapter: The Halls\nneeds: 1 levels\nmusic: halls.mid\n"
        "level: b.txt\nmusic: b.mid\nlevel: c.txt\nchapter: Later\nneeds: 6 silver\n";
    Pack pack;
    CHECK(read(lines, pack).empty() && pack.chapters.size() == 2 && pack.lives == 5);
    CHECK(pack.chapters[0] == (Pack::Chapter{"The Halls", {1, &Winnings::levels}, "halls.mid", 1}));
    CHECK(pack.chapters[1] == (Pack::Chapter{"Later", {6, &Winnings::silver}, "", 3}));
    CHECK(!pack.chapterOf(0) && pack.chapterOf(1) == 0u && pack.chapterOf(2) == 0u);
    CHECK(pack.chapterEnd(0) == 3 && pack.chapterEnd(1) == 3);
    // A level's own tune, else its chapter's, else the game's.
    CHECK(pack.levelTune(0) == "title.mid" && pack.levelTune(1) == "b.mid" && pack.levelTune(2) == "halls.mid");
    CHECK(pack.chapterTune(std::nullopt) == "title.mid" && pack.chapterTune(1) == "title.mid");
    pack.chapters[0].music = kNoMusic;
    CHECK(pack.levelTune(2).empty() && pack.levelTune(1) == "b.mid");
    CHECK(Pack::missingFiles(tmp) == (std::vector<std::string>{"title.mid", "halls.mid", "b.mid"}));
    // Written back as it was.
    pack.chapters[0].music = "halls.mid";
    CHECK(!pack.saveList());
    std::string text;
    CHECK(!readTextFile(tmp / kPackFile, text) && text.substr(text.find("lives")) == lines);

    const std::string start = "game.pack: line ";
    CHECK(read("needs: 1 level\nlevel: a.txt\n", pack) ==
          start + "4: what a chapter needs goes under its title, before its levels");
    CHECK(read("chapter: One\nlevel: a.txt\nneeds: 1 level\n", pack) ==
          start + "6: what a chapter needs goes under its title, before its levels");
    CHECK(read("chapter: One\nneeds: many\nlevel: a.txt\n", pack) ==
          start + "5: a chapter needs a number of levels, medals, silver, gold or treasures");
    for (const char *lives : {"0", "100", "many", ""})
        CHECK(read("lives: " + std::string(lives) + "\nlevel: a.txt\n", pack) ==
              start + "4: a game's lives are 1 to 99");
    CHECK(read("level: a.txt\n", pack).empty() && pack.lives == 0);
    CHECK(read("chapter: One\n", pack) == start + "4: the game has no levels");
    CHECK(read("chapter:\nlevel: a.txt\n", pack).empty() && pack.chapters[0].title == "Untitled");
}

void testNeeds() {
    Needs needs;
    for (const char *text : {"5 levels", "8 medals", "6 silver", "3 gold"})
        CHECK(parseNeeds(text, needs) && writeNeeds(needs) == text);
    CHECK(parseNeeds(" 1  level ", needs) && writeNeeds(needs) == "1 levels" && needsText(needs) == "1 level beaten");
    CHECK(parseNeeds("6 silver", needs) && needsText(needs) == "6 silver medals");
    CHECK(parseNeeds("1 treasure", needs) && needsText(needs) == "1 treasure" && writeNeeds(needs) == "1 treasures");
    CHECK(parseNeeds("", needs) && needs == Needs() && writeNeeds(needs).empty());
    CHECK(parseNeeds("0 gold", needs) && needs == Needs());
    for (const char *text : {"levels", "5", "5 bronze", "-1 levels", "5 gold medals", "9999999 levels"})
        CHECK(!parseNeeds(text, needs));
}

// A chapter opened by treasures, of which a level can't count more than it has now.
void testTreasuresOpen(const fs::path &tmp) {
    Pack pack = packOf("ab1cd");
    pack.levels[1].level = test::levelOf({"######", "#@..X#", "#V.V.#", "######"});
    pack.chapters[0].needs = {2, &Winnings::treasures};
    Progress progress(tmp / "treasures");
    CHECK(!progress.won("b.txt", pack.levels[1].level, "R30") && !standing(pack, progress).back().open);
    CHECK(standing(pack, progress).back().missing == "2 treasures, you have none");
    CHECK(!progress.won("b.txt", pack.levels[1].level, "D10R30U10") && standing(pack, progress).back().open);
    CHECK(standing(pack, progress)[0].treasures == 2);
    pack.levels[1].level.setThing(1, 2, {});
    CHECK(!standing(pack, progress).back().open);
}

void testStanding(const fs::path &tmp) {
    Pack pack = packOf("ab1cd2e3");
    pack.chapters[0].needs = {1, &Winnings::levels};
    pack.chapters[1].needs = {2, &Winnings::gold};
    Progress progress(tmp);
    const auto now = [&] { return standing(pack, progress); };
    const auto win = [&](const char *file, const char *run) { CHECK(!progress.won(file, smallLevel(), run)); };

    std::vector<ChapterStanding> chapters = now();
    CHECK(chapters.size() == 3); // the third is empty
    CHECK(chapters[0].title == "Game" && chapters[0].first == 0 && chapters[0].end == 2 && chapters[0].open);
    CHECK(!chapters[1].open && chapters[1].missing == "1 level beaten, you have none");
    CHECK(!chapters[2].open && chapters[2].missing == "2 gold medals, you have none");
    CHECK(chapterOf(chapters, 1) == 0 && chapterOf(chapters, 2) == 1 && chapterOf(chapters, 4) == 2);
    // Every way on is shut.
    CHECK(levelAfter(chapters, 0) == 1u && !levelAfter(chapters, 1) && levelToPlay(chapters, pack, progress) == 0);

    win("a.txt", kBronze);
    win("b.txt", kGold);
    chapters = now();
    CHECK(chapters[0].beaten == 2 && chapters[0].medals == 2 && chapters[1].open && chapters[1].missing.empty());
    CHECK(!chapters[2].open && chapters[2].missing == "2 gold medals, you have 1");
    CHECK(levelAfter(chapters, 1) == 2u && !levelAfter(chapters, 3) && levelToPlay(chapters, pack, progress) == 2);

    // A chapter that's shut is passed over.
    pack.chapters[0].needs = {9, &Winnings::levels};
    pack.chapters[1].needs = {2, &Winnings::medals};
    chapters = now();
    CHECK(!chapters[1].open && chapters[2].open && levelAfter(chapters, 1) == 4u);
    CHECK(levelToPlay(chapters, pack, progress) == 4);

    // One that has been played stays open, and the first is open whatever it needs.
    win("c.txt", kGold);
    CHECK(now()[1].open);
    pack = packOf("1a2b");
    pack.chapters[0].needs = pack.chapters[1].needs = {9, &Winnings::levels};
    CHECK(now()[0].open && !now()[0].title.empty());

    // Without chapters there's one, of every level.
    pack = packOf("abc");
    CHECK(now().size() == 1 && now()[0].end == 3 && levelToPlay(now(), pack, progress) == 0);
}

// Where the lists start: at the level played last, or after its first win at the next.
void testPlace(const fs::path &tmp) {
    HeadlessSystem sys;
    audio::Mixer mixer(22050);
    Sounds sounds(mixer, tmp);
    Music music(sys, nullptr, tmp, {});
    Context ctx{
        packOf("1ab2c"), {}, Progress(tmp / "saves"), Unfinished(tmp / "saves"), sounds, music, sys, {}, {}, {}, 0};
    ctx.pack.chapters[1].needs = {2, &Winnings::levels};
    const auto place = [&ctx] { return levelToShow(standing(ctx.pack, ctx.progress), ctx); };
    CHECK(place() == 0);
    ctx.last = {"b.txt", false};
    CHECK(place() == 1);
    CHECK(!ctx.progress.won("b.txt", smallLevel(), kGold));
    ctx.last.beaten = true;
    CHECK(place() == 1); // the next chapter is shut
    CHECK(!ctx.progress.won("a.txt", smallLevel(), kGold));
    CHECK(place() == 2);
    ctx.last = {"gone.txt", false};
    CHECK(place() == 2); // the first not beaten
}

void testList() {
    Pack pack = packOf("ab12cd");
    CHECK(rowsOf(pack) == "ab12cd" && gameRows(pack).size() == 9);
    CHECK(gameRows(pack).front().kind == Kind::kGame && gameRows(pack)[1].kind == Kind::kHub &&
          gameRows(pack).back().kind == Kind::kEnding);
    const auto level = [](char name) { return Pack::Entry{std::string(1, name) + ".txt", smallLevel(), {}}; };
    // After the row that's picked, in its chapter; with the game's own, at the end.
    CHECK(made(pack, addLevel(pack, rowOf(pack, 'b'), level('x')), 'x') && rowsOf(pack) == "abx12cd");
    CHECK(made(pack, addLevel(pack, rowOf(pack, '1'), level('y')), 'y') && rowsOf(pack) == "abx1y2cd");
    CHECK(made(pack, addLevel(pack, {}, level('z')), 'z') && rowsOf(pack) == "abx1y2cdz");
    CHECK(made(pack, addLevel(pack, {Kind::kEnding, 0}, level('w')), 'w') && rowsOf(pack) == "abx1y2cdzw");
    removeRow(pack, rowOf(pack, 'w'));
    // A chapter takes the rest of the one it starts in.
    CHECK(made(pack, addChapter(pack, rowOf(pack, 'd'), "3"), '3') && rowsOf(pack) == "abx1y2c3dz");
    CHECK(made(pack, addChapter(pack, rowOf(pack, '1'), "4"), '4') && rowsOf(pack) == "abx1y42c3dz");
    CHECK(made(pack, addChapter(pack, {}, "5"), '5') && rowsOf(pack) == "5abx1y42c3dz");
    CHECK(made(pack, addChapter(pack, {Kind::kEnding, 0}, "6"), '6') && rowsOf(pack) == "5abx1y42c3dz6");

    pack = packOf("ab12cd");
    const auto move = [&pack](char name, bool up) {
        GameRow row = rowOf(pack, name);
        const bool moved = moveRow(pack, row, up);
        CHECK(row == rowOf(pack, name));
        return moved ? rowsOf(pack) : "";
    };
    // A level goes past the next one, or over a heading at a time.
    CHECK(move('a', true).empty() && move('a', false) == "ba12cd" && move('a', false) == "b1a2cd");
    CHECK(move('a', false) == "b12acd" && move('a', false) == "b12cad" && move('c', true) == "b1c2ad");
    CHECK(move('c', true) == "bc12ad" && move('d', false).empty());
    // A chapter goes with its levels, but not before those that are in none.
    CHECK(move('2', true) == "bc2ad1" && move('2', true).empty() && move('1', false).empty());
    CHECK(move('2', false) == "bc12ad");

    removeRow(pack, rowOf(pack, 'b'));
    CHECK(rowsOf(pack) == "c12ad");
    removeRow(pack, rowOf(pack, 'a'));
    CHECK(rowsOf(pack) == "c12d");
    removeRow(pack, rowOf(pack, '1'));
    removeRow(pack, rowOf(pack, 'c'));
    CHECK(rowsOf(pack) == "2d");
    removeRow(pack, rowOf(pack, '2'));
    CHECK(rowsOf(pack) == "d");
}

int cells(const Level &level, Ground ground) {
    int count = 0;
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x)
            count += level.ground(x, y) == ground;
    return count;
}

// A hub made from a list has a door to each level, and nothing wrong with it.
void testHub(const fs::path &tmp) {
    Pack pack = packOf("ab1c2defghij3");
    pack.folder = tmp;
    pack.chapters[0].needs = {1, &Winnings::levels};
    CHECK(!pack.hasHub() && gameRows(pack)[1] == GameRow({Kind::kHub, 0}));
    pack.hub.file = pack.freeFileName("hub");
    pack.hub.level = startingHub(pack);
    const Level &hub = pack.hub.level;
    CHECK(pack.hub.file == "levels/hub.txt" && hub.title == "Game" && hubProblems(pack).empty());
    CHECK(hub.count(ThingKind::kPlayer) == 1 && cells(hub, Ground::kLevelDoor) == 10);
    // The first chapter's gate is red; the other needs nothing, and has none.
    CHECK(cells(hub, Ground::kGateShut) == 1 && cells(hub, Ground::kSign) == 2);
    // The editor says so once the list and the hub don't agree.
    const auto wrong = [&pack](const std::string &text) {
        for (const GameProblem &problem : checkGame(pack))
            if (problem.row.kind == Kind::kHub && problem.text.find(text) != std::string::npos)
                return true;
        return false;
    };
    CHECK(!wrong("") && hub.width() == 24);
    pack.levels.push_back({"y.txt", smallLevel(), {}});
    pack.levels.push_back({"z.txt", smallLevel(), {}});
    CHECK(wrong("No door leads to y.txt, nor to 1 more."));
    removeRow(pack, rowOf(pack, 'a'));
    CHECK(wrong("isn't in the game"));
    removeRow(pack, {Kind::kHub, 0});
    CHECK(!pack.hasHub() && !wrong(""));

    // As many levels as there may be: what doesn't fit is left out, and the rest is sound.
    for (int i = 0; i < 3000; ++i)
        pack.levels.push_back({"n" + std::to_string(i) + ".txt", smallLevel(), {}});
    const Level large = startingHub(pack);
    CHECK(large.width() <= kMaxLevelSize && large.height() <= kMaxLevelSize && large.count(ThingKind::kPlayer) == 1);
}

// The gates of the chapters' colours open with them.
void testOpenedColors(const fs::path &tmp) {
    Pack pack = packOf("1ab2c3");
    pack.chapters[1].needs = {2, &Winnings::levels};
    Progress progress(tmp / "opened");
    CHECK(openedColors(pack, standing(pack, progress)) == 1);
    CHECK(!progress.won("a.txt", smallLevel(), kGold) && !progress.won("b.txt", smallLevel(), kGold));
    CHECK(openedColors(pack, standing(pack, progress)) == 3);
}

// Whatever is done to a list, its chapters stay in order and nothing but what's asked for changes.
void testManyChanges() {
    std::mt19937 random(7);
    Pack pack = packOf("ab1c2de3");
    for (int i = 0; i < 3000; ++i) {
        const std::string before = rowsOf(pack);
        const std::vector<GameRow> rows = gameRows(pack);
        GameRow row = rows[random() % (rows.size() - 1)]; // but for the ending
        const uint32_t what = random() % 6;
        std::string sorted = before;
        std::string after;
        if (what < 4) {
            (void)moveRow(pack, row, what < 2);
            after = rowsOf(pack);
            std::sort(sorted.begin(), sorted.end());
            std::sort(after.begin(), after.end());
            CHECK(after == sorted);
        } else if (before.size() < 12) {
            const GameRow added =
                what == 4 ? addLevel(pack, row, {"n.txt", smallLevel(), {}}) : addChapter(pack, row, "9");
            CHECK(added.kind == (what == 4 ? Kind::kLevel : Kind::kChapter));
            after = rowsOf(pack);
            const std::vector<GameRow> now = gameRows(pack);
            after.erase(size_t(std::find(now.begin(), now.end(), added) - now.begin()) - 2, 1);
            CHECK(after == before);
        } else {
            const auto at = size_t(std::find(rows.begin(), rows.end(), row) - rows.begin());
            removeRow(pack, row);
            if (at > 1)
                sorted.erase(at - 2, 1);
            CHECK(rowsOf(pack) == sorted);
        }
        for (size_t c = 0; c < pack.chapters.size(); ++c)
            CHECK(pack.chapters[c].first <= pack.chapterEnd(c) && pack.chapterEnd(c) <= pack.levels.size());
    }
}

// Whether a level or the ending could be taken off the list with nothing lost.
void testSaved() {
    Pack saved = packOf("ab");
    saved.levels[1].before = {"tale.txt", {}, {}};
    Pack pack = saved;
    const auto kept = [&](size_t level) { return isSaved(saved, pack, {Kind::kLevel, level}); };
    CHECK(kept(0) && kept(1) && isSaved(saved, pack, {Kind::kEnding, 0}) && isSaved(saved, pack, {Kind::kHub, 0}));
    pack.levels[0].level.title = "Other";
    pack.levels[1].before.story.pages[0].lines = {"New."};
    pack.ending = {"end.txt", {}, {}};
    pack.hub = {"hub.txt", smallLevel(), {}};
    CHECK(!isSaved(saved, pack, {Kind::kHub, 0}));
    CHECK(!kept(0) && !kept(1) && !isSaved(saved, pack, {Kind::kEnding, 0}));
    // Its place and its tune are in the game's list, not its file.
    pack = saved;
    std::swap(pack.levels[0], pack.levels[1]);
    pack.levels[0].music = "a.mid";
    CHECK(kept(0) && kept(1));
    pack.levels.push_back({"c.txt", smallLevel(), {}});
    CHECK(!kept(2));
}

void testCheck(const fs::path &tmp) {
    Pack pack = packOf("1a2bc34d");
    pack.folder = tmp;
    const auto problems = [&pack] {
        std::string all;
        for (const GameProblem &problem : checkGame(pack))
            all += (problem.row.kind == Kind::kGame
                        ? "game"
                        : std::string(1, rowsOf(pack)[size_t([&] {
                                          const std::vector<GameRow> rows = gameRows(pack);
                                          return std::find(rows.begin(), rows.end(), problem.row) - rows.begin() - 2;
                                      }())])) +
                   ": " + problem.text + "\n";
        return all;
    };
    CHECK(problems() == "3: It has no levels, so players don't see it.\n");
    removeRow(pack, rowOf(pack, '3'));
    CHECK(problems().empty());

    // The levels without a medal count for those that are asked for levels alone.
    pack.levels[0].level.medals = {};
    pack.chapters[0].needs = {1, &Winnings::levels};
    pack.chapters[1].needs = {1, &Winnings::levels};
    pack.chapters[2].needs = {3, &Winnings::gold};
    CHECK(problems() == "1: It's the first, so it's open whatever it needs.\n"
                        "4: It can't be opened: it needs 3 gold medals, and 2 can be had without it.\n");
    // Shut in by each other, both can't be.
    pack.chapters[0].needs = {};
    pack.chapters[1].needs = {2, &Winnings::levels};
    pack.chapters[2].needs = {3, &Winnings::levels};
    CHECK(problems() == "2: It can't be opened: it needs 2 levels beaten, and 1 can be had without it.\n"
                        "4: It can't be opened: it needs 3 levels beaten, and 1 can be had without it.\n");
    // In any order: the last one opens the second.
    pack.chapters[2].needs = {1, &Winnings::levels};
    CHECK(problems().empty());

    pack.music = pack.chapters[2].music = pack.levels[1].music = "gone.mid";
    pack.levels[2].music = kNoMusic;
    CHECK(problems() == "game: Its music, gone.mid, isn't in the game's folder.\n"
                        "b: Its music, gone.mid, isn't in the game's folder.\n"
                        "4: Its music, gone.mid, isn't in the game's folder.\n");
}

} // namespace

static const reluva::test::Suite kSuite("tilepuzzle.unit.chapters",
                                        {
                                            {"the file", [](const auto &tmp) { testFile(tmp); }},
                                            {"what a chapter needs", [](const auto &) { testNeeds(); }},
                                            {"opened by treasures", [](const auto &tmp) { testTreasuresOpen(tmp); }},
                                            {"how a player stands", [](const auto &tmp) { testStanding(tmp); }},
                                            {"where the lists start", [](const auto &tmp) { testPlace(tmp); }},
                                            {"the editor's list", [](const auto &) { testList(); }},
                                            {"many changes", [](const auto &) { testManyChanges(); }},
                                            {"what's saved", [](const auto &) { testSaved(); }},
                                            {"what's wrong with a game", [](const auto &tmp) { testCheck(tmp); }},
                                            {"a hub to start from", [](const auto &tmp) { testHub(tmp); }},
                                            {"the colours that open", [](const auto &tmp) { testOpenedColors(tmp); }},
                                        });
