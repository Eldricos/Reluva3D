// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's command that plays Test Drive, from its intro to its score
// table, by keys as a player would press them.

#include "audio/pc_speaker.h"
#include "common/headless_system.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/game.h"
#include "engines/testdrive/game/player_driver.h"
#include "engines/testdrive/game_data.h"
#include "engines/testdrive/tools/made_up_driver.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::testdrive;

/** Presses a made-up player's keys: a made-up driver's in the stages, and others in turn between them. */
class PlayingSystem : public HeadlessSystem, public StageDriver {
public:
    PlayingSystem(const CarFigures &figures, size_t car) : _driver(kDrivers[kPlayer], figures, 0) {
        _next = {key::kSpace};
        _next.insert(_next.end(), car, key::kUp);
        _next.push_back(key::kReturn);
    }

    void play(PlayerDriver &driver) { _stages = &driver; }

    // It passes the stages on, so as to know when there's one.
    Error drive(const StageStart &start, StageEnd &end) override {
        _isDriving = true;
        _isDown = {}; // each stage takes the keys afresh
        const Error err = _stages->drive(start, end);
        _isDriving = false;
        _stage = start.stage;
        // Out of the gas station, and unless there's another stage, a name, the table and the question before leaving.
        _next = {'t', 'd', key::kReturn, key::kEscape, 'y'};
        if (end.way == StageEnd::Way::kDone && start.stage + 1 < Program::kStages)
            _next.push_front(key::kSpace);
        _pressedAt = getMillis();
        return err;
    }

    bool pollEvent(Event &event) override {
        if (_events.empty() && _isDriving)
            workDriving();
        else if (_events.empty())
            workMenus();
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }
    void setTextInput(bool on) override { _isTyping = on; }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        _pictures = crc32(screen.pixels.data(), screen.pixels.size(), _pictures);
    }

    void hear(const audio::SpeakerTone &tone) {
        const int note = tone.isOn ? tone.divisor : 0;
        const std::array<uint8_t, 2> bytes = {uint8_t(note), uint8_t(note >> 8)};
        _notes = crc32(bytes.data(), bytes.size(), _notes);
    }

    uint32_t pictures() const { return _pictures; } ///< A CRC-32 of them all.
    uint32_t notes() const { return _notes; }       ///< And of the speaker's, a word a tick.
    size_t lastStage() const { return _stage; }

private:
    static constexpr size_t kPlayer = 2; ///< Of kDrivers: one that's fast enough for most of the stages.

    void workMenus() {
        constexpr uint64_t kBetween = 25000;
        if (getMillis() - _pressedAt < kBetween)
            return;
        _pressedAt = getMillis();
        if (_next.empty()) {
            _events.push_back(Event{EventType::kQuit});
            return;
        }
        const uint32_t key = _next.front();
        _next.pop_front();
        if (_isTyping && key >= key::kSpace) {
            Event event{EventType::kTextInput};
            event.text[0] = char(key);
            _events.push_back(event);
        } else {
            type(key);
        }
    }
    void workDriving() {
        constexpr uint64_t kBetween = 1000;
        const DrivingState &state = _stages->state();
        if (state.outcome == Outcome::kWrecked || (state.outcome == Outcome::kRoadEnd && state.speed == 0)) {
            if (getMillis() - _pressedAt < kBetween)
                return;
            _pressedAt = getMillis();
            type(key::kSpace);
        } else if (const unsigned step = state.ticks / Driving::kTicksPerStep; step != _step) {
            _step = step;
            work(_driver.controls(state));
        }
    }
    void work(const Controls &controls) {
        constexpr int kUpAGear = 1;
        if (controls.button) {
            type(controls.direction == kUpAGear ? 'a' : 'z');
            return;
        }
        const int direction = controls.direction;
        hold(key::kUp, direction == 8 || direction == 1 || direction == 2);
        hold(key::kRight, direction >= 2 && direction <= 4);
        hold(key::kDown, direction >= 4 && direction <= 6);
        hold(key::kLeft, direction >= 6);
    }
    void type(uint32_t key) {
        add(EventType::kKeyDown, key);
        add(EventType::kKeyUp, key);
    }
    void hold(uint32_t key, bool isDown) {
        bool &wasDown = _isDown[key - key::kUp];
        if (isDown != wasDown)
            add(isDown ? EventType::kKeyDown : EventType::kKeyUp, key);
        wasDown = isDown;
    }
    void add(EventType type, uint32_t key) {
        Event event{type};
        event.key = key;
        _events.push_back(event);
    }

    MadeUpDriver _driver;
    PlayerDriver *_stages = nullptr;
    std::deque<uint32_t> _next; ///< The keys to press between the stages.
    uint64_t _pressedAt = 0;
    std::deque<Event> _events;
    std::array<bool, 4> _isDown{}; ///< The arrows, from key::kUp.
    bool _isDriving = false;
    bool _isTyping = false;
    unsigned _step = 0;
    size_t _stage = 0;
    uint32_t _pictures = 0;
    uint32_t _notes = 0;
};

// Used by the game-files test (tests/engines/testdrive/gamedata.cmake).
int cmdPlayRun(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool testdrive play-run <game folder>\n");
        return 2;
    }
    GameData data;
    if (const Error err = data.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    // Every game starts with an empty table, as the player's own scores differ.
    data.scores.clear();
    for (size_t car = 0; car < data.cars.size(); ++car) {
        PlayingSystem system(data.cars[car].figures, car);
        Display display(system, data, [&](const audio::SpeakerTone &tone) { system.hear(tone); });
        PlayerDriver driver(display, data);
        system.play(driver);
        Game game(display, data, system, "");
        if (const Error err = game.run()) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        constexpr uint64_t kSecond = 1000;
        constexpr uint64_t kMinute = 60;
        const uint64_t seconds = system.getMillis() / kSecond;
        const Score best = game.scores().empty() ? Score{} : game.scores().front();
        std::printf(
            "%s: %s stage %zu, %d cars left, %d points for %s in %s, %llu:%02llu, %d pictures, %08x, notes %08x\n",
            data.cars[car].name.c_str(), driver.state().outcome == Outcome::kRoadEnd ? "to the end of" : "gave up in",
            system.lastStage() + 1, driver.state().carsLeft, best.points, best.driver.c_str(), best.car.c_str(),
            static_cast<unsigned long long>(seconds / kMinute), static_cast<unsigned long long>(seconds % kMinute),
            system.frames(), system.pictures(), system.notes());
    }
    std::printf("%zu games played\n", data.cars.size());
    return 0;
}

const Commands
    kCommands("testdrive",
              {
                  {"play-run", "<game folder>",
                   "play the whole game in each car, from the intro to the score table, by a made-up "
                   "player's keys, and say how it went, with checksums of every picture shown and every note",
                   cmdPlayRun},
              });

} // namespace
