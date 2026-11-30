// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/cue.h"

#include <functional>
#include <span>

namespace reluva {

/** A contiguous file in the primary ISO 9660 directory tree of a Mode 1 track. */
struct IsoFile {
    std::string name;
    uint32_t sector = 0;
    uint32_t size = 0;
};

/** Lists the files of a Mode 1 track without unpacking the image. */
Error listIsoFiles(const CueTrack &track, std::vector<IsoFile> &files);

/** Reads up to limit bytes of a file sector by sector. The consumer can stop the copy. */
Error readIsoFile(const CueTrack &track, const IsoFile &file, uint32_t limit,
                  const std::function<bool(std::span<const uint8_t>)> &consume);

} // namespace reluva
