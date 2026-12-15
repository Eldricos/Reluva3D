// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's own pointers: the pictures the scripts load and choose, drawn
// over the view. See docs/engines/phoenixvr/games/shmummy/systems/pointers.md.

#include "common/types.h"
#include "engines/phoenixvr/game/look.h"
#include "image/image.h"

#include <array>
#include <filesystem>
#include <optional>

namespace reluva::phoenixvr {

/** A pointer's picture and its hot point, the pixel that points, from its top left. */
struct Pointer {
    image::Image picture;
    int hotX = 0;
    int hotY = 0;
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

    /** Puts a picture in pointer `n`, its hot point the middle until set (0x44b760). */
    void load(int n, image::Image picture);

    /** Sets pointer `n`'s hot point, if it's loaded (0x43ee20). */
    void setHotPoint(int n, int x, int y);

    /** `SH_Cursor_Set(kind, n)` (0x413160): `kind` kOnIdle or kOnTest. */
    void choose(int kind, int n);

    /**
     * The pointer to show (0x43d4c0): over a hot spot the test's, if it's
     * loaded, else the idle one; none when that isn't loaded (as the
     * loading screen's `sh_cursor_set(_ON_IDDLE,10)` has it).
     */
    const Pointer *shown(bool overHotSpot) const;

    const Pointer *pointer(int n) const;

private:
    std::array<std::optional<Pointer>, kCount> _pointers;
    int _idle = 0;
    int _test = 1;
};

/**
 * `Load_Cursors` (0x412480): the five pictures of `data\Sprites\` in the
 * game's folder, as pointers 0 to 4, with their hot points.
 */
Error loadCursors(const std::filesystem::path &game, Pointers &pointers);

/**
 * Where the pointer is drawn over a `width` x `height` view (0x43d51e):
 * none in kSystem, Windows' own showing; the middle in kFollow; else where
 * the look's pointer is.
 */
std::optional<std::pair<float, float>> pointerPlace(const Look &look, int width, int height);

/**
 * Draws a pointer with its hot point at (x, y), blended by its alpha, sized
 * as the game sizes pictures: as on a 640 x 480 window stretched to the
 * surface's size (0x44c150).
 */
void drawPointer(Surface &out, const Pointer &pointer, float x, float y);

} // namespace reluva::phoenixvr
