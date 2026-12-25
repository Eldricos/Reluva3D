// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>
#include <memory>

namespace reluva::audio {

/**
 * The FM chip of an AdLib or a Sound Blaster, for music that writes to its
 * registers itself (docs/common/audio/fm.md): an emulated OPL3, which is an
 * OPL2 until told otherwise (register 0x105).
 */
class OPLChip {
public:
    /** A chip giving `rate` frames a second. */
    explicit OPLChip(int rate);
    ~OPLChip();
    OPLChip(const OPLChip &) = delete;
    OPLChip &operator=(const OPLChip &) = delete;

    /**
     * Sets a register, 0x100 and up being the OPL3's second bank. Writes
     * take effect one after another, about as far apart as the real chip
     * needs, so a key let go and pressed again at once is heard.
     */
    void write(int reg, uint8_t value);
    /** The next frame, left and right; the same on both from an OPL2. */
    std::array<int16_t, 2> next();

private:
    struct Chip;
    std::unique_ptr<Chip> _chip;
};

} // namespace reluva::audio
