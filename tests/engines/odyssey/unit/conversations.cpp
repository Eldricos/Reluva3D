// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Conversations: DLG files read (docs/engines/odyssey/games/kotor/formats/
// dlg.md).

#include "engines/odyssey/formats/dlg.h"
#include "engines/odyssey/formats/gff.h"

#include "tests/support/test.h"

#include <filesystem>

using namespace reluva;
using namespace reluva::odyssey;

namespace {

void addLink(std::vector<GFFStruct> &list, uint32_t index, const char *active, bool child = false) {
    GFFStruct &l = list.emplace_back();
    l.addDword("Index", index);
    l.addResRef("Active", active);
    l.addByte("IsChild", child);
    if (child)
        l.addString("LinkComment", "back to the start");
}

GFFStruct &addNode(std::vector<GFFStruct> &list, uint32_t strref, uint32_t cameraAngle, const char *script = "") {
    GFFStruct &n = list.emplace_back();
    GFFLocString text;
    text.strRef = strref;
    n.addLocString("Text", text);
    n.addResRef("Script", script);
    n.addDword("Delay", 0xffffffff);
    n.addDword("CameraAngle", cameraAngle);
    n.addInt("CameraID", 7);
    n.addInt("PlotIndex", -1);
    n.addFloat("PlotXPPercentage", 1);
    return n;
}

// Two entries and a reply between them, and a second start.
GFF dialogTree() {
    GFF gff("DLG ");
    GFFStruct &root = gff.root();
    root.addResRef("EndConversation", "k_end");
    root.addResRef("EndConverAbort", "k_abort");
    root.addByte("Skippable", 1);
    root.addInt("ConversationType", 1);
    root.addResRef("CameraModel", "");

    std::vector<GFFStruct> &entries = root.addList("EntryList");
    GFFStruct &first = addNode(entries, 100, 6);
    first.addString("Speaker", "trask");
    first.addResRef("VO_ResRef", "m01aa_c01001_");
    first.addFloat("CamFieldOfView", 0);
    first.addString("Quest", "end_escape");
    first.addDword("QuestEntry", 10);
    GFFStruct &anim = first.addList("AnimList").emplace_back();
    anim.addString("Participant", "trask");
    anim.addWord("Animation", 10040);
    std::vector<GFFStruct> &firstReplies = first.addList("RepliesList");
    addLink(firstReplies, 0, "");
    addLink(firstReplies, 1, "k_con_hasitem");
    GFFStruct &second = addNode(entries, 101, 4);
    second.addFloat("CamFieldOfView", 42.5f);
    second.addList("RepliesList");

    std::vector<GFFStruct> &replies = root.addList("ReplyList");
    GFFStruct &reply = addNode(replies, 200, 0, "k_act_give");
    addLink(reply.addList("EntriesList"), 1, "");
    GFFStruct &back = addNode(replies, 201, 0);
    addLink(back.addList("EntriesList"), 0, "", true);

    std::vector<GFFStruct> &starts = root.addList("StartingList");
    addLink(starts, 1, "k_con_talked");
    addLink(starts, 0, "");
    return gff;
}

void testRead() {
    Dialog d;
    CHECK(!d.read(dialogTree()));
    CHECK(d.endScript() == "k_end");
    CHECK(d.abortScript() == "k_abort");
    CHECK(d.skippable());
    CHECK(d.conversationType() == 1);
    CHECK(d.entries().size() == 2);
    CHECK(d.replies().size() == 2);

    CHECK(d.starts().size() == 2);
    CHECK(d.starts()[0].index == 1);
    CHECK(d.starts()[0].active == "k_con_talked");
    CHECK(d.starts()[1].active.empty());

    const DialogNode &first = d.entries()[0];
    CHECK(first.speaker == "trask");
    CHECK(first.listener.empty());
    CHECK(first.text.strRef == 100);
    CHECK(first.voice == "m01aa_c01001_");
    CHECK(first.delay == 0xffffffff);
    CHECK(first.quest == "end_escape");
    CHECK(first.questEntry == 10);
    CHECK(first.plotIndex == -1);
    // A field of view of 0 is the camera's own; the number is kept at angle 6.
    CHECK(first.camFieldOfView == -1);
    CHECK(first.cameraID == 7);
    CHECK(first.animations.size() == 1);
    CHECK(first.animations[0].participant == "trask");
    CHECK(first.animations[0].animation == 10040);
    CHECK(first.links.size() == 2);
    CHECK(first.links[1].index == 1);
    CHECK(first.links[1].active == "k_con_hasitem");

    const DialogNode &second = d.entries()[1];
    CHECK(second.camFieldOfView == 42.5f);
    CHECK(second.cameraID == -1);
    CHECK(second.links.empty());
    // Fields the file leaves out are what the program reads them as.
    CHECK(second.camVidEffect == -1);
    CHECK(second.questEntry == 0);

    CHECK(d.replies()[0].script == "k_act_give");
    CHECK(d.replies()[0].links[0].index == 1);
    CHECK(d.replies()[1].links[0].isChild);
    CHECK(d.replies()[1].links[0].comment == "back to the start");
    CHECK(!d.replies()[0].links[0].isChild);
}

void testRejects() {
    Dialog d;
    CHECK(d.read(GFF("UTC ")).message == "not a DLG file but UTC ");

    GFF pastEnd("DLG ");
    addNode(pastEnd.root().addList("EntryList"), 100, 0).addList("RepliesList");
    addLink(pastEnd.root().addList("StartingList"), 1, "");
    CHECK(d.read(pastEnd).message == "a start leads to 1 of 1");

    GFF badReply("DLG ");
    addLink(addNode(badReply.root().addList("ReplyList"), 300, 0).addList("EntriesList"), 5, "");
    CHECK(d.read(badReply).message == "reply 0 leads to 5 of 0");
    CHECK(d.replies().empty());
}

} // namespace

static const reluva::test::Suite kSuite("odyssey.unit.conversations",
                                        {
                                            {"read", [](const std::filesystem::path &) { testRead(); }},
                                            {"rejects", [](const std::filesystem::path &) { testRejects(); }},
                                        });
