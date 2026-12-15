// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: SimCity 2000's cities, from ones built
// in the test.

#include "common/bytes.h"
#include "engines/sparkal/formats/sc2.h"

#include "tests/engines/sparkal/support.h"
#include "tests/support/test.h"

#include <cstring>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::sparkal;
using namespace reluva::sparkal::testdata;

namespace {

void testUnpack() {
    const std::vector<uint8_t> packed = {3, 'a', 'b', 'c', 130, 'z', 1, '!'};
    const auto out = unpackSc2(packed.data(), packed.size());
    CHECK(out && std::string(out->begin(), out->end()) == "abczzz!");
    for (const std::vector<uint8_t> &bad : std::vector<std::vector<uint8_t>>{{0}, {128, 1}, {3, 'a'}, {130}}) {
        CHECK(!unpackSc2(bad.data(), bad.size()));
    }
    // The packer here is the game's coding, as unpacking it gives back.
    std::vector<uint8_t> mixed;
    for (int i = 0; i < 600; i++)
        mixed.push_back(uint8_t(i % 7 == 0 ? 9 : (i / 50) % 3 == 0 ? i : 1));
    const std::vector<uint8_t> repacked = pack(mixed);
    CHECK(unpackSc2(repacked.data(), repacked.size()) == mixed);
}

void testRead() {
    Sc2City c;
    const Error e = c.read(file(city("Testville")));
    CHECK(!e);
    if (e)
        return;
    CHECK(c.name() == "Testville");
    CHECK(c.chunks().size() == 6 && c.chunk("XBLD") && !c.chunk("XTHG"));
    CHECK(c.altitude(0, 0) == 4 && c.altitude(3, 5) == 12 && c.altitude(5, 3) == 4);
    CHECK(c.water(7, 9) && !c.water(9, 7));
    CHECK(c.building(1, 2) == 0x1d && c.building(2, 1) == 0);
    CHECK(c.altitude(-1, 0) == 0 && c.building(0, kCityTiles) == 0);
    CHECK(c.labels().size() == 256 && c.labels()[0] == "Mayor" && c.labels()[1] == "streets start" &&
          c.labels()[2].empty());
}

void testDamaged() {
    Sc2City c;
    CHECK(c.read({'R', 'I', 'F', 'F', 0, 0, 0, 4, 'S', 'C', 'D', 'H'}));
    std::vector<uint8_t> bytes = file(city("Testville"));
    writeBE32(bytes.data() + 4, uint32_t(bytes.size()));
    CHECK(c.read(bytes)); // the length off by 8
    bytes = file(city("Testville"));
    bytes.resize(bytes.size() - 1);
    writeBE32(bytes.data() + 4, uint32_t(bytes.size() - 8));
    CHECK(c.read(bytes)); // XLAB cut short
    std::vector<Chunk> chunks = city("Testville");
    chunks[3].data = pack(std::vector<uint8_t>(100, 0)); // XBLD too small
    CHECK(c.read(file(chunks)));
    chunks = city("Testville");
    chunks[3].data = {0};
    CHECK(c.read(file(chunks)));
    chunks = city("Testville");
    chunks.erase(chunks.begin() + 1); // no ALTM
    CHECK(c.read(file(chunks)));
    // A chunk it doesn't know is kept as it is.
    chunks = city("Testville");
    chunks.push_back({"XNEW", {1, 2, 3}});
    CHECK(!c.read(file(chunks)) && c.chunk("XNEW") && c.chunk("XNEW")->data.size() == 3);
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.unit.sc2",
                                        {
                                            {"unpacking", [](const std::filesystem::path &) { testUnpack(); }},
                                            {"a city", [](const std::filesystem::path &) { testRead(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
