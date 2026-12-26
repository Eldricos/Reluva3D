// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Data for playing Avoid the Noid with, made up for tests, someone at the
// keyboard, and a host for a game without a session.

#pragma once

#include "audio/mixer.h"
#include "common/events.h"
#include "common/headless_system.h"
#include "engines/noid/game/game.h"
#include "engines/noid/game/host.h"
#include "engines/noid/game_data.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** The colours of things in the building. */
///@{
constexpr uint8_t kNoidPlayer = 14; ///< All the player's sprites.
constexpr uint8_t kNoidNoid = 13;   ///< All the Noids'.
constexpr uint8_t kNoidRocket = 11;
constexpr uint8_t kNoidBalloon = 4;    ///< Whole, and as it bursts.
constexpr uint8_t kNoidFurniture = 12; ///< The thing on floor 1.
constexpr uint8_t kNoidOpenDoor = 9;
constexpr uint8_t kNoidShutDoor = 8;
constexpr uint8_t kNoidKey = 10;
constexpr uint8_t kNoidHole = 7;
constexpr uint8_t kNoidPhone = 6;
constexpr uint8_t kNoidRinging = 5;
constexpr uint8_t kNoidLock = 14; ///< Floor 29's, and one more for its other picture.
///@}
constexpr int kNoidRollH = 21; ///< The height of a rolling sprite; the others are 31.
constexpr int kNoidRocketW = 16;
constexpr int kNoidRocketH = 6;
constexpr int kNoidPlaneW = 40;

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
    data.pictures.push_back({"KEYBOX.XYZ", {plain(200, 60, 7)}});
    data.pictures.push_back({"BONUS.XYZ", {plain(200, 60, 8)}});
    data.pictures.push_back({"CLUEBOX.XYZ", {plain(200, 80, 9)}});
    data.pictures.push_back({"GAMEOVER.XYZ", {plain(200, 60, 10)}});
    data.pictures.push_back({"COMPUTER.XYZ", {plain(200, 80, 11)}});
    data.pictures.push_back({"FINALD.XYZ", {plain(200, 80, 12)}});
    data.pictures.push_back({"FINAL.XYZ", {plain(80, 100, 13), plain(80, 100, 14), plain(kScreenW, kScreenH, 12)}});
    PictureFile &font = data.pictures.emplace_back();
    font.name = "FONT.XYZ";
    // The score's digits, the boxes', and the computer's blank.
    for (int digit = 0; digit < 20; ++digit)
        font.pictures.push_back(plain(16, 13, digit % 10 + 1));
    font.pictures.push_back(plain(16, 13, 15));
    PictureFile &background = data.pictures.emplace_back();
    background.name = "BACKGR.XYZ";
    for (int i = 0; i < 26; ++i)
        background.pictures.push_back(plain(8, 8, 9));
    const std::pair<int, uint8_t> colors[] = {{kDoorPictures, kNoidOpenDoor},
                                              {kDoorPictures + 1, kNoidOpenDoor},
                                              {kDoorPictures + 2, kNoidShutDoor},
                                              {kDoorPictures + 3, kNoidShutDoor},
                                              {kKeyPicture, kNoidKey},
                                              {kKeyMask, uint8_t(0)},
                                              {kHolePicture, kNoidHole},
                                              {13, kNoidFurniture},
                                              {kPhonePicture, kNoidPhone},
                                              {kPhoneRingingPicture, kNoidRinging},
                                              {kLockedDoorPicture, kNoidLock},
                                              {kLockedDoorPicture + 1, uint8_t(kNoidLock + 1)}};
    for (const auto &[picture, color] : colors)
        background.pictures[size_t(picture)] = plain(8, 8, color);

    // Sprite n is step n of the animations, each after the one before.
    data.tables.storeyY = {145, 86, 27};
    data.tables.doorY = {126, 67, 8};
    using Lengths = std::vector<std::pair<int, int>>;
    const auto animate = [&](const Lengths &lengths, auto &animations, std::vector<Sprite> &sprites, uint8_t color) {
        for (const auto &[row, length] : lengths)
            for (int side = 0; side < 2; ++side)
                for (int i = 0; i < length; ++i) {
                    animations[size_t(row + side)].push_back(int(sprites.size()));
                    const int h = row == kRolling ? kNoidRollH : 31;
                    sprites.push_back({plain(24, h, color), std::vector<uint8_t>(size_t(24 * h))});
                }
    };
    animate({{kStanding, 1},
             {kRunning, 4},
             {kWalking, 4},
             {kJumping, 13},
             {kRolling, 10},
             {kKnockedDown, 12},
             {kBlownUp, 8},
             {kFalling, 16},
             {kUnlocking, 24},
             {kTurningAway, 11},
             {kSoaked, 21}},
            data.tables.player, data.player, kNoidPlayer);
    animate({{kStanding, 1},
             {kWalking, 6},
             {kJumping, 13},
             {kPouncing, 20},
             {kFiring, 12},
             {kFlying, 2},
             {kArmedStanding, 1},
             {kArmedWalking, 8},
             {kSwooping, 2},
             {kDropping, 4}},
            data.tables.noids, data.noids, kNoidNoid);
    const auto redraw = [&](int row, int w, int h, uint8_t color) {
        for (const int sprite : data.tables.noids[size_t(row)])
            data.noids[size_t(sprite)] = {plain(w, h, color), std::vector<uint8_t>(size_t(w * h))};
    };
    for (int side = 0; side < 2; ++side) {
        redraw(kFlying + side, kNoidRocketW, kNoidRocketH, kNoidRocket);
        redraw(kSwooping + side, kNoidPlaneW, 31, kNoidNoid);
    }
    redraw(kDropping, 16, 12, kNoidBalloon);
    redraw(kSplash, 40, 24, kNoidBalloon);
    data.tables.floors[1].furniture.push_back({200, 160, 13});
    data.laughs.assign(8, SpeakerSound(207)); // a tenth of a second each
    return data;
}

