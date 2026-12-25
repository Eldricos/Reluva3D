// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/formats/tunes.h"

#include "common/bytes.h"

#include <cstddef>

namespace reluva::testdrive {

namespace {

// Each command's number, below 0 in the file (the table at 0x6b42).
enum Command : uint8_t { kEnd = 1, kGap = 2, kRepeat = 3, kRepeatEnd = 6, kLeave = 9, kCommands = 12 };
constexpr int kLevels = 3;

bool readSteps(std::span<const uint8_t> bytes, std::vector<TuneStep> &out) {
    using Kind = TuneStep::Kind;
    for (size_t at = 0; at < bytes.size();) {
        const int first = int8_t(bytes[at++]);
        const size_t left = bytes.size() - at;
        const int command = -first;
        TuneStep step;
        if (command == kEnd)
            return true;
        if (command >= kCommands)
            return false;
        if (command == kGap) {
            if (left < 1)
                return false;
            step.kind = Kind::kGap;
            step.shift = bytes[at++];
        } else if (command < kRepeatEnd) { // a note or a repeat, and a word
            if (left < 2)
                return false;
            const int word = readLE16(&bytes[at]);
            at += 2;
            if (first >= 0) {
                step.note = first;
                step.ticks = word;
            } else {
                step.kind = Kind::kRepeat;
                step.level = command - kRepeat;
                step.times = word;
            }
        } else {
            step.kind = command < kLeave ? Kind::kRepeatEnd : Kind::kLeave;
            step.level = (command - kRepeatEnd) % kLevels;
        }
        out.push_back(step);
    }
    return false;
}

} // namespace

Error readTunes(std::span<const uint8_t> file, std::vector<Tune> &out) {
    constexpr size_t kTable = 6;
    constexpr size_t kEntry = 4;
    out.clear();
    const Error damaged = Error::fail("not the game's tunes, or damaged");
    if (file.size() < kTable)
        return damaged;
    // The file may be longer than it says, with what's left of another
    // version's tunes after its own.
    const size_t size = readLE32(&file[0]);
    const size_t count = readLE16(&file[4]);
    const size_t start = kTable + count * 2 * kEntry;
    if (size > file.size() || start > size || count == 0)
        return damaged;
    for (size_t i = 0; i < count; ++i) {
        Tune tune;
        const uint8_t *name = &file[kTable + i * kEntry];
        tune.name.assign(name, name + kEntry);
        const size_t at = readLE32(&file[kTable + (count + i) * kEntry]);
        if (at > size - start || !readSteps(file.first(size).subspan(start + at), tune.steps))
            return damaged;
        out.push_back(std::move(tune));
    }
    return Error::success();
}

} // namespace reluva::testdrive
