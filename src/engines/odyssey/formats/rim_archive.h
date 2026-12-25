// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/odyssey/formats/resource_archive.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace reluva::odyssey {

/**
 * A RIM archive: the modules' areas and what they hold, and `rims/`. See
 * docs/engines/odyssey/games/kotor/formats/rim.md.
 */
class RIMArchive : public ResourceArchive {
public:
    /**
     * Reads the header and the resource table. Fails if the file is shorter
     * than its header, its signature isn't `RIM ` or its version `V1.0`, or
     * the table or a resource runs past the end; it then holds nothing.
     */
    Error open(const std::filesystem::path &path);

    /**
     * The header's word at 20, whose meaning isn't known: 1 in the dx
     * twins, whose resources start on multiples of 128, 0 in the others.
     */
    uint32_t word20() const { return _word20; }

private:
    Error load(const std::filesystem::path &path);

    uint32_t _word20 = 0;
};

/** The archive's layout, for the tests that build one. */
///@{
constexpr size_t kRIMHeaderSize = 120;
constexpr size_t kRIMEntrySize = 32;
///@}

} // namespace reluva::odyssey
