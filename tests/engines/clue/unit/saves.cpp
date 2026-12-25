// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Clue engine's unit tests: saved games: written and read back, and
// damaged ones refused.

#include "common/headless_system.h"
#include "engines/clue/game/ai.h"
#include "engines/clue/game/board.h"
#include "engines/clue/ui/frontend.h"
#include "engines/clue/game_data.h"
#include "engines/clue/formats/level.h"
#include "engines/clue/game/mansion.h"
#include "engines/clue/game/netplay.h"
#include "engines/clue/game/play.h"
#include "engines/clue/formats/resi.h"
#include "engines/clue/formats/resources.h"
#include "engines/clue/game/rules.h"
#include "engines/clue/ui/ui.h"
#include "tests/engines/clue/support.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::clue;
using namespace reluva::clue::testing;

using Minds = std::array<ComputerPlayer, kSuspectCount>;
using Seats = std::array<bool, kSuspectCount>;

// What the computer player whose turn it is does next.
static void step(Game &g, Minds &players, const Seats &in) {
    ComputerPlayer &me = players[size_t(g.turn())];
    switch (me.decide(g)) {
    case ComputerPlayer::Action::kRoll:
        g.rollDie();
        break;
    case ComputerPlayer::Action::kPassage:
        CHECK(!g.takePassage());
        break;
    case ComputerPlayer::Action::kWalk:
        CHECK(!g.walk(me.chooseWalk(g)));
        break;
    case ComputerPlayer::Action::kSuggest: {
        const Accusation a = me.chooseSuggestion(g);
        CHECK(!g.suggest(a.suspect, a.weapon));
        if (g.phase() == Game::Phase::kDisprove)
            CHECK(!g.show(players[size_t(g.disprover())].chooseShow(g, g.turn())));
        for (int s = 0; s < kSuspectCount; ++s)
            if (in[size_t(s)])
                players[size_t(s)].observe(g);
        break;
    }
    case ComputerPlayer::Action::kAccuse:
        CHECK(!g.accuse(me.chooseAccusation()));
        break;
    case ComputerPlayer::Action::kEndTurn:
        CHECK(!g.endTurn());
        break;
    }
}

// A game of computer players saved half way and loaded again goes on
// exactly as the one that wasn't.
static void testSaveLoad() {
    Board board;
    CHECK(!board.build(boardLevel()));
    const std::array<bool, kSuspectCount> playing{true, true, false, true, false, true};
    Game game;
    CHECK(!game.start(board, playing, false, 77));
    std::array<ComputerPlayer, kSuspectCount> ai;
    for (int s = 0; s < kSuspectCount; ++s)
        if (playing[size_t(s)])
            ai[size_t(s)].reset(game, s, 100u + uint32_t(s), s % 3);
    for (int i = 0; i < 60 && game.phase() != Game::Phase::kOver; ++i)
        step(game, ai, playing);
    std::stringstream saved;
    game.save(saved);
    for (int s = 0; s < kSuspectCount; ++s)
        if (playing[size_t(s)])
            ai[size_t(s)].save(saved);
    Game copy;
    std::array<ComputerPlayer, kSuspectCount> copyAi;
    CHECK(!copy.load(saved, board));
    for (int s = 0; s < kSuspectCount; ++s)
        if (playing[size_t(s)])
            CHECK(!copyAi[size_t(s)].load(saved, copy, s));
    for (int i = 0; i < 20000 && game.phase() != Game::Phase::kOver; ++i) {
        step(game, ai, playing);
        step(copy, copyAi, playing);
        CHECK(copy.turn() == game.turn() && copy.phase() == game.phase());
        for (int s = 0; s < kSuspectCount; ++s)
            CHECK(copy.place(s) == game.place(s));
    }
    CHECK(copy.phase() == Game::Phase::kOver && copy.winner() == game.winner());
    // Damaged saves are refused.
    std::stringstream bad("game 1\n1 0 9");
    Game broken;
    CHECK(broken.load(bad, board));
    std::stringstream other("notebook 1");
    CHECK(broken.load(other, board));
    std::string text;
    std::stringstream strings;
    saveio::putString(strings, "a name with spaces");
    CHECK(saveio::getString(strings, text) && text == "a name with spaces");
}

