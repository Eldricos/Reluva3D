// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's own pointers: the pictures the scripts load and choose, drawn
// over the view. See docs/engines/phoenixvr/games/shmummy/systems/pointers.md.

#include "common/types.h"
#include "engines/phoenixvr/game/folder.h"
#include "engines/phoenixvr/game/look.h"
#include "engines/phoenixvr/render/colour.h"
#include "image/image.h"

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace reluva::phoenixvr {

/** A pointer's picture and its hot point, the pixel that points, from its top left. */
struct Pointer {
    image::Image picture;
    int hotX = 0;
    int hotY = 0;
};

/** A sprite carried beside the pointer (`SH_Sprite_Cursor`): its middle that far from it, in window pixels. */
struct Carried {
    image::Image picture;
    int dx = 0;
    int dy = 0;
};

/**
 * The game's 64 pointers (+0xa49c), and the two the scripts choose with
 * `SH_Cursor_Set`: the one shown over nothing (`_ON_IDDLE`) and over a hot
 * spot (`_ON_TEST`).
 */
class Pointers {
public:
    static constexpr int kCount = 64;
    /** The scripts' `_ON_IDDLE` and `_ON_TEST` (0x480bf8). */
    static constexpr int kOnIdle = 0;
    static constexpr int kOnTest = 1;

    /** The colours the pointers' pictures are read in (kHigh at first). */
    ///@{
    void setColour(ColourDepth colour) { _colour = colour; }
    ColourDepth colour() const { return _colour; }
    ///@}

    /** Puts a picture in pointer `n`, its hot point the middle until set (0x44b760). */
    void load(int n, image::Image picture);

    /** Sets pointer `n`'s hot point, if it's loaded (0x43ee20). */
    void setHotPoint(int n, int x, int y);

    /** `Cursor_Close(n)` (0x447e50): empties pointer `n`. */
    void close(int n);

    /** `SH_Cursor_Set(kind, n)` (0x413160): `kind` kOnIdle or kOnTest. */
    void choose(int kind, int n);

    /**
     * The pointer to show (0x43d4c0): over a hot spot the test's, if it's
     * loaded, else the idle one; none when that isn't loaded (as the
     * loading screen's `sh_cursor_set(_ON_IDDLE,10)` has it).
     */
    const Pointer *shown(bool overHotSpot) const;

    /** Pointer `n` of the set, or nullptr if it isn't loaded. */
    const Pointer *pointer(int n) const;

    /**
     * `Cursor_Item(item, state, n)` (0x421700): `itemState` is the item's
     * state if the inventory has it. Not there, the test's pointer is `n`;
     * there in `state` (0 to 3, the item's 0, 1, 3 or 5), the idle one is
     * `n`; there in another, the test's is 0. A `state` past 3 does nothing.
     * @return The kind and the pointer chosen, which the game also keeps as
     *         the scripts' (0x47ce00, 0x47ce04); none for a `state` past 3.
     */
    std::optional<std::pair<int, int>> chooseByItem(std::optional<int> itemState, int state, int n);

    /** `SH_Sprite_Cursor(sprite, dx, dy, ...)` (0x412fa0): carries a sprite beside the pointer. */
    void carry(image::Image sprite, int dx, int dy);

    /** `SH_Sprite_Cursor()`: carries nothing. */
    void drop() { _carried.reset(); }

    /** The sprite carried beside the pointer, or nullptr. */
    const Carried *carried() const { return _carried ? &*_carried : nullptr; }

private:
    std::array<std::optional<Pointer>, kCount> _pointers;
    ColourDepth _colour = ColourDepth::kHigh;
    std::optional<Carried> _carried;
    int _idle = 0;
    int _test = 1;
};

/**
 * `Load_Cursors` (0x412480): the five pictures of `data\Sprites\` in the
 * game's folder, as pointers 0 to 4, with their hot points.
 */
Error loadCursors(const Folder &game, Pointers &pointers);

/**
 * `Cursor_Load(n, file[, hotX, hotY])` (0x447ca0): a picture of the
 * level's folder as pointer `n`, 0 to 63, its hot point the middle unless
 * given.
 */
Error loadCursor(const Folder &level, int n, const std::string &file, std::optional<std::pair<int, int>> hot,
                 Pointers &pointers);

/**
 * Where the pointer is drawn over a `width` x `height` view (0x43d51e):
 * none in kSystem, Windows' own showing; the middle in kFollow; else where
 * the look's pointer is.
 */
std::optional<std::pair<float, float>> pointerPlace(const Look &look, int width, int height);

/**
 * Draws a picture with its point (hotX, hotY) at (x, y), blended by its
 * alpha as the software drawer blends (0x442c80). On a surface larger than
 * 640 x 480 it's stretched with it, where the game sizes only the hot
 * point (0x44c040, 0x44c150); the game's window is 640 x 480.
 */
void drawPicture(Surface &out, const image::Image &picture, int hotX, int hotY, float x, float y,
                 ColourDepth colour = ColourDepth::kHigh);

/** Draws a pointer with its hot point at (x, y), as drawPicture draws. */
void drawPointer(Surface &out, const Pointer &pointer, float x, float y, ColourDepth colour = ColourDepth::kHigh);

/**
 * Draws the carried sprite beside a pointer at (x, y), over it (0x44c230):
 * sized as drawPointer sizes, its offset not.
 */
void drawCarried(Surface &out, const Carried &carried, float x, float y, ColourDepth colour = ColourDepth::kHigh);

} // namespace reluva::phoenixvr
