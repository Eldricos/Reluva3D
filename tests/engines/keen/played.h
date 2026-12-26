// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// One of episodes 1 to 3's made-up games as it's played, a step at a time.

#pragma once

#include "common/headless_system.h"
#include "engines/keen/vorticons/console.h"
#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/episode.h"
#include "engines/keen/vorticons/game.h"
#include "tests/engines/keen/fake_data.h"
#include "tests/support/test.h"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::keen::test {

using namespace vorticons;

/** Has the keys given to it pressed, and says how the picture's border looks. */
class KeySystem : public HeadlessSystem {
public:
    void setPalette(const Color *colors, int start, int count) override {
        constexpr int kBorder = 16; // the one after the picture's
        if (start <= kBorder && start + count > kBorder)
            border = colors[kBorder - start];
    }
    void key(uint32_t key, bool down) {
        Event event;
        event.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        event.key = key;
        events.push_back(event);
    }
    void tap(uint32_t code) {
        key(code, true);
        key(code, false);
    }
    bool pollEvent(Event &event) override {
        if (events.empty() || getMillis() < _next)
            return false;
        event = events.front();
        events.pop_front();
        if (slowly)
            _next = getMillis() + 100;
        return true;
    }
    // Whatever waits is given an Enter every second, and Escape once that hasn't helped.
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        constexpr uint64_t kHalf = 500;
        constexpr uint64_t kPatience = 10000;
        if (!answers || getMillis() / kHalf == _halves)
            return;
        _halves = getMillis() / kHalf;
        if (_answer)
            key(std::exchange(_answer, 0), false);
        else
            key(_answer = getMillis() - stepped < kPatience ? key::kReturn : key::kEscape, true);
    }

    Color border;
    std::deque<Event> events;
    bool answers = false;
    bool slowly = false;  // as a person types
    uint64_t stepped = 0; // when the last step was

private:
    uint64_t _next = 0;
    uint64_t _halves = 0;
    uint32_t _answer = 0; // the key that's down
};

/** The game, with its own keys, and steps of 6 ticks however fast it's run. */
struct Played {
    explicit Played(const std::filesystem::path &dir, int episode = 1, const std::filesystem::path &saves = {},
                    const std::map<std::string, std::string> &settings = {})
        : console(system, settings, sounds, [](bool) { return true; }) {
        if (!std::filesystem::exists(dir / ("KEEN" + std::to_string(episode) + ".EXE")))
            makePlayable(dir, episode);
        CHECK(!load(dir, episode, data));
        CHECK(!check(data));
        CHECK(!console.start());
        Random::Tables tables;
        for (size_t i = 0; i < tables.numbers.size(); ++i)
            tables.numbers[i] = uint8_t(i * 7);
        for (size_t i = 0; i < tables.addends.size(); ++i)
            tables.addends[i] = uint16_t(i * 1000 + 1);
        game = std::make_unique<Game>(data, console, Random(tables, 0), dir, saves);
        game->startNew();
        console.setPace([this] {
            system.stepped = system.getMillis();
            if (++steps > mostSteps)
                throw GameLeft{};
            if (const auto now = at.find(steps); now != at.end())
                now->second();
            return Console::kLeastTicks;
        });
    }

    static constexpr int kMostSteps = 600;
    int mostSteps = kMostSteps;
    KeySystem system;
    std::vector<SoundEffect> sounds;
    Data data;
    Console console;
    std::unique_ptr<Game> game;
    int steps = 0;
    std::map<int, std::function<void()>> at; // what happens at a step
};

} // namespace reluva::keen::test
