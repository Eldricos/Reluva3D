// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive's screens, and the ways between them, in an install made up
// here (tests/engines/testdrive/install.h). That each picture is the
// original's, and when, is checked with its program (tools/testdrive-re/).

#include "common/headless_system.h"
#include "common/stream.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/game.h"
#include "engines/testdrive/game/name_entry.h"
#include "engines/testdrive/game_data.h"
#include "tests/engines/testdrive/install.h"
#include "tests/support/test.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <initializer_list>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::testdrive;

namespace {

constexpr uint64_t kTickMillis = 10;

/** Presses keys at their times, or by letters while a name is typed, and then closes the window. */
class KeysSystem : public HeadlessSystem {
public:
    using Key = std::pair<uint64_t, uint32_t>;
    KeysSystem(std::initializer_list<Key> keys, uint64_t until) : _keys(keys), _until(until) {}

    uint64_t tick() const { return getMillis() / kTickMillis; }
    bool isTyping() const { return _isTyping; }
    void setTextInput(bool on) override { _isTyping = on; }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        last = screen.pixels;
    }
    bool pollEvent(Event &event) override {
        if (tick() >= _until) {
            event = Event{EventType::kQuit};
            return true;
        }
        if (_keys.empty() || _keys.front().first > tick())
            return false;
        event = Event{EventType::kKeyDown};
        event.key = _keys.front().second;
        // A keyboard's events for a letter are both.
        if (_isTyping && !_isLetterPressed && event.key >= key::kSpace && event.key < key::kDelete) {
            _isLetterPressed = true;
            return true;
        }
        if (_isLetterPressed) {
            event.type = EventType::kTextInput;
            event.text[0] = char(event.key);
            _isLetterPressed = false;
        }
        _keys.pop_front();
        return true;
    }

    std::vector<uint8_t> last; ///< The picture shown.

private:
    std::deque<Key> _keys;
    uint64_t _until;
    bool _isTyping = false;
    bool _isLetterPressed = false;
};

GameData makeGame(const std::filesystem::path &dir) {
    GameData data;
    test::makeTestDrive(dir);
    CHECK(!data.open(dir));
    return data;
}

void testWaits(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp);
    KeysSystem system({{5, 'x'}, {7, key::kUp}, {30, key::kF1}, {31, key::kReturn}, {200, 0x20}}, 1000);
    Display display(system, data);
    CHECK(!display.open() && system.width() == 320 && !system.cursorVisible());
    // The next key, or none by the end of the wait.
    display.startWait(4);
    CHECK(display.waitForKey() == doskey::kNone && system.tick() == 4);
    display.startWait(4);
    CHECK(display.waitForKey() == 'x' && system.tick() == 5);
    // One typed during another wait is kept, but only the last.
    display.pause(30);
    CHECK(system.tick() == 35 && display.waitForKey() == doskey::kEnter);
    display.startWait(0);
    CHECK(display.waitForKey() == doskey::kNone);
    CHECK(display.waitForAnyKey() == ' ' && system.tick() == 200);
    // The picture's shown when it changes, and now and then if it doesn't.
    const int before = system.frames();
    display.pause(50);
    CHECK(system.frames() == before + 2);
    display.screen().fill(1);
    display.pause(1);
    CHECK(system.frames() == before + 3);
    // Once the game's closed nothing takes any time.
    CHECK(display.waitForAnyKey() == doskey::kClosed && display.isClosed() && system.tick() == 1000);
    display.pause(100);
    CHECK(display.waitForKey() == doskey::kClosed && system.tick() == 1000);
}

void testDroppedKeys(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp);
    KeysSystem system({{1, 'x'}, {10, 'a'}, {10, 'b'}, {10, key::kLeft}}, 100);
    Display display(system, data);
    CHECK(!display.open());
    display.pause(5);
    display.dropKeys();
    CHECK(display.waitForKey() == doskey::kNone);
    // None is lost while a name's typed, and a letter's counted once.
    display.setTyping(true);
    CHECK(system.isTyping());
    display.pause(5);
    CHECK(display.waitForKey() == 'a' && display.waitForKey() == 'b' && display.waitForKey() == doskey::kLeft);
    CHECK(display.waitForKey() == doskey::kNone);
}

