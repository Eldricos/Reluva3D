// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/awe/ui/page.h"
#include "image/image.h"

#include <cstddef>
#include <string>

// What the interface's two files (scene_interface.cpp, Orient Express's
// window; scene_windows.cpp, Evil Under the Sun's) draw and read with.

namespace reluva::awe {

struct Table;

namespace interface_draw {

/** Whether (x, y) is in the rectangle, its right and bottom out. */
bool inside(int x, int y, int l, int t, int r, int b);

/**
 * A picture over the screen, faded by `alpha`, between columns clipL and
 * clipR; the screen's alpha kept (it may be an overlay on the 3D).
 */
void blend(Surface &dst, const image::Image &img, int x, int y, int alpha, int clipL = 0, int clipR = kScreenW);

/** The screen darkened by `alpha` (0..255). */
void darken(Surface &dst, int alpha);

/** The letters in UTF-8 text (the games count their UTF-16 characters). */
size_t letters(const std::string &s);

/** A table's cell without its quotes. */
std::string unquoted(std::string s);

/** A cell, or its translation in the next column if that has one (not "0"). */
std::string translated(const Table &t, size_t r, int col);

} // namespace interface_draw

} // namespace reluva::awe
