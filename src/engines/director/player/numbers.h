// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/formats/score.h"

#include <cstdint>

namespace reluva::director {

/**
 * A member as one number, as `the number of member` gives it: its cast is
 * in the high 16 bits, which are 0 for the movie's own (0x4938ad, 0x4938d8).
 */
///@{
inline int32_t toNumber(MemberRef what) {
    return what.cast <= 1 ? what.member : int32_t(uint32_t(what.cast) << 16 | uint32_t(uint16_t(what.member)));
}
inline MemberRef fromNumber(int32_t number) {
    const int cast = int(uint32_t(number) >> 16);
    return {cast == 0 ? 1 : cast, int(uint16_t(number))};
}
///@}

} // namespace reluva::director
