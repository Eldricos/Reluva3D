// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/formats/pictures.h"

namespace reluva::familyfeud {

namespace {

// By the places in the code that draw them; kFixedPictures is in PictureId's order.
constexpr std::array<FixedPicture, size_t(PictureId::kCount)> kFixedPictures = {{
    {"logo.cut", "Title", {0, 144, 56, 48, 30}},                              // (0x38a8)
    {"board.cut", "Board", {0, 70, 80, 0, 0}},                                // (0x6112)
    {"board.cut", "Covered Place", {0x15E0, 8, 32, 32, 16}},                  // (0x3f12)
    {"board.cut", "Unused Place", {0x16E0, 8, 32, 32, 16}},                   // (0x3f12)
    {"board.cut", "Open Place", {0x17E0, 8, 32, 32, 16}},                     // (0x3fc0)
    {"board.cut", "Family's Desk", {0x18E0, 40, 40, 80, 120}},                // (0x3abf)
    {"board.cut", "Face-Off Podium", {0x1F20, 40, 18, 120, 64}},              // (0x3923)
    {"board.cut", "Podium's Post", {0x21F0, 24, 2, 152, 104}},                // (0x393f)
    {"board.cut", "Strike's Mask", {0x2220, 32, 16, 128, 24}},                // (0x4008)
    {"board.cut", "Strike", {0x2420, 32, 16, 128, 24}},                       // (0x4008)
    {"board.cut", "Fast Money Desk", {0x2620, 40, 12, 60, 120}},              // (0x3c17)
    {"champ.cut", "Champions", {0, 56, 80, 0, 0}},                            // (0x539c)
    {"ban.cut", "Hooray!", {0, 30, 62, 36, 100}},                             // (0x3ca8)
    {"ban.cut", "Oooh!!", {0x744, 30, 50, 60, 100}},                          // (0x3ca8)
    {"monox.cut", "Covered Place, Started with Mono", {0, 8, 32, 32, 16}},    // (0x3633)
    {"monox.cut", "Unused Place, Started with Mono", {0x100, 8, 32, 32, 16}}, // (0x3633)
    {"monox.cut", "Open Place, Started with Mono", {0x200, 8, 32, 32, 16}},   // (0x3633)
}};

} // namespace

// The rows are in the order CGA's memory has them, even ones and then odd (0x3e61).
Error readPicture(std::span<const uint8_t> file, const PictureSpec &spec, Surface &out) {
    if (!spec.fitsScreen())
        return Error::fail("the picture has no such size or place");
    if (spec.offset > file.size() || spec.size() > file.size() - spec.offset)
        return Error::fail("the picture runs past the file's end");
    out.create(spec.rowBytes * kPixelsPerByte, spec.rows, PixelFormat::kCLUT8);
    for (int y = 0; y < spec.rows; ++y) {
        const int stored = y / 2 + (y % 2 ? spec.rows / 2 : 0);
        const uint8_t *bytes = file.data() + spec.offset + size_t(stored) * size_t(spec.rowBytes);
        for (int x = 0; x < out.w; ++x)
            out.row(y)[x] = (bytes[x / kPixelsPerByte] >> (6 - x % kPixelsPerByte * 2)) & 3;
    }
    return Error::success();
}

const FixedPicture &fixedPicture(PictureId id) {
    return kFixedPictures[size_t(id)];
}

} // namespace reluva::familyfeud
