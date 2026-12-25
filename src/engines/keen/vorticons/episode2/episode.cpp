// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/episode2/episode.h"

#include "engines/keen/vorticons/episode2/art.h"
#include "engines/keen/vorticons/episode2/episode_map.h"
#include "engines/keen/vorticons/episode2/episode_title.h"
#include "engines/keen/vorticons/episode2/episode_world.h"
#include "engines/keen/vorticons/episode2/words.h"
#include "engines/keen/vorticons/game.h"

#include <array>
#include <string>

namespace reluva::keen::vorticons::episode2 {

namespace {

constexpr Words kWords = {.quit = 0x2103,
                          .quitTo = 0x2110,
                          .sound = 0x2139,
                          .cheating = 0x2146,
                          .godOn = 0x2264,
                          .godOff = 0x2275,
                          .pressEnter = 0x2a14,
                          .oops = 0x2cf0,
                          .keyLetters = 0x23ae,
                          .firstNames = 0x2d57,
                          .places = 0x2da2,
                          .yourScore = 0x2eb3,
                          .congratulations = 0x2ee9,
                          .youGot = 0x2f02,
                          .enterName = 0x2f10,
                          .livesLeft = 0x2f2b,
                          .menu = 0x2f39,
                          .useThe = 0x2fb4,
                          .useKeys = 0x2fbd,
                          .about = 0x2fd4,
                          .saveOnMap = 0x31ae,
                          .whichSave = 0x31ee,
                          .overwrite = 0x3229,
                          .saved = 0x325d,
                          .continueWhich = 0x32ae,
                          .noSuchSave = 0x32d9,
                          .strangeSave = 0x3300,
                          .readingKeys = 0x3333};

constexpr Pictures kPictures = {
    .gameOver = 7, .an = 8, .presentation = 9, .publisher = 10, .ofA = 15, .product = 16, .makers = 17, .last = 17};

constexpr std::array<StatusPart, 12> kStatusParts = {{{0x219c, 0},
                                                      {0x21ba, 12},
                                                      {0x21bd, 0},
                                                      {0x21db, 19},
                                                      {0x21de, 19},
                                                      {0x21e1, 19},
                                                      {0x21e4, 0},
                                                      {0x2202, 19},
                                                      {0x2205, 19},
                                                      {0x2208, 19},
                                                      {0x220b, 19},
                                                      {0x220e, 0}}};
constexpr Status kStatus = {12, 9, kStatusParts};

class Episode2 : public Episode {
public:
    const Words &words() const override { return kWords; }
    const Pictures &pictures() const override { return kPictures; }
    size_t lastSprite() const override { return size_t(sprite::kShip); }
    size_t lastTile() const override { return tile::kLast; }

    void equip(Progress &progress) const override {
        constexpr int16_t kShots = 3;
        progress.pogo = true;
        progress.shots = kShots;
    }

    std::unique_ptr<World> level(Game &game, int number) const override {
        return std::make_unique<EpisodeWorld>(game, number);
    }
    std::unique_ptr<Overworld> map(Game &game) const override { return std::make_unique<EpisodeMap>(game); }
    std::unique_ptr<Title> title(Game &game) const override { return std::make_unique<EpisodeTitle>(game); }
    const Status &status() const override { return kStatus; }

    // (0x0e3a)
    void drawStatus(Game &game, int left, int top) const override {
        constexpr int kKey = 0x1a8;
        constexpr int kRaygun = 0x19e;
        const Progress &progress = game.progress;
        Windows &windows = game.windows;
        const auto draw = [&](int number, int column, int y) {
            game.page.drawAt(game.data.graphics.tiles[size_t(number)], left + column, top * 8 + y);
        };
        draw(kRaygun, 21, 28);
        windows.setPlace(left + 24, top + 4);
        windows.print(std::to_string(progress.shots));
        for (int i = 0; i < 4; ++i)
            if (progress.keys[size_t(i)])
                draw(kKey + i, 21 + i % 2 * 4, 56 + i / 2 * 16);
        for (int i = 0; i < int(progress.cities.size()); ++i) {
            if (!progress.cities[size_t(i)])
                continue;
            windows.setPlace(left + i / 4 * 10, top + 7 + i % 4);
            windows.print(game.data.program.string(words::kCityNames[size_t(i)]));
        }
    }

    // How many cities were saved.
    void drawFeats(Game &game, int left, int top) const override {
        const Program &program = game.data.program;
        const int cities = game.progress.citiesSaved();
        game.windows.setPlace(left + 6, top + 6);
        game.windows.print(program.string(words::kYouSaved));
        if (cities)
            game.windows.print(std::to_string(cities));
        game.windows.print(program.string(!cities ? words::kNoCities : cities == 1 ? words::kCity : words::kCities));
    }
};

} // namespace

const Episode &episode() {
    static const Episode2 kEpisode;
    return kEpisode;
}

} // namespace reluva::keen::vorticons::episode2
