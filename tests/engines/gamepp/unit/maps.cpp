// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The landscapes' maps.
//
//   reluva-tests gamepp.unit.maps

#include "engines/gamepp/formats/maps.h"

#include "tests/engines/gamepp/made_up_data.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::gamepp;

namespace {

void testRead(const std::filesystem::path &) {
    HeightMap heights;
    CHECK(!readHeightMap(test::makeHeightMap(), heights));
    CHECK(heights.width == 4 && heights.depth == 3 && heights.bounds.most[0] == 40);
    CHECK(std::abs(heights.at(1, 1) - 10) < 1e-3f && std::abs(heights.at(3, 2) - 65.535f) < 1e-3f);

    GradeMap grades;
    CHECK(!readGradeMap(test::makeGradeMap(), grades));
    CHECK(grades.grades.size() == 12 && grades.grades[1].up == 15384 && grades.grades[1].downhill == 5000);
    // Neither is taken for the other.
    CHECK(readGradeMap(test::makeHeightMap(), grades) && readHeightMap(test::makeGradeMap(), heights));

    PassabilityMap passable;
    CHECK(!readPassabilityMap(test::makePassabilityMap(), passable));
    CHECK(passable.cells[1] == 1 && passable.cells[2] == 0 && passable.regions[1].kind == 2);
    // A cell of another kind than its region.
    test::Bytes data = test::makePassabilityMap();
    data[24] = 0x13;
    CHECK(readPassabilityMap(data, passable));
}

void testViews(const std::filesystem::path &) {
    // The older version's blocks end with their last view.
    for (const uint32_t version : {0u, 1u}) {
        VisibleMap map;
        CHECK(!readVisibleMap(test::makeVisibleMap(version), map));
        CHECK(map.size == 9 && map.width == 2 && map.depth == 1);
        const std::vector<VisibleMap::Run> first = map.view(0);
        CHECK(first.size() == 1 && first[0].row == 4 && first[0].first == 0 && first[0].count == 9);
        const std::vector<VisibleMap::Run> second = map.view(1);
        CHECK(second.size() == 1 && second[0].row == 0 && second[0].first == 2 && second[0].count == 3);
    }
    VisibleMap map;
    CHECK(readVisibleMap(test::makeVisibleMap(2), map));
    test::Bytes data = test::makeVisibleMap();
    data.back() = 0x47; // a row short
    CHECK(readVisibleMap(data, map));
}

void testDamaged(const std::filesystem::path &) {
    const auto each = [](const test::Bytes &file, auto map, auto read) {
        test::eachDamaged(file, 1000, [&](const std::vector<uint8_t> &data) { static_cast<void>(read(data, map)); });
    };
    each(test::makeHeightMap(), HeightMap(), readHeightMap);
    each(test::makeGradeMap(), GradeMap(), readGradeMap);
    each(test::makePassabilityMap(), PassabilityMap(), readPassabilityMap);
    for (const uint32_t version : {0u, 1u})
        test::eachDamaged(test::makeVisibleMap(version), 3000, [](const std::vector<uint8_t> &data) {
            VisibleMap map;
            if (readVisibleMap(data, map))
                return;
            for (uint32_t cell = 0; cell < map.views.size(); ++cell)
                for (const VisibleMap::Run &run : map.view(cell))
                    CHECK(run.row < map.size && uint32_t(run.first) + run.count <= map.size);
        });
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.maps",
                                        {{"read", testRead}, {"views", testViews}, {"damaged", testDamaged}});
