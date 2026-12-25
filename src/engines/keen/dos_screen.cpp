// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/dos_screen.h"

#include <algorithm>
#include <array>

namespace reluva::keen {

namespace {

// A tag, the screen's address (B800:0000) and its length, 4000.
constexpr std::array<uint8_t, 7> kHeader = {0xfd, 0x00, 0xb8, 0x00, 0x00, 0xa0, 0x0f};
constexpr uint8_t kEnd = 0x1a;
constexpr size_t kCells = size_t(kDosColumns) * kDosRows * 2;

} // namespace

std::span<const uint8_t> readDosScreen(std::span<const uint8_t> data) {
    if (data.size() < kDosScreenBytes || !std::equal(kHeader.begin(), kHeader.end(), data.begin()) ||
        data[kHeader.size() + kCells] != kEnd)
        return {};
    return data.subspan(kHeader.size(), kCells);
}

std::string dosRow(std::span<const uint8_t> screen, int row) {
    std::string text;
    for (size_t i = 0; i < size_t(kDosColumns); ++i)
        text += char(screen[(size_t(row) * kDosColumns + i) * 2]);
    return text;
}

} // namespace reluva::keen
