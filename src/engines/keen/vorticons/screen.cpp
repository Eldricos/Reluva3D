// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/screen.h"

#include "common/bytes.h"

#include <cstddef>
#include <vector>

namespace reluva::keen::vorticons {

namespace {

constexpr int kWidthBytes = 40;
constexpr int kHeight = 200;
constexpr size_t kPlane = size_t(kWidthBytes) * kHeight;
constexpr uint8_t kCopied = 0x80;
constexpr size_t kShortestRun = 3;
constexpr size_t kSpare = 32; // files have as many as 28 bytes of something else after the picture

} // namespace

Error readScreen(std::span<const uint8_t> file, Picture &out) {
    out = {};
    if (file.size() < 4)
        return Error::fail("it's too short");
    // A plane is stored with what comes after its 8000 bytes, off the screen.
    const size_t size = readLE32(file.data());
    if (size < kPlane * ega::kPlanes || size > 0x4'0000 || size % ega::kPlanes)
        return Error::fail("it doesn't start as a picture does");
    std::vector<uint8_t> planes;
    size_t at = 4;
    while (planes.size() < size) {
        if (at + 2 > file.size())
            return Error::fail("it ends too soon");
        const uint8_t code = file[at++];
        if (code & kCopied) {
            const size_t count = size_t(code & ~kCopied) + 1;
            if (count > file.size() - at)
                return Error::fail("it ends too soon");
            planes.insert(planes.end(), &file[at], &file[at] + count);
            at += count;
        } else {
            planes.insert(planes.end(), code + kShortestRun, file[at++]);
        }
    }
    if (file.size() - at >= kSpare)
        return Error::fail("it goes on after the picture");
    out = readPicture(planes, size / ega::kPlanes, kWidthBytes, kHeight, Mask::kNone);
    return Error::success();
}

} // namespace reluva::keen::vorticons