// The random numbers a saved game goes on with: saved as their seed and how
// many were drawn, the same text whatever the standard library, and read
// back to the same next numbers.
static void testRandomNumbers() {
    Rng a;
    a.seed(2421113660u);
    for (int i = 0; i < 20; ++i)
        a();
    std::stringstream saved;
    a.save(saved);
    CHECK(saved.str() == "2421113660 20");
    std::mt19937 reference(2421113660u);
    reference.discard(20);
    Rng b;
    CHECK(b.load(saved));
    bool same = true;
    for (int i = 0; i < 100; ++i) {
        const uint32_t x = a();
        const uint32_t y = b();
        same = same && x == y && x == uint32_t(reference());
    }
    CHECK(same);
    std::stringstream damaged("12 ");
    CHECK(!b.load(damaged));
    std::stringstream tooMany("12 999999999999");
    CHECK(!b.load(tooMany));
}

static void testResumeDiscovery(const std::filesystem::path &tmp) {
    namespace fs = std::filesystem;
    CHECK(localSaves(tmp).empty());
    CHECK(localSaves({}).empty());
    CHECK(resumeSlot("slot1.sav") == 0 && resumeSlot("slot8.sav") == 7);
    CHECK(resumeSlot("../slot1.sav") == -1 && resumeSlot("slot9.sav") == -1);
    fs::create_directory(tmp / "saves");
    auto fixture = [&](int slot, int version, const std::string &name) {
        std::ofstream out(tmp / "saves" / ("slot" + std::to_string(slot) + ".sav"), std::ios::binary);
        out << "reluva-clue-save " << version << '\n';
        saveio::putString(out, name);
        out << "\nplay 1\n";
    };
    fixture(1, 1, "Older");
    fixture(2, 1, "Newer");
    fixture(3, 2, "Unsupported");
    std::ofstream(tmp / "saves" / "slot4.sav") << "broken";
    const auto now = fs::file_time_type::clock::now();
    fs::last_write_time(tmp / "saves" / "slot1.sav", now - std::chrono::hours(1));
    fs::last_write_time(tmp / "saves" / "slot2.sav", now);
    const auto saves = localSaves(tmp);
    CHECK(saves.size() == 2);
    if (saves.size() == 2) {
        CHECK(saves[0].id == "slot2.sav" && saves[0].label == "Newer");
        CHECK(saves[1].id == "slot1.sav" && saves[1].label == "Older");
    }
}

namespace {

// What a game is played on here: the small board, with a floor for its only
// pictures, no sounds and no windows.
struct Table {
    HeadlessSystem sys;
    Surface screen;
    GameData data;
    Resi resi;
    Fonts fonts{data, resi};
    Level level = boardLevel();
    Mansion mansion;

    explicit Table(const std::filesystem::path &tmp) {
        const auto res = tmp / "Data" / "Classic" / "Resource";
        test::writeFile(res / "floors.a", pack(drive({{"Ahw", animation(false, -1, 64, 64)}})));
        test::writeFile(res / "r_hwfloor.o",
                        drive({{"Ohwfloor", objectRecord("r_hwfloor:Ohwfloor", 1, {{0, "floors:Ahw"}})}}));
        CHECK(!data.open(tmp, Language::kUS));
        CHECK(!mansion.build(data, level));
        screen.create(640, 480, PixelFormat::kRGBA32);
    }

