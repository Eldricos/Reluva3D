// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// ESI fonts (docs/common/graphics/esi-fonts.md) made up for tests.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace reluva::test {

constexpr size_t kEsiHeaderSize = 109;

/**
 * A font of the characters from '!' on, one for each of `widths`.
 * @param pictures Their pictures one after another, `glyphBytes` each and
 *     two of those to a row; what's missing is blank.
 */
inline std::vector<uint8_t> makeEsiFont(const std::vector<uint8_t> &widths, int height, int ascent, int glyphBytes,
                                        const std::vector<uint8_t> &pictures) {
    std::vector<uint8_t> font(kEsiHeaderSize + widths.size() * size_t(glyphBytes));
    const uint8_t header[] = {uint8_t(ascent),    uint8_t(widths.size()), 1, 1, 10, uint8_t(height), 2, 0,
                              uint8_t(glyphBytes)};
    std::copy(std::begin(header), std::end(header), font.begin());
    std::copy(widths.begin(), widths.end(), font.begin() + 13);
    std::copy(pictures.begin(), pictures.end(), font.begin() + kEsiHeaderSize);
    constexpr std::string_view kKey = "(C)1984WKMASON";
    for (size_t i = kEsiHeaderSize; i < font.size(); ++i)
        font[i] ^= uint8_t(kKey[(i - kEsiHeaderSize) % kKey.size()] | 0x80);
    return font;
}

} // namespace reluva::test
