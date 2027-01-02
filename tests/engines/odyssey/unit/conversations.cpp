// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Conversations: DLG files read (docs/engines/odyssey/games/kotor/formats/
// dlg.md), and played in the world (systems/conversations.md).

#include "engines/odyssey/formats/dlg.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/jrl.h"
#include "engines/odyssey/formats/lip.h"
#include "engines/odyssey/formats/nwscript.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/game/area_play.h"
#include "engines/odyssey/render/scene.h"
#include "engines/odyssey/world/objects.h"
#include "engines/odyssey/world/world.h"

#include "tests/engines/odyssey/code.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>

using namespace reluva;
using namespace reluva::odyssey;
using namespace reluva::odyssey::testing;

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

// The routines the world's scripts call, by these numbers.
const char *const kRoutines = "void SetGlobalNumber(string sIdentifier, int nValue);\n"                         // 0
                              "object GetPCSpeaker();\n"                                                        // 1
                              "int GetIsInConversation(object oObject);\n"                                      // 2
                              "void ActionStartConversation(object oObjectToConverse, string sDialogResRef);\n" // 3
                              "object GetFirstPC();\n"                                                          // 4
                              "void ActionPauseConversation();\n"                                               // 5
                              "void ActionResumeConversation();\n";                                             // 6

Code setG(int value) {
    Code c;
    constInt(c, value);
    constString(c, "G");
    action(c, 0, 2);
    return c.op(NCSOp::kReturn, 0);
}

// A start, link or line in four turns: one that's false, one that sets G
// to each number, one that's true if the one spoken to is in it, and the
// owner queuing the conversation with the player.
std::map<std::string, Code> worldScripts() {
    std::map<std::string, Code> out;
    constInt(out["no"], 0).op(NCSOp::kReturn, 0);
    out["say"] = setG(5);
    out["pick"] = setG(7);
    out["end"] = setG(9);
    out["abort"] = setG(11);
    action(out["speaking"], 1, 0);
    action(out["speaking"], 2, 1).op(NCSOp::kReturn, 0);
    constString(out["talk"], "talk");
    action(out["talk"], 4, 0);
    action(out["talk"], 3, 2).op(NCSOp::kReturn, 0);
    action(out["hold"], 5, 0);
    action(out["hold"], 6, 0).op(NCSOp::kReturn, 0);
    return out;
}

// Two starts, the first refused; entry 0 offers replies 0 and 2, reply 1
// refused; reply 0 leads on to entry 2, entry 1 refused; entry 2 and reply
// 2 end it.
GFF talkTree() {
    GFF gff("DLG ");
    GFFStruct &root = gff.root();
    root.addResRef("EndConversation", "end");
    root.addResRef("EndConverAbort", "abort");
    std::vector<GFFStruct> &entries = root.addList("EntryList");
    GFFStruct &first = addNode(entries, 10, 0, "say");
    first.addString("Quest", "Escape");
    first.addDword("QuestEntry", 10);
    std::vector<GFFStruct> &played = first.addList("AnimList");
    for (const auto &[who, number] : {std::pair{"OWNER", 10040}, std::pair{"player", 10042}, std::pair{"nobody", 10040},
                                      std::pair{"OWNER", 1200}}) {
        GFFStruct &a = played.emplace_back(0);
        a.addString("Participant", who);
        a.addWord("Animation", uint16_t(number));
    }
    std::vector<GFFStruct> &offered = first.addList("RepliesList");
    addLink(offered, 0, "speaking");
    addLink(offered, 1, "no");
    addLink(offered, 2, "");
    addNode(entries, 11, 0).addList("RepliesList");
    addNode(entries, 12, 0).addList("RepliesList");
    std::vector<GFFStruct> &replies = root.addList("ReplyList");
    std::vector<GFFStruct> &next = addNode(replies, 20, 0, "pick").addList("EntriesList");
    addLink(next, 1, "no");
    addLink(next, 2, "");
    addNode(replies, 21, 0).addList("EntriesList");
    addNode(replies, 22, 0).addList("EntriesList");
    std::vector<GFFStruct> &starts = root.addList("StartingList");
    addLink(starts, 1, "no");
    addLink(starts, 0, "");
    return gff;
}

