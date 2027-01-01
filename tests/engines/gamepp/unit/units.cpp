// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Where units are, whose side they're on, what's seen, and how they move.
//
//   reluva-tests gamepp.unit.units

#include "engines/gamepp/commands/units.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/game_files.h"
#include "engines/gamepp/script/angles.h"
#include "engines/gamepp/script/easing.h"
#include "engines/gamepp/world/routes.h"

#include "common/maths.h"

#include "tests/engines/gamepp/scripts.h"
#include "tests/support/test.h"

#include <bit>
#include <cmath>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

using Vec3 = std::array<float, 3>;
using Whose = UnitRegister::Whose;

constexpr int32_t kUs = 0;
constexpr int32_t kThem = 1;
constexpr std::array<float, 10> kWeights = {0, 0, 1}; // level ground alone

/** Level ground from 0,0, but for a wall along x at 100, from z at 0 to 60. */
PassabilityMap wall() {
    PassabilityMap m;
    m.most = {1920, 1920};
    constexpr uint32_t kSide = PassabilityMap::kSize;
    m.cells.assign(size_t(kSide) * kSide, 0);
    m.regions.resize(1);
    const auto add = [&m](uint16_t x, uint16_t z, uint16_t width, uint16_t depth, uint16_t kind) {
        for (uint32_t row = z; row < uint32_t(z + depth); ++row)
            for (uint32_t column = x; column < uint32_t(x + width); ++column)
                m.cells[size_t(row) * kSide + column] = uint16_t(m.regions.size());
        m.regions.push_back({uint16_t(x + width / 2), uint16_t(z + depth / 2), width, depth, kind});
    };
    add(0, 0, 10, 6, 2);
    add(10, 0, 1, 6, 1);
    add(11, 0, 10, 6, 2);
    add(0, 6, 21, 10, 2);
    return m;
}

UnitRegister started() {
    UnitRegister r;
    r.start({0, 0}, {1000, 1000}, 20, 20, 6, kUs, nullptr);
    return r;
}

UnitRegister::Unit unitAt(float x, float z, uint32_t id, int32_t team) {
    UnitRegister::Unit u;
    u.place = {x, 0, z};
    u.id = id;
    u.team = team;
    u.radius = 5;
    u.girth = 7.5f;
    return u;
}

void testEasing(const std::filesystem::path &) {
    CHECK(moveSmoothly(0.0f, 10.0f, 2.0f) == 2 && moveSmoothly(8.0f, 10.0f, 2.0f) == 9);
    CHECK(moveSmoothly(10, 0, 3) == 7 && moveSmoothly(1, 0, 3) == 0);
    // The short way, over where angles start again.
    CHECK(turnSmoothly(0x7f00, 0x8100, 0x10) == 0x7f10 && turnSteadily(0x7ff8, 0x8100, 0x10) == -0x7ff8);
    CHECK(turnSteadily(0, 8, 0x10) == 8);
}

void testRegister(const std::filesystem::path &) {
    UnitRegister r = started();
    CHECK(r.add(1, unitAt(100, 100, 11, kUs)) == 0 && r.add(1, unitAt(140, 100, 12, kThem)) == 1);
    CHECK(r.add(1, unitAt(300, 100, 13, kThem)) == 2 && r.add(1, unitAt(-10, 100, 14, kThem)) == -1);
    UnitRegister::Search s;
    s.place = {110, 0, 100};
    s.range = 60;
    CHECK(r.nearest(s) == 11 && r.all(s).size() == 2);
    s.anyTeam = false;
    s.whose = Whose::kEnemies;
    CHECK(r.nearest(s) == 12);
    s.range = 300;
    CHECK(r.all(s).size() == 2);
    s.least = 100;
    CHECK(r.nearest(s) == 13);
    s.least = 0;
    s.matches = [](uint32_t id) { return id == 13; };
    CHECK(r.nearest(s) == 13);
    r.setAlly(kThem, kUs, true);
    CHECK(r.isAlly(kThem, kUs) && !r.isAlly(kUs, kThem) && !r.nearest(s));
    CHECK(!r.isOpen({100, 0, 108}, 5) && r.isOpen({100, 0, 130}, 5));
    // The next frame's first clears them.
    CHECK(r.add(2, unitAt(500, 500, 15, kUs)) == 0 && r.units().size() == 1);
    // Starting it again clears them too, but leaves the sides.
    r.start({0, 0}, {1000, 1000}, 20, 20, 6, kUs, nullptr);
    CHECK(r.units().empty() && r.isAlly(kThem, kUs) && r.isAlly(kUs, kUs) && !r.isAlly(kUs, kThem));
}

