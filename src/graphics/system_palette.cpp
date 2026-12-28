// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/system_palette.h"

#include <algorithm>

namespace reluva {

namespace {

constexpr int kEachEnd = 10; // Windows' colours in the first slots, and in the last

} // namespace

const std::array<uint32_t, 20> &windowsColors() {
    static constexpr std::array<uint32_t, 20> kColors = {
        0x000000, 0x000080, 0x008000, 0x008080, 0x800000, 0x800080, 0x808000, 0xc0c0c0, 0xc0dcc0, 0xf0caa6,
        0xf0fbff, 0xa4a0a0, 0x808080, 0x0000ff, 0x00ff00, 0x00ffff, 0xff0000, 0xff00ff, 0xffff00, 0xffffff};
    return kColors;
}

SystemPalette::SystemPalette() {
    _slots.fill(Slot::kFree);
    resetStatic();
}

void SystemPalette::resetStatic() {
    for (int i = 0; i < 2 * kEachEnd; ++i) {
        const auto slot = size_t(i < kEachEnd ? i : 256 - 2 * kEachEnd + i);
        const bool kept = !_allSlots || slot == 0 || slot == 255;
        if (kept)
            _colors[slot] = windowsColors()[size_t(i)];
        _slots[slot] = kept ? Slot::kStatic : Slot::kFree;
    }
}

void SystemPalette::setAllSlots(bool all) {
    if (all == _allSlots)
        return;
    _allSlots = all;
    resetStatic();
}

uint8_t SystemPalette::nearest(uint32_t color) const {
    size_t best = 0;
    int bestDistance = 1 << 30;
    for (size_t i = 0; i < _colors.size(); ++i) {
        if (_slots[i] == Slot::kReserved)
            continue;
        int distance = 0;
        for (int shift = 0; shift < 24; shift += 8) {
            const int d = int(_colors[i] >> shift & 0xff) - int(color >> shift & 0xff);
            distance += d * d;
        }
        if (distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }
    return uint8_t(best);
}

SystemPalette::Realized SystemPalette::realize(std::span<const uint32_t> entries, bool foreground) {
    if (foreground)
        for (Slot &slot : _slots)
            if (slot != Slot::kStatic)
                slot = Slot::kFree;
    Realized out;
    out.slots.reserve(entries.size());
    size_t next = 0; // no slot before it is free
    for (const uint32_t entry : entries) {
        const uint32_t color = entry & 0xffffff;
        const auto flags = uint8_t(entry >> 24);
        if (flags & kPaletteExplicit) {
            out.slots.push_back(uint8_t(entry));
            continue;
        }
        if (!(flags & (kPaletteReserved | kPaletteNoCollapse))) {
            size_t same = 0;
            while (same < 256 &&
                   !(_colors[same] == color && (_slots[same] == Slot::kStatic || _slots[same] == Slot::kUsed)))
                ++same;
            if (same < 256) {
                out.slots.push_back(uint8_t(same));
                continue;
            }
        }
        while (next < 256 && _slots[next] != Slot::kFree)
            ++next;
        if (next == 256) {
            out.slots.push_back(nearest(color));
            continue;
        }
        _slots[next] = flags & kPaletteReserved ? Slot::kReserved : Slot::kUsed;
        if (_colors[next] != color) {
            _colors[next] = color;
            ++out.changed;
        }
        out.slots.push_back(uint8_t(next));
    }
    return out;
}

bool SystemPalette::animate(uint8_t slot, uint32_t color) {
    if (_slots[slot] != Slot::kReserved)
        return false;
    _colors[slot] = color & 0xffffff;
    return true;
}

} // namespace reluva