    std::unique_ptr<Play> play() {
        return std::make_unique<Play>(sys, screen, data, nullptr, resi, fonts, mansion, level);
    }
};

std::string saved(const Play &play) {
    std::ostringstream out;
    play.save(out);
    return out.str();
}

bool loads(Play &play, const std::string &text) {
    std::istringstream in(text);
    return !play.load(in);
}

// A game of Miss Scarlet, a person, and Colonel Mustard and Mrs. White,
// computer players, saved as soon as it can be. Its lines, from 0: the
// players from 1; the seats from 9, the places from 15, the turn 21, the
// die 22; each player's mind from 23, nine lines each; then, two lines
// each, where the suspects stand and their notes, from 50.
std::string savedGame(Table &table) {
    std::array<Player, kSuspectCount> players;
    players[kScarlet] = {Player::kHuman, "Ann B", 1};
    players[kMustard] = {Player::kComputer, "", 1};
    players[kWhite] = {Player::kComputer, "", 2};
    const auto play = table.play();
    CHECK(!play->start(players, false, 5));
    for (uint64_t now = 100; now < 5000 && !play->canSave(); now += 100)
        play->update(now);
    CHECK(play->canSave());
    return saved(*play);
}

// Where a line's word is in a saved game, and how long.
std::pair<size_t, size_t> wordAt(const std::string &text, int line, int word) {
    size_t at = 0;
    for (; line > 0; --line)
        at = text.find('\n', at) + 1;
    for (; word > 0; --word)
        at = text.find(' ', at) + 1;
    return {at, text.find_first_of(" \n", at) - at};
}

std::string changed(std::string text, int line, int word, const std::string &to) {
    const auto [at, length] = wordAt(text, line, word);
    return text.replace(at, length, to);
}

// Hands `use` the text cut short every few letters, and with each number
// changed to those a damaged file could have; of a line of notes, 21 cards'
// alike, only the first card's.
template<typename Use>
void eachDamagedText(const std::string &text, Use &&use) {
    for (size_t n = 0; n < text.size(); n += 17)
        use(text.substr(0, n));
    for (size_t at = 0; at < text.size();) {
        const size_t lineEnd = std::min(text.find('\n', at), text.size());
        auto words = 1 + std::count(text.begin() + ptrdiff_t(at), text.begin() + ptrdiff_t(lineEnd), ' ');
        if (words > kCardCount * 4)
            words = 4;
        for (; words > 0 && at < lineEnd; --words) {
            const size_t end = std::min(text.find(' ', at), lineEnd);
            for (const char *to : {"0", "-1", "2147483647", "4294967295"})
                if (end > at)
                    use(std::string(text).replace(at, end - at, to));
            at = end + 1;
        }
        at = lineEnd + 1;
    }
}

} // namespace

