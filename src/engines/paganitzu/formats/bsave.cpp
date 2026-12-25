// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/formats/bsave.h"

#include "common/bytes.h"

#include <cstddef>

namespace reluva::paganitzu {

namespace {

constexpr uint8_t kMark = 0xfd;
constexpr size_t kHeaderSize = 7; // the mark; the segment and the offset it came from; its size
constexpr size_t kSizeAt = 5;

} // namespace

Error readBsave(std::span<const uint8_t> file, std::vector<uint8_t> &out) {
    out.clear();
    if (file.size() < kHeaderSize || file[0] != kMark)
        return Error::fail("isn't a file BASIC saved from memory");
    const size_t size = readLE16(&file[kSizeAt]);
    if (file.size() < kHeaderSize + size)
        return Error::fail("is cut short");
    const std::span<const uint8_t> data = file.subspan(kHeaderSize, size);
    out.assign(data.begin(), data.end());
    return Error::success();
}

} // namespace reluva::paganitzu
