// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva {

/** A DOS program (the MZ format; docs/common/mz.md): what DOS would load, and where it starts. */
struct MzImage {
    /** A place in the image, as DOS programs give one. */
    struct Address {
        uint16_t segment = 0; // in 16 bytes, from the image's start
        uint16_t offset = 0;
        /** Its bytes from the image's start. */
        size_t linear() const { return size_t(segment) * 16 + offset; }
        /** Equal when written the same: one place has many addresses. */
        bool operator==(const Address &) const = default;
    };

    std::vector<uint8_t> image;
    std::vector<Address> relocations; // the words that hold a segment, which DOS adds the image's own to
    Address entry;
    Address stack;
    size_t fileSize = 0; // the program's part of its file: an overlay, or a Windows program, may follow
};

/**
 * Reads a DOS program, or the DOS part of a Windows one.
 * @return An error if it's something else, or cut short.
 */
Error parseMz(std::span<const uint8_t> file, MzImage &out);

/** Whether the program was packed by Microsoft's EXEPACK (or LINK's /EXEPACK), and unpacks itself as it starts. */
bool isExepacked(const MzImage &program);

/**
 * Unpacks such a program: its image, relocations, entry and stack become
 * those it had before. `fileSize` stays the packed file's.
 * @return An error if it isn't packed, or is damaged; `program` is then
 *         as it was.
 */
Error unpackExepack(MzImage &program);

} // namespace reluva
