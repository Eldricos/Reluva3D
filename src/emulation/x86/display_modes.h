// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The display modes a hosted program is offered (docs/common/x86/windows.md,
// Display modes): one list for EnumDisplaySettings, and one for DirectDraw
// and Direct3D 8, each by bits, then width, then height but for what a
// host puts in of its own.

#pragma once

#include <optional>
#include <vector>

namespace reluva::x86 {

/** A display mode: its size, and bits per pixel. */
struct DisplayMode {
    int width = 0;
    int height = 0;
    int bits = 0;
    bool operator==(const DisplayMode &) const = default;
};

/** Which display modes a host has its program offered. */
struct DisplayModeChoice {
    // Those of the program's time (false), or more: moreDisplayModes.
    bool more = false;
    // The player's desktop, for `more`; none (a tool's run, with no window)
    // stops the sizes at 1920x1200.
    std::optional<DisplayMode> desktop;
};

/**
 * Adds each of `extra` that `modes` lacks, before the first mode that sorts
 * after it (by bits, then width, then height), so a list in that order
 * stays in it and the modes already there keep their order.
 */
void addDisplayModes(std::vector<DisplayMode> &modes, const std::vector<DisplayMode> &extra);

/**
 * `offered` with the sizes of later monitors added at each depth it has:
 * 4:3, 5:4, 5:3, 16:10 and 16:9 ones up to `desktop`'s size (to 1920x1200
 * without one), and the desktop's own, none past 4096 (what Direct3D 8 and
 * ChangeDisplaySettings take) nor under 640x480.
 */
std::vector<DisplayMode> moreDisplayModes(std::vector<DisplayMode> offered, const std::optional<DisplayMode> &desktop);

} // namespace reluva::x86