// A conversation queued by its owner, its lines and replies as their
// scripts let through, a reply given, and its end; then one broken off.
void testWorld() {
    NWScript routines;
    CHECK(!routines.parse(kRoutines));
    std::map<std::string, std::shared_ptr<const NCSScript>> scripts;
    for (const auto &[name, code] : worldScripts()) {
        auto script = std::make_shared<NCSScript>();
        CHECK(!script->parse(code.script()));
        scripts[name] = script;
    }
    World world(routines, [&](const std::string &resref) -> std::shared_ptr<const NCSScript> {
        const auto it = scripts.find(resref);
        return it == scripts.end() ? nullptr : it->second;
    });
    TwoDA globals;
    const std::string_view table = "2DA V2.0\n\nname type\n0 G Number\n";
    CHECK(!globals.parse(std::vector<uint8_t>(table.begin(), table.end())));
    world.setGlobals(globals);

    GFF utc("UTC ");
    utc.root().addString("Tag", "trask");
    const GFF talk = talkTree();
    const auto read = [&](const std::string &resref, uint16_t type, GFF &out) {
        if (type == resourceTypeOf("utc"))
            out = utc;
        else if (type == resourceTypeOf("dlg") && resref == "talk")
            out = talk;
        else
            return false;
        return true;
    };
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    GFF git("GIT ");
    git.root().addList("Creature List").emplace_back(4).addResRef("TemplateResRef", "c");
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), git, read));
    world.setBlueprints(read);
    world.load(objects);
    const ObjectId player = world.addPlayer({0, 0, 0}, {1, 0, 0});
    world.start();
    const WorldObject *trask = objects.findTag("trask");
    const ObjectId owner = trask ? trask->id : kInvalidObject;

    world.takeAnimations();
    CHECK(world.runScript("talk", owner));
    CHECK(!world.conversation());
    world.advance(0.1f);
    const Conversation *c = world.conversation();
    CHECK(c && c->resref == "talk" && c->owner == owner && c->with == player);
    CHECK(c && c->entry == 0 && c->speaker == owner && c->listener == player);
    CHECK(c && c->replies == std::vector<size_t>({0, 2}));
    CHECK(world.global("G") == 5);
    CHECK(world.journalState("escape") == 10);
    // The line's tlkforce for its owner and tlksad for the player; one for no
    // one, and a number no script's reaches, passed over.
    const auto animations = world.takeAnimations();
    CHECK(animations.size() == 2);
    CHECK(animations.size() == 2 && animations[0].object == owner && animations[0].number == 7);
    CHECK(animations.size() == 2 && animations[1].object == player && animations[1].number == 9);
    CHECK(!world.startConversation(owner, player, "talk"));

    // The owner's pause holds it until the resume's turn, a tick later.
    CHECK(world.runScript("hold", owner));
    world.advance(0.01f);
    CHECK(c && c->paused);
    world.advance(0.1f);
    CHECK(c && !c->paused);

    const uint64_t first = c ? c->lines : 0;
    world.chooseReply(0);
    c = world.conversation();
    CHECK(world.global("G") == 7);
    CHECK(c && c->entry == 2 && c->replies.empty() && c->lines > first);
    world.chooseReply(0);
    CHECK(!world.conversation());
    CHECK(world.global("G") == 9);

    CHECK(world.startConversation(owner, player, "talk"));
    world.endConversation(true);
    CHECK(!world.conversation());
    CHECK(world.global("G") == 11);
    CHECK(!world.startConversation(owner, player, "missing"));
    CHECK(!world.conversation());
}

// A journal of one quest with two entries, the second its end; a quest's
// state raised, not lowered unless asked, and taken out.
void testJournal() {
    GFF jrl("JRL ");
    GFFStruct &q = jrl.root().addList("Categories").emplace_back(0);
    q.addString("Tag", "end_attack");
    q.addDword("Priority", 2);
    q.addInt("PlanetID", 0);
    std::vector<GFFStruct> &entries = q.addList("EntryList");
    for (const auto &[id, end] : {std::pair{10u, 0}, std::pair{20u, 1}}) {
        GFFStruct &e = entries.emplace_back(0);
        e.addDword("ID", id);
        e.addWord("End", uint16_t(end));
        e.addFloat("XP_Percentage", 0.5f);
    }
    Journal journal;
    CHECK(!journal.read(jrl));
    const JournalQuest *quest = journal.find("END_Attack");
    CHECK(quest && quest->priority == 2 && quest->planetID == 0 && quest->plotIndex == -1);
    CHECK(quest && quest->entries.size() == 2 && quest->entry(20) && quest->entry(20)->end && !quest->entry(10)->end);
    CHECK(quest && !quest->entry(30) && !journal.find("other"));
    CHECK(journal.read(GFF("DLG ")) && journal.quests().empty());

    NWScript routines;
    World world(routines, [](const std::string &) { return std::shared_ptr<const NCSScript>(); });
    CHECK(world.journalState("end_attack") == 0);
    CHECK(world.setJournalState("End_Attack", 20) && world.journalState("end_attack") == 20);
    CHECK(!world.setJournalState("end_attack", 10) && world.journalState("end_attack") == 20);
    CHECK(!world.setJournalState("end_attack", 20));
    CHECK(world.setJournalState("end_attack", 10, true) && world.journalState("end_attack") == 10);
    CHECK(world.journal().size() == 1 && world.journal().count("end_attack") == 1);
    CHECK(world.setJournalState("Second", 5));
    CHECK(world.journalOrder() == std::vector<std::string>({"end_attack", "second"}));
    world.removeJournalState("END_ATTACK");
    CHECK(world.journalState("end_attack") == 0 && world.journal().size() == 1);
    CHECK(world.journalOrder() == std::vector<std::string>({"second"}));
}

