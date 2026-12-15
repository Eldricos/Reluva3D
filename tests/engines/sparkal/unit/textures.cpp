// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: Maxis's texture files, from ones built
// in the test.

#include "common/bytes.h"
#include "engines/sparkal/formats/textures.h"

#include "tests/engines/sparkal/support.h"
#include "tests/support/test.h"

#include <vector>

using namespace reluva;
using namespace reluva::sparkal;
using namespace reluva::sparkal::testdata;

namespace {

void testRead() {
    for (const bool reversed : {false, true}) {
        TextureFile f;
        const Error e = f.read(textureFile({picture(4, 3), picture(1, 256, 7)}, reversed));
        CHECK(!e);
        if (e)
            return;
        CHECK(f.textures().size() == 2);
        const Texture &t = f.textures()[0];
        CHECK(t.width == 4 && t.height == 3 && t.at(0, 0) == 0 && t.at(3, 2) == 35);
        CHECK(t.at(4, 0) == 0 && t.at(0, -1) == 0);
        CHECK(f.textures()[1].height == 256 && f.textures()[1].at(0, 1) == 23);
    }
}

void testDamaged() {
    TextureFile f;
    const std::vector<uint8_t> good = textureFile({picture(4, 3), picture(2, 2)});
    CHECK(!f.read({16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}) && f.textures().empty()); // empty, but whole
    std::vector<uint8_t> bytes = good;
    bytes.push_back(0); // the length the header gives one short
    CHECK(f.read(bytes));
    bytes = good;
    writeLE32(bytes.data() + 12, 3); // the two counts differ
    CHECK(f.read(bytes));
    bytes = good;
    writeLE32(bytes.data() + 16, 5); // the list's width isn't the picture's
    CHECK(f.read(bytes));
    bytes = good;
    writeLE32(bytes.data() + 16 + 24 + 12 + 8, 9); // the last row of the first past its pixels
    CHECK(f.read(bytes));
    bytes = good;
    bytes.resize(bytes.size() - 1);
    writeLE32(bytes.data(), uint32_t(bytes.size())); // the last picture cut short
    CHECK(f.read(bytes));
    bytes = textureFile({picture(4, 3)});
    bytes.insert(bytes.end(), 4, 0);
    writeLE32(bytes.data(), uint32_t(bytes.size())); // bytes after it
    CHECK(f.read(bytes));
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.unit.textures",
                                        {
                                            {"a file", [](const std::filesystem::path &) { testRead(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