void testSight(const std::filesystem::path &) {
    UnitRegister r = started();
    UnitRegister::Watcher w{.place = {500, 0, 500}, .team = kUs, .scan = 3};
    r.add(1, w);
    r.add(2, w);
    CHECK(r.isSensed({600, 0, 500}, kThem, kUs) && !r.isSensed({700, 0, 500}, kThem, kUs));
    CHECK(!r.isSensed({600, 0, 500}, kUs, kThem) && r.isSensed({900, 0, 900}, kUs, kUs));
    CHECK(r.known(10, 10) == 2 && r.known(0, 0) == 0);
    // Another's jammer hides what's round it, and what was seen stays known.
    r.add(3, w);
    r.add(3, UnitRegister::Watcher{.place = {600, 0, 500}, .team = kThem, .scan = 2, .jams = true});
    r.add(4, w);
    CHECK(!r.isSensed({600, 0, 500}, kThem, kUs) && r.known(12, 10) == 1);
}

void testRoutes(const std::filesystem::path &) {
    const PassabilityMap map = wall();
    const Routes routes(map);
    CHECK((routes.between(1, 3, kWeights) == std::vector<uint16_t>{4, 3}));
    CHECK((routes.between(2, 1, kWeights) == std::vector<uint16_t>{2}));
    CHECK(routes.isStraight({2, 2}, {8, 2}, kWeights) && !routes.isStraight({2, 2}, {18, 2}, kWeights));
    const std::optional<Cell> open = routes.nearestOpen({2, 2}, {10, 2}, kWeights);
    CHECK(open && *open == (Cell{9, 2}));
    const Routes::Path path = routes.path({9, 4}, {11, 4}, kWeights);
    CHECK((path.cells == std::vector<Cell>{{9, 4}, {9, 5}, {10, 6}, {11, 5}, {11, 4}}));
    CHECK((path.side == Cell{9, 5}));
    // Ends too far apart for one search.
    CHECK(routes.path({0, 0}, {60, 0}, kWeights).cells.empty());
}

/** A unit's words, as its script sets them going. */
struct Walker {
    std::array<uint32_t, 32> place{};
    std::array<uint32_t, 160> move{};

    explicit Walker(const Vec3 &at, uint32_t id = 1) {
        move[unit::kUnit] = id;
        for (size_t i = 0; i < at.size(); ++i)
            set(place[i], at[i]);
        for (size_t i = 0; i < kWeights.size(); ++i)
            set(move[unit::kWeights + i], kWeights[i]);
        set(move[unit::kSpeedStep], 0.5f);
        set(move[unit::kRadius], 5);
        set(move[unit::kAbove], 2);
        move[unit::kYawStep] = 0x800;
        move[unit::kOnGround] = move[unit::kAlwaysSeen] = 1;
    }
    static void set(uint32_t &word, float value) { word = std::bit_cast<uint32_t>(value); }
    float at(size_t axis) const { return std::bit_cast<float>(place[axis]); }
    void go(const Vec3 &to) {
        for (size_t i = 0; i < to.size(); ++i)
            set(move[unit::kGoal + i], to[i]);
    }
    /** A frame: what moves it, and the scripts' part, which is to face where it's next to be. */
    void frame(UnitMotion &motion, const UnitMotion::Ground &ground) {
        motion.frame(place.data(), move.data(), ground);
        const float dx = std::bit_cast<float>(move[unit::kTarget]) - at(0);
        const float dz = std::bit_cast<float>(move[unit::kTarget + 2]) - at(2);
        const bool there = maths::hypot(dx, dz) < 3;
        if (!there)
            move[unit::kWantedYaw] = uint32_t(angleOf(dx, dz));
        set(move[unit::kWantedSpeed], there ? 0.0f : 1.0f);
        for (int i = 0; i < ScriptMachine::kStepsAFrame; ++i)
            motion.step(place.data(), move.data(), ground);
    }
};

