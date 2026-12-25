// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: the directories and the volumes.

#include "engines/agi/formats/resources.h"

#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::agi;

namespace {

void testDirectory() {
    // An entry for volume 2 at 0x51234, two not there, volume 0's start, and a byte too many.
    const test::Bytes bytes = {0x25, 0x12, 0x34, 0xff, 0xff, 0xff, 0xf0, 0, 0, 0, 0, 0, 0x10};
    const auto places = parseDirectory(bytes);
    CHECK(places.size() == 2);
    if (places.size() != 2)
        return;
    CHECK(places[0].number == 0 && places[0].volume == 2 && places[0].offset == 0x51234);
    CHECK(places[1].number == 3 && places[1].volume == 0 && places[1].offset == 0);
    CHECK(parseDirectory({}).empty());
    CHECK(parseDirectory(test::Bytes(3 * 300)).size() == 256);
}

void testResource() {
    const test::Bytes volume = {9, 0x12, 0x34, 1, 3, 0, 'a', 'b', 'c'};
    std::span<const uint8_t> out;
    CHECK(!findResource(volume, {0, 1, 1}, out));
    CHECK(std::ranges::equal(out, std::string_view("abc")));
    // Another volume's, not at a header, a header cut short, past the end, and too long for the volume.
    CHECK(findResource(volume, {0, 2, 1}, out));
    CHECK(findResource(volume, {0, 1, 0}, out));
    CHECK(findResource(volume, {0, 1, 5}, out));
    CHECK(findResource(volume, {0, 1, 0xfffff}, out));
    CHECK(findResource(std::span(volume).first(8), {0, 1, 1}, out));
    CHECK(findResource({}, {0, 1, 0}, out));
}

void testGame(const std::filesystem::path &tmp) {
    const auto dir = tmp / "game";
    test::madeUpGame("TEST").write(dir);
    Resources resources;
    CHECK(!resources.open(dir));
    CHECK(resources.places(ResourceType::kLogic).size() == 2);
    std::span<const uint8_t> out;
    CHECK(!resources.find(ResourceType::kView, 2, out) && out.size() == 300 && out[0] == 1);
    const Error none = resources.find(ResourceType::kView, 1, out);
    CHECK(none && none.message == "view 1 isn't in viewdir");

    std::filesystem::remove(dir / "vol.2");
    const Error missing = resources.open(dir);
    CHECK(missing && missing.message == "vol.2 is missing");
    std::filesystem::remove(dir / "picdir");
    const Error noDirectory = resources.open(dir);
    CHECK(noDirectory && noDirectory.message == "picdir is missing");
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.resources",
                                        {
                                            {"directory", [](const std::filesystem::path &) { testDirectory(); }},
                                            {"resource", [](const std::filesystem::path &) { testResource(); }},
                                            {"game", testGame},
                                        });
