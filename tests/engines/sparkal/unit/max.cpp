// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: Maxis's model files, from ones built
// in the test.

#include "common/bytes.h"
#include "engines/sparkal/formats/max.h"

#include "tests/engines/sparkal/support.h"
#include "tests/support/test.h"

#include <vector>

using namespace reluva;
using namespace reluva::sparkal;
using namespace reluva::sparkal::testdata;

namespace {

void testRead() {
    MaxFile f;
    const Error e = f.read(modelFile("sim3dt", models()));
    CHECK(!e);
    if (e)
        return;
    CHECK(f.name() == "sim3dt");
    CHECK(f.palette()[1].r == 255 && f.palette()[2].b == 255 && f.palette()[200].r == 200);
    CHECK(f.objects().size() == 2);
    const MaxObject *pyramid = f.find(7);
    CHECK(pyramid && pyramid->name == "PYRAMID" && pyramid->label == "obj PYRAMID" && pyramid->radius == 64 << 16);
    if (!pyramid)
        return;
    CHECK(pyramid->points.size() == 6 && pyramid->points[5].y == 64 << 16);
    CHECK(pyramid->faces.size() == 5);
    const MaxFace &side = pyramid->faces[3];
    CHECK(side.type == 15 && side.colour == 1 && side.flags == 0x2002 && side.unknown == 48);
    CHECK((side.points == std::vector<uint16_t>{4, 1, 5}));
    CHECK(side.uvs.size() == 3 && side.uvs[2].u == 2 << 16 && side.uvs[2].v == 1 << 16);
    CHECK(pyramid->faces[4].type == 13 && pyramid->faces[4].points.size() == 4);
    CHECK(f.find(9) && f.find(9)->faces.size() == 1 && !f.find(8));
}

void testDamaged() {
    MaxFile f;
    CHECK(f.read({'R', 'I', 'F', 'F', 12, 0, 0, 0, 0, 0, 0, 0}));
    std::vector<uint8_t> bytes = modelFile("sim3dt", models());
    bytes.push_back(0); // the length the header gives one short
    CHECK(f.read(bytes));
    std::vector<Model> bad = models();
    bad[1].faces[0].points[2] = 0; // a face on the point none uses
    CHECK(f.read(modelFile("sim3dt", bad)));
    bad = models();
    bad[1].faces[0].points[2] = 5; // past the square's points
    CHECK(f.read(modelFile("sim3dt", bad)));
    // A face's size that isn't 21 bytes and 10 for each point.
    bytes = modelFile("sim3dt", models());
    const size_t face = bytes.size() - (21 + 40);
    CHECK(bytes[face] == 'F');
    writeLE32(bytes.data() + face + 4, 21 + 41);
    CHECK(f.read(bytes));
    // An object the table puts past the end.
    bytes = modelFile("sim3dt", models());
    const size_t entry = readLE32(bytes.data() + 829 + 16) + 2 * 53;
    writeLE32(bytes.data() + entry + 17, uint32_t(bytes.size() + 100));
    CHECK(f.read(bytes));
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.unit.max",
                                        {
                                            {"a file", [](const std::filesystem::path &) { testRead(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
