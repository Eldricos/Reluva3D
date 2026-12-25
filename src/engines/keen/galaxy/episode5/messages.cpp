// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/episode5/messages.h"

#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/episode5/numbers.h"
#include "engines/keen/galaxy/game.h"

#include <array>
#include <vector>

namespace reluva::keen::galaxy::episode5 {

namespace {

// Pictures and such, by chunk.
constexpr size_t kGalaxy = 0x59;
constexpr size_t kKeen = 0x5a; // the next has his thumb up
constexpr size_t kGameOver = 0x62;
constexpr size_t kStars = 0x133d;

// The picture flashes, by two of its colours; the numbers are the card's registers' (0x185a in the data).
bool flashGalaxy(Console &console) {
    constexpr int kSteps = 18;
    constexpr int kFrames = 10;
    constexpr std::array<uint8_t, kSteps> kDark = {8, 8, 7, 15, 7, 8, 0, 8, 7, 15, 7, 8, 0, 0, 0, 0, 0, 0};
    constexpr std::array<uint8_t, kSteps> kLight = {7, 7, 7, 7, 7, 15, 7, 8, 0, 7, 15, 7, 8, 0, 0, 0, 0, 0};
    std::array<uint8_t, 16> registers = {0, 1, 2, 3, 4, 5, 6, 7, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f};
    for (size_t i = 0; i < kSteps; ++i) {
        registers[7] = kLight[i];
        registers[8] = kDark[i];
        console.setColors(registers);
        console.frames(kFrames);
        if (console.key())
            return false;
    }
    return true;
}

// Then its stars fly apart.
void burstGalaxy(Game &game) {
    constexpr int kSteps = 60;
    constexpr int kFrames = 4;
    constexpr int kUnit = 128; // to a pixel
    constexpr uint8_t kWhite = 15;
    std::vector<Star> stars;
    if (const Extra *extra = game.extra(kStars); !extra || readStars(extra->bytes, stars))
        return;
    for (int i = 0; i < kSteps && !game.console.key(); ++i) {
        game.page.fill(0, 0, Page::kWidth, Page::kHeight, 0);
        for (Star &star : stars) {
            // One that leaves the screen stays out of sight.
            const auto x = uint16_t(star.x + star.speedX);
            if (x > Page::kScreenWidth * kUnit)
                continue;
            star.x = x;
            const auto y = uint16_t(star.y + star.speedY);
            if (y > Page::kScreenHeight * kUnit)
                continue;
            star.y = y;
            game.page.set(x / kUnit, y / kUnit, kWhite);
        }
        game.console.show(game.page);
        game.console.frames(kFrames);
    }
}

} // namespace

void sayFused(Game &game, int level) {
    constexpr int kPictureWidth = 0x30;
    constexpr int kFrames = 30;
    game.console.waitForSound();
    Canvas canvas(game.console, game.data.graphics, game.page);
    canvas.open(26, 8);
    Canvas::Area area = canvas.area();
    area.width -= kPictureWidth;
    canvas.setArea(area);
    canvas.setY(area.top + 12);
    canvas.picture(kKeen, area.left + area.width, area.top);
    canvas.printCentred(game.data.program.text(level == kBaseLevel ? 0x18bb : 0x18e0));
    canvas.showAndWait(kFrames);
    canvas.picture(kKeen + 1, area.left + area.width, area.top);
    canvas.showAndWait(kFrames);
    game.console.stopSong();
}

void blowUpGalaxy(Game &game) {
    constexpr int kSongLevel = 18; // no level, but the table has a song for it
    constexpr int kTicks = 0x690;
    Console &console = game.console;
    console.fadeOut();
    game.page.setPan(0, 0);
    Canvas canvas(console, game.data.graphics, game.page);
    canvas.fill({0, 0, Page::kWidth, Page::kHeight}, 0);
    canvas.picture(kGalaxy, 0, 0);
    canvas.show();
    console.fadeIn();
    console.forgetKeys();
    console.play(sound::kGalaxyFlashes);
    if (flashGalaxy(console)) {
        console.play(sound::kGalaxyBursts);
        burstGalaxy(game);
    }
    canvas.fill({0, 0, Page::kWidth, Page::kHeight}, 0);
    console.show(game.page);
    console.setLight(Light::kNormal);
    console.startSong(game.data.program.levelSong(kSongLevel));
    canvas.picture(kGameOver, 0x20, 0x50);
    canvas.show();
    console.forgetKeys();
    console.waitForKey(kTicks);
    console.stopSong();
}

} // namespace reluva::keen::galaxy::episode5
