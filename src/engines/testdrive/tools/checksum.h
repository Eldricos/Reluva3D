// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <initializer_list>

namespace reluva::testdrive {

/** FNV-1a, 64 bits, over numbers, so the same on every machine. */
class Checksum {
public:
    void add(int64_t value) {
        for (int i = 0; i < 8; ++i)
            _hash = (_hash ^ (uint64_t(value) >> (8 * i) & 0xff)) * 0x100000001b3ull;
    }
    void add(std::initializer_list<int> values) {
        for (const int value : values)
            add(int64_t(value));
    }
    void add(Point point) { add({point.x, point.y}); }
    template<class Numbers>
    void addAll(const Numbers &numbers) {
        add(int64_t(numbers.size()));
        for (const auto number : numbers)
            add(int64_t(number));
    }
    unsigned long long value() const { return _hash; }

private:
    uint64_t _hash = 0xcbf29ce484222325ull;
};

} // namespace reluva::testdrive
