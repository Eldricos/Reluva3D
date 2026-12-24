// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a game says of its progress, its achievements earned by it, how far a saved case was played, and the file
// fair play checks.
//
//   reluva-tests clue.unit.progress

#include "engines/clue/game/progress.h"

#include "common/achievements.h"
#include "common/headless_system.h"
#include "engines/achievement_sets.h"
#include "engines/clue/formats/resi.h"
#include "engines/clue/game/case_journal.h"
#include "engines/clue/game/case_record.h"
#include "engines/clue/game/mansion.h"
#include "engines/clue/game/play.h"
#include "engines/clue/game/rules.h"
#include "engines/clue/play_files.h"
#include "engines/registry.h"
#include "tests/engines/clue/support.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::clue;
using namespace reluva::clue::testing;

namespace {

using Ids = std::vector<std::string>;
using Players = std::array<Player, kSuspectCount>;

Players table(int person, int opponents, int level) {
    Players players;
    players[size_t(person)].kind = Player::kHuman;
    for (int k = 1; k <= opponents; ++k)
        players[size_t((person + k) % kSuspectCount)] = {Player::kComputer, "", level};
    return players;
}

// A deal on the test board; with `guilty`, whether the first player's own suspect is to be the murderer.
void deal(Game &game, const Board &board, const Players &players, bool noDieRoll, std::optional<bool> guilty = {}) {
    std::array<bool, kSuspectCount> playing{};
    for (size_t s = 0; s < playing.size(); ++s)
        playing[s] = players[s].kind != Player::kNone;
    uint32_t seed = 0;
    do
        CHECK(!game.start(board, playing, noDieRoll, ++seed));
    while (guilty && (game.solution().suspect == game.turn()) != *guilty);
}

// The game's own set, judged as it's played: the ids earned, in order.
class Judge {
public:
    Judge() {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("clue", "clue", set))
            test::fail(err.message);
        _session = std::make_unique<achievements::Session>(
            "clue/clue", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.push_back(event.achievement->id);
            },
            [] { return 1; });
    }

    void judge(const Progress &progress) {
        _session->tick([&](const std::string &name) { return progressFact(progress, name); });
    }

    Ids earned;

private:
    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
};

void testFacts(const std::filesystem::path & /*tmp*/) {
    Board board;
    CHECK(!board.build(boardLevel()));
    Players players = table(0, 3, ComputerPlayer::kExpert);
    players[2].level = ComputerPlayer::kNormal;
    Game game;
    deal(game, board, players, true, false);
    CaseRecord record;
    record.suggestions = 3;
    record.rooms = 0b101;
    record.touched = {4, 9};
    const auto fact = [&](const std::string &name) { return progressFact({game, players, record}, name); };
    CHECK(fact("case.won") == 0 && fact("case.suspect") == 1 && fact("case.guilty") == 0);
    CHECK(fact("case.opponents") == 3 && fact("case.easiest-opponent") == 1 && fact("case.no-die") == 1);
    CHECK(fact("case.suggestions") == 3 && fact("case.rooms") == 2 && fact("case.touched") == 2);
    CHECK(!fact("case.no-such-fact"));

    // The test board's one passage, between the kitchen (3) and the study (8), from either end.
    CHECK(fact("case.passages") == 0);
    record.passages = 1u << 8;
    CHECK(fact("case.passages") == 1);
    record.passages |= 1u << 3;
    CHECK(fact("case.passages") == 1);

    // From a save without the record, how many suggestions came before isn't known.
    record.whole = false;
    CHECK(!fact("case.suggestions") && fact("case.rooms") == 2);

    // More than one person, or none, or a network: nothing.
    for (const std::string &name : progressFacts()) {
        CHECK(!progressFact({game, players, record, true}, name));
        Players two = players;
        two[1].kind = Player::kHuman;
        CHECK(!progressFact({game, two, record}, name));
        two = table(0, 0, 0);
        two[0].kind = Player::kComputer;
        CHECK(!progressFact({game, two, record}, name));
    }
}