void testShape(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp);
    const auto shape = [&](const std::map<std::string, std::string> &settings) {
        HeadlessSystem system;
        CHECK(!Display(system, data, {}, settings).open());
        return system.screenShape();
    };
    CHECK(shape({}) == std::pair(4, 3) && shape({{kPictureShape, ""}}) == std::pair(4, 3));
    CHECK(shape({{kPictureShape, kSquarePixels}}) == std::pair(0, 0));
}

// Ctrl+P stops everything until a key, which does nothing else.
void testPause(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp);
    class PausingSystem : public HeadlessSystem {
        bool pollEvent(Event &event) override {
            const uint64_t tick = getMillis() / kTickMillis;
            if (_next == 2 || tick < (_next == 0 ? 5 : 50))
                return false;
            event = Event{EventType::kKeyDown};
            event.key = _next == 0 ? 'p' : 'q';
            event.mods = _next == 0 ? keymod::kCtrl : 0;
            _next++;
            return true;
        }
        int _next = 0;
    };
    PausingSystem system;
    Display display(system, data);
    CHECK(!display.open());
    display.startWait(20);
    CHECK(display.waitForKey() == doskey::kNone && system.getMillis() == 50 * kTickMillis);
}

void testName() {
    const auto typed = [](std::initializer_list<DosKey> keys) {
        NameEntry name;
        for (const DosKey key : keys)
            name.type(key);
        return name.text().substr(0, name.text().find_last_not_of(' ') + 1);
    };
    CHECK(typed({'A', ' ', 'b', '{', 0x3b00, doskey::kUp}) == "A b");
    CHECK(typed({'a', 'b', doskey::kLeft, doskey::kLeft, doskey::kLeft, 'c'}) == "cb");
    CHECK(typed({'a', 'b', 'c', doskey::kBackspace, doskey::kBackspace, 'd'}) == "ad");
    CHECK(typed({'a', 'b', 'c', doskey::kLeft, doskey::kLeft, doskey::kDelete}) == "ac");
    CHECK(typed({doskey::kBackspace, doskey::kRight, 'a'}) == " a");
    // A letter put in takes the place of the one it's put before, and the next is there twice.
    CHECK(typed({'a', 'b', 'c', 'd', doskey::kLeft, doskey::kLeft, doskey::kLeft, doskey::kInsert, 'x'}) == "axccd");

    NameEntry name;
    for (int i = 0; i < 20; ++i)
        name.type(DosKey('a' + i));
    CHECK(name.text() == "abcdefghijklmnt" && name.cursor() == 14);
    name.type(doskey::kInsert);
    name.type('z');
    CHECK(name.isInserting() && name.text() == "abcdefghijklmnz" && name.text().size() == NameEntry::kLetters);
}

void testPoints() {
    CHECK(Game::pointsFor(0, 0) == 40000 + 100 + 98 * 12);
    CHECK(Game::pointsFor(0, 98) == 40100 && Game::pointsFor(1, 134) == 50100);
    CHECK(Game::pointsFor(4, 153 + 5) == 80040 && Game::pointsFor(3, 123 + 100) == 7000000 / 1200);
}

/** Ends each stage as it's told, and keeps what it was asked for. */
class TestDriver : public StageDriver {
public:
    explicit TestDriver(std::initializer_list<StageEnd> ends) : _ends(ends) {}

    Error drive(const StageStart &start, StageEnd &end) override {
        starts.push_back(start);
        if (_ends.empty())
            return Error::fail("no more stages");
        end = _ends.front();
        _ends.pop_front();
        return Error::success();
    }

    std::vector<StageStart> starts;

private:
    std::deque<StageEnd> _ends;
};

constexpr int kSteps = 100 * 12;   // of a stage of 100 seconds
constexpr int kStretches = kSteps; // at 90 miles an hour
constexpr StageEnd kDone = {StageEnd::Way::kDone, kStretches, kSteps, 4};
constexpr StageEnd kLeft = {StageEnd::Way::kLeft, 0, 0, 5};
constexpr StageEnd kGameOver = {StageEnd::Way::kGameOver, 0, 0, 0};

