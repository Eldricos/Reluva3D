// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/familyfeud/game_data.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// The pages of Family Feud's data viewer (viewer.cpp): each draws into a
// 640 by 426 RGBA32 screen, the game's 320 by 200 at twice its size with
// two lines of information under it.

namespace reluva::familyfeud {

constexpr int kPageW = kScreenW * 2;
constexpr int kPictureH = kScreenH * 2; // what's above the information lines
constexpr int kPageH = kPictureH + 26;

/** One page. Its keys are the viewer's but for Tab and Esc. */
class Page {
public:
    virtual ~Page() = default;
    /** Its name, for the window's title. */
    virtual const char *name() const = 0;
    /** Draws the page as it stands. */
    virtual void draw(Surface &screen) const = 0;
    /** A key pressed on the page; what it changes shows when it's next drawn. */
    virtual void handleKey(uint32_t key) = 0;
};

/**
 * The pages, in the order Tab goes through them. They read `data`, which
 * has to outlive them:
 *
 * - Pictures, each where the game draws it. Left and Right for the one
 *   before and after, Page Up and Page Down for the next file's.
 * - Questions, with their answers and points. Up and Down for the
 *   question, Left and Right for the file.
 * - Fonts, every character. Left and Right for the other font.
 * - Tunes, their notes. Up and Down for the tune.
 * - Words: the questions' openings, and the letters tried as others. Up
 *   and Down to go through them.
 */
std::vector<std::unique_ptr<Page>> makePages(const GameData &data);

} // namespace reluva::familyfeud
