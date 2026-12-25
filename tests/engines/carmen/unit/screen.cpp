// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's screen: its ticks, colours, banks and pointer, the
// animations played on it, and the game's random numbers.

#include "engines/carmen/game/animate.h"
#include "engines/carmen/game/chance.h"
#include "engines/carmen/game/screen.h"
#include "engines/carmen/tools/player.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <optional>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

void openMadeUp(GameData &data, const std::filesystem::path &tmp) {
    CHECK(!data.open({test::makeCarmen(tmp, true)}, tmp));
}

int shownAt(const Player &player, int x, int y) {
    return *draw::at(player.screen(), x, y);
}

void testChance() {
    // Microsoft C's rand() gives 41, 18467 and 6334 after srand(1).
    Chance chance(1);
    CHECK(chance.upTo(0x7ffe) == 41 && chance.upTo(318) == 18467 / 102 && chance.upTo(198) == 6334 / 164);
    // Never past the most, however the division falls.
    bool all[4] = {};
    for (int i = 0; i < 1000; ++i) {
        const int drawn = chance.upTo(3);
        CHECK(drawn >= 0 && drawn <= 3);
        all[drawn & 3] = true;
    }
    CHECK(std::ranges::all_of(all, [](bool seen) { return seen; }));
}

void testTime(const std::filesystem::path &tmp) {
    GameData data;
    openMadeUp(data, tmp);
    Player player;
    Screen screen(player, data, {});
    CHECK(!screen.open() && player.width() == 320 && player.height() == 200 && !player.cursorVisible());
    screen.wait(144); // two seconds, at 72.005 a second
    CHECK(player.getMillis() >= 1999 && player.getMillis() <= 2014);

    // It's shown once however long it waits, until something's drawn or a colour changes.
    const int frames = player.frames();
    screen.wait(10);
    CHECK(player.frames() == frames);
    screen.canvas().dot(3, 4, 5);
    screen.wait(10);
    CHECK(player.frames() == frames + 1 && shownAt(player, 3, 4) == 5);
    screen.setColor(5, vgaColor(1, 2, 3));
    screen.wait(0); // even this shows it
    CHECK(player.frames() == frames + 2 && player.colors()[5].g == 2 << 2);
    screen.restoreColors();
    screen.poll();
    CHECK(player.colors()[5].r == 5 << 2 && player.colors()[5].g == 1 << 2);

    // Cancelled, a wait ends; by any other key it doesn't.
    uint64_t from = player.getMillis();
    player.press(from + 100, 'x');
    player.press(from + 300, key::kEscape);
    screen.wait(720);
    CHECK(player.getMillis() - from >= 300 && player.getMillis() - from < 350);

    // What's done meanwhile, which ends with what it was given for.
    int done = 0;
    {
        const WhileWaiting counting(screen, [&] {
            ++done;
            return screen.poll();
        });
        screen.wait(5);
        CHECK(done >= 5);
        done = 0;
    }
    screen.wait(5);
    CHECK(!done);

    // Gone from in the middle of anything.
    for (const bool byKey : {true, false}) {
        from = player.getMillis();
        if (byKey)
            player.press(from + 100, 'q', keymod::kCtrl);
        else
            player.leave(from + 100);
        std::optional<Error> why;
        try {
            screen.wait(72);
        } catch (const Ending &ending) {
            why = ending.why;
        }
        CHECK(why && !*why);
        if (byKey)
            player.delayMillis(100);
    }
}

void testBanks(const std::filesystem::path &tmp) {
    GameData data;
    openMadeUp(data, tmp);
    Player player;
    Screen screen(player, data, {});
    const PictureBank crowns = screen.load(DataFile::kInterface, 50, 1);
    CHECK(crowns.count() == 6 && crowns[0].pixel(0, 0) == 16 + 1 && crowns.color(15) == 31);
    CHECK(crowns[1].pixel(0, 0) == 1 && crowns[1].pixel(1, 0) == 0); // a shape has no colours of its own
    CHECK(screen.color(16 + 3).r == 3 << 2 && screen.color(16 + 3).g >> 2 == 50);
    // The first free one from the ninth, and again once it's let go.
    std::vector<std::optional<PictureBank>> held;
    for (int bank = 9; bank < 16; ++bank) {
        held.push_back(screen.load(DataFile::kInterface, 65));
        CHECK(held.back()->color(1) == bank * 16 + 1);
    }
    bool full = false;
    try {
        screen.load(DataFile::kInterface, 65);
    } catch (const Ending &ending) {
        full = bool(ending.why);
    }
    CHECK(full);
    held[2].reset();
    CHECK(screen.load(DataFile::kInterface, 65).color(1) == 11 * 16 + 1);
    held.clear();
    CHECK(screen.load(DataFile::kInterface, 80).color(1) == 9 * 16 + 1);
    // One without colours is in the program's own.
    CHECK(screen.load(DataFile::kBubbles, 65476)[2].pixel(0, 0) == 3);
    bool missing = false;
    try {
        screen.load(DataFile::kInterface, 41);
    } catch (const Ending &ending) {
        missing = bool(ending.why);
    }
    CHECK(missing);
}

