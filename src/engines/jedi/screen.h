// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::jedi {

/** The screen the game draws on. */
///@{
constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 200;
///@}

/** What everything is shown on: that size, or one the player chose. */
struct ScreenSize {
    int scale = 1;            // how many pixels across and down one of the original's is
    int width = kScreenWidth; // in the original's pixels, an even number of them

    int w() const { return width * scale; }
    int h() const { return kScreenHeight * scale; }
    /** Where the original's own width of it starts, in its middle. */
    int left() const { return (w() - kScreenWidth * scale) / 2; }
    bool isOriginal() const { return scale == 1 && width == kScreenWidth; }
};

} // namespace reluva::jedi
