// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Clue commands for its achievements: the file fair play checks, and cases played through by
// clicking the board and the game's own windows, to see that every achievement can be earned.

#include "common/achievements.h"
#include "common/headless_system.h"
#include "devtools/tool.h"
#include "engines/achievement_sets.h"
#include "engines/clue/formats/level.h"
#include "engines/clue/formats/resi.h"
#include "engines/clue/game/mansion.h"
#include "engines/clue/game/play.h"
#include "engines/clue/game_data.h"
#include "engines/clue/play_files.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::clue {

namespace {

bool isUk(int argc, char **argv) {
    return argc > 3 && std::string(argv[3]) == "-uk";
}

int cmdPlayFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool clue play-files <game folder> [-uk]\n");
        return 2;
    }
    const std::vector<PlayFiles> files = playFiles(argv[2], isUk(argc, argv) ? Language::kUK : Language::kUS);
    for (const PlayFiles &f : files)
        std::printf("%-8s %zu files  %s\n", f.what.c_str(), f.count, f.digest.c_str());
    const PlayRelease *release = playRelease(files, playReleases());
    std::printf("release: %s\n", release ? release->name.c_str() : "not a known one");
    return 0;
}

// How a case is played by someone who knows the answer all along.
struct Case {
    const char *title;
    int suspect;
    int opponents;
    int level;
    bool noDieRoll = false;
    // The whole house gone through before the accusation, or the accusation at once.
    bool thorough = false;
    // Dealt until the player's own suspect is the murderer.
    bool guilty = false;
};

constexpr Case kCases[] = {
    {"the whole house, as Miss Scarlet, against two novices", 0, 2, ComputerPlayer::kNovice, false, true},
    {"as Colonel Mustard, against five experts", 1, 5, ComputerPlayer::kExpert},
    {"without the die, as Mrs. White, against two normal players", 2, 2, ComputerPlayer::kNormal, true},
    {"as Mr. Green, who did it", 3, 2, ComputerPlayer::kNovice, false, false, true},
    {"as Mrs. Peacock", 4, 2, ComputerPlayer::kNovice},
    {"as Professor Plum", 5, 2, ComputerPlayer::kNovice},
};

// The parts of the screen clicked (docs/engines/clue/systems/screen.md): the bar's board button and actions, and
// the board from above.
constexpr int kBarY = 440;
constexpr int kBoardButtonX = 110;
constexpr int kActionX[] = {550, 586, 620};
constexpr int kMapSquare = 13;
constexpr int kMapColumn9X = 216;
constexpr int kMapRow9Y = 20;

class Person {
public:
    Person(Play &play, const Mansion &mansion, const Case &plan) : _play(play), _mansion(mansion), _plan(plan) {}

    // Does the next thing there is to do, if any.
    void act() {
        const Game &game = _play.game();
        if (const DialogView *window = _play.window()) {
            answer(*window);
            return;
        }
        // It can be saved only while a person is to act.
        if (!_play.canSave())
            return;
        if (!_board) {
            click(kBoardButtonX, kBarY);
            _board = true;
        } else if (_plan.thorough && !touch()) {
            return;
        } else if (done() && game.canAccuse()) {
            _accusing = true;
            click(kActionX[2], kBarY);
        } else if (game.canSuggest()) {
            _accusing = false;
            click(kActionX[1], kBarY);
        } else if (game.canTakePassage() && wantsPassage()) {
            clickSquare(game.board().roomSquares(game.board().passage(here().room)).front());
        } else if (game.canRoll() || !game.canMove() || !move()) {
            click(kActionX[0], kBarY);
        }
    }

private:
    const Place &here() const { return _play.game().place(_plan.suspect); }
    const CaseRecord &record() const { return _play.progress().record; }

    bool done() const {
        return !_plan.thorough || (record().rooms == (1u << kRoomCount) - 1 && record().bluffs && record().right &&
                                   record().summoned && *progressFact(_play.progress(), "case.passages") == 2);
    }

    bool wantsPassage() const {
        const int to = _play.game().board().passage(here().room);
        return !(record().passages >> here().room & 1 || record().passages >> to & 1) || !(record().rooms >> to & 1);
    }