void testWalking(const std::filesystem::path &) {
    const PassabilityMap map = wall();
    HeightMap heights;
    heights.width = heights.depth = 2;
    heights.heights.assign(4, 0);
    heights.bounds.most = {1920, 100, 1920};
    const UnitMotion::Ground ground{&map, &heights};
    UnitRegister units;
    UnitMotion motion(units);
    Walker w({25, 0, 25});
    w.go({185, 0, 25});
    float furthest = 0;
    bool inWall = false;
    for (int i = 0; i < 400; ++i) {
        w.frame(motion, ground);
        furthest = std::max(furthest, w.at(2));
        inWall = inWall || (w.at(0) >= 100 && w.at(0) < 110 && w.at(2) < 60);
    }
    CHECK(furthest > 60 && !inWall && maths::hypot(w.at(0) - 185, w.at(2) - 25) < 5);
    CHECK(w.at(1) == 2 && !std::bit_cast<float>(w.move[unit::kSpeed]));
    // A place in the wall is as near as it gets.
    w.go({105, 0, 25});
    for (int i = 0; i < 100; ++i)
        w.frame(motion, ground);
    CHECK(w.at(0) > 110 && w.at(0) < 120);
    // Each has a way of its own, however many go at once.
    Walker back({185, 0, 25}, 2);
    w.go({25, 0, 25});
    back.go({25, 0, 105});
    for (int i = 0; i < 400; ++i) {
        w.frame(motion, ground);
        back.frame(motion, ground);
    }
    CHECK(maths::hypot(w.at(0) - 25, w.at(2) - 25) < 5 && maths::hypot(back.at(0) - 25, back.at(2) - 105) < 5);
}

void testBlocked(const std::filesystem::path &) {
    const PassabilityMap map = wall();
    UnitRegister units;
    UnitMotion motion(units);
    Walker w({98.5f, 0, 30});
    w.move[unit::kWantedYaw] = w.place[position::kYaw] = 0x3000; // towards the wall, and along it
    Walker::set(w.move[unit::kWantedSpeed], 1);
    Walker::set(w.move[unit::kBeyond + 2], 100);
    for (int i = 0; i < 10; ++i)
        motion.step(w.place.data(), w.move.data(), {&map, nullptr});
    CHECK(w.at(0) < 100 && w.at(2) > 32 && w.move[unit::kStopped] && w.move[unit::kBlocked]);
}

void testAvoiding(const std::filesystem::path &) {
    UnitRegister r = started();
    UnitRegister::Unit u = unitAt(500, 500, 1, kUs);
    u.speed = 1;
    r.add(1, u);
    UnitRegister::Unit other = unitAt(501, 512, 2, kUs);
    other.kind = 3;
    r.add(1, other);
    Avoiding a;
    r.avoid(0, a);
    CHECK(a.inWay && a.turn < 0);
    a = {};
    r.avoid(1, a); // it's behind this one
    CHECK(!a.inWay);
}

