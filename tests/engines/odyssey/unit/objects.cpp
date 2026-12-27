// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: a module's objects from an IFO, ARE and GIT built
// here, as docs/engines/odyssey/games/kotor/systems/objects.md says the
// game's are.

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/world/objects.h"

#include "tests/support/test.h"

#include <map>
#include <string>
#include <utility>

using namespace reluva;
using namespace reluva::odyssey;

namespace {

void testObjects() {
    GFF ifo("IFO ");
    ifo.root().addString("Mod_Tag", "mod");
    ifo.root().addResRef("Mod_OnModLoad", "k_load");
    ifo.root().addResRef("Mod_OnHeartbeat", "");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "m01aa");
    GFF are("ARE ");
    are.root().addString("Tag", "the_area");
    are.root().addResRef("OnEnter", "k_enter");

    // The lists out of the program's order, to see it read in its own.
    GFF git("GIT ");
    GFFStruct &door = git.root().addList("Door List").emplace_back(8);
    door.addResRef("TemplateResRef", "door1");
    door.addString("Tag", "door_from_git");
    door.addString("LinkedTo", "wp_out");
    door.addFloat("X", 1);
    door.addFloat("Y", 2);
    door.addFloat("Z", 3);
    door.addFloat("Bearing", 1.5f);
    std::vector<GFFStruct> &creatures = git.root().addList("Creature List");
    for (const char *t : {"c1", "nothing", "c1"}) {
        GFFStruct &c = creatures.emplace_back(4);
        c.addResRef("TemplateResRef", t);
        c.addFloat("XPosition", 4);
        c.addFloat("XOrientation", -1);
    }
    GFFStruct &trigger = git.root().addList("TriggerList").emplace_back(1);
    trigger.addResRef("TemplateResRef", "t1");
    trigger.addResRef("ScriptOnEnter", ""); // clears the blueprint's
    std::vector<GFFStruct> &points = trigger.addList("Geometry");
    for (int i = 0; i < 3; ++i)
        points.emplace_back(3).addFloat("PointX", float(i));
    GFFStruct &store = git.root().addList("StoreList").emplace_back(0);
    store.addResRef("ResRef", "shop");

    std::map<std::pair<std::string, uint16_t>, GFF> blueprints;
    GFF &utc = blueprints[{"c1", resourceTypeOf("utc")}];
    utc.root().addString("Tag", "carth");
    utc.root().addResRef("ScriptSpawn", "k_spawn");
    utc.root().addResRef("ScriptDeath", "");
    utc.root().addResRef("Conversation", "carth_dlg");
    GFF &utd = blueprints[{"door1", resourceTypeOf("utd")}];
    utd.root().addString("Tag", "door_from_blueprint");
    utd.root().addResRef("OnOpen", "k_open");
    GFF &utt = blueprints[{"t1", resourceTypeOf("utt")}];
    utt.root().addString("Tag", "trig");
    utt.root().addResRef("ScriptOnEnter", "k_trig");
    utt.root().addResRef("ScriptHeartbeat", "k_beat");
    blueprints[{"shop", resourceTypeOf("utm")}].root().addString("Tag", "store");

    ModuleObjects objects;
    CHECK(!objects.load(ifo, are, git, [&](const std::string &resref, uint16_t type, GFF &out) {
        auto it = blueprints.find({resref, type});
        if (it == blueprints.end())
            return false;
        out = it->second;
        return true;
    }));
    const std::vector<WorldObject> &o = objects.objects();
    CHECK(o.size() == 7);
    CHECK(objects.areaName() == "m01aa");
    CHECK(objects.module().id == 1 && objects.module().tag == "mod");
    CHECK(objects.module().scripts.size() == 1 && objects.module().script("Mod_OnModLoad") == "k_load");
    CHECK(objects.area().id == 2 && objects.area().tag == "the_area" && objects.area().script("OnEnter") == "k_enter");

    // Creatures, then doors, triggers and stores; the one with no
    // blueprint left out.
    CHECK(o[2].kind == ObjectKind::kCreature && o[3].kind == ObjectKind::kCreature);
    CHECK(o[2].id == 3 && o[3].id == 4 && o[4].id == 5);
    CHECK(o[2].tag == "carth" && o[2].conversation == "carth_dlg" && o[2].script("ScriptSpawn") == "k_spawn");
    CHECK(o[2].scripts.size() == 1 && o[2].position[0] == 4 && o[2].orientation[0] == -1);
    CHECK(objects.problems().size() == 1 && objects.problems()[0] == "creature nothing: no blueprint");

    CHECK(o[4].kind == ObjectKind::kDoor && o[4].tag == "door_from_git" && o[4].linkedTo == "wp_out");
    CHECK(o[4].script("OnOpen") == "k_open" && o[4].bearing == 1.5f && o[4].position[2] == 3);
    CHECK(o[5].kind == ObjectKind::kTrigger && o[5].script("ScriptOnEnter").empty());
    CHECK(o[5].script("ScriptHeartbeat") == "k_beat" && o[5].geometry.size() == 3 && o[5].geometry[2][0] == 2);
    CHECK(o[6].kind == ObjectKind::kStore && o[6].tag == "store" && o[6].blueprint == "shop");

    CHECK(objects.find(5) == &o[4] && !objects.find(0) && !objects.find(8));
    CHECK(objects.findTag("CARTH") == &o[2] && !objects.findTag("nobody"));

    GFF noArea("IFO ");
    CHECK(objects.load(noArea, are, git, {}).message == "module.ifo names no area");
}

} // namespace

static const reluva::test::Suite kSuite("odyssey.unit.objects",
                                        {
                                            {"objects", [](const std::filesystem::path &) { testObjects(); }},
                                        });
