// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive as it's played: its keys, and its stages one after another,
// in an install made up here.

#include "common/headless_system.h"
#include "engines/testdrive/game/driving_keys.h"
#include "engines/testdrive/game/journey.h"
#include "engines/testdrive/game_data.h"
#include "tests/engines/testdrive/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::testdrive;

namespace {

void testDirections() {
    DrivingKeys keys;
    CHECK(keys.controls().direction == 0 && !keys.controls().button);
    const auto together = [](std::initializer_list<uint32_t> held) {
        DrivingKeys all;
        for (const uint32_t key : held)
            all.press(key);
        return all.controls().direction;
    };
    CHECK(together({key::kUp}) == 1 && together({key::kUp, key::kRight}) == 2 && together({key::kRight}) == 3);
    CHECK(together({key::kDown, key::kRight}) == 4 && together({key::kDown}) == 5);
    CHECK(together({key::kDown, key::kLeft}) == 6 && together({key::kLeft}) == 7);
    CHECK(together({key::kUp, key::kLeft}) == 8 && together({key::kLeft, key::kRight, key::kUp}) == 1);
    CHECK(together({key::kHome}) == 8 && together({key::kPageUp}) == 2 && together({key::kPageDown}) == 4);
    CHECK(together({key::kEnd}) == 6 && together({key::kKp0 + 9}) == 2 && together({key::kKp0 + 5}) == 0);
    // It counts while it's held, and once if it wasn't at any step.
    keys.press(key::kUp);
    keys.endStep();
    CHECK(keys.controls().direction == 1);
    keys.release(key::kUp);
    CHECK(keys.controls().direction == 1);
    keys.endStep();
    CHECK(keys.controls().direction == 0);
    keys.press(key::kDown);
    keys.releaseAll();
    CHECK(keys.controls().direction == 0);
}

void testOtherKeys() {
    DrivingKeys keys;
    const auto typed = [&](uint32_t key) {
        keys.press(key);
        const Controls controls = keys.controls();
        keys.endStep();
        return controls;
    };
    // A gear key counts for one step, and for that one the throttle doesn't.
    keys.press(key::kUp);
    CHECK(typed('z').direction == 5);
    CHECK(keys.controls().direction == 1 && !keys.controls().button);
    keys.releaseAll();
    CHECK(typed('a').button && typed('a').direction == 1 && typed('a').strayKey == 0);
    for (const auto &[key, direction] :
         {std::pair('8', 1), {'9', 2}, {'6', 3}, {'3', 4}, {'2', 5}, {'1', 6}, {'4', 7}, {'7', 8}, {'5', 0}})
        CHECK(typed(uint32_t(key)).direction == direction && typed(uint32_t(key)).button);
    CHECK(typed('d').showLever && typed('o').switchLever && !typed('o').showLever && typed(key::kEscape).leave);
    // What does nothing goes on as DOS has it, by where it is on the keyboard.
    CHECK(typed('q').strayKey == 0x1071 && typed(key::kReturn).strayKey == 0x1c0d);
    CHECK(typed(key::kSpace).strayKey == 0x3920 && typed('/').strayKey == 0x352f && typed('-').strayKey == 0x0c2d);
    CHECK(typed(key::kF1).strayKey == 0 && typed(key::kKpEnter).strayKey == 0);
    CHECK(DrivingKeys::isTyped('q') && DrivingKeys::isTyped(key::kKpEnter) && !DrivingKeys::isTyped(key::kF1));
    CHECK(!DrivingKeys::isTyped(key::kUp) && !DrivingKeys::isTyped(key::kKp0) && !DrivingKeys::isTyped(key::kLShift));
}

/** Asks what to do each time a picture is shown; closes the game after more of them than any test needs. */
class PlayingSystem : public HeadlessSystem {
public:
    using Player = std::function<void(PlayingSystem &)>;
    explicit PlayingSystem(Player player) : _player(std::move(player)) {}

    void updateScreen(const Surface &screen) override {
        constexpr int kMost = 20000;
        HeadlessSystem::updateScreen(screen);
        last = screen.pixels;
        if (frames() > kMost)
            _events.push_back({EventType::kQuit});
        _player(*this);
    }
    bool pollEvent(Event &event) override {
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }
    void add(EventType type, uint32_t key = 0) {
        Event event{type};
        event.key = key;
        _events.push_back(event);
    }
    void type(uint32_t key) {
        add(EventType::kKeyDown, key);
        add(EventType::kKeyUp, key);
    }

