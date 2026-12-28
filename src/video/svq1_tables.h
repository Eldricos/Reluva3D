// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

namespace reluva::svq1 {

/** One variable-length code: its bits, the last read lowest, and how many. */
struct Code {
    uint32_t bits;
    uint8_t length;
};

/** The means: values -256 to 255 (inter) and 0 to 255 (intra), in order. */
///@{
extern const Code kInterMeanCodes[512];
extern const Code kIntraMeanCodes[256];
///@}
/** A motion vector's part, less its prediction: -32 to 31 half pixels, in order. */
extern const Code kMotionCodes[64];
/** How a 16x16 block of an inter frame is coded: a BlockType, in order. */
extern const Code kBlockCodes[4];
/** How many vectors a block adds, -1 (the block is left as it is) to 6, in order, by the block's level (0 to 5). */
///@{
extern const Code kIntraStageCodes[6][8];
extern const Code kInterStageCodes[6][8];
///@}

/**
 * The vectors: for each of 6 stages, 16 of a block's size, its rows from
 * the top. Levels 0 to 3 are blocks of 4x2, 4x4, 8x4 and 8x8.
 */
///@{
extern const int8_t kIntraVectors0[768];
extern const int8_t kInterVectors0[768];
extern const int8_t kIntraVectors1[1536];
extern const int8_t kInterVectors1[1536];
extern const int8_t kIntraVectors2[3072];
extern const int8_t kInterVectors2[3072];
extern const int8_t kIntraVectors3[6144];
extern const int8_t kInterVectors3[6144];
///@}

} // namespace reluva::svq1