// What a case won so earns.
Ids earnedBy(const Players &players, bool noDieRoll, bool guilty, int suggestions, bool rightly = true) {
    Board board;
    CHECK(!board.build(boardLevel()));
    Game game;
    deal(game, board, players, noDieRoll, guilty);
    CaseRecord record;
    record.suggestions = suggestions;
    Judge judge;
    judge.judge({game, players, record});
    Accusation answer = game.solution();
    if (!rightly)
        answer.room = (answer.room + 1) % kRoomCount;
    CHECK(!game.accuse(answer));
    judge.judge({game, players, record});
    judge.judge({game, players, record});
    return judge.earned;
}

void testWins(const std::filesystem::path & /*tmp*/) {
    using enum ComputerPlayer::Level;
    CHECK(earnedBy(table(0, 2, kNovice), false, false, 5) == Ids({"case-closed", "scarlet-investigates"}));
    CHECK(earnedBy(table(0, 2, kNovice), false, false, 5, false).empty());
    CHECK(earnedBy(table(0, 2, kNovice), false, true, 4) ==
          Ids({"case-closed", "a-person-of-few-words", "the-last-to-suspect", "scarlet-investigates"}));
    CHECK(earnedBy(table(1, 2, kNormal), true, false, 5) ==
          Ids({"case-closed", "nothing-left-to-chance", "no-beginners", "mustard-investigates"}));
    CHECK(earnedBy(table(3, 2, kExpert), false, false, 5) ==
          Ids({"case-closed", "no-beginners", "expert-witnesses", "green-investigates"}));
    CHECK(earnedBy(table(0, 5, kExpert), false, false, 5) ==
          Ids({"case-closed", "no-beginners", "full-house", "expert-witnesses", "the-finest-minds",
               "scarlet-investigates"}));
    // One Novice among them.
    Players mixed = table(0, 5, kExpert);
    mixed[5].level = kNovice;
    CHECK(earnedBy(mixed, false, false, 5) == Ids({"case-closed", "full-house", "scarlet-investigates"}));

    // Cluedo's set is the same but for its names of two suspects, a title and a description each.
    achievements::AchievementSet us;
    achievements::AchievementSet uk;
    CHECK(!builtInAchievements("clue", "clue", us) && !builtInAchievements("clue", "clue-uk", uk));
    CHECK(us.facts == uk.facts &&
          std::equal(us.achievements.begin(), us.achievements.end(), uk.achievements.begin(), uk.achievements.end(),
                     [](const achievements::Achievement &a, const achievements::Achievement &b) {
                         return a.id == b.id && a.points == b.points && a.hidden == b.hidden &&
                                std::equal(a.when.begin(), a.when.end(), b.when.begin(), b.when.end(),
                                           [](const achievements::Condition &x, const achievements::Condition &y) {
                                               return x.fact == y.fact && x.test == y.test && x.number == y.number;
                                           });
                     }));
}

// The choices' window, as far as the test clicks it: the suspects, the weapons and Suggest.
Resi choices() {
    Bytes b = {'R', 'E', 'S', 'I', 1, 1};
    put32(b, 6);
    putResiText(b, "menu:Afont");
    put32(b, 0);
    put32(b, 6);
    for (int i = 0; i < 9; ++i)
        put32(b, i == 0 ? 30 : i == 6 ? 6 : 0);
    putResiText(b, "menu:Abackground");
    const std::vector<int> ids = {2, 3, 4, 5, 6, 7, 10, 11, 12, 13, 14, 15, 27};
    b.push_back(uint8_t(ids.size()));
    for (size_t i = 0; i < ids.size(); ++i)
        putControl(b, 3, ids[i], 10, 10 + 20 * int(i), 100, 25 + 20 * int(i), 1, 6, 0, "", "menu:Abutton");
    Resi resi;
    CHECK(!parseResi(b, resi));
    return resi;
}

