// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/mmfw.h"
#include "image/image.h"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::scoobydoo {

/** What the pictures' table says of one picture. */
struct PictureInfo {
    /** The table's first byte, which the game skips (0x413ed5): 41 in most of HD.MMP, 1, 9 or 32 in most of Mummy.MMP. */
    uint8_t kind = 0;
    uint8_t flags = 0; // kPicturePalette, kPictureRuns, and in bits 2 and 3 how it's clicked on (0x413dc0)
    uint16_t width = 0;
    uint16_t height = 0;
    /** The picture's size once unpacked, or 0 if it's stored as it is. */
    uint32_t unpackedSize = 0;
    /** The table's last byte, where its colours come from (0x413d60): 1 its own palette, as in every picture with one, else 0. */
    uint8_t hasPalette = 0;
};

/** The picture starts with 256 colours, and its pixels are a byte each, a colour's number. */
constexpr uint8_t kPicturePalette = 0x01;
/** Its rows are runs of pixels skipped and drawn, after a table of where each row's are. */
constexpr uint8_t kPictureRuns = 0x10;

/**
 * Unpacks a picture stored packed (PictureInfo::unpackedSize not 0): a
 * stream of literal runs and copies of what's already out, read at
 * 0x42b560 (docs/engines/scoobydoo/games/jinx/formats/mmp.md, The
 * pixels).
 * @return An error if the stream runs out, reaches back before its start,
 *         or doesn't come to `size` bytes.
 */
Error unpackPicture(const std::vector<uint8_t> &packed, size_t size, std::vector<uint8_t> &out);

/**
 * Draws a picture's bytes, unpacked, as RGBA: a colour's first byte is how
 * see-through it is (0 opaque), then its red, green and blue.
 * @return An error if the rows don't fit the picture's size.
 */
Error decodePicture(const PictureInfo &info, const std::vector<uint8_t> &bytes, image::Image &out);

/**
 * A pictures file, `HD.MMP` or `Mummy.MMP`: a resource file, with its own
 * table of each picture's size and how it's stored.
 */
class PictureFile {
public:
    /** Opens the file and reads its table. */
    Error open(const std::filesystem::path &path);

    const ResourceFile &resources() const { return _file; }
    const std::vector<PictureInfo> &pictures() const { return _pictures; }
    /** The number the header holds at 0x18, as the scripts name the file by: 10000 or 0. */
    uint16_t fileNumber() const { return _file.field18(); }

    /** Picture `index`, read, unpacked and drawn. */
    Error read(size_t index, image::Image &out) const;

private:
    ResourceFile _file;
    std::vector<PictureInfo> _pictures;
};

} // namespace reluva::scoobydoo
