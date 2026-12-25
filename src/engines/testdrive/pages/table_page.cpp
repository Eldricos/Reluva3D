// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/pages/viewers.h"

namespace reluva::testdrive {

void TablePage::draw(Surface &screen, size_t shown, uint64_t /*now*/) {
    drawKeys(screen, "Left/Right: letters and colours, or the scores");
    if (shown == 1) {
        drawHeading(screen, shown, count(), "the scores");
        int y = 40;
        for (const Score &score : _data.scores) {
            write(screen, 40, y, score.driver);
            write(screen, 240, y, score.car);
            write(screen, 440, y, std::to_string(score.points));
            y += 16;
        }
        return;
    }
    drawHeading(screen, shown, count(), "the letters, by ASCII from 32, and the 16 colours");
    // Twice their size, 32 to a row.
    constexpr int kAcross = 32;
    for (int c = 32; c < int(_data.program.letters.size()); ++c)
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                if (_data.program.letters[size_t(c)][size_t(y)] >> (7 - x) & 1) {
                    const int left = 32 + (c % kAcross) * 18 + x * 2;
                    const int top = 40 + (c / kAcross - 1) * 24 + y * 2;
                    fillBox(screen, {left, top, left + 2, top + 2}, {230, 230, 230});
                }
    for (int i = 0; i < 16; ++i) {
        const int left = 32 + i * 36;
        fillBox(screen, {left - 1, 159, left + 33, 193}, {90, 90, 100});
        fillBox(screen, {left, 160, left + 32, 192}, _data.color(uint8_t(i)));
        write(screen, left, 198, std::to_string(i));
    }
}

} // namespace reluva::testdrive
