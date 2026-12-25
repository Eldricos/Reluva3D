// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// An AdLib card's FM chip, for games that write its registers themselves.
// See docs/common/audio/adlib.md.

#include <cstddef>
#include <cstdint>
#include <memory>

namespace reluva::audio {

/**
 * The chip, a Yamaha OPL2 (YM3812), as a program sees it: registers to
 * write, and sound that comes of them. Not thread-safe.
 */
class AdLib {
public:
    /** A chip just switched on, making `rate` samples a second. */
    explicit AdLib(int rate);
    ~AdLib();
    AdLib(const AdLib &) = delete;
    AdLib &operator=(const AdLib &) = delete;

    /** Writes a register: what a program does by ports 388h and 389h. */
    void write(uint8_t reg, uint8_t value);
    /** The next `count` samples, mono. */
    void read(int16_t *out, size_t count);
    /** Samples a second. */
    int rate() const { return _rate; }

private:
    struct Chip;
    std::unique_ptr<Chip> _chip;
    int _rate;
};

} // namespace reluva::audio
