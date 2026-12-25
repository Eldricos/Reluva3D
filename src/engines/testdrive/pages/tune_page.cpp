// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/pages/viewers.h"

#include <algorithm>

namespace reluva::testdrive {

void TunePage::draw(Surface &screen, size_t shown, uint64_t /*now*/) {
    constexpr Rect kNotes = {8, 40, 632, 392};
    constexpr Color kNote = {120, 190, 230};
    constexpr Color kRepeat = {220, 160, 60};
    const Tune &tune = _data.tunes[shown];
    int ticks = 0;
    int notes = 0;
    int lowest = int(_data.program.noteDivisors.size());
    int highest = 0;
    for (const TuneStep &step : tune.steps) {
        if (step.kind != TuneStep::Kind::kNote)
            continue;
        ticks += step.ticks;
        if (step.note == 0)
            continue;
        ++notes;
        lowest = std::min(lowest, step.note);
        highest = std::max(highest, step.note);
    }

    const int rows = std::max(highest - lowest + 1, 1);
    const auto across = [&](int tick) { return kNotes.left + kNotes.width() * tick / std::max(ticks, 1); };
    int at = 0;
    int shift = 0;
    int written = 0; // how many repeats' marks have been, each a line lower
    for (const TuneStep &step : tune.steps) {
        const int x = across(at);
        if (step.kind == TuneStep::Kind::kGap) {
            shift = step.shift;
        } else if (step.kind != TuneStep::Kind::kNote) {
            fillBox(screen, {x, kNotes.top, x + 1, kNotes.bottom}, kRepeat);
            if (step.kind == TuneStep::Kind::kRepeat)
                write(screen, x + 3, kNotes.top - 12 + 11 * (written++ % 2),
                      std::to_string(step.times) + " more times");
        } else {
            if (step.note > 0) {
                const int heard = shift > 0 ? step.ticks - (step.ticks >> shift) : step.ticks;
                const int top = kNotes.top + kNotes.height() * (highest - step.note) / rows;
                const int bottom = kNotes.top + kNotes.height() * (highest - step.note + 1) / rows;
                fillBox(screen, {x, top, std::max(across(at + heard), x + 1), std::max(bottom - 1, top + 1)}, kNote);
            }
            at += step.ticks;
        }
    }
    drawHeading(screen, shown, count(),
                tune.name + "  " + std::to_string(notes) + " notes, " + std::to_string(ticks) +
                    " hundredths of a second once through, notes " + std::to_string(lowest) + " to " +
                    std::to_string(highest));
    drawKeys(screen, "Left/Right: tune");
}

} // namespace reluva::testdrive
