// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Champions page: the list in the copy's CLIST.DAT, if it has one,
// under the heading the game shows it with.

#include "engines/wof/pages/pages.h"

#include "graphics/draw.h"

namespace reluva::wof {

namespace {

class ChampionPage : public Page {
public:
    ChampionPage(Surface &screen, const GameData &data) : _screen(screen), _data(data) {}

    void activate(uint64_t /*nowMs*/) override {
        draw::fill(_screen, kBlack);
        draw::blit(_screen, _data.championsHeading, 0, 0);
        int row = 6;
        for (const Champion &champion : _data.champions) {
            drawText(_screen, 4, row, champion.name, kYellow);
            drawText(_screen, 18, row, std::to_string(champion.visits));
            drawText(_screen, 26, row, "$" + std::to_string(champion.winnings));
            ++row;
        }
        if (_data.champions.empty())
            drawText(_screen, 4, row, "Nobody yet");
    }

    void handleKey(uint32_t /*key*/, uint64_t /*nowMs*/) override {}

    std::string title() const override { return "Wheel of Fortune: Champions"; }

private:
    Surface &_screen;
    const GameData &_data;
};

} // namespace

std::unique_ptr<Page> makeChampionPage(Surface &screen, const GameData &data) {
    return std::make_unique<ChampionPage>(screen, data);
}

} // namespace reluva::wof
