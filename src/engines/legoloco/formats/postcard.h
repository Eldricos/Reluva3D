// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::legoloco {

/** A postcard file's size: the game's card record, saved as it is in memory. */
constexpr size_t kPostcardSize = 920;

/** A sticker on a postcard: a clip art picture, centred on its place. */
struct PostcardSticker {
    uint8_t set = 0;    // its clip art category and digit, packed (clipArtName)
    uint8_t number = 0; // in its set, from 1
    int x = 0;          // the centre, in pixels on the card
    int y = 0;
    int width = 0;
    int height = 0;
};

/**
 * A postcard (`.crd`): who it's to and from, its message, stamp and
 * background, and its stickers (docs/engines/legoloco/formats/crd.md).
 */
struct Postcard {
    uint32_t number = 0; // as its file is named, 0910000 for 0910000.crd
    std::string to;      // the addressee's name; "Anyone" unless sent to a player
    std::string from;
    std::string message;
    uint8_t stamp = 0;         // clip art S0nnn; 0 for none
    uint8_t background = 0;    // clip art Rdnnn's number; 0 for none
    uint8_t backgroundSet = 0; // Rdnnn's digit, plus one
    /** The colour the card is filled with, red, green and blue: the editor's colour buttons. */
    std::array<uint8_t, 3> colour{};
    std::vector<PostcardSticker> stickers;
    uint32_t maker = 0;      // the number of the player who made it (their profile's)
    uint16_t attachment = 0; // its attached file's number; 0 for none
    uint32_t notSound = 0;   // 0 when the attachment is a sound (.wav), 1 otherwise
};

/** Reads a postcard file. */
Error parsePostcard(const std::vector<uint8_t> &data, Postcard &out);

/**
 * One of the CD's reply lists, `<n>.crd` or `<n>.rsp` beside the `Easter`
 * cards: what the game picks from at random when a card is posted to the
 * nth name of `easter.usr` (docs/engines/legoloco/formats/crd.md, Replies).
 */
struct ReplyList {
    int count = 0;                  // its first two digits: the game picks from this many lines
    std::vector<std::string> lines; // card numbers (`.crd`) or messages (`.rsp`), in order
};

/** Reads a reply list: a count in two digits, then a line each, ending in CR LF. */
Error parseReplyList(const std::vector<uint8_t> &data, ReplyList &out);

/**
 * Reads `easter.usr`: the names a card can be posted to for a reply, one a
 * line, as the game does (at most 16, of 12 letters).
 */
std::vector<std::string> parseReplyNames(const std::vector<uint8_t> &data);

/**
 * The clip art file a sticker's set and number name (`d1004.bmp`), in
 * art-res's `Clipart` folder or the resource file's `CLIPART`, as the game
 * spells it (the files' own case varies).
 */
std::string clipArtName(uint8_t set, uint8_t number);

/** The set a stamp's and a background's numbers belong to (`category` 31 and 30). */
uint8_t clipArtSet(int category, int digit);

} // namespace reluva::legoloco
