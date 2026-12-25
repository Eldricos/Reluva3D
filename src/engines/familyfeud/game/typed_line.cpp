// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/game/typed_line.h"

#include <algorithm>
#include <utility>

namespace reluva::familyfeud {

namespace {

constexpr size_t kRoom = 60; // the original's for an answer: 0s, but for what's typed

} // namespace

TypedLine::TypedLine(size_t most) : _kept(kRoom, '\0'), _most(std::min(most, kAnswerLength)) {
}

bool TypedLine::type(char c) {
    if (c == '\0' || _length >= _most)
        return false;
    _kept[_length++] = c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
    return true;
}

bool TypedLine::takeBack() {
    if (_length == 0)
        return false;
    --_length;
    return true;
}

// (0x4279)
void TypedLine::finish() {
    _kept[_length] = '\0';
    const auto takeOut = [this](size_t at) {
        for (; at < _length; ++at)
            _kept[at] = _kept[at + 1];
        --_length;
    };
    for (size_t i = 0; i + 1 < _length;) {
        if (_kept[i] == ' ' && _kept[i + 1] == ' ')
            takeOut(i);
        else
            ++i;
    }
    if (_kept[0] == ' ')
        takeOut(0);
    if (_length > 0 && _kept[_length - 1] == ' ')
        _kept[--_length] = '\0';
}

void TypedLine::drop() {
    _kept[0] = '\0';
    _length = 0;
}

void TypedLine::setKept(std::string kept) {
    _kept = std::move(kept);
    _length = std::min(_kept.find('\0'), _kept.size());
}

} // namespace reluva::familyfeud
