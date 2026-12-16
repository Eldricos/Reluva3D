// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/mmfw.h"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::scoobydoo {

/** What the sounds' table gives for one sound (docs/engines/scoobydoo/games/jinx/formats/mmfw.md, The sounds' table). */
struct SoundInfo {
    uint8_t kind = 0;  // the table's first byte: 5, 13, 69 or 77; its meaning isn't known
    uint8_t kind2 = 0; // its second: 9, 34 or 62; its meaning isn't known
    /** How long it plays, in 25ths of a second *(inferred)*. */
    uint32_t length = 0;
    /** Its size once unpacked: 16-bit samples, 22050 a second, rounded up to a multiple of 1024 in most *(inferred)*. */
    uint32_t unpackedSize = 0;

    /** How long it plays, in milliseconds. */
    uint32_t milliseconds() const { return length * 40; }
};

/** `HD.MMA` or `Mummy.MMA`: the sounds' table, its samples not unpacked yet. */
class SoundFile {
public:
    /** Opens the file and reads its table. */
    Error open(const std::filesystem::path &path);

    const ResourceFile &resources() const { return _file; }
    const std::vector<SoundInfo> &sounds() const { return _sounds; }
    /** The number the header holds at 0x18, as the scripts name the file by: 10000 or 0. */
    uint16_t fileNumber() const { return _file.field18(); }

private:
    ResourceFile _file;
    std::vector<SoundInfo> _sounds;
};

} // namespace reluva::scoobydoo
