// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/ui/desk.h"

#include <cstdint>
#include <vector>

namespace reluva::cluemd {

/** The screens of cards (0392:0006): laid out in rows, to choose one or to look at them. */
class CardTable {
public:
    /** How many cards there's room for. */
    enum class Layout : uint8_t { kTwelve, kTen, kThree };

    /** GameText::prompts, by its place there. */
    enum class Prompt : uint8_t {
        kSnoopPlayer,
        kSnoopCard,
        kSuggestSuspect,
        kSuggestWeapon,
        kAccuseRoom,
        kAccuseSuspect,
        kAccuseWeapon,
        kNone
    };

    /** `cards` are the numbers of CARDS' pictures, as many as there's room for; `desk` has to outlive it. */
    CardTable(Desk &desk, Layout layout, std::vector<uint8_t> cards, Prompt prompt = Prompt::kNone);

    /** Shows them, with an [ Exit ] if `exit`. */
    void draw(bool exit);
    /** Shows another card at a place. */
    void put(int place, uint8_t card);

    /** The number of the card at a pixel, from 0; -1 if there's none. */
    int cardAt(Point pixel) const;
    /** Whether [ Exit ] is at a pixel. */
    bool exitAt(Point pixel) const;

    /** Waits until one of those drawn is chosen: its number is then in `chosen`. */
    Outcome choose(int &chosen);

private:
    Point position(int place) const;

    Desk &_desk;
    Layout _layout;
    std::vector<uint8_t> _cards;
    Prompt _prompt;
};

/** The back of a card. */
constexpr uint8_t kCardBack = 0;

} // namespace reluva::cluemd
