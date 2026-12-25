// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's windows: choosing with the mouse and the keys, a
// question, a message, "press any key" and speech bubbles.

#include "engines/carmen/tools/player.h"
#include "engines/carmen/ui/windows.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <string>

using namespace reluva;
using namespace reluva::carmen;

namespace {

// A screen all of colour 7, and somebody to use it.
struct Fixture {
    static constexpr uint64_t kLongest = 60000; // so that one still waiting for an answer fails

    GameData data;
    Player player;
    std::optional<Screen> screen;
    std::optional<Sounds> sounds;
    std::optional<Windows> windows;

    explicit Fixture(const std::filesystem::path &tmp) {
        CHECK(!data.open({test::makeCarmen(tmp, true)}, tmp));
        screen.emplace(player, data, std::map<std::string, std::string>{});
        CHECK(!screen->open());
        sounds.emplace(player, data, std::map<std::string, std::string>{});
        windows.emplace(*screen, *sounds);
        screen->canvas().fill(kWholeScreen, 7);
        player.leave(kLongest);
    }

    uint64_t now() const { return player.getMillis(); }
    int shown(int x, int y) const { return *draw::at(player.screen(), x, y); }
    bool untouched() {
        return std::ranges::all_of(screen->canvas().surface().pixels, [](uint8_t pixel) { return pixel == 7; });
    }
};

// Two small ones, and a large one that the keys go to from both.
constexpr std::array<Button, 3> kButtons = {
    {{{10, 10, 20, 20}, 2, 1, 0, 2}, {{30, 10, 40, 20}, 0, 2, 1, 2}, {{50, 50, 100, 90}, 1, 0, 0, 2}}};

void testChoosing(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    f.player.click(100, 35, 12);
    CHECK(f.windows->choose(kButtons, 0) == 1);
    CHECK(!f.screen->showPointer(false)); // only while there's something to choose
    // A click on nothing, then the edge of a button and past it.
    f.player.click(f.now() + 100, 5, 5);
    f.player.click(f.now() + 300, 100, 60);
    f.player.click(f.now() + 500, 99, 89);
    CHECK(f.windows->choose(kButtons, 0) == 2);
    f.player.press(f.now() + 100, key::kEscape);
    CHECK(f.windows->choose(kButtons, 0) == -1);

    // The first press only brings the pointer to the button it's at; the next goes on from there.
    f.player.move(f.now() + 50, 0, 0);
    f.player.press(f.now() + 100, key::kRight);
    f.player.press(f.now() + 200, key::kReturn);
    CHECK(f.windows->choose(kButtons, 0) == 0 && f.screen->pointer() == Point(17, 17));
    f.player.press(f.now() + 100, key::kRight);
    f.player.press(f.now() + 200, key::kReturn);
    CHECK(f.windows->choose(kButtons, 0) == 1 && f.screen->pointer() == Point(37, 17));
    f.player.press(f.now() + 100, key::kSpace); // the next of all
    f.player.press(f.now() + 200, key::kReturn);
    CHECK(f.windows->choose(kButtons, 1) == 2 && f.screen->pointer() == Point(75, 70));
    f.player.press(f.now() + 100, key::kSpace);
    f.player.press(f.now() + 200, key::kReturn);
    CHECK(f.windows->choose(kButtons, 2) == 0);

    // Only the first two can be chosen, but the keys go to the third too; a click on nothing beeps.
    f.player.click(f.now() + 100, 60, 60);
    f.player.at(f.now() + 150, [&] { CHECK(f.sounds->playing() == std::vector<uint16_t>{kBeep}); });
    f.player.press(f.now() + 300, key::kReturn);
    f.player.click(f.now() + 500, 35, 12);
    CHECK(f.windows->choose(kButtons, 0, 2) == 1);
    CHECK(f.untouched());
}

void testModes(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    // With the keyboard, the pointer goes to the first button by itself, and the first press moves on.
    f.player.press(100, key::kTab);
    f.player.press(500, 'x'); // its message goes
    f.player.press(1000, key::kEscape);
    CHECK(f.windows->choose(kButtons, 0) == -1);
    f.player.press(f.now() + 200, key::kDown);
    f.player.press(f.now() + 300, key::kReturn);
    bool there = false;
    f.player.at(f.now() + 100, [&] { there = f.screen->pointer() == Point(17, 17); });
    CHECK(f.windows->choose(kButtons, 0) == 2 && there);

    // The version is in a window, over what was there.
    int white = 0;
    const uint64_t from = f.now();
    f.player.press(from + 100, 'v', keymod::kCtrl);
    f.player.at(from + 300, [&] { white = f.shown(53, 65); });
    // Three seconds later it's gone.
    f.player.at(from + 100 + 3100, [&] { white += 100 * f.shown(53, 65); });
    f.player.press(from + 4000, key::kEscape);
    CHECK(f.windows->choose(kButtons, 0) == -1 && white == 15 + 700 && f.untouched());
}

void testSoundKey(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    f.player.press(100, 's', keymod::kCtrl);
    f.player.at(300, [&] { CHECK(!f.sounds->on() && f.shown(53, 65) == 15); });
    f.player.press(400, 'x'); // its message goes
    f.player.press(500, 's', keymod::kCtrl);
    f.player.press(800, 'x');
    f.player.press(1000, key::kEscape);
    CHECK(f.windows->choose(kButtons, 0) == -1 && f.sounds->on() && f.now() < 1100 && f.untouched());
}

void testTyping(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    constexpr Rect kLine{100, 50, 130, 60};
    f.screen->canvas().fill(kLine, 15);
    const auto typed = [&](const std::string &words, uint32_t end, int most = 19) {
        f.player.type(f.now() + 100, words);
        f.player.press(f.now() + 200 + Player::kTyped * words.size(), end);
        std::string got = f.windows->type(kLine, most);
        // The line is left empty.
        for (int x = kLine.left; x < kLine.right; ++x)
            for (int y = kLine.top; y < kLine.bottom; ++y)
                CHECK(f.screen->canvas().at(x, y) == 15);
        return got;
    };
    CHECK(typed("AB", key::kReturn) == "AB" && typed("AB", key::kEscape).empty() && typed("", key::kReturn).empty());
    // Spaces, and what's bound to something else in the game, are typed too.
    CHECK(typed("xA v", key::kReturn) == "xA v");
    CHECK(typed("AAAAAA", key::kReturn, 3) == "AAA");
    // Seven of 'A', four wide each, would leave two of the line's 30; none can touch its end.
    CHECK(typed("AAAAAAAAA", key::kReturn) == "AAAAAAA");
    CHECK(f.screen->canvas().at(99, 50) == 7);

    // Taken back, one after another, and past the first.
    const uint64_t from = f.now();
    f.player.type(from + 100, "ABA");
    f.player.press(from + 500, key::kBackspace);
    f.player.press(from + 600, key::kDelete);
    f.player.at(from + 650, [&] { CHECK(f.shown(100, 51) == 0 && f.shown(104, 51) == 15); });
    f.player.press(from + 700, key::kBackspace);
    f.player.press(from + 800, key::kBackspace);
    f.player.at(from + 850, [&] { CHECK(f.sounds->playing() == std::vector<uint16_t>{kBeep}); });
    f.player.type(from + 1000, "B");
    f.player.click(from + 1200, 1, 1); // as Enter is
    CHECK(f.windows->type(kLine, 19) == "B");
    // The keys work the game again.
    f.player.press(f.now() + 100, key::kSpace);
    f.player.press(f.now() + 200, key::kReturn);
    CHECK(f.windows->choose(kButtons, 0) == 0);
}

void testQuestions(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    const auto asked = [&](auto answer) {
        answer(f.now() + 100);
        const uint64_t from = f.now();
        const bool yes = f.windows->ask("AB");
        CHECK(f.untouched() && f.now() - from < 700);
        return yes;
    };
    CHECK(asked([&](uint64_t at) { f.player.click(at, 120, 108); }));
    CHECK(!asked([&](uint64_t at) { f.player.click(at, 200, 108); }));
    CHECK(!asked([&](uint64_t at) { f.player.press(at, key::kEscape); }));
    // From No, which the arrows start at, to Yes.
    CHECK(asked([&](uint64_t at) {
        f.player.move(at, 200, 108);
        f.player.press(at + 100, key::kLeft);
        f.player.press(at + 200, key::kReturn);
    }));
}

void testMessages(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    // Nothing moves behind a message.
    int moved = 0;
    const WhileWaiting moving(*f.screen, [&] {
        ++moved;
        return f.screen->poll();
    });
    uint64_t from = f.now();
    f.windows->message("A");
    CHECK(!moved && f.now() - from >= 2990 && f.now() - from < 3030 && f.untouched());
    from = f.now();
    f.player.click(from + 200, 1, 1);
    f.windows->message("A");
    CHECK(f.now() - from < 300);

    from = f.now();
    std::array<int, 3> box{};
    f.player.at(from + 100, [&] { box = {f.shown(160, 140), f.shown(161, 141), f.shown(164, 144)}; });
    f.player.press(from + 200, 'x');
    f.windows->pressAnyKey({160, 140, 280, 170});
    CHECK((box == std::array{14, 12, 15}) && moved && f.untouched());
}

void testBubbles(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    Canvas &canvas = f.screen->canvas();
    const auto drawn = [&](int color) { return std::ranges::count(canvas.surface().pixels, uint8_t(color)); };
    // Two lines, twenty rows, up from the area's bottom; its corners and its tail are blocks of their places' colours.
    f.windows->bubble("A\rA", {100, 0, 160, 100});
    CHECK(canvas.at(130, 78) == 15 && canvas.at(130, 77) == 7 && canvas.at(130, 100) == 15);
    CHECK(canvas.at(100, 80) == 0 && canvas.at(100, 90) == 0); // the letters
    CHECK(drawn(1) == 32 && drawn(2) == 32 && drawn(3) == 32 && drawn(4) == 32);
    CHECK(drawn(7 - 1) == 0 && drawn(5) == 0);
    // Down from its top, and at the side, where it's no lower than thirty rows.
    canvas.fill(kWholeScreen, 7);
    f.windows->bubble("A", {100, 20, 160, 100}, Tail::kLeft, false);
    CHECK(canvas.at(130, 18) == 15 && canvas.at(130, 50) == 15 && canvas.at(130, 54) == 7);
    CHECK(drawn(5) == 32 && drawn(6) == 0);
    canvas.fill(kWholeScreen, 7);
    f.windows->bubble("A", {100, 20, 160, 100}, Tail::kRight, false);
    CHECK(drawn(5) == 0 && drawn(6) == 32);
}

} // namespace

static const test::Suite kSuite("carmen.unit.windows", {{"choosing", testChoosing},
                                                        {"modes", testModes},
                                                        {"sound key", testSoundKey},
                                                        {"typing", testTyping},
                                                        {"questions", testQuestions},
                                                        {"messages", testMessages},
                                                        {"bubbles", testBubbles}});
