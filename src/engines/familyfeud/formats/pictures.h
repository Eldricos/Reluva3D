// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

// Family Feud's pictures (docs/engines/familyfeud/formats/cut.md).

namespace reluva::familyfeud {

constexpr int kScreenW = 320;
constexpr int kScreenH = 200;
constexpr int kPixelsPerByte = 4;

/** The game's colours: CGA's second palette, bright, on black. */
constexpr std::array<Color, 4> kPalette = {{{0, 0, 0}, {85, 255, 85}, {255, 85, 85}, {255, 255, 85}}};

/** Where a picture is in its file, its size, and where the game draws it. */
struct PictureSpec {
    size_t offset = 0;
    int rows = 0;
    int rowBytes = 0;
    int x = 0; // on the screen, in pixels; for one drawn in several places, the first
    int y = 0;

    /** Its size in the file. */
    size_t size() const { return size_t(rows) * size_t(rowBytes); }
    /**
     * Whether it's a picture that fits on the screen where it goes. The
     * game draws rows in pairs, from an even one.
     */
    bool fitsScreen() const {
        return rows > 0 && rows % 2 == 0 && rowBytes > 0 && x >= 0 && y >= 0 && y % 2 == 0 &&
               x + rowBytes * kPixelsPerByte <= kScreenW && y + rows <= kScreenH;
    }
};

/** Decodes a picture into a CLUT8 surface, a pixel an index in kPalette; fails if it runs past the file. */
Error readPicture(std::span<const uint8_t> file, const PictureSpec &spec, Surface &out);

/** The pictures whose sizes and places are in the game's code. The people's are in its tables (program.h). */
enum class PictureId {
    kTitle,
    kBoard,
    kPlaceCovered, // an answer's place on the board, while it's hidden
    kPlaceUnused,  // one the question has no answer for
    kPlaceOpen,    // one with its answer showing, to be written over it
    kFamilyDesk,
    kPodium, // where two face off, and what it stands on
    kPodiumPost,
    kStrikeMask, // kept where it's yellow and cleared where it's black, then the strike added to it
    kStrike,
    kFastMoneyDesk,
    kChampions, // the word, over their list
    kHooray,
    kOooh,
    kMonoPlaceCovered, // in place of kPlaceCovered and those after it, when started with "mono"
    kMonoPlaceUnused,
    kMonoPlaceOpen,
    kCount
};

/** One of them. */
struct FixedPicture {
    const char *file; // "board.cut"
    const char *name; // for the viewer
    PictureSpec spec;
};

/** Where to find a picture. */
const FixedPicture &fixedPicture(PictureId id);

} // namespace reluva::familyfeud
