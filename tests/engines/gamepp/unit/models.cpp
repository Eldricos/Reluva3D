// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The scripts' commands for models and for shapes of their own.
//
//   reluva-tests gamepp.unit.models

#include "engines/gamepp/commands/models.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/game_files.h"

#include "tests/engines/gamepp/scripts.h"
#include "tests/support/test.h"

#include <bit>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

constexpr uint32_t kInstance = 0x21f;
constexpr uint32_t kObject = 0x220;
constexpr uint32_t kShapes = 0x3ac;

MadeUpLine command(uint32_t library, uint32_t number, std::initializer_list<Words> parts) {
    return {library, join({{number}, join(parts)})};
}

/** An object that shows a triangle it draws itself, whose corners go up by one each time. */
MadeUpScript withShape() {
    MadeUpScript s;
    s.names = {{"Shown", kVariable, kInt},
               {"Object", kVariable, kInt},
               {"Height", kVariable, kFloat},
               {"Drawn", kVariable, kInt},
               {"Where", kStructure, kTransformation},
               {"Three", kVariable, kInt},
               {"Corners", kStructure, kVector},
               {"Lines", kVariable, kInt},
               {"Corner List", kEventFunction, 0},
               {"Line List", kEventFunction, 0},
               {"Each", kEventFunction, 0},
               {"Watches", kVariable, kInt},
               {"Seen", kVariable, kInt}};
    s.variables = {{"Shown", kInt, 0}, {"Object", kInt, 0}, {"Height", kFloat, 0}, {"Drawn", kInt, 0},
                   {"Three", kInt, 3}, {"Lines", kInt, 0},  {"Watches", kInt, 0},  {"Seen", kInt, 0}};
    s.structures = {{"Where", kTransformation}, {"Corners", kVector}};
    s.messages = {{{},
                   {"Go",
                    {command(kObject, 0x5000f, {variable(1), number(1), number(0)}),
                     command(kObject, 0x140005, {variable(1), {8}}), command(kObject, 0x14000a, {variable(1), {9}}),
                     command(kInstance, 0xa, {variable(0), number(1), number(2), structure(4), variable(1)})}}},
                  // One with no corners, only there to be told of each picture.
                  {{},
                   {"Watch",
                    {command(kObject, 0x5000f, {variable(11), number(1), number(0)}),
                     command(kObject, 0x140000, {variable(11), {10}}),
                     command(kInstance, 0xa, {variable(0), number(1), number(2), structure(4), variable(11)})}}}};
    s.events = {{12, {"Each", {setInt(variable(12), 0x32, number(1))}}},
                {13,
                 {"Corner List",
                  {command(kShapes, 0xf000a, {number(3)}), command(kShapes, 0xf000f, {number(1), structure(6)}),
                   setInt(variable(3), 0x32, number(1))}}},
                {14, {"Line List", {command(kShapes, 0xf0028, {number(1), variable(7)})}}}};
    return s;
}

void testShapes(const std::filesystem::path &dir) {
    const GameFiles files;
    Scene scene(files);
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), withShape()}});
    ModelCommands commands(*w.machine, scene);
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Go") && w.machine->unsupported().empty());
    Scene::Instance *shown = scene.instance(w.value(o, "Shown"));
    CHECK(shown && shown->shown && shown->stage == 2);
    commands.drawShapes();
    commands.drawShapes();
    // Its corners and lines are its events'; a list longer than what's there ends with the object's own words.
    Scene::Object *object = scene.object(shown->object);
    CHECK(object && object->parts.size() == 1 && w.value(o, "Drawn") == 2);
    CHECK(!object->corners[0].places.empty() && object->corners[0].places.size() <= 3);
    CHECK(object->lines[0].sprites.size() == 1);
    // One not shown isn't drawn.
    shown->shown = false;
    commands.drawShapes();
    CHECK(w.value(o, "Drawn") == 2);
    CHECK(w.machine->call(o, "Watch") && w.value(o, "Seen") == 0);
    commands.drawShapes();
    // Its event doesn't say there's anything to draw, so what was there goes.
    Scene::Object *watched = scene.object(w.value(o, "Watches"));
    CHECK(watched && watched->lines.size() == 1);
    watched->lines[0].sprites = {{}};
    commands.drawShapes();
    CHECK(watched->lines[0].sprites.empty());
    CHECK(w.value(o, "Seen") == 2 && w.value(o, "Drawn") == 2);
}

void testMotions(const std::filesystem::path &dir) {
    MadeUpScript s;
    s.names = {{"One", kVariable, kInt}, {"Two", kVariable, kInt}};
    s.variables = {{"One", kInt, 0}, {"Two", kInt, 0}};
    constexpr uint32_t kMotion = 0x222;
    s.messages = {{{},
                   {"Go",
                    {command(kMotion, 0x5000a, {variable(0)}), command(kMotion, 0x5000a, {variable(1)}),
                     command(kMotion, 0x14000a, {variable(0), number(2.0f), number(3.0f)}),
                     command(kMotion, 0xf0041, {variable(1), variable(0)}), command(kMotion, 0xa000a, {variable(1)}),
                     command(kMotion, 0x140000, {variable(1), number(0.25f)})}}}};
    const GameFiles files;
    Scene scene(files);
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    const ModelCommands commands(*w.machine, scene);
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Go") && w.machine->unsupported().empty());
    const Scene::Motion *m = scene.motion(w.value(o, "Two"));
    CHECK(m && m->kind == Scene::Motion::Kind::kBlend && m->much == 0.25f);
    CHECK(m->of[1].faster == 2 && m->of[1].later == 3 && m->of[0].faster == 1);
}

void testBox(const std::filesystem::path &dir) {
    const auto text = [](const Bytes &b) { return std::string(b.begin(), b.end()); };
    makeForceCommander(dir);
    const std::vector<uint8_t> main = makeRpk(
        {{"One/body.3dm", std::string("\7\0\0\0", 4)}, {"Subsystems/RE3D/Models/7_body.rto", text(makeModel())}});
    writeMadeUp(dir, {{kMainArchive, std::string(main.begin(), main.end())}});
    GameFiles files;
    CHECK(!files.open(dir));
    Scene scene(files);
    constexpr uint32_t kModelFile = 0x30c;
    MadeUpScript s;
    s.names = {{"Body", kResource, kModelFile}, {"Larger", kStructure, kVector}, {"Box", kStructure, kTransformation}};
    s.structures = {{"Larger", kVector}, {"Box", kTransformation}};
    s.resources = {{"Body", kModelFile, "body.rto"}};
    s.messages = {{{}, {"Go", {command(kModelFile, 0x34, {part(kResource, 0), structure(1), structure(2)})}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    const ModelCommands commands(*w.machine, scene);
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    const ScriptSlot *larger = o.is->slot(kStructure, kVector, "Larger");
    CHECK(larger != nullptr);
    o.data[larger->offset] = std::bit_cast<uint32_t>(1.5f);
    const auto at = [&](uint32_t word) {
        return std::bit_cast<float>(w.value(o, "Box", kTransformation, kStructure, word));
    };
    CHECK(w.machine->call(o, "Go") && w.machine->unsupported().empty());
    // Two triangles, 1 across and from 1 up to 3; what it's made larger by stays as it was.
    CHECK(at(0) == 1.5f && at(1) == 1 && at(2) == 0 && at(3) == -0.5f && at(4) == 1);
    CHECK(o.data[larger->offset] == std::bit_cast<uint32_t>(1.5f));
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.models",
                                        {{"shapes", testShapes}, {"motions", testMotions}, {"box", testBox}});
