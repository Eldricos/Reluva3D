// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva {

/** PALETTEENTRY's flags, in an entry's top byte. */
///@{
constexpr uint8_t kPaletteReserved = 1;   // its slot is its own, to be animated
constexpr uint8_t kPaletteExplicit = 2;   // not a colour, but a slot's number
constexpr uint8_t kPaletteNoCollapse = 4; // takes a slot even if its colour is there already
///@}

/**
 * The one palette of a 256-colour Windows display, shared by every program
 * on it (docs/common/graphics/system-palette.md). Programs ask for the
 * colours they'd like, and are told which slot each one ended up in.
 * Colours are as Windows has them, 0x00bbggrr, a palette's own entries with
 * their flags in the top byte.
 */
class SystemPalette {
public:
    /** Windows' 20 colours in place, the rest black and free. */
    SystemPalette();

    /** What the display shows for each slot. */
    const std::array<uint32_t, 256> &colors() const { return _colors; }
    /** Whether all but black and white may be taken, not only the 236 between Windows' own (SYSPAL_NOSTATIC). */
    ///@{
    bool allSlots() const { return _allSlots; }
    void setAllSlots(bool all);
    ///@}

    /** Where a palette's entries ended up. */
    struct Realized {
        std::vector<uint8_t> slots; // for each entry
        int changed = 0;            // slots given another colour
    };
    /**
     * Fits a program's palette in, as RealizePalette does. The one in
     * front takes slots from all others; one behind, only those still free.
     * An entry with no slot of its own gets the nearest colour's.
     */
    Realized realize(std::span<const uint32_t> entries, bool foreground);
    /** Changes a slot's colour at once, for AnimatePalette. False for one that isn't reserved. */
    bool animate(uint8_t slot, uint32_t color);
    /** The slot with the nearest colour, reserved ones left out. */
    uint8_t nearest(uint32_t color) const;

private:
    enum class Slot : uint8_t { kStatic, kFree, kUsed, kReserved };
    void resetStatic();

    std::array<uint32_t, 256> _colors{};
    std::array<Slot, 256> _slots{};
    bool _allSlots = false;
};

/** Windows' own 20 colours: the first ten slots', then the last ten's. */
const std::array<uint32_t, 20> &windowsColors();

} // namespace reluva
