// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive's stages as a player drives them: the keys, and how a stage
// ends, in an install made up here.

#include "common/headless_system.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/driving_keys.h"
#include "engines/testdrive/game/game.h"
#include "engines/testdrive/game/player_driver.h"
#include "engines/testdrive/game/player_input.h"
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
#include <tuple>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::testdrive;

namespace {

/** Keys as they go down and up, and what a step's controls are of them. */
struct Keyboard {
    Keyboard() { input.setPlace(PlayerInput::Place::kDriving); }
    void send(EventType type, uint32_t key, bool isRepeat = false) {
        Event event{type};
        event.key = key;
        event.repeat = isRepeat;
        input.take(event);
        Input next;
        while (input.next(next)) {
            isTyped = DrivingKeys::isTyped(next);
            if (next.change == Input::Change::kPressed)
                keys.press(next);
            else if (next.change == Input::Change::kReleased)
                keys.release(next.act);
        }
    }
    void press(uint32_t key) { send(EventType::kKeyDown, key); }
    void repeat(uint32_t key) { send(EventType::kKeyDown, key, true); }
    void release(uint32_t key) { send(EventType::kKeyUp, key); }

    PlayerInput input;
    DrivingKeys keys;
    bool isTyped = false; ///< Whether the last was a key typed.
};

void testDirections() {
    Keyboard board;
    DrivingKeys &keys = board.keys;
    CHECK(keys.controls().direction == 0 && !keys.controls().button);
    const auto together = [](std::initializer_list<uint32_t> held) {
        Keyboard all;
        for (const uint32_t key : held)
            all.press(key);
        return all.keys.controls().direction;
    };
    CHECK(together({key::kUp}) == 1 && together({key::kUp, key::kRight}) == 2 && together({key::kRight}) == 3);
    CHECK(together({key::kDown, key::kRight}) == 4 && together({key::kDown}) == 5);
    CHECK(together({key::kDown, key::kLeft}) == 6 && together({key::kLeft}) == 7);
    CHECK(together({key::kUp, key::kLeft}) == 8 && together({key::kLeft, key::kRight, key::kUp}) == 1);
    CHECK(together({key::kHome}) == 8 && together({key::kPageUp}) == 2 && together({key::kPageDown}) == 4);
    CHECK(together({key::kEnd}) == 6 && together({key::kKp0 + 9}) == 2 && together({key::kKp0 + 5}) == 0);
    // It counts while it's held, and once if it wasn't at any step.
    board.press(key::kUp);
    keys.endStep();
    CHECK(keys.controls().direction == 1);
    board.release(key::kUp);
    CHECK(keys.controls().direction == 1);
    keys.endStep();
    CHECK(keys.controls().direction == 0);
    board.press(key::kDown);
    keys.releaseAll();
    CHECK(keys.controls().direction == 0);
    // Two keys for the same: it's over once both are up.
    board.press(key::kUp);
    board.press(key::kKp0 + 8);
    board.release(key::kUp);
    keys.endStep();
    CHECK(keys.controls().direction == 1);
    board.release(key::kKp0 + 8);
    keys.endStep();
    CHECK(keys.controls().direction == 0);
    // One held since before the drive is heard of by its repeats.
    board.repeat('a');
    CHECK(!keys.controls().button);
    board.repeat(key::kUp);
    board.repeat(key::kUp);
    board.release(key::kUp);
    keys.endStep();
    CHECK(keys.controls().direction == 0);
    board.repeat(key::kUp);
    CHECK(keys.controls().direction == 1);
}

void testOtherKeys() {
    Keyboard board;
    DrivingKeys &keys = board.keys;
    const auto typed = [&](uint32_t key) {
        board.press(key);
        const Controls controls = keys.controls();
        keys.endStep();
        return controls;
    };
    // A gear key counts for one step, and for that one the throttle doesn't.
    board.press(key::kUp);
    CHECK(typed('z').direction == 5);
    CHECK(keys.controls().direction == 1 && !keys.controls().button);
    keys.releaseAll();
    CHECK(typed('a').button && typed('a').direction == 1 && typed('a').strayKey == 0);
    // The numbers do as the pad's directions, but that a gear up or down is only that.
    for (const auto &[key, direction] :
         {std::pair('7', 1), {'8', 1}, {'9', 1}, {'4', 7}, {'5', 0}, {'6', 3}, {'1', 5}, {'2', 5}, {'3', 5}})
        CHECK(typed(uint32_t(key)).direction == direction && typed(uint32_t(key)).button);
    CHECK(typed('d').showLever && typed('o').switchLever && !typed('o').showLever && typed(key::kEscape).leave);
    // What does nothing goes on as DOS has it, by where it is on the keyboard.
    CHECK(typed('q').strayKey == 0x1071 && typed(key::kReturn).strayKey == 0x1c0d);
    CHECK(typed(key::kSpace).strayKey == 0x3920 && typed('/').strayKey == 0x352f && typed('-').strayKey == 0x0c2d);
    CHECK(typed(key::kF1).strayKey == 0 && typed(key::kKpEnter).strayKey == 0);
    const auto counts = [&](uint32_t key) {
        board.press(key);
        return board.isTyped;
    };
    CHECK(counts('q') && counts('a') && counts(key::kKpEnter) && !counts(key::kF1));
    CHECK(!counts(key::kUp) && !counts(key::kKp0) && !counts(key::kLShift));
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

/** One stage driven, and how it ended. */
struct Drive {
    Drive(PlayingSystem &system, const GameData &data, bool isSmooth = false)
        : display(system, data), driver(display, data, isSmooth) {}
    Error run(const StageStart &start) {
        const Error err = display.open();
        return err ? err : driver.drive(start, end);
    }

    Display display;
    PlayerDriver driver;
    StageEnd end;
};

void testStages(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp, false);
    constexpr size_t kLast = Program::kStages - 1;
    for (const auto &[car, stage] : {std::pair(size_t(0), size_t(0)), {size_t(1), kLast}}) {
        const DrivingState *state = nullptr;
        int stopped = 0;
        PlayingSystem system([&](PlayingSystem &player) {
            stopped += state->outcome == Outcome::kRoadEnd && state->speed == 0 ? 1 : 0;
            if (player.frames() == 1)
                player.add(EventType::kKeyDown, key::kUp);
            if (wantsGear(*state))
                player.type('a');
            // At the dealership, whose picture and whose note each wait for a key other than a direction.
            if (stopped == 10 || stopped == 30)
                player.type(key::kReturn);
            else if (stopped > 1)
                player.type(key::kUp);
        });
        Drive drive(system, data);
        state = &drive.driver.state();
        CHECK(!drive.run({car, stage, false, 3}));
        CHECK(drive.end.way == StageEnd::Way::kDone && drive.end.carsLeft == 3);
        CHECK(drive.end.stretches > 40 && drive.end.stretches < 60 && drive.end.steps > 60);
        CHECK(stage == kLast ? stopped >= 30 && stopped < 40 : stopped <= 1);
        // 12.5 pictures a second, though one that stays is shown 4 times.
        CHECK(std::abs(int(system.getMillis()) - drive.end.steps * 80) < 10000);
    }
}

// The road drawn between the steps too: many more pictures, of the same drive.
void testSmooth(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp, true);
    const auto demonstrate = [&](bool isSmooth) {
        PlayingSystem system([](PlayingSystem &) {});
        Drive drive(system, data, isSmooth);
        CHECK(!drive.run({0, 0, true, 5}));
        return std::tuple(drive.end.steps, drive.end.stretches, system.getMillis(), system.frames());
    };
    const auto [steps, stretches, millis, frames] = demonstrate(false);
    const auto [smoothSteps, smoothStretches, smoothMillis, smoothFrames] = demonstrate(true);
    CHECK(smoothSteps == steps && smoothStretches == stretches && smoothMillis == millis);
    CHECK(smoothFrames > frames * 2);
}

