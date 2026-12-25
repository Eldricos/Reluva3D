// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/name_entry.h"

#include <algorithm>

namespace reluva::testdrive {

void NameEntry::type(DosKey key) {
    constexpr size_t kLast = kLetters - 1;
    switch (key) {
    case doskey::kRight:
        _cursor = std::min(_cursor + 1, kLast);
        return;
    case doskey::kLeft:
        _cursor -= _cursor > 0 ? 1 : 0;
        return;
    case doskey::kInsert:
        _isInserting = !_isInserting;
        return;
    case doskey::kDelete:
        _text.erase(_cursor, 1);
        _text += ' ';
        return;
    case doskey::kBackspace:
        // It leaves a space, even when inserting.
        if (_cursor > 0)
            _text[--_cursor] = ' ';
        return;
    default:
        break;
    }
    if (key < ' ' || key > 'z')
        return;
    // By 0x942f, which moves what's after the cursor, but not the letter
    // under it: that one's lost, and the next is there twice.
    if (_isInserting && _cursor < kLast) {
        _text.insert(_cursor + 1, 1, _text[_cursor + 1]);
        _text.pop_back();
    }
    _text[_cursor] = char(key);
    _cursor = std::min(_cursor + 1, kLast);
}

} // namespace reluva::testdrive