    // Clicks one of the room's things not tried yet; whether there's none left.
    bool touch() {
        if (!here().inRoom())
            return true;
        for (size_t i = 0; i < _mansion.items().size(); ++i) {
            const Mansion::Item &item = _mansion.items()[i];
            const bool reacts = std::any_of(item.object->states.begin(), item.object->states.end(),
                                            [](const ObjectDef::State &s) { return s.id >= 20 && s.id <= 22; });
            const Square square = Board::squareAt(item.worldX, item.worldY);
            if (!reacts || _play.game().board().roomAt(square) != here().room || !_tried.insert(i).second)
                continue;
            const auto onMap = [](int first, int world) {
                return first + (world - Board::kGridOrigin - 9 * Board::kSquareSize) * kMapSquare / Board::kSquareSize;
            };
            click(onMap(kMapColumn9X, item.box.x + item.box.sizeX / 2),
                  onMap(kMapRow9Y, item.box.y + item.box.sizeY / 2));
            return false;
        }
        return true;
    }

    // Walks towards a room not suggested in yet; false if there's nowhere to go.
    bool move() {
        const Game &game = _play.game();
        const std::vector<std::vector<Place>> ways = game.destinations();
        if (ways.empty())
            return false;
        const auto best = std::min_element(ways.begin(), ways.end(), [&](const auto &a, const auto &b) {
            return distance(a.back()) < distance(b.back());
        });
        const std::vector<Place> way = *best;
        for (const Place &place : way)
            clickSquare(place.inRoom() ? game.board().roomSquares(place.room).front() : place.square);
        // Short of the moves there are, the walk waits for its last square again.
        if (_play.canSave() && game.canMove() && !way.back().inRoom())
            clickSquare(way.back().square);
        return true;
    }

    // The steps to the nearest room wanted, as the board alone has it.
    int distance(const Place &from) const {
        const auto wanted = [&](const Place &p) {
            return p.inRoom() && p.room != here().room && !(record().rooms >> p.room & 1);
        };
        std::map<std::pair<Square, int>, int> steps{{{from.square, from.room}, 0}};
        std::deque<Place> queue{from};
        while (!queue.empty()) {
            const Place place = queue.front();
            queue.pop_front();
            const int far = steps.at({place.square, place.room});
            if (wanted(place))
                return far;
            for (const Place &next : _play.game().board().neighbours(place))
                if (steps.try_emplace({next.square, next.room}, far + 1).second)
                    queue.push_back(next);
        }
        return 1000;
    }

    // Clicks one of the open window's buttons.
    void answer(const DialogView &window) {
        const Accusation &answer = _play.game().solution();
        Accusation choice = answer;
        if (!_accusing && !record().bluffs) {
            // Two of the player's own cards, if they go together.
            const std::vector<int> &hand = _play.game().seat(_plan.suspect).hand;
            for (int card : hand) {
                if (card < kSuspectCount)
                    choice.suspect = card;
                else if (card < kSuspectCount + kWeaponCount)
                    choice.weapon = card - kSuspectCount;
            }
        }
        // The choices' pages and their buttons, then Suggest or Accuse; a card to show; and OK.
        for (int id : {2 + choice.suspect, 10 + choice.weapon, 18 + choice.room, 27, 33, 12, 13, 10001})
            if (window.visible(id) && window.rect(id).w > 0) {
                const UiRect r = window.rect(id);
                click(r.x + r.w / 2, r.y + r.h / 2);
                return;
            }
    }

    void clickSquare(const Square &square) {
        click(kMapColumn9X + (square.x - 9) * kMapSquare + kMapSquare / 2,
              kMapRow9Y + (square.y - 9) * kMapSquare + kMapSquare / 2);
    }

    void click(int x, int y) {
        Event event;
        event.button = MouseButton::kLeft;
        event.mouseX = x;
        event.mouseY = y;
        event.clicks = 1;
        for (EventType type : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
            event.type = type;
            _play.handleEvent(event);
        }
    }

    Play &_play;
    const Mansion &_mansion;
    const Case &_plan;
    bool _board = false;
    bool _accusing = false;
    std::set<size_t> _tried;
};

// The game, loaded once for every case.
struct Loaded {
    GameData data;
    Resi resi;
    Level level;
    Mansion mansion;