// A game on the test board, clicked by its one person, Mrs. White, whose turn is the first.
class Table {
public:
    explicit Table(const std::filesystem::path &tmp) : _resi(choices()), _level(boardLevel()) {
        std::filesystem::create_directories(tmp / "Data" / "Classic");
        CHECK(!_data.open(tmp, Language::kUS));
        // Where the board from above shows it.
        for (Placement &p : _level.placements) {
            p.x = int16_t(p.x + kFirst * Board::kSquareSize);
            p.y = int16_t(p.y + kFirst * Board::kSquareSize);
        }
        _screen.create(640, 480, PixelFormat::kRGBA32);
        _fonts = std::make_unique<Fonts>(_data, _resi);
        play = std::make_unique<Play>(_sys, _screen, _data, nullptr, _resi, *_fonts, _mansion, _level);
        play->setLook({false, false, false, false, {}});
    }

    // Runs until the person is to act.
    void wait() {
        for (int i = 0; i < 20000 && !play->finished(); ++i) {
            _sys.delayMillis(100);
            play->update(_sys.getMillis());
            if (play->canSave())
                return;
        }
        test::fail("the person's turn never came");
    }
    void click(int x, int y) const {
        Event event;
        event.button = MouseButton::kLeft;
        event.mouseX = x;
        event.mouseY = y;
        for (EventType type : {EventType::kMouseDown, EventType::kMouseUp}) {
            event.type = type;
            play->handleEvent(event);
        }
    }
    void clickSquare(int column, int row) const { click(222 + 13 * column, 26 + 13 * row); }
    void clickButton(int id) const {
        const UiRect r = play->window()->rect(id);
        click(r.x + r.w / 2, r.y + r.h / 2);
    }
    void suggest(int suspect, int weapon) const {
        click(586, 440);
        if (!play->window())
            return test::fail("no choices offered");
        clickButton(2 + suspect);
        clickButton(10 + weapon);
        clickButton(27);
    }
    const CaseRecord &record() const { return play->progress().record; }

    std::unique_ptr<Play> play;

private:
    static constexpr int kFirst = 9;

    HeadlessSystem _sys;
    Surface _screen;
    GameData _data;
    Resi _resi;
    std::unique_ptr<Fonts> _fonts;
    Mansion _mansion;
    Level _level;
};

void testRecord(const std::filesystem::path &tmp) {
    Table table(tmp);
    CHECK(!table.play->start(::table(kWhite, 2, ComputerPlayer::kNovice), true, 5));
    table.wait();
    const CaseRecord &record = table.record();
    CHECK(record.whole && record.played == 0 && record.suggestions == 0);
    // The board from above, and into the kitchen: its door is two squares from where Mrs. White starts.
    table.click(110, 440);
    table.clickSquare(9, 3);
    table.clickSquare(9, 2);
    table.clickSquare(9, 0);
    table.wait();
    CHECK(table.play->game().place(kWhite).room == 3 && record.played == 0);
    // Whoever the suggestion names, nothing is told until it's answered.
    const Accusation answer = table.play->game().solution();
    table.suggest(answer.suspect, answer.weapon);
    CHECK(record.played == 1 && record.suggestions == 0);
    table.wait();
    CHECK(record.suggestions == 1 && record.rooms == 1u << 3 && record.summoned == 0);
    CHECK(record.right == (answer.room == 3) && record.passages == 0);

    // The next turn, by the passage to the study.
    table.click(550, 440);
    CHECK(record.played == 2);
    table.wait();
    CHECK(table.play->game().turn() == kWhite && record.suggestions == 1);
    if (table.play->game().place(kWhite).room == 3) {
        table.clickSquare(24, 0);
        table.wait();
        CHECK(table.play->game().place(kWhite).room == 8 && record.passages == 1u << 3 && record.played == 2);
    } else {
        test::fail("the computer players brought Mrs. White away: another seed is needed");
    }

    // Saved and loaded with the game; one from before there was a record begins part way.
    std::ostringstream out;
    table.play->save(out);
    std::string text = out.str();
    Table loaded(tmp);
    std::istringstream in(text);
    CHECK(!loaded.play->load(in));
    CHECK(loaded.play->seed() == 5 && loaded.record().whole && loaded.record().played == 2 &&
          loaded.record().rooms == 1u << 3 && loaded.record().passages == 1u << 3);
    std::ostringstream line;
    record.save(line);
    const size_t at = text.find(line.str());
    CHECK(text.starts_with("play 2\n") && at != std::string::npos);
    std::istringstream damaged(std::string(text).replace(at, line.str().size(), "1 -2\n"));
    CHECK(loaded.play->load(damaged));
    text.replace(at, line.str().size(), "").replace(0, 6, "play 1");
    std::istringstream old(text);
    CHECK(!loaded.play->load(old));
    CHECK(!loaded.record().whole && loaded.record().played == 0 && loaded.play->game().place(kWhite).room == 8);
}

