// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/episode1/episode.h"

#include "engines/keen/vorticons/episode1/art.h"
#include "engines/keen/vorticons/episode1/episode_map.h"
#include "engines/keen/vorticons/episode1/episode_title.h"
#include "engines/keen/vorticons/episode1/episode_world.h"
#include "engines/keen/vorticons/game.h"

#include <array>
#include <string>

namespace reluva::keen::vorticons::episode1 {

namespace {

constexpr Words kWords = {.quit = 0x1d5b,
                          .quitTo = 0x1d68,
                          .sound = 0x1d91,
                          .cheating = 0x1d9e,
                          .godOn = 0x1ea6,
                          .godOff = 0x1eb7,
                          .pressEnter = 0x240f,
                          .oops = 0x2444,
                          .keyLetters = 0x244e,
                          .firstNames = 0x28ef,
                          .places = 0x2ac3,
                          .yourScore = 0x2e36,
                          .congratulations = 0x2e46,
                          .youGot = 0x2e5f,
                          .enterName = 0x2e6d,
                          .livesLeft = 0x2e88,
                          .menu = 0x2e96,
                          .useThe = 0x2f11,
                          .useKeys = 0x2f1a,
                          .about = 0x2f30,
                          .saveOnMap = 0x3130,
                          .whichSave = 0x3170,
                          .overwrite = 0x31ab,
                          .saved = 0x31df,
                          .continueWhich = 0x3230,
                          .noSuchSave = 0x325b,
                          .strangeSave = 0x3282,
                          .readingKeys = 0x32b5};

constexpr Pictures kPictures = {
    .gameOver = 7, .an = 8, .presentation = 9, .publisher = 10, .ofA = 15, .product = 16, .makers = 17, .last = 17};

constexpr std::array<StatusPart, 18> kStatusParts = {{{0x1e02, 0},
                                                      {0x1e20, 12},
                                                      {0x1e23, 0},
                                                      {0x1e41, 14},
                                                      {0x1e44, 14},
                                                      {0x1e47, 14},
                                                      {0x1e4a, 0},
                                                      {0x1e68, 8},
                                                      {0x1e6a, -6},
                                                      {0x1e6d, 8},
                                                      {0x1e6f, -6},
                                                      {0x1e72, 8},
                                                      {0x1e74, -6},
                                                      {0x1e77, 0},
                                                      {0x1e81, -6},
                                                      {0x1e84, 8},
                                                      {0x1e86, -6},
                                                      {0x1e89, 0}}};
constexpr Status kStatus = {13, 6, kStatusParts};

class Episode1 : public Episode {
public:
    const Words &words() const override { return kWords; }
    const Pictures &pictures() const override { return kPictures; }
    size_t lastSprite() const override { return size_t(sprite::kQuestion); }
    size_t lastTile() const override { return tile::kLast; }
    void equip(Progress &) const override {}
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
        constexpr int kPogo = 0x19f;
        const Progress &progress = game.progress;
        const auto draw = [&](int number, int column, int row, int pixels) {
            game.page.drawAt(game.data.graphics.tiles[size_t(number)], left + column, (top + row) * 8 + pixels);
        };
        for (int i = 0; i < 4; ++i)
            draw((progress.parts[size_t(i)] ? tile::kPart : tile::kMissingPart) + i, 16 + i * 3, 3, 4);
        for (int i = 0; i < 4; ++i)
            if (progress.keys[size_t(i)])
                draw(kKey + i, 19 + i % 2 * 4, 7, i < 2 ? 3 : 21);
        draw(kRaygun, 3, 7, 4);
        game.windows.setPlace(left + 3, top + 11);
        game.windows.print(std::to_string(progress.shots));
        if (progress.pogo)
            draw(kPogo, 11, 8, 4);
    }

    // The ship's parts.
    void drawFeats(Game &game, int left, int top) const override {
        constexpr int kColumn = 11;
        for (int i = 0; i < int(game.progress.parts.size()); ++i)
            if (game.progress.parts[size_t(i)])
                game.page.drawAt(game.data.graphics.tiles[size_t(tile::kPart + i)], left + kColumn + i * 2,
                                 (top + 6) * 8 - 4);
    }
};

} // namespace

const Episode &episode() {
    static const Episode1 kEpisode;
    return kEpisode;
}

} // namespace reluva::keen::vorticons::episode1
