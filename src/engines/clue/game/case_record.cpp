// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/clue/game/case_record.h"

#include "engines/clue/game/board.h"

#include <istream>
#include <ostream>

namespace reluva::clue {

void CaseRecord::save(std::ostream &out) const {
    out << whole << ' ' << played << ' ' << suggestions << ' ' << bluffs << ' ' << summoned << ' ' << right << ' '
        << rooms << ' ' << passages << ' ' << touched.size();
    for (size_t thing : touched)
        out << ' ' << thing;
    out << '\n';
}

bool CaseRecord::load(std::istream &in) {
    // Far more things than any level has.
    constexpr size_t kMostThings = 65536;
    CaseRecord read;
    size_t count = 0;
    if (!(in >> read.whole >> read.played >> read.suggestions >> read.bluffs >> read.summoned >> read.right >>
          read.rooms >> read.passages >> count) ||
        read.played < 0 || read.suggestions < 0 || read.bluffs < 0 || read.summoned < 0 || read.right < 0 ||
        read.rooms >> kRoomCount || read.passages >> kRoomCount || count > kMostThings)
        return false;
    for (size_t i = 0; i < count; ++i) {
        size_t thing = 0;
        if (!(in >> thing))
            return false;
        read.touched.insert(thing);
    }
    *this = std::move(read);
    return true;
}

} // namespace reluva::clue