void testDemonstration(const std::filesystem::path &tmp) {
    GameData data = makeGame(tmp, false);
    for (auto &road : data.program.roads)
        road.assign(3000, 0);
    const auto drive = [&](int typedAt) {
        PlayingSystem system([&](PlayingSystem &player) {
            if (player.frames() == typedAt)
                player.type(key::kSpace);
        });
        Drive drive(system, data);
        CHECK(!drive.run({0, 0, true, 5}));
        CHECK(drive.end.way == StageEnd::Way::kLeft);
        return int(system.getMillis());
    };
    // 720 steps, counted once it's off.
    const int whole = drive(0);
    CHECK(whole > 720 * 80 && whole < 740 * 80);
    CHECK(drive(50) < 7000);
}

void testWrecks(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp, true);
    const DrivingState *state = nullptr;
    int wrecks = 0;
    int shownWrecked = 0;
    PlayingSystem system([&](PlayingSystem &player) {
        const bool isWrecked = state->outcome == Outcome::kWrecked;
        wrecks += isWrecked && shownWrecked == 0 ? 1 : 0;
        shownWrecked = isWrecked ? shownWrecked + 1 : 0;
        if (player.frames() == 1)
            player.add(EventType::kKeyDown, key::kUp);
        if (wantsGear(*state))
            player.type('a');
        // P is as good as any key here, and doesn't pause the next car.
        if (shownWrecked == 20)
            player.type('p');
    });
    Drive drive(system, data);
    state = &drive.driver.state();
    CHECK(!drive.run({1, 0, false, 2}));
    CHECK(drive.end.way == StageEnd::Way::kGameOver && wrecks == 2 && shownWrecked >= 20 && drive.end.carsLeft == 0);
}

