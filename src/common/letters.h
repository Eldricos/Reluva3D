// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

namespace reluva {

/** Where a letter's accent goes on its base letter. */
enum class AccentPlace : uint8_t {
    kAbove,  ///< centred over it
    kBar,    ///< a macron: over it, cut to its width
    kBelow,  ///< centred under it: a cedilla
    kOgonek, ///< under it, its right edge at the base's
    kAfter,  ///< an apostrophe after it, its top at the base's: the caron of ď, ľ, ť and Ľ
    kBefore, ///< before it, at its top: a Greek capital's tonos (Ά)
};

/** A letter as a base letter and a spacing accent. */
struct LetterParts {
    uint32_t letter;
    uint32_t base;   ///< under an accent, a small i is the dotless one (U+0131)
    uint32_t accent; ///< the spacing accent: U+00B4 for an acute, U+02C7 for a caron...
    AccentPlace place;
};

/** The spacing accents letterParts names. */
///@{
inline constexpr uint32_t kGraveAccent = 0x0060;
inline constexpr uint32_t kDiaeresisAccent = 0x00a8;
inline constexpr uint32_t kMacronAccent = 0x00af;
inline constexpr uint32_t kAcuteAccent = 0x00b4;
inline constexpr uint32_t kCedillaAccent = 0x00b8;
inline constexpr uint32_t kCircumflexAccent = 0x02c6;
inline constexpr uint32_t kCaronAccent = 0x02c7;
inline constexpr uint32_t kBreveAccent = 0x02d8;
inline constexpr uint32_t kDotAccent = 0x02d9;
inline constexpr uint32_t kRingAccent = 0x02da;
inline constexpr uint32_t kOgonekAccent = 0x02db;
inline constexpr uint32_t kTildeAccent = 0x02dc;
inline constexpr uint32_t kDoubleAcuteAccent = 0x02dd;
inline constexpr uint32_t kApostropheAccent = 0x2019;
inline constexpr uint32_t kTonosAccent = 0x0384;
inline constexpr uint32_t kDialytikaTonosAccent = 0x0385;
inline constexpr uint32_t kDotlessI = 0x0131;
///@}

/**
 * What `letter` is made of, as Unicode decomposes it, for Latin-1's and
 * Latin Extended-A's accented letters, Windows-1251's Cyrillic ones (Ё Ѓ
 * Ї Ќ Ў Й, and Ѐ Ѝ) and Greek's with a tonos or a dialytika; null for any
 * other. Those with a stroke or a bar (đ, ħ, ł, ŧ, ø), the ligatures (æ,
 * œ, ĳ), and ĸ, ŀ, ŉ, ŋ, ſ, ĵ (no dotless j) and ģ (a turned comma) aren't
 * made of parts.
 */
const LetterParts *letterParts(uint32_t letter);

} // namespace reluva
