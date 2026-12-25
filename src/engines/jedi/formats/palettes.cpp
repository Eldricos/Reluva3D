// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/palettes.h"

#include <algorithm>
#include <string>

namespace reluva::jedi {

namespace {

constexpr size_t kPaletteSize = 768;

Error wrongSize(size_t is, size_t shouldBe) {
    return Error::fail(std::to_string(is) + " bytes, not " + std::to_string(shouldBe));
}

} // namespace

Error parsePalette(const std::vector<uint8_t> &data, Palette &out) {
    if (data.size() != kPaletteSize)
        return wrongSize(data.size(), kPaletteSize);
    out.loadVga(data.data());
    return Error::success();
}

Error parsePartialPalette(const std::vector<uint8_t> &data, PartialPalette &out) {
    out = {};
    if (data.size() < 2 || data[1] < data[0])
        return Error::fail("no range of colours");
    const size_t count = size_t(data[1]) - data[0] + 1;
    // A byte of 0 follows the colours.
    if (data.size() != 2 + count * 3 + 1)
        return wrongSize(data.size(), 2 + count * 3 + 1);
    out.first = data[0];
    for (size_t i = 0; i < count; ++i)
        out.colors.push_back({data[2 + i * 3], data[3 + i * 3], data[4 + i * 3]});
    return Error::success();
}

Error parseColormap(const std::vector<uint8_t> &data, Colormap &out) {
    if (data.size() != out.shades.size() + out.falloff.size())
        return wrongSize(data.size(), out.shades.size() + out.falloff.size());
    std::copy_n(data.begin(), out.shades.size(), out.shades.begin());
    std::copy(data.begin() + std::ptrdiff_t(out.shades.size()), data.end(), out.falloff.begin());
    return Error::success();
}

} // namespace reluva::jedi
