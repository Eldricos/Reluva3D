// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/answer.h"

namespace reluva::wof {

Answer::Answer(const Letters &letters) {
    for (int row = 0; row < kBoardRows; ++row) {
        for (int column = 0; column < kBoardColumns; ++column) {
            if (letters.isShown(column, row))
                continue;
            _gaps.push_back({column, row});
            _letters += letters.rows()[size_t(row)][size_t(column)];
        }
    }
}

} // namespace reluva::wof
