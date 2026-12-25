// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Data for playing Avoid the Noid with, made up for tests, and someone at
// the keyboard.

#pragma once

#include "common/events.h"
#include "common/headless_system.h"
#include "engines/noid/game/game.h"
#include "engines/noid/game_data.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

constexpr uint8_t kNoidPlayer = 14;    ///< The colour of all the player's sprites.
constexpr uint8_t kNoidFurniture = 12; ///< And of the thing on floor 1.
constexpr int kNoidRollH = 21;         ///< The height of a rolling sprite; the others are 31.

/** A building of plain colours: each floor's picture is its number's, and each file's by its place after them. */
inline noid::GameData makeNoidData() {
    using namespace noid;
    const auto plain = [](int w, int h, int color) {
        return Picture{w, h, std::vector<uint8_t>(size_t(w * h), uint8_t(color))};
    };
    GameData data;
    for (int floor = 0; floor < kFloors; ++floor)
        if (!data.picture(floorPictureFile(floor)))
            data.pictures.push_back({floorPictureFile(floor), {plain(kScreenW, kScreenH, 1 + floor % 8)}});
    data.pictures.push_back({"CREDITS.XYZ", {plain(kScreenW, kScreenH, 2)}});
    data.pictures.push_back({"NTITLE.XYZ", {plain(kScreenW, kScreenH, 3)}});
    data.pictures.push_back({"BNOID.XYZ", {plain(kScreenW, kScreenH, 4), plain(168, 144, 5)}});
    data.pictures.push_back({"HELPSCR.XYZ", {plain(296, 116, 6)}});
    PictureFile &font = data.pictures.emplace_back();
    font.name = "FONT.XYZ";
    for (int digit = 0; digit < 10; ++digit)
        font.pictures.push_back(plain(16, 13, digit + 1));
    PictureFile &background = data.pictures.emplace_back();
    background.name = "BACKGR.XYZ";
    for (int i = 0; i < 26; ++i)
        background.pictures.push_back(plain(8, 8, i == 13 ? kNoidFurniture : 9));

    // Sprite n is step n of the animations, each after the one before.
    data.tables.storeyY = {145, 86, 27};
    data.tables.doorY = {126, 67, 8};
    const std::pair<int, int> lengths[] = {{kStanding, 1}, {kRunning, 4},     {kWalking, 4},     {kJumping, 13},
                                           {kRolling, 10}, {kKnockedDown, 9}, {kTurningAway, 11}};
    for (const auto &[row, length] : lengths)
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < length; ++i) {
                data.tables.player[size_t(row + side)].push_back(int(data.player.size()));
                const int h = row == kRolling ? kNoidRollH : 31;
                data.player.push_back({plain(24, h, kNoidPlayer), std::vector<uint8_t>(size_t(24 * h))});
            }
    data.tables.floors[1].furniture.push_back({200, 160, 13});
    data.laughs.assign(8, SpeakerSound(207)); // a tenth of a second each
    return data;
}

/** A System with someone at its keyboard, who does as they were told at given times. */
class NoidPlayer : public HeadlessSystem {
public:
    /** Presses a key at `at` milliseconds, and lets it go after `held`. */
    void press(uint64_t at, uint32_t key, uint64_t held = 1) {
        add(at, EventType::kKeyDown, key);
        add(at + held, EventType::kKeyUp, key);
    }
    void add(uint64_t at, EventType type, uint32_t key = key::kUnknown) {
        Event event;
        event.type = type;
        event.key = key;
        _events.emplace_back(at, event);
        std::ranges::stable_sort(_events, {}, [](const auto &e) { return e.first; });
    }

    bool pollEvent(Event &event) override {
        if (_events.empty() || _events.front().first > getMillis())
            return false;
        event = _events.front().second;
        _events.erase(_events.begin());
        return true;
    }
    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        const std::pair<uint8_t, uint8_t> corners(s.row(0)[160], s.row(100)[160]);
        if (_shown.empty() || _shown.back() != corners)
            _shown.push_back(corners);
    }
    /** What was at the top and in the middle of the screen, each time either changed. */
    const std::vector<std::pair<uint8_t, uint8_t>> &shown() const { return _shown; }

private:
    std::vector<std::pair<uint64_t, Event>> _events;
    std::vector<std::pair<uint8_t, uint8_t>> _shown;
};

} // namespace reluva::test
