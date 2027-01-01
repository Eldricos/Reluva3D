// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/values.h"

#include <bit>

namespace reluva::gamepp {

SceneColour colourOf(uint32_t packed) {
    const auto channel = [packed](int which) { return float(packed >> (8 * which) & 0xff); };
    return {channel(0) / 127, channel(1) / 127, channel(2) / 127, channel(3) / 255};
}

Model::Vec3 vectorOf(const uint32_t *words) {
    return {std::bit_cast<float>(words[0]), std::bit_cast<float>(words[1]), std::bit_cast<float>(words[2])};
}

void putVector(uint32_t *words, const Model::Vec3 &v) {
    for (size_t i = 0; i < v.size(); ++i)
        words[i] = std::bit_cast<uint32_t>(v[i]);
}

Placed placedOf(const uint32_t *words) {
    Placed out;
    for (size_t r = 0; r < 3; ++r)
        out.rows[r] = vectorOf(words + 3 * r);
    out.place = vectorOf(words + 9);
    return out;
}
void putPlaced(uint32_t *words, const Placed &placed) {
    for (size_t r = 0; r < 3; ++r)
        putVector(words + 3 * r, placed.rows[r]);
    putVector(words + 9, placed.place);
}

} // namespace reluva::gamepp
