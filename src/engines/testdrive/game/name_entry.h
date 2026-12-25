// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/testdrive/game/display.h"

#include <cstddef>
#include <string>

namespace reluva::testdrive {

/** A name being typed for the score table (0x92a8). It's spaces where nothing has been. */
class NameEntry {
public:
    static constexpr size_t kLetters = 15;

    /** A letter, an arrow left or right, Backspace, Insert or Delete; any other key does nothing. */
    void type(DosKey key);

    const std::string &text() const { return _text; }
    size_t cursor() const { return _cursor; } ///< The letter it's on.
    bool isInserting() const { return _isInserting; }

private:
    std::string _text = std::string(kLetters, ' ');
    size_t _cursor = 0;
    bool _isInserting = false;
};

} // namespace reluva::testdrive