void testCommands(const std::filesystem::path &dir) {
    enum : uint32_t { kPlace, kFound, kNumber, kNear, kAt, kTurret, kAim, kLimited };
    constexpr uint32_t kUnits = 0x3b1;
    constexpr uint32_t kMotion = 0x3c8;
    const auto command = [](uint32_t library, uint32_t which, std::initializer_list<Words> values) {
        return MadeUpLine{library, join({{which}, join(values)})};
    };
    const auto angle = [](int32_t n) { return Words{kAngle << 16 | kValue, uint32_t(n), 0xffffffff}; };
    const Words place = structure(kPlace);
    const Words found = variable(kFound);
    MadeUpScript s;
    s.names = {{"Place", kStructure, kVector},  {"Found", kVariable, kObjectID}, {"Number", kVariable, kInt},
               {"Near", kStructure, kUnitList}, {"At", kVariable, kInt},         {"Angle", kVariable, kAngle},
               {"Aim", kVariable, kAngle},      {"Limited", kVariable, kBool}};
    s.variables = {{"Found", kObjectID, 0}, {"Number", kInt, 0},     {"At", kInt, 0},
                   {"Angle", kAngle, 0},    {"Aim", kAngle, 0x3000}, {"Limited", kBool, 0}};
    s.structures = {{"Place", kVector}, {"Near", kUnitList}};
    s.messages = {{{},
                   {"Begin",
                    {command(kUnits, 0xa,
                             {number(0), number(-100.0f), number(-100.0f), number(100.0f), number(100.0f), number(10),
                              number(10), number(2), number(0)}),
                     command(kUnits, 0xf,
                             {place, number(77), number(1), number(3.0f), number(2.0f), number(0.0f), angle(0),
                              angle(0), variable(kNumber)}),
                     // The nearest of its enemies. Whose is a word of its own.
                     {kUnits, join({{0x78}, place, number(50.0f), found, number(0), {uint32_t(Whose::kEnemies)}})}}}},
                  {{},
                   {"List",
                    {command(kUnitList, 0xa, {structure(kNear)}),
                     command(kUnitList, 0x14, {structure(kNear), number(5), place, number(4.0f), number(0)}),
                     command(kUnitList, 0x14, {structure(kNear), number(6), place, number(4.0f), number(0)}),
                     command(kUnitList, 0x64, {structure(kNear), found, place, number(1.0f), variable(kAt)}),
                     command(kUnitList, 0x6e, {structure(kNear), found, place, number(1.0f), variable(kAt)})}}},
                  // A turret that turns an eighth of a turn at most to a side.
                  {{},
                   {"Turn",
                    {command(kMotion, 0xf,
                             {variable(kTurret), variable(kAim), angle(0x1800), angle(0), angle(-0x2000), angle(0x2000),
                              variable(kLimited)})}}}};
    const GameFiles files;
    Landscapes landscapes(files);
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    UnitCommands commands(*w.machine, landscapes);
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Begin") && w.value(o, "Found", kObjectID) == 77 && w.value(o, "Number") == 0);
    CHECK(w.machine->call(o, "List") && w.value(o, "Found", kObjectID) == 6 && w.value(o, "At") == 1);
    CHECK(w.value(o, "Near", kUnitList, kStructure, 3) == 2);
    CHECK(w.machine->call(o, "Turn") && w.value(o, "Angle", kAngle) == 0x1800 && !w.value(o, "Limited", kBool));
    CHECK(w.machine->call(o, "Turn") && w.value(o, "Angle", kAngle) == 0x2000 && w.value(o, "Limited", kBool));
    CHECK(w.machine->unsupported().empty());
}

void testMarks(const std::filesystem::path &dir) {
    enum : uint32_t { kMarks, kKind, kIs };
    MadeUpScript s;
    s.flags = {{"Kind", {"None", "Tank", "Plane"}}};
    s.names = {{"Marks", kStructure, kTemplateFlags}, {"Kind", kTemplateFlag, 0}, {"Is", kVariable, kTemplateID}};
    s.variables = {{"Is", kTemplateID, 0}};
    s.structures = {{"Marks", kTemplateFlags}};
    s.references = {1};
    // Of the template a variable names, as bolts ask whether their shooter is one.
    s.messages = {
        {{},
         {"Mark",
          {{kTemplateFlags, join({{0x28}, structure(kMarks), variable(kIs), part(kTemplateFlag, kKind, 2)})}}}}};
    const GameFiles files;
    Landscapes landscapes(files);
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    UnitCommands commands(*w.machine, landscapes);
    const ScriptTemplate *is = w.templates.find("One");
    ScriptObject &o = w.machine->boot(*is);
    CHECK(w.machine->call(o, "Mark") && w.machine->unsupported().empty());
    const ScriptFlag kind = *is->flag("Kind");
    CHECK(w.value(o, "Marks", kTemplateFlags, kStructure, kind.word) == kind.mask);
    CHECK(w.value(o, "Marks", kTemplateFlags, kStructure, kind.word + 2) == 1u << kind.shift);
}

void testFormation(const std::filesystem::path &) {
    const PassabilityMap map = wall();
    UnitRegister units;
    UnitMotion motion(units);
    const Walker w({25, 0, 25});
    const auto place = [&](uint32_t n) {
        return motion.inFormation(w.move.data(), {25, 0, 25}, {25, 0, 105}, n, 5, map);
    };
    const auto isAt = [](const Vec3 &p, float x, float z) { return maths::hypot(p[0] - x, p[2] - z) < 0.01f; };
    CHECK(isAt(place(0), 25, 105) && isAt(place(1), 15, 105) && isAt(place(5), 35, 95));
    CHECK(isAt(place(10), 45, 105) && isAt(place(15), 25, 75));
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.units", {{"easing", testEasing},
                                                              {"register", testRegister},
                                                              {"sight", testSight},
                                                              {"routes", testRoutes},
                                                              {"walking", testWalking},
                                                              {"blocked", testBlocked},
                                                              {"avoiding", testAvoiding},
                                                              {"commands", testCommands},
                                                              {"marks", testMarks},
                                                              {"formation", testFormation}});
