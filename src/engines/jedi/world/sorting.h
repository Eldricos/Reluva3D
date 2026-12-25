// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <algorithm>
#include <cstddef>
#include <span>
#include <utility>

namespace reluva::jedi {

/**
 * Sorts as the original's `qsort` does (0x989f8), leaving equal items in the
 * order it leaves them, in which they're then drawn over each other.
 * `isAfter(a, b)` says whether `a` belongs after `b`.
 */
template<typename Item, typename IsAfter>
void sortAsOriginal(std::span<Item> items, IsAfter isAfter) {
    constexpr size_t kFew = 16;
    constexpr size_t kSome = 30;
    constexpr size_t kMany = 43;
    if (items.size() < kFew) {
        for (const size_t gap : {size_t(3), size_t(1)})
            for (size_t i = gap; i < items.size(); i += gap)
                for (size_t at = i; at >= gap && isAfter(items[at - gap], items[at]); at -= gap)
                    std::swap(items[at], items[at - gap]);
        return;
    }

    // Split about an item near the middle one: 0x989a0
    const auto middleOf = [&](size_t a, size_t b, size_t c) {
        if (isAfter(items[a], items[b])) {
            if (!isAfter(items[a], items[c]))
                return a;
            return isAfter(items[b], items[c]) ? b : c;
        }
        if (!isAfter(items[c], items[a]))
            return a;
        return isAfter(items[b], items[c]) ? c : b;
    };
    size_t chosen = items.size() / 2;
    if (items.size() >= kSome) {
        size_t first = 0;
        size_t last = items.size() - 1;
        if (items.size() >= kMany) {
            const size_t step = items.size() / 8;
            first = middleOf(0, step, 2 * step);
            chosen = middleOf(chosen - step, chosen, chosen + step);
            last = middleOf(last - 2 * step, last - step, last);
        }
        chosen = middleOf(first, chosen, last);
    }
    const Item middle = items[chosen];

    // Its equals are put by at both ends, then swapped into the middle.
    size_t equalBelow = 0;
    size_t below = 0;
    size_t above = items.size();
    size_t equalAbove = items.size();
    while (true) {
        for (; below < above && !isAfter(items[below], middle); ++below)
            if (!isAfter(middle, items[below]))
                std::swap(items[equalBelow++], items[below]);
        for (; below < above && !isAfter(middle, items[above - 1]); --above)
            if (!isAfter(items[above - 1], middle))
                std::swap(items[above - 1], items[--equalAbove]);
        if (below == above)
            break;
        std::swap(items[below++], items[--above]);
    }
    const auto exchange = [&](size_t from, size_t to, size_t count) {
        for (size_t i = 0; i < count; ++i)
            std::swap(items[from + i], items[to + i]);
    };
    const size_t smaller = below - equalBelow;
    const size_t larger = equalAbove - above;
    const size_t movedBelow = std::min(equalBelow, smaller);
    exchange(0, below - movedBelow, movedBelow);
    const size_t movedAbove = std::min(larger, items.size() - equalAbove);
    exchange(below, items.size() - movedAbove, movedAbove);
    sortAsOriginal(items.first(smaller), isAfter);
    sortAsOriginal(items.last(larger), isAfter);
}

} // namespace reluva::jedi