// A LIP of four keys, two at one time; the mouth between them, and silent
// outside; a bad signature, a short file and a shape past 15 refused.
void testLips() {
    std::vector<uint8_t> lip{'L', 'I', 'P', ' ', 'V', '1', '.', '0'};
    auto add = [&lip](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            lip.push_back(uint8_t(v >> (8 * i)));
    };
    auto addFloat = [&add](float f) {
        uint32_t bits = 0;
        std::memcpy(&bits, &f, 4);
        add(bits);
    };
    addFloat(1);
    add(4);
    for (const auto &[time, shape] : {std::pair{0.0f, 0}, std::pair{0.5f, 2}, std::pair{0.5f, 4}, std::pair{1.0f, 0}}) {
        addFloat(time);
        lip.push_back(uint8_t(shape));
    }
    LipSync lips;
    CHECK(!lips.read(lip.data(), lip.size()));
    CHECK(lips.length() == 1 && lips.keys().size() == 4);
    const LipSync::Mouth early = lips.at(0.25f);
    CHECK(early.from == 0 && early.to == 2 && std::fabs(early.blend - 0.5f) < 1e-6f);
    const LipSync::Mouth late = lips.at(0.75f);
    CHECK(late.from == 4 && late.to == 0 && std::fabs(late.blend - 0.5f) < 1e-6f);
    CHECK(lips.at(-1).from == 0 && lips.at(-1).to == 0 && lips.at(1).to == 0);

    CHECK(lips.read(lip.data(), lip.size() - 1) && lips.keys().empty());
    std::vector<uint8_t> bad = lip;
    bad[20] = 16;
    CHECK(lips.read(bad.data(), bad.size()));
    bad = lip;
    bad[5] = '2';
    CHECK(lips.read(bad.data(), bad.size()));
}

// The Endar Spire's camera 17, which frames Trask's first line.
void testCameras() {
    GFF git("GIT ");
    GFFStruct &c = git.root().addList("CameraList").emplace_back(14);
    c.addInt("CameraID", 17);
    c.addFloat3("Position", {13.37f, 16.77f, -1.27f});
    c.addFloat("Pitch", 89.2f);
    c.addFloat4("Orientation", {0.893371403f, 0, 0, -0.449319005f});
    c.addFloat("Height", 1.5f);
    c.addFloat("FieldOfView", 55);
    const std::vector<PlacedCamera> cameras = readPlacedCameras(git.root());
    CHECK(cameras.size() == 1);
    if (cameras.empty())
        return;
    // Turned 53.4 degrees clockwise from north, past the module's entry to
    // Trask's door, nearly level.
    CHECK(cameras[0].id == 17 && std::abs(cameras[0].yaw - 0.6388f) < 0.001f && cameras[0].viewAngle == 55);
    const CameraPlace v = placedView(cameras[0]);
    CHECK(std::abs(v.eye[2] - 0.23f) < 0.001f);
    CHECK(std::abs(v.forward[0] - 0.8027f) < 0.001f && std::abs(v.forward[1] - 0.5962f) < 0.001f &&
          std::abs(v.forward[2] + 0.0140f) < 0.001f);
}

bool near(const reluva::gfx::Vec3 &v, float x, float y, float z) {
    return std::abs(v[0] - x) < 0.001f && std::abs(v[1] - y) < 0.001f && std::abs(v[2] - z) < 0.001f;
}