void testChanges(const std::filesystem::path &tmp) {
    GameData data;
    openMadeUp(data, tmp);
    Player player;
    Screen screen(player, data, {});
    CHECK(!screen.open());
    Canvas next;
    next.fill(kWholeScreen, 7);
    const uint64_t from = player.getMillis();
    std::vector<int> rows; // of the first six, as each pass shows them
    for (int pass = 0; pass < 5; ++pass)
        player.at(from + 30 + uint64_t(pass) * 1000 * 4 / 72, [&] {
            int shown = 0;
            for (int y = 0; y < 6; ++y)
                shown |= (shownAt(player, 100, y) == 7) << y;
            rows.push_back(shown);
        });
    screen.reveal(next);
    CHECK(rows == std::vector<int>({0b100001, 0b100011, 0b100111, 0b101111, 0b111111}));
    CHECK(player.getMillis() - from > 270 && player.getMillis() - from < 290);

    screen.setColor(20, vgaColor(3, 0, 1));
    screen.setColor(21, vgaColor(63, 63, 63));
    screen.fadeOut({20, 21});
    CHECK(!screen.color(20).r && !screen.color(21).r && !screen.color(21).b);

    // The pointer: a point in a square, over the picture and never in it.
    screen.canvas().fill(kWholeScreen, 7);
    CHECK(!screen.showPointer(true));
    screen.movePointer({50, 60});
    screen.poll();
    CHECK(shownAt(player, 50, 60) == 14 && shownAt(player, 49, 59) == 0 && shownAt(player, 51, 61) == 0);
    CHECK(shownAt(player, 48, 60) == 7 && shownAt(player, 52, 60) == 7 && screen.canvas().at(50, 60) == 7);
    screen.movePointer({319, 199});
    screen.poll();
    CHECK(shownAt(player, 319, 199) == 14 && shownAt(player, 50, 60) == 7);
    CHECK(screen.showPointer(false));
    screen.poll();
    CHECK(shownAt(player, 319, 199) == 7);
}

void testAnimation(const std::filesystem::path &tmp) {
    GameData data;
    openMadeUp(data, tmp);
    Player player;
    Screen screen(player, data, {});
    CHECK(!screen.open());
    Sounds sounds(player, data, {});
    const PictureBank pictures = screen.load(DataFile::kInterface, 40);
    screen.canvas().fill(kWholeScreen, 7);

    using Op = Animation::Op;
    Animation script;
    script.area = {100, 100, 140, 140};
    const auto shownAfter = [&](std::vector<Animation::Step> steps) {
        script.steps = std::move(steps);
        screen.canvas().fill(kWholeScreen, 7);
        animate(screen, sounds, script, pictures);
        return screen.canvas();
    };
    const uint8_t first = pictures[0].pixel(0, 0);
    // The third of its frames goes back to the first of its two pictures; its foot is five above the area's.
    Canvas end = shownAfter({{Op::kFrames, {0, 0, 1}}, {Op::kX, {0, 10, 0}}, {Op::kY, {0, 5, 0}}, {Op::kPlay, {3, 2}}});
    CHECK(end.at(110, 131) == first && end.at(117, 134) == first);
    CHECK(end.at(109, 131) == 7 && end.at(110, 130) == 7 && end.at(110, 135) == 7);
    // Moving, it leaves nothing behind, and what's outside the area stays.
    end = shownAfter({{Op::kFrames, {0, 0, 0}},
                      {Op::kX, {0, 0xfc, 0xff}},
                      {Op::kY, {0, 0, 0}},
                      {Op::kSpeed, {0, 2, 1}},
                      {Op::kPlay, {4, 1}}});
    CHECK(end.at(104, 132) == first && end.at(111, 135) == first && end.at(103, 135) == 7 && end.at(104, 136) == 7);
    // Round again as many times as it's told, five frames in all.
    const uint64_t from = player.getMillis();
    shownAfter({{Op::kFrames, {0, 0, 0}}, {Op::kRepeat, {4}}, {Op::kPlay, {1, 10}}, {Op::kNext, {0xff}}});
    CHECK(player.getMillis() - from > 680 && player.getMillis() - from < 720);
    // In one colour, on a ground of its own; and a sprite and a picture that aren't there.
    script.background = 1 + 9;
    end = shownAfter({{Op::kFrames, {4, 0, 0}},
                      {Op::kY, {4, 0, 0}},
                      {Op::kColor, {4, 1 + 3}},
                      {Op::kFrames, {5, 0, 0}},
                      {Op::kFrames, {1, 90, 91}},
                      {Op::kShowAll, {}},
                      {Op::kPlay, {1, 1}},
                      {Op::kWait, {3, 0}}});
    CHECK(end.at(100, 139) == 3 && end.at(139, 100) == 9 && end.at(140, 100) == 7);
    // Told to show no picture, a sprite is gone.
    script.background = 0;
    end = shownAfter({{Op::kFrames, {0, 0, 0}},
                      {Op::kY, {0, 0, 0}},
                      {Op::kPlay, {1, 1}},
                      {Op::kFrames, {0, 255, 255}},
                      {Op::kPlay, {1, 1}}});
    CHECK(std::ranges::all_of(end.surface().pixels, [](uint8_t pixel) { return pixel == 7; }));

    // One sound waited for, 50 ms long, and another that goes on till it's told to stop.
    uint64_t start = player.getMillis();
    shownAfter({{Op::kSound, {12, 1}}});
    CHECK(player.getMillis() - start >= 40 && player.getMillis() - start < 80 && sounds.playing().empty());
    sounds.play(test::kCarmenLoop);
    shownAfter({{Op::kSound, {99, 0}}, {Op::kPlay, {1, 9}}});
    CHECK(sounds.playing().size() == 1);
    shownAfter({{Op::kSound, {255, 0}}});
    CHECK(sounds.playing().empty());
    // Whatever the player does stops one that's waited for.
    start = player.getMillis();
    sounds.play(test::kCarmenLoop);
    player.press(start + 100, 'x');
    shownAfter({{Op::kSound, {254, 0}}});
    CHECK(player.getMillis() - start < 200);
}

} // namespace

static const test::Suite kSuite("carmen.unit.screen", {{"chance", [](const std::filesystem::path &) { testChance(); }},
                                                       {"time", testTime},
                                                       {"banks", testBanks},
                                                       {"changes", testChanges},
                                                       {"animation", testAnimation}});