/** The game played by keys, up to a tick, with its stages ending as they're told to. */
struct Played {
    Played(const GameData &data, const std::filesystem::path &saves, std::initializer_list<KeysSystem::Key> keys,
           uint64_t until, std::initializer_list<StageEnd> ends)
        : system(keys, until), display(system, data), driver(ends), game(display, data, driver, saves),
          error(game.run()) {}

    KeysSystem system;
    Display display;
    TestDriver driver;
    Game game;
    Error error;
};

// Left alone, it shows the intro, the scores, the credits, some cars and the
// last stage, and all of that again.
void testLeftAlone(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp / "install");
    const Played played(data, tmp / "saves", {}, 40000, {kLeft, kLeft, kLeft, kLeft, kLeft, kLeft});
    CHECK(!played.error && played.driver.starts.size() > 2);
    for (const StageStart &start : played.driver.starts)
        CHECK(start.isDemonstration && start.stage == Program::kStages - 1 && start.carsLeft == 5);
    CHECK(!std::filesystem::exists(tmp / "saves" / "SCORES"));
}

// A key and a car, and on through the stages to a name in the table, which
// the install's own scores were in and never change.
void testPlayed(const std::filesystem::path &tmp) {
    test::makeTestDrive(tmp / "install");
    const std::vector<uint8_t> installed = writeScores({{"BEFORE", "alpha", 1000}});
    CHECK(writeFile(tmp / "install" / "SCORES", installed));
    GameData data;
    CHECK(!data.open(tmp / "install"));
    const Played played(data, tmp / "saves",
                        {{10, key::kSpace},
                         {500, key::kUp},
                         {1000, key::kReturn},
                         {10000, key::kSpace},
                         {14000, key::kSpace},
                         {14500, 'M'},
                         {14500, 'e'},
                         {14501, key::kReturn},
                         {15000, key::kEscape},
                         {15100, 'Y'}},
                        90000, {kDone, kDone, kGameOver});
    CHECK(!played.error && !played.display.isClosed() && played.system.tick() == 15100);
    const std::vector<StageStart> &starts = played.driver.starts;
    CHECK(starts.size() == 3 && starts[0].carsLeft == 5 && starts[1].carsLeft == 6 && starts[2].stage == 2);
    for (const StageStart &start : starts)
        CHECK(start.car == 1 && !start.isDemonstration);
    const int points = Game::pointsFor(0, 100) + Game::pointsFor(1, 100);
    std::vector<uint8_t> bytes;
    CHECK(readFile(tmp / "saves" / "SCORES", bytes));
    const std::vector<Score> scores = readScores(bytes);
    CHECK(scores.size() == kMostScores && scores[0].driver == "Me" && scores[0].car == "beta");
    CHECK(scores[0].points == points && scores[1].driver == "BEFORE" && scores[1].points == 1000);
    CHECK(readFile(tmp / "install" / "SCORES", bytes) && bytes == installed);

    // The next time it's those that are gone on from.
    const Played again(data, tmp / "saves", {}, 100, {});
    CHECK(again.game.scores().size() == kMostScores && again.game.scores()[0].driver == "Me");
}

// Too slow is as good as no cars left, and with no points there's no name to ask for.
void testTooSlow(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp / "install");
    const StageEnd slow = {StageEnd::Way::kDone, 49 * 1000 / 90, 1000, 5};
    const Played played(data, "", {{10, key::kReturn}, {1000, key::kReturn}, {9000, key::kSpace}}, 9500, {slow});
    CHECK(played.driver.starts.size() == 1 && played.display.isClosed());
    // Closed while its name was asked for, a score is kept with none.
    CHECK(played.game.scores().size() == 1 && played.game.scores()[0].driver.empty());
    CHECK(played.game.scores()[0].points == Game::pointsFor(0, 1000 / 12));
}