    std::vector<uint8_t> last;

private:
    Player _player;
    std::deque<Event> _events;
};

/** Whether it's time for the next gear up. */
bool wantsGear(const DrivingState &state) {
    constexpr int kHighRevs = 6000;
    return state.outcome == Outcome::kDriving && !state.leverMoving && (state.gear == 0 || state.revs > kHighRevs);
}

/** The made-up install, but its roads all straight, or with a bend. */
GameData makeGame(const std::filesystem::path &dir, bool hasBend) {
    GameData data;
    test::makeTestDrive(dir);
    CHECK(!data.open(dir));
    data.program.roadKinds[0] = {};
    data.program.roadKinds[1] = {.curve = 40};
    for (auto &road : data.program.roads) {
        road.assign(130, 0);
        if (hasBend)
            std::fill(road.begin() + 60, road.end() - 41, uint8_t(1));
    }
    return data;
}

void testStages(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp, false);
    for (const size_t car : {size_t(0), size_t(1)}) {
        const Journey *journey = nullptr;
        int stopped = 0;
        int stages = 0;
        int place = 0;
        PlayingSystem system([&](PlayingSystem &player) {
            const DrivingState &state = journey->state();
            stages += state.place < place || place == 0 ? 1 : 0;
            place = state.place;
            const bool isStopped = state.outcome == Outcome::kRoadEnd && state.speed == 0;
            stopped = isStopped ? stopped + 1 : 0;
            if (player.frames() == 1)
                player.add(EventType::kKeyDown, key::kUp);
            if (wantsGear(state))
                player.type('a');
            // At the dealership, whose picture and whose note each wait for a key other than a direction.
            if (stopped == 10 || stopped == 30)
                player.type(key::kReturn);
            else if (stopped > 1)
                player.type(key::kUp);
        });
        Journey game(system, data, car);
        journey = &game;
        CHECK(!game.run());
        CHECK(stages == int(Program::kStages) && stopped >= 30 && stopped < 40);
        CHECK(system.width() == 320 && system.height() == 200 && !system.cursorVisible());
        // 12.5 pictures a second.
        CHECK(std::abs(int(system.getMillis()) - system.frames() * 80) < 1000);
    }
}

void testWrecks(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp, true);
    const Journey *journey = nullptr;
    int wrecks = 0;
    int shownWrecked = 0;
    PlayingSystem system([&](PlayingSystem &player) {
        const DrivingState &state = journey->state();
        const bool isWrecked = state.outcome == Outcome::kWrecked;
        wrecks += isWrecked && shownWrecked == 0 ? 1 : 0;
        shownWrecked = isWrecked ? shownWrecked + 1 : 0;
        if (player.frames() == 1)
            player.add(EventType::kKeyDown, key::kUp);
        if (wantsGear(state))
            player.type('a');
        // P is as good as any key here, and doesn't pause the next car.
        if (shownWrecked == 20)
            player.type('p');
    });
    Journey game(system, data, 1);
    journey = &game;
    CHECK(!game.run());
    CHECK(wrecks == 5 && shownWrecked >= 20 && game.state().carsLeft == 0);
}

void testPause(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp, false);
    const Journey *journey = nullptr;
    unsigned ticksAt = 0;
    std::vector<uint8_t> pausedAt;
    PlayingSystem system([&](PlayingSystem &player) {
        switch (player.frames()) {
        case 10:
            player.type('p');
            break;
        case 12:
            ticksAt = journey->state().ticks;
            pausedAt = player.last;
            break;
        case 50:
            CHECK(journey->state().ticks == ticksAt && player.last == pausedAt);
            // It ends the pause, and does nothing else.
            player.type(key::kEscape);
            break;
        case 60:
            CHECK(journey->state().ticks > ticksAt);
            player.add(EventType::kKeyDown, key::kUp);
            break;
        case 70:
            CHECK(journey->state().revs > 800);
            player.add(EventType::kFocusLost);
            break;
        case 80:
            player.type(key::kEscape);
            break;
        default:
            break;
        }
    });
    Journey game(system, data, 0);
    journey = &game;
    CHECK(!game.run());
    CHECK(game.state().outcome == Outcome::kLeft && system.frames() < 84);
}

// What it draws is told from what it has: a file without one of the shapes says so.
void testNoPicture(const std::filesystem::path &tmp) {
    GameData data = makeGame(tmp, false);
    for (auto &pictures : data.pictures)
        if (pictures.file == "XROADB.PES")
            pictures.shapes.pop_back();
    PlayingSystem system([](PlayingSystem &) {});
    CHECK(Journey(system, data, 0).run().message == "XROADB.PES has no picture \"sd4m\"");
}

} // namespace

static const test::Suite kSuite("testdrive.unit.playing",
                                {{"directions", [](const std::filesystem::path &) { testDirections(); }},
                                 {"other keys", [](const std::filesystem::path &) { testOtherKeys(); }},
                                 {"stages", [](const std::filesystem::path &tmp) { testStages(tmp); }},
                                 {"wrecks", [](const std::filesystem::path &tmp) { testWrecks(tmp); }},
                                 {"pause", [](const std::filesystem::path &tmp) { testPause(tmp); }},
                                 {"no picture", [](const std::filesystem::path &tmp) { testNoPicture(tmp); }}});
