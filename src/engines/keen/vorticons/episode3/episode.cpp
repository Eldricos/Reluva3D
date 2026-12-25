// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/episode3/episode.h"

#include "engines/keen/vorticons/episode3/art.h"
#include "engines/keen/vorticons/episode3/episode_map.h"
#include "engines/keen/vorticons/episode3/episode_title.h"
#include "engines/keen/vorticons/episode3/episode_world.h"
#include "engines/keen/vorticons/game.h"

#include <array>
#include <memory>
#include <string>

namespace reluva::keen::vorticons::episode3 {

namespace {

constexpr Words kWords = {.quit = 0x223b,
                          .quitTo = 0x2248,
                          .sound = 0x2271,
                          .cheating = 0x227e,
                          .godOn = 0x2360,
                          .godOff = 0x2371,
                          .pressEnter = 0,
                          .oops = 0x2d2a,
                          .keyLetters = 0x24aa,
                          .firstNames = 0x2d91,
                          .places = 0x2e44,
                          .yourScore = 0x2f55,
                          .congratulations = 0x2f65,
                          .youGot = 0x2f7e,
                          .enterName = 0x2f8c,
                          .livesLeft = 0x2fa7,
                          .menu = 0x2fb5,
                          .useThe = 0x3030,
                          .useKeys = 0x3039,
                          .about = 0x3050,
                          .saveOnMap = 0x3222,
                          .whichSave = 0x3262,
                          .overwrite = 0x329d,
                          .saved = 0x32d1,
                          .continueWhich = 0x3322,
                          .noSuchSave = 0x334d,
                          .strangeSave = 0x3374,
                          .readingKeys = 0x33a7};

constexpr Pictures kPictures = {
    .gameOver = 6, .an = 7, .presentation = 8, .publisher = 9, .ofA = 11, .product = 12, .makers = 13, .last = 13};

constexpr std::array<StatusPart, 11> kStatusParts = {{{0x22d4, 0},
                                                      {0x22f2, 12},
                                                      {0x22f5, 0},
                                                      {0x2313, 19},
                                                      {0x2316, 19},
                                                      {0x2319, 19},
                                                      {0x231c, 0},
                                                      {0x233a, 11},
                                                      {0x233d, 11},
                                                      {0x2340, 11},
                                                      {0x2343, 0}}};
constexpr Status kStatus = {11, 9, kStatusParts};

class Episode3 : public Episode {
public:
    const Words &words() const override { return kWords; }
    const Pictures &pictures() const override { return kPictures; }
    size_t lastSprite() const override { return size_t(sprite::kLast); }
    size_t lastTile() const override { return tile::kArmMiddle; }

    void equip(Progress &progress) const override {
        constexpr int16_t kShots = 5;
        progress.pogo = true;
        progress.shots = kShots;
    }

    std::unique_ptr<World> level(Game &game, int number) const override {
        return std::make_unique<EpisodeWorld>(game, number);
    }
    std::unique_ptr<Overworld> map(Game &game) const override { return std::make_unique<EpisodeMap>(game); }
    std::unique_ptr<Title> title(Game &game) const override { return std::make_unique<EpisodeTitle>(game); }
    const Status &status() const override { return kStatus; }

    // (0x0ea7)
    void drawStatus(Game &game, int left, int top) const override {
        constexpr int kAnkhTicks = 0x90; // to what's shown as one
        const Progress &progress = game.progress;
        Windows &windows = game.windows;
        const auto draw = [&](int number, int column, int y) {
            game.page.drawAt(game.data.graphics.tiles[size_t(number)], left + column, top * 8 + y);
        };
        draw(tile::kPistol, 21, 28);
        windows.setPlace(left + 24, top + 4);
        windows.print(std::to_string(progress.shots));
        draw(tile::kAnkh, 3, 60);
        windows.setPlace(left + 7, top + 8);
        windows.print(std::to_string(game.ankh / kAnkhTicks));
        for (int i = 0; i < 4; ++i)
            if (progress.keys[size_t(i)])
                draw(tile::kKeyCard + i, 13 + i * 4, 60);
    }

    void drawFeats(Game &, int, int) const override {}
};

} // namespace

const Episode &episode() {
    static const Episode3 kEpisode;
    return kEpisode;
}

} // namespace reluva::keen::vorticons::episode3