void testPause(const std::filesystem::path &tmp) {
    const GameData data = makeGame(tmp, false);
    const DrivingState *state = nullptr;
    unsigned ticksAt = 0;
    std::vector<uint8_t> pausedAt;
    PlayingSystem system([&](PlayingSystem &player) {
        switch (player.frames()) {
        case 10:
            player.type('p');
            break;
        case 12:
            ticksAt = state->ticks;
            pausedAt = player.last;
            break;
        case 30:
            CHECK(state->ticks == ticksAt && player.last == pausedAt);
            // It ends the pause, and does nothing else.
            player.type(key::kEscape);
            break;
        case 40:
            CHECK(state->ticks > ticksAt);
            player.add(EventType::kKeyDown, key::kUp);
            break;
        case 43: // before the engine's had too much
            CHECK(state->revs > 800);
            player.add(EventType::kFocusLost);
            break;
        case 55:
            player.type(key::kEscape);
            break;
        default:
            break;
        }
    });
    Drive drive(system, data);
    state = &drive.driver.state();
    CHECK(!drive.run({0, 0, false, 5}));
    CHECK(drive.end.way == StageEnd::Way::kLeft && state->outcome == Outcome::kLeft && system.frames() < 60);
}

// What it draws is told from what it has: a file without one of the shapes says so.
void testNoPicture(const std::filesystem::path &tmp) {
    GameData data = makeGame(tmp, false);
    for (auto &pictures : data.pictures)
        if (pictures.file == "XROADB.PES")
            pictures.shapes.pop_back();
    PlayingSystem system([](PlayingSystem &) {});
    CHECK(Drive(system, data).run({}).message == "XROADB.PES has no picture \"sd4m\"");
}

} // namespace

static const test::Suite kSuite("testdrive.unit.playing",
                                {{"directions", [](const std::filesystem::path &) { testDirections(); }},
                                 {"other keys", [](const std::filesystem::path &) { testOtherKeys(); }},
                                 {"stages", [](const std::filesystem::path &tmp) { testStages(tmp); }},
                                 {"demonstration", [](const std::filesystem::path &tmp) { testDemonstration(tmp); }},
                                 {"smooth", [](const std::filesystem::path &tmp) { testSmooth(tmp); }},
                                 {"wrecks", [](const std::filesystem::path &tmp) { testWrecks(tmp); }},
                                 {"pause", [](const std::filesystem::path &tmp) { testPause(tmp); }},
                                 {"no picture", [](const std::filesystem::path &tmp) { testNoPicture(tmp); }}});
