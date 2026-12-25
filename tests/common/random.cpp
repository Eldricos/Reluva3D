// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Random numbers (common/random.h): from one seed the same on every system
// and compiler, and within their ranges. As with the maths functions', the
// expected numbers stand for every system and aren't to be updated for one.
//
//   reluva-tests common.unit.random
//
// tests/common/maths/ builds this suite with the maths functions', for CI
// to run everywhere.

#include "common/random.h"
#include "tests/support/test.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <random>

using namespace reluva;

namespace {

// Gives the numbers it's told to, in turn.
class Told {
public:
    using result_type = uint32_t;
    static constexpr uint32_t min() { return 0; }
    static constexpr uint32_t max() { return 0xffffffffu; }
    explicit Told(std::array<uint32_t, 3> numbers) : _numbers(numbers) {}
    uint32_t operator()() { return _numbers.at(_drawn++); }
    size_t drawn() const { return _drawn; }

private:
    std::array<uint32_t, 3> _numbers;
    size_t _drawn = 0;
};

// FNV-1a over what `draw` gives, 100,000 times.
template<typename Draw>
uint64_t sumOf(Draw draw) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (int i = 0; i < 100000; ++i) {
        const auto v = std::bit_cast<uint32_t>(draw(i));
        for (int k = 0; k < 32; k += 8) {
            h ^= (v >> k) & 0xff;
            h *= 0x100000001b3ull;
        }
    }
    return h;
}

void same(const char *what, uint64_t sum, uint64_t wanted) {
    if (sum != wanted)
        std::printf("%s: 0x%016llx, not 0x%016llx\n", what, static_cast<unsigned long long>(sum),
                    static_cast<unsigned long long>(wanted));
    CHECK(sum == wanted);
}

void testSameEverywhere() {
    std::mt19937 twister(12345);
    same("below", sumOf([&](int i) { return random::below(twister, uint32_t(i % 1000) + 1); }), 0x894ac28ccaed77ccull);
    same("below, large", sumOf([&](int i) { return random::below(twister, 3000000000u + uint32_t(i)); }),
         0x6064ab6537d4719dull);
    same("between, whole", sumOf([&](int i) { return random::between(twister, -(i % 50), i % 70); }),
         0x7a1b9f03b724d478ull);
    same("between", sumOf([&](int i) { return random::between(twister, -0.3f * float(i % 9), 1.7f); }),
         0x5f77f0be3bfed97cull);
    same("unit", sumOf([&](int) { return random::unit(twister); }), 0x24aec1ceff41c994ull);
    std::minstd_rand small(7);
    same("unit, of minstd_rand", sumOf([&](int) { return random::unit(small); }), 0xe714fabf6821defcull);
    std::mt19937 shuffler(1);
    std::array<int, 8> even = {0, 1, 2, 3, 4, 5, 6, 7};
    random::shuffle(shuffler, even);
    CHECK((even == std::array<int, 8>{1, 0, 2, 5, 7, 4, 6, 3}));
    std::array<int, 5> odd = {0, 1, 2, 3, 4};
    random::shuffle(shuffler, odd);
    CHECK((odd == std::array<int, 5>{3, 0, 4, 2, 1}));
}

void testRanges() {
    // The ends of the generator's range are the ends of ours.
    Told ends({0xffffffffu, 0xffffffffu, 0});
    CHECK(random::below(ends, 8) == 7);
    CHECK(random::unit(ends) == 1 - std::numeric_limits<float>::epsilon() / 2);
    CHECK(random::unit(ends) == 0);
    Told whole({0xffffffffu, 0x80000000u, 0x80000000u});
    CHECK(random::between(whole, -3, 4) == 4);
    CHECK(random::between(whole, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() - 1) == -1);
    CHECK(random::between(whole, -1.0f, 1.0f) == 0);
    // 0 of 2^32 would make 0 of 3 likelier than 1 and 2, so it's drawn again.
    Told uneven({0, 0x80000000u, 0});
    CHECK(random::below(uneven, 3) == 1);
    CHECK(uneven.drawn() == 2);
    // One to choose from still takes a draw.
    Told one({5, 0, 0});
    CHECK(random::below(one, 1) == 0);
    CHECK(one.drawn() == 1);
    const std::array<int, 4> items = {10, 20, 30, 40};
    Told third({0x80000000u, 0, 0});
    CHECK(&random::pick(third, items) == &items[2]);
    // Nothing to put in order takes no draw.
    Told none({0, 0, 0});
    std::array<int, 1> alone = {1};
    random::shuffle(none, alone);
    CHECK(alone[0] == 1 && none.drawn() == 0);
}

void testMsvcRand() {
    // The well-known first numbers of a program that never calls srand().
    uint32_t seed = 1;
    for (const int wanted : {41, 18467, 6334, 26500, 19169})
        CHECK(random::msvcRand(seed) == wanted);
}

void testBorlandRand() {
    // The well-known first numbers of a Turbo C program that calls srand(1).
    uint32_t seed = 1;
    for (const int wanted : {346, 130, 10982, 1090, 11656})
        CHECK(random::borlandRand(seed) == wanted);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.random", {
                                     {"same everywhere", [](const std::filesystem::path &) { testSameEverywhere(); }},
                                     {"ranges", [](const std::filesystem::path &) { testRanges(); }},
                                     {"Visual C++'s", [](const std::filesystem::path &) { testMsvcRand(); }},
                                     {"Borland's", [](const std::filesystem::path &) { testBorlandRand(); }},
                                 });