    Error load(const std::filesystem::path &dir, Language language) {
        if (Error err = data.open(dir, language))
            return err;
        std::vector<uint8_t> bytes;
        const std::filesystem::path *dialogs = data.find("dialogInfo.res");
        if (!dialogs || !readFile(*dialogs, bytes))
            return Error::fail("no dialogInfo.res");
        if (Error err = parseResi(bytes, resi))
            return err;
        const std::filesystem::path *file = data.find("clue.lvl");
        if (!file)
            return Error::fail("no clue.lvl");
        DataDrive drive;
        if (Error err = drive.open(*file))
            return err;
        if (Error err = parseLevel(drive, level))
            return err;
        return mansion.build(data, level);
    }
};

// Plays the case dealt from `seed` to its end, and returns whether it was won.
bool playCase(Loaded &game, const Fonts &fonts, const Case &plan, uint32_t seed, achievements::Session &session) {
    HeadlessSystem sys;
    Surface screen;
    screen.create(640, 480, PixelFormat::kRGBA32);
    Play play(sys, screen, game.data, nullptr, game.resi, fonts, game.mansion, game.level);
    PlayLook look;
    look.suggestMovies = look.walkAnimations = false;
    play.setLook(look);
    std::array<Player, kSuspectCount> players;
    players[size_t(plan.suspect)].kind = Player::kHuman;
    for (int k = 1; k <= plan.opponents; ++k)
        players[size_t((plan.suspect + k) % kSuspectCount)] = {Player::kComputer, "", plan.level};
    if (play.start(players, plan.noDieRoll, seed) || (plan.guilty && play.game().solution().suspect != plan.suspect))
        return false;

    session.interrupt();
    Person person(play, game.mansion, plan);
    // Longer than any case: the computer players find the answer sooner.
    constexpr int kMostSteps = 400000;
    for (int step = 0; step < kMostSteps && !play.finished(); ++step) {
        sys.delayMillis(100);
        play.update(sys.getMillis());
        person.act();
        session.tick([&](const std::string &name) { return progressFact(play.progress(), name); });
    }
    return play.game().winner() == plan.suspect;
}

int cmdProgress(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool clue progress <game folder> [-uk]\n");
        return 2;
    }
    const std::string id = isUk(argc, argv) ? "clue-uk" : "clue";
    Loaded game;
    if (Error err = game.load(argv[2], isUk(argc, argv) ? Language::kUK : Language::kUS)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const Fonts fonts(game.data, game.resi);
    achievements::AchievementSet set;
    if (Error err = builtInAchievements("clue", id, set)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::set<std::string> earned;
    achievements::UnlockStore store;
    achievements::Session session(
        "clue/" + id, std::move(set), achievements::Play::kFair, store,
        [&](const achievements::Event &event) {
            if (event.achievement && earned.insert(event.achievement->id).second)
                std::printf("  earned: %s (%s)\n", event.achievement->title.c_str(), event.achievement->id.c_str());
        },
        [] { return 1; });
    for (const Case &plan : kCases) {
        std::printf("%s\n", plan.title);
        // The computer players can be first, and not every case brings the player to a room.
        constexpr uint32_t kMostDeals = 60;
        uint32_t seed = 1;
        while (seed <= kMostDeals && !playCase(game, fonts, plan, seed, session))
            ++seed;
        std::printf("  %s\n", seed <= kMostDeals ? ("won, deal " + std::to_string(seed)).c_str() : "never won");
    }
    for (const achievements::Achievement &achievement : session.set().achievements)
        if (!earned.count(achievement.id))
            std::printf("not earned: %s\n", achievement.id.c_str());
    std::printf("%zu cases, achievements: %zu of %zu\n", std::size(kCases), earned.size(),
                session.set().achievements.size());
    return 0;
}

const reluva::tool::Commands kCommands(
    "clue", {
                {"play-files", "<game folder> [-uk]", "the file fair play checks, and the release it is", cmdPlayFiles},
                {"progress", "<game folder> [-uk]",
                 "a few cases played on the board and in the game's own windows, by someone who knows the answer, and "
                 "the achievements each earns",
                 cmdProgress},
            });

} // namespace

} // namespace reluva::clue
