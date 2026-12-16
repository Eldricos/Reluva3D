// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: MIFF files, the scenarios and the
// cars, from ones built in the test.

#include "common/bytes.h"
#include "engines/sparkal/formats/scenario.h"

#include "tests/engines/sparkal/support.h"
#include "tests/support/test.h"

#include <vector>

using namespace reluva;
using namespace reluva::sparkal;
using namespace reluva::sparkal::testdata;

namespace {

void testMiff() {
    MiffFile f;
    const Error e = f.read(scenarioFile());
    CHECK(!e);
    if (e)
        return;
    CHECK(f.family() == "SCED" && f.kind() == "STSC");
    CHECK(f.chunks().size() == 14 && f.chunks()[0].tag == "CITY");
    CHECK(f.number("TIME") == 110 && !f.number("CITY") && !f.number("NONE"));
    CHECK(f.text("NAME") == "01 Test Drive" && f.text("ITXT") == "Don’t crash." && f.text("NONE").empty());
    CHECK(!f.read(miffFile("SCED", "STSC", {})) && f.chunks().empty());
}

void testScenario() {
    Scenario s;
    MiffFile f;
    CHECK(!f.read(scenarioFile()));
    const Error e = s.read(f);
    CHECK(!e);
    if (e)
        return;
    CHECK(s.name() == "01 Test Drive" && s.city() == "Tutorial.sc2" && s.won().empty());
    CHECK(s.start().row == 5 && s.start().column == 7);
    CHECK(s.checkpoints().size() == 2 && s.checkpoints()[1].row == 10 && s.checkpoints()[1].column == 20);
    CHECK(s.events().size() == 2);
    if (s.events().size() != 2)
        return;
    const ScenarioEvent &area = s.events()[0];
    CHECK(area.number == 1 && area.kind == 1 && area.fields.size() == 9);
    CHECK(area.message == "\\c*** Welcome ***" && area.label.empty() && area.sound == "radar2.wav");
    const auto covers = area.area();
    CHECK(covers && covers->first.row == 2 && covers->first.column == 3 && covers->second.row == 6 &&
          covers->second.column == 9);
    const ScenarioEvent &bonus = s.events()[1];
    CHECK(bonus.kind == 0 && bonus.fields.size() == 6 && bonus.fields[1] == 500 && bonus.label == "500 Bonus");
    CHECK(!bonus.area());
    CHECK(!f.read(carFile()) && s.read(f)); // a car isn't a scenario
}

void testDamaged() {
    MiffFile f;
    std::vector<uint8_t> bytes = scenarioFile();
    bytes[0] = 'X'; // not MIFF
    CHECK(f.read(bytes));
    bytes = scenarioFile();
    bytes.push_back(0); // longer than its header says
    CHECK(f.read(bytes));
    bytes = scenarioFile();
    writeLE32(bytes.data() + 28 + 4, 4); // a chunk shorter than its header
    CHECK(f.read(bytes));
    bytes = scenarioFile();
    writeLE32(bytes.data() + 28 + 4, uint32_t(bytes.size())); // a chunk past the end
    CHECK(f.read(bytes));
    Scenario s;
    auto scenario = [&](const std::vector<uint8_t> &event) {
        MiffFile file;
        CHECK(!file.read(miffFile("SCED", "STSC", {{"EVNT", event}})));
        return s.read(file);
    };
    CHECK(!scenario(miffEvent(1, 3, {0, 0, 1, 1200, 1}, "", "", "")));
    CHECK(scenario(miffEvent(1, 5, {0, 0, 1, 1200, 1}, "", "", ""))); // a kind past 4
    CHECK(scenario(miffEvent(1, 1, {0, 0, 5}, "", "", "")));          // fewer numbers than its kind has
    std::vector<uint8_t> event = miffEvent(1, 3, {0, 0, 1, 1200, 1}, "a", "b", "c.wav");
    writeLE32(event.data() + 28, 5); // its texts' length not the two texts'
    CHECK(scenario(event));
    event.resize(28 + 4 + 4 + 2); // its sound's name cut off
    writeLE32(event.data() + 28, 4);
    CHECK(scenario(event));
    MiffFile file;
    CHECK(!file.read(miffFile("SCED", "STSC", {{"CHCK", {1, 2}}})));
    CHECK(s.read(file)); // a checkpoint of 2 bytes
}

void testCar() {
    CarFile c;
    MiffFile f;
    CHECK(!f.read(carFile()));
    const Error e = c.read(f);
    CHECK(!e);
    if (e)
        return;
    CHECK(c.plate() == "1ABC234" && c.name().empty() && c.value() == 5110 && c.mileage() == 12);
    CHECK(c.tank() == 500 && c.fuel() == 250 && c.weapons() == 2);
    CHECK(!f.read(scenarioFile()) && c.read(f)); // a scenario isn't a car
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.unit.miff",
                                        {
                                            {"MIFF", [](const std::filesystem::path &) { testMiff(); }},
                                            {"scenario", [](const std::filesystem::path &) { testScenario(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                            {"car", [](const std::filesystem::path &) { testCar(); }},
                                        });
