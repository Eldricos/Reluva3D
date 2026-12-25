// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>

/**
 * Numbers in a range, or one of several things, from a random number
 * generator, the same on every system. The standard fixes what
 * std::mt19937 and std::minstd_rand give from a seed, but leaves what
 * std::uniform_int_distribution and the like, std::shuffle and std::rand
 * make of it to each library: use these instead (tools/check-maths.py).
 * docs/common/random.md says more.
 *
 * Two draws in one call's arguments, or on both sides of a `+`, come in an
 * order each compiler chooses: give each a statement of its own. Within
 * braces they come left to right.
 */
namespace reluva::random {

/** A whole number from 0 to `n` - 1, each as likely; `n` is at least 1. Takes one draw, seldom more. */
template<typename Generator>
inline uint32_t below(Generator &generator, uint32_t n) {
    static_assert(Generator::min() == 0 && Generator::max() == 0xffffffffu, "takes 32 random bits a draw");
    // Lemire's method, as libstdc++'s distribution has it, so that records
    // made with that one still hold: the product's high half, but for the
    // few low halves that would make some numbers likelier.
    uint64_t product = uint64_t(uint32_t(generator())) * n;
    if (uint32_t(product) < n) {
        const uint32_t uneven = (0u - n) % n;
        while (uint32_t(product) < uneven)
            product = uint64_t(uint32_t(generator())) * n;
    }
    return uint32_t(product >> 32);
}

/** A number from 0 up to but not including 1. Takes one draw, of any generator. */
template<typename Generator>
inline float unit(Generator &generator) {
    constexpr float kRange = float(uint64_t(Generator::max()) - uint64_t(Generator::min()) + 1);
    const float v = float(uint32_t(generator() - Generator::min())) / kRange;
    return v < 1 ? v : 0x1.fffffep-1f; // the highest draws round up to 1
}

/** A whole number from `low` to `high`, both included; `high` isn't below `low`, nor the two all of int's range. */
template<typename Generator>
inline int between(Generator &generator, int low, int high) {
    return int(uint32_t(low) + below(generator, uint32_t(high) - uint32_t(low) + 1));
}

/** A number from `low` to `high`. */
template<typename Generator>
inline float between(Generator &generator, float low, float high) {
    return unit(generator) * (high - low) + low;
}

/** One of `items` (a vector or array, not empty), each as likely. */
template<typename Generator, typename Items>
inline const auto &pick(Generator &generator, const Items &items) {
    return items[size_t(below(generator, uint32_t(items.size())))];
}

/** Puts `items` (a vector or array, fewer than 65,536) in a random order, each as likely. */
template<typename Generator, typename Items>
inline void shuffle(Generator &generator, Items &items) {
    // As libstdc++'s does, two places from each draw, for the same reason as below().
    const uint32_t n = uint32_t(items.size());
    uint32_t i = 1;
    if (n > 0 && n % 2 == 0) {
        std::swap(items[1], items[below(generator, 2)]);
        i = 2;
    }
    for (; i + 1 < n; i += 2) {
        const uint32_t places = below(generator, (i + 1) * (i + 2));
        std::swap(items[i], items[places / (i + 2)]);
        std::swap(items[i + 1], items[places % (i + 2)]);
    }
}

/** Visual C++'s rand(), 0 to 32767, for games that draw from it. `seed` is srand()'s, 1 if the game never calls it. */
inline int msvcRand(uint32_t &seed) {
    seed = seed * 214013u + 2531011u;
    return int((seed >> 16) & 0x7fff);
}

/** Borland's and Turbo C's rand(), 0 to 32767, for games that draw from it. `seed` is as msvcRand()'s. */
inline int borlandRand(uint32_t &seed) {
    seed = seed * 0x015a4e35u + 1u;
    return int((seed >> 16) & 0x7fff);
}

} // namespace reluva::random
