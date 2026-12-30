// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::surfacethunder {

/** The mark every `.mgSnd` and `.mgMusic` file has at 0x04, checked by the program (0x4539c2). */
constexpr uint32_t kSoundMark = 0xfa0101ce;
/** The size of their header, before the samples. */
constexpr size_t kSoundHeader = 0x28;

/**
 * Reads a `.mgSnd` sound or `.mgMusic` piece, both PCM after the same
 * header (docs/engines/surfacethunder/formats/mgsnd.md), into `out` as
 * 16-bit samples. Fails if the mark is missing, the kind of samples isn't
 * one seen (8 or 16 bits, one or two channels), or the file is cut short.
 */
Error parseSound(const std::vector<uint8_t> &bytes, audio::Sound &out);

} // namespace reluva::surfacethunder
