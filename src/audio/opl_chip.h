// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>
#include <memory>

namespace reluva::audio {

/**
 * Yamaha's FM chip, emulated (docs/common/audio/fm.md): for a synthesizer,
 * or for a game that has a driver of its own.
 */
class OplChip {
public:
    /** Which chip it starts as: an AdLib's, or the later Sound Blasters'. */
    enum class Model { kOpl2, kOpl3 };
    /** A chip giving `rate` frames a second. */
    OplChip(Model model, int rate);
    ~OplChip();
    OplChip(OplChip &&other) noexcept;
    OplChip &operator=(OplChip &&other) noexcept;

    /**
     * Writes a register: 0 to 0xff, and 0x100 on for an OPL3's second half.
     * Writes made together take effect one after another, a moment apart, as
     * a program has to make them: so a key let go of and pressed again is
     * two things to the chip.
     */
    void write(int reg, uint8_t value);
    /** The next frame, left and right; the chip leaves room for every voice at its loudest. */
    std::array<int16_t, 2> frame();

private:
    struct Chip;
    std::unique_ptr<Chip> _chip;
};

} // namespace reluva::audio
