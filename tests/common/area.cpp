// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Sets of pixels, compared with the same done a pixel at a time.
//
//   reluva-tests common.unit.area

#include "graphics/area.h"
#include "tests/support/test.h"

#include <algorithm>
#include <bitset>
#include <filesystem>
#include <random>

namespace {

using namespace reluva;

constexpr int kSide = 24;
using Pixels = std::bitset<size_t(kSide) * kSide>;

Pixels pixelsOf(const Area &a) {
    Pixels p;
    for (const Rect &r : a.rects())
        for (int y = r.top; y < r.bottom; ++y)
            for (int x = r.left; x < r.right; ++x) {
                const size_t at = size_t(y) * kSide + size_t(x);
                CHECK(!p[at]); // no two rectangles overlap
                p[at] = true;
            }
    return p;
}

void testAgainstPixels() {
    std::minstd_rand random(5);
    const auto side = [&] { return int(random() % (kSide + 1)); };
    for (int round = 0; round < 300; ++round) {
        Area a;
        Pixels want;
        for (int step = 0; step < 12; ++step) {
            const Rect r(side(), side(), side(), side()); // some of them empty
            Area other(r);
            other.add(Rect(side(), side(), side(), side()));
            const Pixels one = pixelsOf(Area(r));
            const Pixels two = pixelsOf(other);
            switch (random() % 6) {
            case 0:
                a.add(r), want |= one;
                break;
            case 1:
                a.add(other), want |= two;
                break;
            case 2:
                a.subtract(r), want &= ~one;
                break;
            case 3:
                a.subtract(other), want &= ~two;
                break;
            case 4:
                a.clip(Rect(0, 0, kSide, side())), want = pixelsOf(a);
                break;
            default:
                if (step > 6)
                    a.clip(other), want &= two;
                break;
            }
            CHECK(pixelsOf(a) == want && a.isEmpty() == want.none());
            const int x = side();
            const int y = side();
            CHECK(a.contains(x, y) == (x < kSide && y < kSide && want[size_t(y) * kSide + size_t(x)]));
            CHECK(a.intersects(r) == (want & one).any());
        }
    }
}

void testBounds() {
    Area a(Rect(2, 3, 4, 5));
    a.add(Rect(10, 1, 12, 2));
    CHECK(a.bounds() == Rect(2, 1, 12, 5) && Area().bounds() == Rect());
    a.translate(-2, 1);
    CHECK(a.bounds() == Rect(0, 2, 10, 6) && a.contains(0, 4) && !a.contains(5, 4));
    a.add(a);
    CHECK(a.bounds() == Rect(0, 2, 10, 6));
    a.subtract(a);
    CHECK(a.isEmpty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.area",
                                        {
                                            {"pixels", [](const std::filesystem::path &) { testAgainstPixels(); }},
                                            {"bounds", [](const std::filesystem::path &) { testBounds(); }},
                                        });