// Each value a saved game can't have, refused; and a game being played left
// as it was by a load that fails.
static void testDamagedGame(const std::filesystem::path &tmp) {
    Table table(tmp);
    const std::string good = savedGame(table);
    CHECK(loads(*table.play(), good));
    const auto word = [&](int line, int n) {
        const auto [at, length] = wordAt(good, line, n);
        return good.substr(at, length);
    };
    struct Fault {
        const char *what;
        int line;
        int word;
        std::string to;
    };
    const Fault faults[] = {
        {"a seat played by nobody", 4, 0, "1"},
        {"a player without a seat", 1, 0, "0"},
        {"a hand for a seat not played", 12, 2, "1 " + word(9, 3)},
        {"a card dealt twice", 9, 3, word(9, 4)},
        {"a card of the case file's in a hand", 9, 3, word(21, 0)},
        {"a square off the board", 15, 0, "2147483647"},
        {"a square off the corridors", 15, 1, "7"},
        {"a room suggested in", 15, 4, "9"},
        {"a computer player's turn", 21, 4, "1"},
        {"the turn of a seat not played", 21, 4, "3"},
        {"the turn of a player who is out", 9, 1, "1"},
        {"a move without a die's number", 21, 5, "1"},
        {"a suggestion waiting for a card", 21, 5, "3"},
        {"a game over", 21, 5, "5"},
        {"a die's number", 21, 6, "7"},
        {"the moves left", 21, 7, "10"},
        {"the room the turn began in", 21, 8, "9"},
        {"a suspect suggested", 21, 11, "-1"},
        {"a weapon suggested", 21, 12, "6"},
        {"a room suggested", 21, 13, "9"},
        {"a disprover not playing", 21, 14, "3"},
        {"a card shown", 21, 15, "21"},
        {"a winner before the end", 21, 16, "0"},
        {"a player asked", 21, 17, "1 6"},
        {"the random numbers drawn", 22, 1, "4000000000"},
        {"another seat's mind", 23, 2, "1"},
        {"cards there aren't", 25, 2, "2097152"},
        {"a mind's moves", 25, 4, "2147483647"},
        {"a hand of cards there aren't", 26, 0, "4294967295"},
        {"where a suspect stands", 50, 1, "2147483647"},
        {"where a suspect stands", 50, 2, "-2147483648"},
        {"a suspect far to the east of the board", 50, 1, "32767"},
        {"a suspect far to the north of it", 50, 2, "-32768"},
        {"who showed a card", 51, 3, "6"},
    };
    const auto playing = table.play();
    CHECK(loads(*playing, good));
    playing->update(1000);
    for (const Fault &f : faults)
        if (loads(*playing, changed(good, f.line, f.word, f.to)))
            reluva::test::fail(std::string("a damaged save was taken: ") + f.what);
    CHECK(saved(*playing) == good && playing->canSave());

    // A notebook's count of a hand's cards (its line 22).
    Board board;
    CHECK(!board.build(table.level));
    Game game;
    CHECK(!game.start(board, {true, true, true}, false, 5));
    Notebook notebook;
    notebook.reset(game, 0, true, true);
    std::stringstream notes;
    notebook.save(notes);
    std::istringstream bad(changed(notes.str(), 22, 0, "22"));
    CHECK(Notebook(notebook).load(bad));
    CHECK(!Notebook(notebook).load(notes));
}

// A person's mind can hold two answers of a kind: loaded, but not taken for
// all three cards.
static void testTwoOfAKind() {
    Board board;
    CHECK(!board.build(boardLevel()));
    Game game;
    CHECK(!game.start(board, {true, true, true}, false, 5));
    ComputerPlayer mind;
    mind.reset(game, 0, 5);
    std::ostringstream out;
    mind.save(out);
    for (const auto &[solution, ready] : {std::pair{"4161", true}, std::pair{"67", false}}) {
        std::istringstream in(changed(out.str(), 2, 2, solution));
        CHECK(!mind.load(in, game, 0) && mind.ready() == ready);
    }
}

// Whatever is damaged, a game is refused or played on without harm (best
// seen in a build with the sanitizers), and a sound one still loads.
static void testDamagedAnywhere(const std::filesystem::path &tmp) {
    Table table(tmp);
    const std::string good = savedGame(table);
    int taken = 0;
    eachDamagedText(good, [&](const std::string &text) {
        const auto play = table.play();
        if (!loads(*play, text))
            return;
        ++taken;
        for (uint64_t now = 1000; now < 3000; now += 250)
            play->update(now);
        play->draw();
        CHECK(loads(*table.play(), saved(*play)));
    });
    CHECK(taken > 0);
    CHECK(loads(*table.play(), good));

    // By the rules alone, with every player the computer's.
    Board board;
    CHECK(!board.build(table.level));
    const Seats in{true, true, false, true};
    Game game;
    CHECK(!game.start(board, in, false, 21));
    Minds minds;
    for (int s = 0; s < kSuspectCount; ++s)
        if (in[size_t(s)])
            minds[size_t(s)].reset(game, s, uint32_t(s));
    for (int i = 0; i < 30; ++i)
        step(game, minds, in);
    std::ostringstream out;
    game.save(out);
    for (int s = 0; s < kSuspectCount; ++s)
        if (in[size_t(s)])
            minds[size_t(s)].save(out);
    const auto playOn = [&](const std::string &text) {
        std::istringstream from(text);
        Game copy;
        Minds copies;
        if (copy.load(from, board))
            return false;
        for (int s = 0; s < kSuspectCount; ++s)
            if (in[size_t(s)] && copies[size_t(s)].load(from, copy, s))
                return false;
        for (int i = 0; i < 40 && copy.phase() != Game::Phase::kOver; ++i)
            step(copy, copies, in);
        return true;
    };
    eachDamagedText(out.str(), playOn);
    CHECK(playOn(out.str()));
}

