// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/text.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** A character placed on the screen. */
struct TextQuad {
    int32_t picture = 0;         ///< Which of the font's.
    std::array<float, 4> on{};   ///< Left, top, right, bottom.
    std::array<float, 4> from{}; ///< The same in the picture, in pixels.
    void keep(Snapshot &s) { s(picture, on, from); }
};

/** A rectangle of whole numbers: left, top, right, bottom. */
using TextRect = std::array<int32_t, 4>;

/** How text is set: docs/engines/gamepp/systems/scene.md#text. */
struct TextLayout {
    float scaleX = 1;
    float scaleY = 1;
    std::optional<int32_t> wrapWidth; ///< Lines are broken to fit; else it's all on one.
    std::optional<TextRect> clip;     ///< What's outside isn't shown.
};

std::vector<TextQuad> layText(const GameFont &font, const std::string &text, float x, float y, const TextLayout &how);
/** How far down its lines go together. */
int32_t heightOfText(const GameFont &font, const std::string &text, const TextLayout &how);
/** The width and height of a line. */
std::array<int32_t, 2> sizeOfText(const GameFont &font, const std::string &text, float scaleX, float scaleY);

} // namespace reluva::gamepp
