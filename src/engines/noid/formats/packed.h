// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's packed files (docs/engines/noid/formats/packed.md).

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::noid {

/** What comes before packed data. */
struct PackedHeader {
    uint16_t method = 0; ///< 6 always: PKZIP's implode, as a zip numbers it.
    uint16_t flags = 0;  ///< A zip entry's too; MAN.XXZ has bit 15 as well, which the game never looks at.
    uint32_t packedSize = 0;
    uint32_t size = 0;
    uint32_t crc = 0; ///< CRC-32 of the data unpacked, as a zip's.

    static constexpr size_t kSize = 16; ///< In the file.
};

/** The header at the start of `data`; false if there isn't one of packed data. */
bool readPackedHeader(std::span<const uint8_t> data, PackedHeader &header);

/** Unpacks what's at the start of `data`, header first, and checks its CRC-32. */
Error unpack(std::span<const uint8_t> data, std::vector<uint8_t> &out);

/** The parts of `MDIDF.BIN`, each unpacked: the music's instruments, then its songs. */
Error unpackBank(std::span<const uint8_t> data, std::vector<std::vector<uint8_t>> &parts);

} // namespace reluva::noid
