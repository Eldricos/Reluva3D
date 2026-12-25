// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/display_modes.h"

#include <algorithm>
#include <array>
#include <tuple>

namespace reluva::x86 {

namespace {

bool sortsBefore(const DisplayMode &a, const DisplayMode &b) {
    return std::tie(a.bits, a.width, a.height) < std::tie(b.bits, b.width, b.height);
}

// The sizes monitors and cards came to offer, from the VGA's to 4K's, by
// width: 4:3, 5:4, 5:3, 16:10 and 16:9 (and the 1360 and 1366 of 16:9
// panels).
constexpr std::array<std::array<int, 2>, 22> kSizes = {
    {{640, 480},   {800, 600},   {1024, 768},  {1152, 864},  {1280, 720},  {1280, 768}, {1280, 800},  {1280, 960},
     {1280, 1024}, {1360, 768},  {1366, 768},  {1400, 1050}, {1440, 900},  {1600, 900}, {1600, 1200}, {1680, 1050},
     {1920, 1080}, {1920, 1200}, {2048, 1536}, {2560, 1440}, {2560, 1600}, {3840, 2160}}};
constexpr DisplayMode kNoDesktop{1920, 1200, 32};
constexpr int kLargest = 4096;

} // namespace

void addDisplayModes(std::vector<DisplayMode> &modes, const std::vector<DisplayMode> &extra) {
    for (const DisplayMode &mode : extra) {
        if (std::find(modes.begin(), modes.end(), mode) != modes.end())
            continue;
        const auto after =
            std::find_if(modes.begin(), modes.end(), [&](const DisplayMode &m) { return sortsBefore(mode, m); });
        modes.insert(after, mode);
    }
}

std::vector<DisplayMode> moreDisplayModes(std::vector<DisplayMode> offered, const std::optional<DisplayMode> &desktop) {
    const DisplayMode top = desktop.value_or(kNoDesktop);
    std::vector<std::array<int, 2>> sizes;
    for (const auto &size : kSizes)
        if (size[0] <= top.width && size[1] <= top.height)
            sizes.push_back(size);
    if (desktop && desktop->width >= 640 && desktop->height >= 480 && desktop->width <= kLargest &&
        desktop->height <= kLargest)
        sizes.push_back({desktop->width, desktop->height});
    std::vector<int> depths;
    for (const DisplayMode &mode : offered)
        if (std::find(depths.begin(), depths.end(), mode.bits) == depths.end())
            depths.push_back(mode.bits);
    std::vector<DisplayMode> extra;
    for (const int bits : depths)
        for (const auto &size : sizes)
            extra.push_back({size[0], size[1], bits});
    // In order, so each goes after the one before it.
    std::stable_sort(extra.begin(), extra.end(), sortsBefore);
    addDisplayModes(offered, extra);
    return offered;
}

} // namespace reluva::x86