// Load Game says that a damaged game is, and goes back to the menu; one
// resumed from the launcher gives the error.
static void testDamagedInMenu(const std::filesystem::path &tmp) {
    // The main menu (1), Load Game (3), Loading (26) and the message (27),
    // which alone has a picture: green at (2, 0).
    Bytes b = {'R', 'E', 'S', 'I', 4, 0};
    for (const auto &[number, button] : {std::pair{1, 3}, std::pair{3, 0}, std::pair{26, 1}, std::pair{27, 10001}}) {
        for (int i = 0; i < 9; ++i)
            put32(b, i == 0 ? uint32_t(number) : 0);
        putResiText(b, number == 27 ? "test:Ia" : "");
        b.push_back(1);
        putControl(b, 3, button, 100, 100, 200, 130, 1, 6, 0, "", "");
    }
    test::writeFile(tmp / "dialogInfo.res", b);
    test::writeFile(tmp / "Data" / "Classic" / "Resource" / "test.res", pack(drive({{"Ia", image200()}})));
    test::writeFile(tmp / "Data" / "Classic" / "Levels" / "clue.lvl", boardFile());
    Table table(tmp);
    const std::string good = savedGame(table);
    const auto prefs = tmp / "save" / "preferences.ini";
    const auto write = [&](const std::string &game) {
        std::string text = "reluva-clue-save 1\n6 A game \n" + game;
        test::writeFile(tmp / "save" / "saves" / "slot1.sav", Bytes(text.begin(), text.end()));
    };
    const std::string damaged = changed(good, 15, 0, "2147483647");
    for (const bool sound : {true, false}) {
        write(sound ? good : damaged);
        FrontEnd resumed(table.sys, table.screen, table.data, nullptr, prefs);
        CHECK(bool(resumed.open("slot1.sav")) == !sound);

        FrontEnd front(table.sys, table.screen, table.data, nullptr, prefs);
        CHECK(!front.open());
        uint64_t now = 100;
        const auto click = [&] {
            for (const EventType type : {EventType::kMouseDown, EventType::kMouseUp}) {
                Event e;
                e.type = type;
                e.button = MouseButton::kLeft;
                e.mouseX = 150;
                e.mouseY = 115;
                front.handleEvent(e);
            }
            for (int i = 0; i < 15; ++i)
                front.update(now += 100);
        };
        const auto told = [&] { return table.screen.row(0)[2 * 4 + 1] != 0; };
        click(); // Load Game
        CHECK(!told());
        click(); // the game
        CHECK(told() == !sound);
        if (!sound) {
            click(); // OK
            CHECK(!told());
        }
    }
}

static const reluva::test::Suite
    kSuite("clue.unit.saves", {
                                  {"save and load", [](const std::filesystem::path &) { testSaveLoad(); }},
                                  {"random numbers", [](const std::filesystem::path &) { testRandomNumbers(); }},
                                  {"resume discovery", testResumeDiscovery},
                                  {"damaged game", testDamagedGame},
                                  {"two of a kind", [](const std::filesystem::path &) { testTwoOfAKind(); }},
                                  {"damaged anywhere", testDamagedAnywhere},
                                  {"damaged in the menu", testDamagedInMenu},
                              });
