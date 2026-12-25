// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: reading a view's loops and cels.

#include "engines/agi/formats/view.h"

#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

/**
 * A view of two loops with the same data, one 3x2 cel stored for the first
 * and turned round for the second, and a description after it.
 */
test::Bytes twoWays(uint8_t flags = 0x82) {
    test::Bytes out = {1, 1, 2, 0, 0};
    test::addLE16(out, 9);
    test::addLE16(out, 9);
    out.insert(out.end(), {1, 3, 0});                             // the loop: one cel, just after
    out.insert(out.end(), {3, 2, flags, 0x51, 0x72, 0, 0x41, 0}); // a full row, and one that ends early
    out[3] = uint8_t(out.size());
    out.insert(out.end(), {'A', ' ', 'c', 'u', 'p', 0});
    return out;
}

void testCels() {
    const test::Bytes bytes = twoWays();
    View view;
    CHECK(!parseView(bytes, view));
    CHECK(view.size == bytes.size());
    CHECK(view.description == "A cup");
    CHECK(view.loops.size() == 2 && view.loops[0].cels.size() == 1 && view.loops[1].cels.size() == 1);
    if (view.loops.size() != 2 || view.loops[0].cels.empty() || view.loops[1].cels.empty())
        return;
    const Cel &cel = view.loops[0].cels[0];
    CHECK(cel.width == 3 && cel.height == 2 && cel.transparent == 2 && !cel.mirrored);
    CHECK(cel.pixels == test::Bytes({5, 7, 7, 4, 2, 2}));
    const Cel &turned = view.loops[1].cels[0];
    CHECK(turned.mirrored);
    CHECK(turned.pixels == test::Bytes({7, 7, 5, 2, 2, 4}));
}

void testMirrorLoop() {
    // Stored for loop 1, so it's loop 0 that turns it round.
    View view;
    CHECK(!parseView(twoWays(0x92), view));
    CHECK(view.loops.size() == 2 && view.loops[0].cels[0].mirrored && !view.loops[1].cels[0].mirrored);
    // Without the top bit loops may share a cel, but never turn it round.
    CHECK(!parseView(twoWays(0x02), view));
    CHECK(view.loops.size() == 2 && !view.loops[0].cels[0].mirrored && !view.loops[1].cels[0].mirrored);
}

void testDamaged() {
    const test::Bytes whole = twoWays();
    View view;
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(parseView(std::span(whole).first(size), view));
    // A run past the cel's right edge.
    test::Bytes wide = whole;
    wide[16] = 0x73;
    CHECK(parseView(wide, view));
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.view",
                                        {
                                            {"cels", [](const std::filesystem::path &) { testCels(); }},
                                            {"mirroring", [](const std::filesystem::path &) { testMirrorLoop(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