/** Plays a game by itself, with no time passing, and writes down what it's asked to do. */
class NoidHost : public noid::Host {
public:
    std::deque<noid::Command> keys; ///< Pressed and not taken yet.
    noid::Stick joystick;           ///< As it's held.
    std::vector<std::string> done;
    noid::Picture lastBox;
    std::optional<int> typed;        ///< At the computer.
    int seconds = 0;                 ///< Counted at the end.
    std::function<void()> onRefresh; ///< What's done each time the screen is copied to the Hercules.
    bool laughs = true;              ///< Once a pizza is lost.
    int pitch = 0;                   ///< The tone there is; 0 for none.
    int song = -1;                   ///< The last floor's that came with one.

    /** How often that was done. */
    int count(const std::string &what) const { return int(std::ranges::count(done, what)); }

    std::optional<noid::Command> key() override {
        if (keys.empty())
            return std::nullopt;
        const noid::Command command = keys.front();
        keys.pop_front();
        return command;
    }
    noid::Stick stick() override { return joystick; }
    void dropKeys() override { keys.clear(); }
    void refresh() override {
        if (onRefresh)
            onRefresh();
    }
    void pause() override { done.emplace_back("pause"); }
    void tone(int hz) override { pitch = hz; }
    void quiet() override { pitch = 0; }
    void effect(int n) override { done.push_back("effect " + std::to_string(n)); }
    void box(const noid::Picture &picture) override {
        done.emplace_back("box");
        lastBox = picture;
    }
    void bomb(int, int, int rounds) override { done.push_back("bomb " + std::to_string(rounds)); }
    void avoider() override { done.emplace_back("avoider"); }
    bool lostPizza() override {
        done.emplace_back("lost");
        return laughs;
    }
    void arrive(const noid::Picture &, std::optional<int> n) override {
        done.emplace_back("arrive");
        if (n)
            song = *n;
    }
    std::optional<int> accessCode(const noid::Picture &) override {
        done.emplace_back("computer");
        return typed;
    }
    void deliver(const noid::Picture &) override { done.emplace_back("deliver"); }
    void count() override { ++seconds; }
    void gameOver(bool won) override { done.emplace_back(won ? "won" : "game over"); }
};

/** A game in play on the made-up building, from the given floor. */
struct NoidPlay {
    explicit NoidPlay(int floor = noid::kStreet, noid::Card card = noid::Card::kEga) : data(dataFor(card)) {
        start(floor);
    }
    static noid::GameData dataFor(noid::Card card) {
        noid::GameData data = makeNoidData();
        drawFor(data, card);
        return data;
    }

    void start(int floor) { game.start(host, floor); }
    /** Lets a frame pass, with these keys pressed before it. True if it ended on another floor, or this one anew. */
    bool step(std::initializer_list<noid::Command> commands = {}) {
        host.keys.assign(commands);
        const int before = host.count("arrive");
        over = !game.step(host);
        return host.count("arrive") != before;
    }
    /** Frames until something's true; -1 if it isn't in 400. */
    template<typename Done>
    int until(Done done) {
        for (int i = 1; i <= 400; ++i) {
            step();
            if (done())
                return i;
        }
        return -1;
    }
    /** Puts someone there, on their feet but for the frame to come. */
    noid::Noid &put(noid::NoidKind kind, int storey, int x, int vx) {
        noid::Noid &n = game.noids()[0];
        n = {};
        n.here = true;
        n.kind = kind;
        n.storey = storey;
        n.x = x;
        n.y = data.tables.storeyY[size_t(storey - 1)];
        n.vx = vx;
        n.facing = vx < 0 ? -1 : 1;
        n.animation = n.facingRow(kind == noid::NoidKind::kRocket     ? noid::kFlying
                                  : kind == noid::NoidKind::kPlane    ? noid::kSwooping
                                  : kind == noid::NoidKind::kBalloon  ? noid::kDropping
                                  : kind == noid::NoidKind::kLauncher ? noid::kArmedWalking
                                                                      : noid::kWalking);
        n.step = 1;
        n.sprite = data.tables.noids[size_t(n.animation)][0];
        return n;
    }

    noid::GameData data;
    NoidHost host;
    noid::Game game{data, 1};
    noid::Figure &p = game.player();
    bool over = false;
};

/** A System with someone at its keyboard, who does as they were told at given times. */
class NoidPlayer : public HeadlessSystem {
public:
    audio::Mixer *mixer = nullptr; ///< What's heard, all of it kept; null to do without.
    std::vector<int16_t> heard;    ///< Left and right by turns.
    /** A controller, as it is from each of those times on; none for one that's never there. */
    std::vector<std::pair<uint64_t, GamepadState>> pads;
    std::function<void()> watch; ///< Called each time the screen is shown.

    bool readGamepad(GamepadState &out) override {
        const auto next = std::ranges::upper_bound(pads, getMillis(), {}, [](const auto &p) { return p.first; });
        if (next == pads.begin())
            return false;
        out = std::prev(next)->second;
        return true;
    }

    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        if (!mixer)
            return;
        const size_t had = heard.size();
        heard.resize(size_t(getMillis()) * size_t(mixer->outputRate()) / 1000 * 2);
        mixer->mix(heard.data() + had, int((heard.size() - had) / 2));
    }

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
        if (watch)
            watch();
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
