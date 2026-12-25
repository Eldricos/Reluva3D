// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's command that plays Test Drive, from the first stage to
// wherever it ends, by keys as a player would press them.

#include "common/headless_system.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/testdrive/game/journey.h"
#include "engines/testdrive/game_data.h"
#include "engines/testdrive/tools/made_up_driver.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <deque>

namespace {

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::testdrive;

/** Presses a made-up driver's keys, by what each picture would show it. */
class PlayingSystem : public HeadlessSystem {
public:
    explicit PlayingSystem(const CarFigures &car) : _driver(kDrivers.front(), car, 0) {}

    void play(const Journey &journey) { _journey = &journey; }

    bool pollEvent(Event &event) override {
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        _pictures = crc32(screen.pixels.data(), screen.pixels.size(), _pictures);
        const DrivingState &state = _journey->state();
        const bool isStopped =
            state.outcome == Outcome::kWrecked || (state.outcome == Outcome::kRoadEnd && state.speed == 0);
        if (!isStopped)
            work(_driver.controls(state));
        else if (_wasStopped)
            type(key::kSpace);
        if (state.place < _place)
            _starts++;
        _place = state.place;
        _wasStopped = isStopped;
    }

    uint32_t pictures() const { return _pictures; } ///< A CRC-32 of them all.
    /** Stages driven, or begun. */
    int stages() const { return _starts + 1; }

private:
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
    const Journey *_journey = nullptr;
    std::deque<Event> _events;
    std::array<bool, 4> _isDown{}; ///< The arrows, from key::kUp.
    bool _wasStopped = false;
    int _place = 0;
    int _starts = 0;
    uint32_t _pictures = 0;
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
    for (size_t car = 0; car < data.cars.size(); ++car) {
        PlayingSystem system(data.cars[car].figures);
        Journey journey(system, data, car);
        system.play(journey);
        if (const Error err = journey.run()) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        constexpr uint64_t kSecond = 1000;
        constexpr uint64_t kMinute = 60;
        const uint64_t seconds = system.getMillis() / kSecond;
        std::printf("%s: %s in stage %d after %llu:%02llu, %d cars left, %d pictures, %08x\n",
                    data.cars[car].name.c_str(), journey.state().outcome == Outcome::kRoadEnd ? "arrived" : "gave up",
                    system.stages(), static_cast<unsigned long long>(seconds / kMinute),
                    static_cast<unsigned long long>(seconds % kMinute), journey.state().carsLeft, system.frames(),
                    system.pictures());
    }
    std::printf("%zu cars driven\n", data.cars.size());
    return 0;
}

const Commands kCommands("testdrive",
                         {
                             {"play-run", "<game folder>",
                              "play the whole of the driving in each car, by a made-up driver's keys, and say how it "
                              "went, with a checksum of every picture shown",
                              cmdPlayRun},
                         });

} // namespace
