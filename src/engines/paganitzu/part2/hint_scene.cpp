// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part2/hint_scene.h"

#include "common/random.h"
#include "engines/paganitzu/ui/boxes.h"

#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace reluva::paganitzu::part2 {

namespace {

/** What the face says in each room, by the messages' numbers (0x85a4). */
const std::array<std::vector<int>, 20> kSaid{{{262, 267, 272, 275},
                                              {278, 281},
                                              {282},
                                              {285},
                                              {287},
                                              {291},
                                              {296},
                                              {301, 305},
                                              {310, 312},
                                              {307},
                                              {317},
                                              {320, 323, 326, 330, 334, 339},
                                              {344, 348},
                                              {314},
                                              {349, 352, 354, 356, 360, 363, 367},
                                              {370, 371, 373, 377, 380},
                                              {385, 391, 396, 399},
                                              {402, 406, 410},
                                              {415},
                                              {418}}};

/** Two pictures of the mouth, shut and then open, as `tile` counts them, and where they go (0x8298). */
struct Mouth {
    size_t tile;
    Point at;
};
constexpr std::array<Mouth, 10> kMouths{{{79, {108, 55}},
                                         {81, {108, 50}},
                                         {83, {108, 60}},
                                         {85, {113, 55}},
                                         {87, {103, 55}},
                                         {89, {111, 52}},
                                         {91, {111, 58}},
                                         {93, {105, 52}},
                                         {95, {105, 58}},
                                         {97, {106, 54}}}};

} // namespace

// 0x804e
void showHint(Painter &painter, Console &console, std::mt19937 &random, int room) {
    constexpr Rect kFace(22, 15, 182, 175);
    constexpr Rect kWall(182, 49, 310, 193);
    openBox(painter, console, {0, 0, 320, 200});
    painter.outline({1, 1, 319, 199}, ega::kBlack);
    painter.outline({0, 0, 320, 200}, ega::kBlack);
    const Artwork &art = painter.art();
    painter.columns(art.faceTiles, 0, kFace);
    painter.columns(art.mouthTiles, 0, kWall);

    console.controls().forget();
    const std::span<const int> said = kSaid.at(size_t(room - 1));
    for (size_t i = 0; i < said.size(); ++i) {
        if (i > 0)
            painter.text(art.messages.message(size_t(said[i - 1])), ega::kBlack);
        painter.message(said[i]);
        Console::Answer answer = Console::Answer::kNone;
        while (answer == Console::Answer::kNone && !console.isLeaving()) {
            const Mouth &mouth = kMouths.at(size_t(random::below(random, int(kMouths.size()))));
            painter.picture(art.mouthTiles, mouth.tile + 1, mouth.at);
            answer = console.waitOnForKey(2);
            painter.picture(art.mouthTiles, mouth.tile, mouth.at);
        }
        if (answer == Console::Answer::kBack)
            return;
    }
}

} // namespace reluva::paganitzu::part2