// A drive that's left leads back to the intro, where Esc and any key but Y
// lead back too; then the same car can be had again, or another.
void testLeft(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp);
    const Played played(data, "",
                        {{10, key::kSpace},
                         {500, key::kDown},
                         {1000, key::kReturn},
                         {3000, key::kEscape},
                         {3100, 'n'},
                         {3200, key::kSpace},
                         {3300, key::kReturn},
                         {4000, key::kSpace},
                         {4100, key::kDown},
                         {4200, key::kReturn},
                         {4500, key::kReturn}},
                        6000, {kLeft, kLeft, kLeft});
    CHECK(!played.error && played.driver.starts.size() == 3);
    if (played.driver.starts.size() != 3)
        return;
    CHECK(played.driver.starts[0].car == 1 && played.driver.starts[1].car == 1 && played.driver.starts[2].car == 0);
}

// The gas station has the car whose page was seen last, though Esc left it
// and the same car as before was driven.
void testOtherCarAtStation(const std::filesystem::path &tmp) {
    GameData data = makeGame(tmp);
    for (auto &pictures : data.pictures)
        if (pictures.file == "BETASB.PES")
            for (Shape &shape : pictures.shapes)
                if (shape.name == "gcar")
                    std::ranges::fill(shape.pixels, uint8_t(9));
    const auto station = [&](std::initializer_list<KeysSystem::Key> keys, std::initializer_list<StageEnd> ends) {
        const Played played(data, "", keys, 6000, ends);
        CHECK(played.driver.starts.size() == ends.size());
        std::vector<uint8_t> pixels = played.system.last;
        pixels.resize(size_t(Display::kWidth) * 170); // without what's said
        return std::pair(played.driver.starts.back().car, pixels);
    };
    const auto alpha = station({{10, key::kSpace}, {1000, key::kReturn}}, {kDone});
    const auto beta = station({{10, key::kSpace}, {500, key::kUp}, {1000, key::kReturn}}, {kDone});
    const auto mixed = station({{10, key::kSpace},
                                {500, key::kUp},
                                {1000, key::kReturn},
                                {3000, key::kSpace},
                                {3100, key::kDown},
                                {3200, key::kReturn},
                                {3400, key::kEscape},
                                {3500, 'n'},
                                {3600, key::kSpace},
                                {3700, key::kReturn}},
                               {kLeft, kDone});
    CHECK(alpha.first == 0 && beta.first == 1 && alpha.second != beta.second);
    CHECK(mixed.first == 1 && mixed.second == alpha.second);
}

void testNoPicture(const std::filesystem::path &tmp) {
    for (const auto &[file, picture] : {std::pair("ACCOLADE.PES", "bull"),
                                        {"TESTDRV.PES", "wndR"},
                                        {"GAS.PES", "tony"},
                                        {"BETASB.PES", "rrmC"},
                                        {"SLOGO.PES", "beta"}}) {
        GameData data = makeGame(tmp);
        for (auto &pictures : data.pictures)
            if (pictures.file == file)
                std::erase_if(pictures.shapes, [&](const Shape &shape) { return shape.name == picture; });
        const Played played(data, "", {}, 100, {});
        CHECK(played.error.message == std::string(file) + " has no picture \"" + picture + "\"");
    }
}

} // namespace

static const test::Suite kSuite("testdrive.unit.screens",
                                {{"waits", [](const std::filesystem::path &tmp) { testWaits(tmp); }},
                                 {"dropped keys", [](const std::filesystem::path &tmp) { testDroppedKeys(tmp); }},
                                 {"pause", [](const std::filesystem::path &tmp) { testPause(tmp); }},
                                 {"shape", [](const std::filesystem::path &tmp) { testShape(tmp); }},
                                 {"name", [](const std::filesystem::path &) { testName(); }},
                                 {"points", [](const std::filesystem::path &) { testPoints(); }},
                                 {"left alone", [](const std::filesystem::path &tmp) { testLeftAlone(tmp); }},
                                 {"played", [](const std::filesystem::path &tmp) { testPlayed(tmp); }},
                                 {"too slow", [](const std::filesystem::path &tmp) { testTooSlow(tmp); }},
                                 {"left", [](const std::filesystem::path &tmp) { testLeft(tmp); }},
                                 {"another car at the station", testOtherCarAtStation},
                                 {"no picture", [](const std::filesystem::path &tmp) { testNoPicture(tmp); }}});