// A speaker at the origin and the listener 2 m east of them, both with
// their camera hooks 1.7 m up.
void testShots() {
    const reluva::gfx::Vec3 speaker{0, 0, 1.7f};
    const reluva::gfx::Vec3 listener{2, 0, 1.7f};
    const reluva::gfx::Vec3 eye{5, 5, 2};
    // The face: 0.2 m before it and 4 cm down, from 0.5 m off, 30 degrees
    // clockwise from the listener.
    CameraPlace s = dialogShot(1, speaker, listener, eye, 0, 0, 0);
    CHECK(near(s.eye, 0.6330f, -0.25f, 1.66f) && near(s.forward, -0.8660f, 0.5f, 0));
    // Bow's pull back stands 1.5 m further off and looks 0.3 m lower.
    s = dialogShot(1, speaker, listener, eye, 0, 0, 1.5f);
    CHECK(near(s.eye, 1.9321f, -1, 1.66f));
    // Over the listener's shoulder, at a point 30% of the way to the speaker.
    s = dialogShot(2, speaker, listener, eye, 0, 0, 0);
    CHECK(near(s.eye, 2.9153f, -0.8749f, 1.6575f));
    // From the side of both, at the middle of them.
    s = dialogShot(3, speaker, listener, eye, 0, 0, 0);
    CHECK(near(s.eye, 1, -3, 1.9f) && near(s.forward, 0, 0.9806f, -0.1961f));
    // 4 stays where it is, raised by CamHeightOffset, and turns to the speaker.
    s = dialogShot(4, speaker, listener, eye, 0.5f, 0, 0);
    CHECK(near(s.eye, 5, 5, 2.5f) && near(s.forward, -0.7026f, -0.7026f, -0.1124f));
}

// Trask's first conversation, as the recording of the game shot it:
// its hash starts the walk at 9, forwards, by 1. The first line takes 2,
// the player's replies walk on too, and a line's own angle is kept.
void testShotWalk() {
    ShotWalk walk("END_TRASK01");
    const uint32_t seen[] = {walk.next(0), walk.next(0), walk.next(0), walk.next(0),
                             walk.next(1), walk.next(0), walk.next(0), walk.next(0)};
    const uint32_t shot[] = {2, 1, 2, 1, 1, 2, 3, 1};
    CHECK(std::equal(std::begin(seen), std::end(seen), std::begin(shot)));
    // "a" starts at 4 and walks back by 5: past the first place it goes on
    // from the last, 18, then 13.
    ShotWalk back("a");
    CHECK(back.next(0) == 2 && back.next(0) == 1 && back.next(0) == 3);
}

// With Subtitles off, only a line whose voice isn't heard keeps its words.
void testSubtitles() {
    CHECK(subtitle("Get up!", true, true) == "Get up!" && subtitle("Get up!", true, false) == "Get up!");
    CHECK(subtitle("Get up!", false, true).empty() && subtitle("Get up!", false, false) == "Get up!");
}

// A head's turn keeps where it stands and takes what's before it round:
// a quarter turn left takes ahead to the left, and one up takes it up.
void testHeadTurn() {
    const auto moved = [](const gfx::Mat4 &m, const gfx::Vec3 &v) {
        return gfx::Vec3{m[0] * v[0] + m[4] * v[1] + m[8] * v[2] + m[12],
                         m[1] * v[0] + m[5] * v[1] + m[9] * v[2] + m[13],
                         m[2] * v[0] + m[6] * v[1] + m[10] * v[2] + m[14]};
    };
    const auto near = [](const gfx::Vec3 &a, const gfx::Vec3 &b) {
        return std::abs(a[0] - b[0]) < 1e-5f && std::abs(a[1] - b[1]) < 1e-5f && std::abs(a[2] - b[2]) < 1e-5f;
    };
    const float quarter = 3.14159265f / 2;
    const gfx::Mat4 left = turnedAbout({1, 0, 1.5f}, quarter, 0);
    CHECK(near(moved(left, {1, 0, 1.5f}), {1, 0, 1.5f}));
    CHECK(near(moved(left, {1, 1, 1.5f}), {0, 0, 1.5f}));
    const gfx::Mat4 up = turnedAbout({0, 0, 1.5f}, 0, quarter);
    CHECK(near(moved(up, {0, 1, 1.5f}), {0, 0, 2.5f}));
    // Pitched first, then yawed: up stays up whatever the yaw.
    const gfx::Mat4 both = turnedAbout({0, 0, 0}, quarter, quarter);
    CHECK(near(moved(both, {0, 1, 0}), {0, 0, 1}));
    CHECK(near(moved(both, {1, 0, 0}), {0, 1, 0}));
}

} // namespace

static const reluva::test::Suite kSuite("odyssey.unit.conversations",
                                        {
                                            {"read", [](const std::filesystem::path &) { testRead(); }},
                                            {"rejects", [](const std::filesystem::path &) { testRejects(); }},
                                            {"world", [](const std::filesystem::path &) { testWorld(); }},
                                            {"cameras", [](const std::filesystem::path &) { testCameras(); }},
                                            {"journal", [](const std::filesystem::path &) { testJournal(); }},
                                            {"lips", [](const std::filesystem::path &) { testLips(); }},
                                            {"shots", [](const std::filesystem::path &) { testShots(); }},
                                            {"walk", [](const std::filesystem::path &) { testShotWalk(); }},
                                            {"subtitles", [](const std::filesystem::path &) { testSubtitles(); }},
                                            {"heads", [](const std::filesystem::path &) { testHeadTurn(); }},
                                        });
