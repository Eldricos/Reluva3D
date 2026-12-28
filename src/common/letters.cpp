// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/letters.h"

#include <algorithm>
#include <iterator>
#include <vector>

namespace reluva {

namespace {

using enum AccentPlace;

// A capital at `letter` and its small one at `letter + gap`: Latin-1 puts
// them 32 apart, Extended-A side by side.
struct Pair {
    uint32_t letter;
    char upper;
    uint32_t lower;
    uint32_t accent;
    AccentPlace place;
};

constexpr uint32_t kLatin1Gap = 0x20;

constexpr Pair kLatin1[] = {
    {0x00c0, 'A', 'a', kGraveAccent, kAbove},           {0x00c1, 'A', 'a', kAcuteAccent, kAbove},
    {0x00c2, 'A', 'a', kCircumflexAccent, kAbove},      {0x00c3, 'A', 'a', kTildeAccent, kAbove},
    {0x00c4, 'A', 'a', kDiaeresisAccent, kAbove},       {0x00c5, 'A', 'a', kRingAccent, kAbove},
    {0x00c7, 'C', 'c', kCedillaAccent, kBelow},         {0x00c8, 'E', 'e', kGraveAccent, kAbove},
    {0x00c9, 'E', 'e', kAcuteAccent, kAbove},           {0x00ca, 'E', 'e', kCircumflexAccent, kAbove},
    {0x00cb, 'E', 'e', kDiaeresisAccent, kAbove},       {0x00cc, 'I', kDotlessI, kGraveAccent, kAbove},
    {0x00cd, 'I', kDotlessI, kAcuteAccent, kAbove},     {0x00ce, 'I', kDotlessI, kCircumflexAccent, kAbove},
    {0x00cf, 'I', kDotlessI, kDiaeresisAccent, kAbove}, {0x00d1, 'N', 'n', kTildeAccent, kAbove},
    {0x00d2, 'O', 'o', kGraveAccent, kAbove},           {0x00d3, 'O', 'o', kAcuteAccent, kAbove},
    {0x00d4, 'O', 'o', kCircumflexAccent, kAbove},      {0x00d5, 'O', 'o', kTildeAccent, kAbove},
    {0x00d6, 'O', 'o', kDiaeresisAccent, kAbove},       {0x00d9, 'U', 'u', kGraveAccent, kAbove},
    {0x00da, 'U', 'u', kAcuteAccent, kAbove},           {0x00db, 'U', 'u', kCircumflexAccent, kAbove},
    {0x00dc, 'U', 'u', kDiaeresisAccent, kAbove},       {0x00dd, 'Y', 'y', kAcuteAccent, kAbove},
};

constexpr Pair kExtendedA[] = {
    {0x0100, 'A', 'a', kMacronAccent, kBar},        {0x0102, 'A', 'a', kBreveAccent, kAbove},
    {0x0104, 'A', 'a', kOgonekAccent, kOgonek},     {0x0106, 'C', 'c', kAcuteAccent, kAbove},
    {0x0108, 'C', 'c', kCircumflexAccent, kAbove},  {0x010a, 'C', 'c', kDotAccent, kAbove},
    {0x010c, 'C', 'c', kCaronAccent, kAbove},       {0x0112, 'E', 'e', kMacronAccent, kBar},
    {0x0114, 'E', 'e', kBreveAccent, kAbove},       {0x0116, 'E', 'e', kDotAccent, kAbove},
    {0x0118, 'E', 'e', kOgonekAccent, kOgonek},     {0x011a, 'E', 'e', kCaronAccent, kAbove},
    {0x011c, 'G', 'g', kCircumflexAccent, kAbove},  {0x011e, 'G', 'g', kBreveAccent, kAbove},
    {0x0120, 'G', 'g', kDotAccent, kAbove},         {0x0124, 'H', 'h', kCircumflexAccent, kAbove},
    {0x0128, 'I', kDotlessI, kTildeAccent, kAbove}, {0x012a, 'I', kDotlessI, kMacronAccent, kBar},
    {0x012c, 'I', kDotlessI, kBreveAccent, kAbove}, {0x012e, 'I', 'i', kOgonekAccent, kOgonek},
    {0x0136, 'K', 'k', kCedillaAccent, kBelow},     {0x0139, 'L', 'l', kAcuteAccent, kAbove},
    {0x013b, 'L', 'l', kCedillaAccent, kBelow},     {0x0143, 'N', 'n', kAcuteAccent, kAbove},
    {0x0145, 'N', 'n', kCedillaAccent, kBelow},     {0x0147, 'N', 'n', kCaronAccent, kAbove},
    {0x014c, 'O', 'o', kMacronAccent, kBar},        {0x014e, 'O', 'o', kBreveAccent, kAbove},
    {0x0150, 'O', 'o', kDoubleAcuteAccent, kAbove}, {0x0154, 'R', 'r', kAcuteAccent, kAbove},
    {0x0156, 'R', 'r', kCedillaAccent, kBelow},     {0x0158, 'R', 'r', kCaronAccent, kAbove},
    {0x015a, 'S', 's', kAcuteAccent, kAbove},       {0x015c, 'S', 's', kCircumflexAccent, kAbove},
    {0x015e, 'S', 's', kCedillaAccent, kBelow},     {0x0160, 'S', 's', kCaronAccent, kAbove},
    {0x0162, 'T', 't', kCedillaAccent, kBelow},     {0x0168, 'U', 'u', kTildeAccent, kAbove},
    {0x016a, 'U', 'u', kMacronAccent, kBar},        {0x016c, 'U', 'u', kBreveAccent, kAbove},
    {0x016e, 'U', 'u', kRingAccent, kAbove},        {0x0170, 'U', 'u', kDoubleAcuteAccent, kAbove},
    {0x0172, 'U', 'u', kOgonekAccent, kOgonek},     {0x0174, 'W', 'w', kCircumflexAccent, kAbove},
    {0x0176, 'Y', 'y', kCircumflexAccent, kAbove},  {0x0179, 'Z', 'z', kAcuteAccent, kAbove},
    {0x017b, 'Z', 'z', kDotAccent, kAbove},         {0x017d, 'Z', 'z', kCaronAccent, kAbove},
};

// Cyrillic's capitals from Ѐ to Џ and their small letters, 0x50 on (Й and
// й, 0x20 apart, are among the singles). Ї's small base is a dotless i, as
// ï's.
constexpr uint32_t kCyrillicLowGap = 0x50;

struct CyrillicPair {
    uint32_t letter;
    uint32_t base;
    uint32_t smallBase;
    uint32_t accent;
};

constexpr CyrillicPair kCyrillic[] = {
    {0x0400, 0x0415, 0x0435, kGraveAccent}, {0x0401, 0x0415, 0x0435, kDiaeresisAccent},
    {0x0403, 0x0413, 0x0433, kAcuteAccent}, {0x0407, 0x0406, kDotlessI, kDiaeresisAccent},
    {0x040c, 0x041a, 0x043a, kAcuteAccent}, {0x040d, 0x0418, 0x0438, kGraveAccent},
    {0x040e, 0x0423, 0x0443, kBreveAccent},
};

// Greek's capitals with a tonos, which goes before them, and their small
// letters with it over them.
struct GreekPair {
    uint32_t letter;
    uint32_t base;
    uint32_t lower;
    uint32_t smallBase;
};

constexpr GreekPair kGreekTonos[] = {
    {0x0386, 0x0391, 0x03ac, 0x03b1}, {0x0388, 0x0395, 0x03ad, 0x03b5}, {0x0389, 0x0397, 0x03ae, 0x03b7},
    {0x038a, 0x0399, 0x03af, 0x03b9}, {0x038c, 0x039f, 0x03cc, 0x03bf}, {0x038e, 0x03a5, 0x03cd, 0x03c5},
    {0x038f, 0x03a9, 0x03ce, 0x03c9},
};

// Those whose two halves differ, or that have only one.
constexpr LetterParts kSingles[] = {
    {0x00ff, 'y', kDiaeresisAccent, kAbove},
    {0x010e, 'D', kCaronAccent, kAbove},
    {0x010f, 'd', kApostropheAccent, kAfter},
    {0x0122, 'G', kCedillaAccent, kBelow},
    {0x0130, 'I', kDotAccent, kAbove},
    {0x0134, 'J', kCircumflexAccent, kAbove},
    {0x013d, 'L', kApostropheAccent, kAfter},
    {0x013e, 'l', kApostropheAccent, kAfter},
    {0x0164, 'T', kCaronAccent, kAbove},
    {0x0165, 't', kApostropheAccent, kAfter},
    {0x0178, 'Y', kDiaeresisAccent, kAbove},
    {0x0419, 0x0418, kBreveAccent, kAbove},
    {0x0439, 0x0438, kBreveAccent, kAbove},
    {0x0390, 0x03b9, kDialytikaTonosAccent, kAbove},
    {0x03aa, 0x0399, kDiaeresisAccent, kAbove},
    {0x03ab, 0x03a5, kDiaeresisAccent, kAbove},
    {0x03b0, 0x03c5, kDialytikaTonosAccent, kAbove},
    {0x03ca, 0x03b9, kDiaeresisAccent, kAbove},
    {0x03cb, 0x03c5, kDiaeresisAccent, kAbove},
};

const std::vector<LetterParts> &allParts() {
    static const std::vector<LetterParts> kAll = [] {
        std::vector<LetterParts> all(std::begin(kSingles), std::end(kSingles));
        for (const Pair &p : kLatin1) {
            all.push_back({p.letter, uint32_t(p.upper), p.accent, p.place});
            all.push_back({p.letter + kLatin1Gap, p.lower, p.accent, p.place});
        }
        for (const Pair &p : kExtendedA) {
            all.push_back({p.letter, uint32_t(p.upper), p.accent, p.place});
            all.push_back({p.letter + 1, p.lower, p.accent, p.place});
        }
        for (const CyrillicPair &p : kCyrillic) {
            all.push_back({p.letter, p.base, p.accent, kAbove});
            all.push_back({p.letter + kCyrillicLowGap, p.smallBase, p.accent, kAbove});
        }
        for (const GreekPair &p : kGreekTonos) {
            all.push_back({p.letter, p.base, kTonosAccent, kBefore});
            all.push_back({p.lower, p.smallBase, kTonosAccent, kAbove});
        }
        std::stable_sort(all.begin(), all.end(),
                         [](const LetterParts &a, const LetterParts &b) { return a.letter < b.letter; });
        return all;
    }();
    return kAll;
}

} // namespace

const LetterParts *letterParts(uint32_t letter) {
    const auto &all = allParts();
    const auto it =
        std::lower_bound(all.begin(), all.end(), letter, [](const LetterParts &p, uint32_t l) { return p.letter < l; });
    return it != all.end() && it->letter == letter ? &*it : nullptr;
}

} // namespace reluva