void testRecordText(const std::filesystem::path & /*tmp*/) {
    CaseRecord record;
    record.played = 7;
    record.right = 1;
    record.touched = {3, 2600};
    std::stringstream text;
    record.save(text);
    CaseRecord read;
    CHECK(read.load(text) && read.played == 7 && read.right == 1 && read.touched == record.touched);
    for (const char *bad : {"", "1 0 0 0", "1 -1 0 0 0 0 0 0 0", "1 0 0 0 0 0 512 0 0", "1 0 0 0 0 0 0 0 99999999",
                            "1 0 0 0 0 0 0 0 2 5"}) {
        std::istringstream in(bad);
        CHECK(!read.load(in) && read.played == 7);
    }
}

void testJournal(const std::filesystem::path &tmp) {
    const std::filesystem::path file = tmp / "saves" / "cases.txt";
    CaseJournal journal(file);
    CHECK(!journal.has(11) && !journal.isLatest(11, 0));
    CHECK(!std::filesystem::exists(file));
    CHECK(!journal.note(11, 0) && !journal.note(4000000000u, 3) && !journal.note(11, 4));
    // An earlier save of it written over doesn't take it back.
    CHECK(!journal.note(11, 2));
    const CaseJournal again(file);
    CHECK(again.has(11) && again.isLatest(11, 4) && !again.isLatest(11, 2) && again.isLatest(4000000000u, 3));
    // Somewhere it can't be written.
    test::writeFile(tmp / "file", {'x'});
    CHECK(CaseJournal(tmp / "file" / "cases.txt").note(1, 1));
}

void testPlayFiles(const std::filesystem::path &tmp) {
    const auto classic = tmp / "Data" / "Classic";
    const std::string level = "the mansion";
    const std::string sentence = "The files of its mansion aren't a known release's.";
    test::writeFile(classic / "Levels" / "clue.lvl", Bytes(level.begin(), level.end()));
    const std::vector<PlayFiles> known = playFiles(tmp, Language::kUS);
    CHECK(known.size() == 1 && known[0].count == 1);
    const std::vector<PlayRelease> releases = {{"known", {known[0].digest}}};
    const auto altered = [&] { return alteredPlayFiles(playFiles(tmp, Language::kUS), releases); };
    test::writeFile(classic / "UI" / "small.res", {1, 2, 3});
    CHECK(altered().empty());
    // The one beside Clue.exe is read first.
    test::writeFile(tmp / "clue.lvl", {'x'});
    CHECK(altered() == Ids{sentence});
    std::filesystem::remove(tmp / "clue.lvl");
    CHECK(altered().empty());
    std::filesystem::remove(classic / "Levels" / "clue.lvl");
    CHECK(altered() == Ids{sentence});

    const MetaEngine &engine = *findEngine("clue");
    GameTarget target;
    target.engineId = "clue";
    target.path = tmp;
    for (const char *id : {"clue", "clue-uk"}) {
        target.gameId = id;
        CHECK(engine.fairPlayProblems(target) == Ids{sentence});
        CHECK(engine.gameplayCapabilities(id).achievementFacts == progressFacts());
    }
}

const test::Suite kSuite("clue.unit.progress", {{"facts", testFacts},
                                                {"wins", testWins},
                                                {"record", testRecord},
                                                {"record as text", testRecordText},
                                                {"journal", testJournal},
                                                {"play files", testPlayFiles}});

} // namespace
