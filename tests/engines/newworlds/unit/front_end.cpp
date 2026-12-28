// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: the campaign, the front end, briefings and star systems.
//
//   reluva-tests newworlds.unit.front_end

#include "engines/newworlds/game/ai_sides.h"
#include "engines/newworlds/formats/arf.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/field_work.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/repairs.h"
#include "engines/newworlds/game/research.h"
#include "engines/newworlds/game/script_effects.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/ui/front_end.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/game/placement.h"
#include "engines/newworlds/game/model_pose.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/render/star_system.h"
#include "engines/newworlds/game/start_data.h"
#include "engines/newworlds/game/world.h"

#include "tests/engines/newworlds/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <numeric>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::newworlds;
using namespace reluva::newworlds::testing;

namespace {

void testCampaign() {
    std::vector<Level> levels;
    CHECK(!parseLevelList("// header\r\nF1,2,Power Corrupts\r\nK1,2,The Insult\r\nR1,2,Et Tu\r\n"
                          "F2,2,A Harsh Lesson\r\n// J1,6,Defiant\r\nJ1,3,Into the Arena\r\nC4,2,Building\r\n",
                          levels));
    CHECK(levelNumber(levels, "F1") == 1 && levelNumber(levels, "f2") == 4 && levelNumber(levels, "J1") == 5);
    CHECK(levelNumber(levels, "X9") == 0);
    const std::string ini = "[STNW]\r\nGAMEXRES=1024\r\nFedLevel=1\r\nKliLevel=2\r\nRomLevel=3\r\n\r\n";
    CampaignProgress p = parseProgress(ini);
    CHECK(p.read && p.reached[0] == 1 && p.reached[1] == 2 && p.reached[2] == 3 && p.reached[3] == 0);
    CHECK(levelReached(p, levels, "F1", 'F') && !levelReached(p, levels, "F2", 'F') &&
          !levelReached(p, levels, "J1", 'K'));
    CHECK(levelReached(p, levels, "C4", 'F')); // the tutorials are always offered
    // F1 won: F2 (4) reached; a lower number leaves the line as it is.
    const std::string after = recordProgress(ini, 0, 4);
    CHECK(after == "[STNW]\r\nGAMEXRES=1024\r\nFedLevel=4\r\nKliLevel=2\r\nRomLevel=3\r\n\r\n");
    CHECK(recordProgress(after, 0, 2) == after);
    p = parseProgress(after);
    CHECK(levelReached(p, levels, "F2", 'F') && levelReached(p, levels, "J1", 'F') == false);
    // No line for the side: one is added after [STNW].
    CHECK(recordProgress("[STNW]\nGAMEXRES=1024\n", 2, 7) == "[STNW]\nRomLevel=7\nGAMEXRES=1024\n");
    CHECK(recordProgress("", 1, 5) == "[STNW]\nKliLevel=5\n");
    // The play screen's size: [STNW] GAMEXRES and GAMEYRES, else 640 x 480.
    GameResolution r = parseResolution("[STNW]\r\nGAMEXRES=1024\r\nGAMEYRES = 768\r\n");
    CHECK(r.width == 1024 && r.height == 768);
    r = parseResolution("[Other]\nGAMEXRES=800\n[STNW]\nFedLevel=1\n");
    CHECK(r.width == 640 && r.height == 480);
}

// The front end's pieces: a bitmap resource, a dialog template and
// game.ini's screen size written.
void testFrontEnd() {
    auto put16 = [](std::vector<uint8_t> &d, uint32_t v) { d.push_back(uint8_t(v)), d.push_back(uint8_t(v >> 8)); };
    auto put32 = [&](std::vector<uint8_t> &d, uint32_t v) { put16(d, v & 0xffff), put16(d, v >> 16); };
    auto header = [&](std::vector<uint8_t> &d, int w, int h, int bits, int colours) {
        put32(d, 40), put32(d, uint32_t(w)), put32(d, uint32_t(h)), put16(d, 1), put16(d, uint32_t(bits));
        put32(d, 0), put32(d, 0), put32(d, 0), put32(d, 0), put32(d, uint32_t(colours)), put32(d, 0);
    };
    // 24-bit, bottom up, rows padded to 4 bytes: (blue, green) over (red, white).
    std::vector<uint8_t> dib;
    header(dib, 2, 2, 24, 0);
    for (uint8_t b : {0, 0, 255, 255, 255, 255, 0, 0}) // bottom row: red, white (BGR), padding
        dib.push_back(b);
    for (uint8_t b : {255, 0, 0, 0, 255, 0, 0, 0}) // top row: blue, green
        dib.push_back(b);
    DibImage img;
    CHECK(!decodeDib(dib, img) && img.w == 2 && img.h == 2);
    CHECK(img.rgb[0] == 0 && img.rgb[2] == 255 && img.rgb[4] == 255 && img.rgb[6] == 255 && img.rgb[7] == 0 &&
          img.rgb[9] == 255 && img.rgb[10] == 255);
    // 8-bit through its palette.
    std::vector<uint8_t> pal;
    header(pal, 1, 1, 8, 2);
    for (uint8_t b : {0, 0, 0, 0, 10, 20, 30, 0, 1, 0, 0, 0})
        pal.push_back(b);
    CHECK(!decodeDib(pal, img) && img.w == 1 && img.rgb[0] == 30 && img.rgb[1] == 20 && img.rgb[2] == 10);
    dib.resize(50);
    CHECK(decodeDib(dib, img)); // cut short

    // DLGTEMPLATEEX: font MS Sans Serif 8, a bitmap button and a bitmap
    // static with an ordinal title.
    std::vector<uint8_t> dlg;
    auto wide = [&](const char *t) {
        for (; *t; ++t)
            put16(dlg, uint8_t(*t));
        put16(dlg, 0);
    };
    auto align = [&] {
        while (dlg.size() % 4)
            dlg.push_back(0);
    };
    put16(dlg, 1), put16(dlg, 0xffff), put32(dlg, 0), put32(dlg, 0), put32(dlg, 0x800008d4), put16(dlg, 2);
    put16(dlg, 0), put16(dlg, 0), put16(dlg, 422), put16(dlg, 292);
    put16(dlg, 0), put16(dlg, 0), put16(dlg, 0); // no menu, class, caption
    put16(dlg, 8), put16(dlg, 0), dlg.push_back(0), dlg.push_back(0);
    wide("MS Sans Serif");
    align();
    put32(dlg, 0), put32(dlg, 0x20), put32(dlg, 0x50010080);
    put16(dlg, 251), put16(dlg, 264), put16(dlg, 119), put16(dlg, 19), put32(dlg, 0x43f);
    put16(dlg, 0xffff), put16(dlg, 0x80);
    wide("Play");
    put16(dlg, 0);
    align();
    put32(dlg, 0), put32(dlg, 0), put32(dlg, 0x5000000e);
    put16(dlg, 0), put16(dlg, 0), put16(dlg, 427), put16(dlg, 295), put32(dlg, 0xffffffff);
    put16(dlg, 0xffff), put16(dlg, 0x82);
    put16(dlg, 0xffff), put16(dlg, 206);
    put16(dlg, 0);
    DialogTemplate t;
    CHECK(!parseDialog(dlg, t) && t.cx == 422 && t.cy == 292 && t.pointSize == 8 && t.face == "MS Sans Serif");
    CHECK(t.items.size() == 2 && t.items[0].id == 0x43f && t.items[0].kind == 0x80 && t.items[0].title == "Play" &&
          t.items[0].x == 251 && t.items[0].cy == 19);
    CHECK(t.items[1].id == 0xffffffff && t.items[1].kind == 0x82 && t.items[1].image == 206);
    dlg.resize(40);
    CHECK(parseDialog(dlg, t));

    // Accept Settings: GAMEXRES and GAMEYRES in [STNW], other lines kept.
    CHECK(setIniValue("\t\t[STNW]\r\nGAMEXRES=1024\r\nGAMEYRES=768\r\nFedLevel=1\r\n", "GAMEXRES", "800") ==
          "\t\t[STNW]\r\nGAMEXRES=800\r\nGAMEYRES=768\r\nFedLevel=1\r\n");
    CHECK(setIniValue("[STNW]\nFedLevel=1\n", "GAMEYRES", "600") == "[STNW]\nGAMEYRES=600\nFedLevel=1\n");
    CHECK(setIniValue("", "GAMEXRES", "640") == "[STNW]\nGAMEXRES=640\n");
    CHECK(setIniValue("[STNW]\ngamexres = 1024", "GAMEXRES", "640") == "[STNW]\nGAMEXRES=640");
}

void testBriefing() {
    CHECK(clipBefore("K12009", "K12009A") && clipBefore("K12009A", "K12010") && !clipBefore("K12010", "K12009A"));
    StringTable table;
    CHECK(!table.parse(makeTable({{1, "'Test.'"},
                                  {2, "~INCOMING TRANSMISSION~Test"},
                                  {3, "~STELLAR CARTOGRAPHY~Systems"},
                                  {4, "~PLANETARY DATA~A planet"},
                                  {5, "~SPEECH~ "},
                                  {6, "~OBJECTIVE~Do it"},
                                  {7, "~MISSION PASS~Done"}})));
    // A mission the executable has no table for: the general rule.
    auto steps = briefingScript("Z1", 'F', table, {"Z1007", "Z1005", "Z1006", "Z1008"});
    CHECK(steps.size() == 4 && steps[0].clip == "Z1005" && steps[0].page == 3 &&
          steps[0].view == BriefingView::kGalaxy);
    CHECK(steps[1].page == 4 && steps[1].view == BriefingView::kStarSystem);
    CHECK(steps[2].clip == "Z1007" && steps[2].page == 6 && steps[2].view == BriefingView::kGround);
    CHECK(steps[3].clip == "Z1008" && steps[3].page == 0 && steps[3].view == BriefingView::kEmblem);
    CHECK(!hasRecordedBriefing("Z1", 'F') && hasRecordedBriefing("R8", 'R') && hasRecordedBriefing("k12", 'K'));
    // The executable's tables: K12's lettered clip as its own step; a
    // joint mission's clips carry the side's letter; each opens with the
    // silent transmission page; each step its minimum (script seconds).
    steps = briefingScript("K12", 'K', table, {});
    CHECK(steps.size() == 14 && steps[8].clip == "K12009A" && steps[9].clip == "K12010");
    steps = briefingScript("J8", 'K', table, {});
    CHECK(steps[1].clip.empty() && steps[1].page == 7 && steps[3].clip == "J8K005");
    steps = briefingScript("F1", 'F', table, {});
    CHECK(steps[0].clip.empty() && steps[0].page == 3 && steps[4].view == BriefingView::kGalaxy &&
          std::abs(steps[4].minimum - 8) < 1e-9);
    CHECK(steps[8].clip == "F1009" && steps[8].siteA == 438 && steps[8].siteB == 218);    // the colony hub
    CHECK(steps[10].view == BriefingView::kModel && steps[10].model == "geo/bad/tt.geo"); // the temple
    // F1012's relief view draws its ground in grid lines (scheme 2); the rest the ring.
    CHECK(steps[11].clip == "F1012" && steps[11].scheme == 2 && steps[10].scheme == 0);
    // Each step sets the Tricorders' zoom and view too: F1012's relief in
    // Relief orbit, the rest Relief at X2; F2009 zooms to X4; J1F's last two
    // relief steps take the Starship view.
    CHECK(steps[11].tricorderView == 2 && steps[11].zoom == 1 && steps[10].tricorderView == 1 && steps[10].zoom == 1);
    auto byClip = [&](const std::vector<BriefingStep> &v, const char *clip) -> const BriefingStep * {
        const auto it = std::find_if(v.begin(), v.end(), [&](const BriefingStep &x) { return x.clip == clip; });
        return it == v.end() ? nullptr : &*it;
    };
    const auto f2 = briefingScript("F2", 'F', table, {});
    const BriefingStep *f2009 = byClip(f2, "F2009");
    CHECK(f2009 && f2009->zoom == 0 && f2009->tricorderView == 2 && f2009->view == BriefingView::kRelief);
    const auto j1 = briefingScript("J1", 'F', table, {});
    const BriefingStep *j1f019 = byClip(j1, "J1F019");
    CHECK(j1f019 && j1f019->tricorderView == 0 && j1f019->scheme == 0);
    // F1's shuttle scene: the ground steps after the held star system
    // follow the briefing shuttle along its path.
    CHECK(steps[6].scene >= 0 && steps[7].scene == steps[6].scene && briefingScene(steps[6].scene) &&
          briefingScene(steps[6].scene)->type == 6 && briefingScene(steps[6].scene)->ways == 2);
    // The officer numbers the mission's mail carries, by section (a
    // message's face is the portrait at that number less one).
    CHECK(messageOfficer("F1", 'F', "science") == 5 && messageOfficer("f1", 'F', "engineering") == 3 &&
          messageOfficer("F1", 'F', "nobody") == 0);
    CHECK(missionSides("C10") == std::vector<char>{'K'} && missionSides("C11") == std::vector<char>{'R'});
}

void testStarSystem() {
    // The system a table names most, by letters only.
    StringTable table;
    CHECK(!table.parse(makeTable({{1, "~STELLAR CARTOGRAPHY~Near Alpha and the F'Thorc system"},
                                  {2, "~PLANETARY DATA~F'thorc III, past ALPHA's belt; fthorc"}})));
    CHECK(starSystemName(table, {"alpha", "fthorc", "taal"}) == "fthorc");
    CHECK(starSystemName(table, {"taal"}).empty());
    CHECK(planetPicture("icewrld.cat") == "ice" && planetPicture("ALNWRLD.CAT") == "alien4" &&
          planetPicture("x").empty());

    // A model: a starfield wall (texture 2), a star at the middle (two
    // slices numbered 0), a planet (two slices in 1, their backs in 0) and
    // a ringed planet (a slice in 3, the ring in 4, backs in 0).
    GeoModel m;
    m.parts.resize(1);
    auto quad = [&](float cx, float cy, float z, float r, uint32_t slot, bool back) {
        auto &v = m.parts[0].vertices;
        const uint32_t base = uint32_t(v.size());
        for (const auto &[dx, dy] : {std::pair{-r, -r}, std::pair{r, -r}, std::pair{r, r}, std::pair{-r, r}})
            v.push_back({cx + dx, cy + dy, z});
        auto face = [&](std::initializer_list<uint32_t> corners, uint32_t number) {
            GeoModel::Face f;
            for (const uint32_t c : corners)
                f.corners.push_back({base + c, 0, 0, {0, 0, 0, 0, 0}});
            f.corners.back().extra[4] = number;
            m.faces.push_back(f);
        };
        if (back)
            face({1, 0, 2}, 0), face({2, 0, 3}, 0);
        face({0, 1, 2, 3}, slot);
    };
    quad(0, 0, 0, 4000, 2, false);                               // the wall
    quad(0, 0, 30, 70, 0, false), quad(0, 0, -30, 70, 0, false); // the star
    quad(2000, 0, 50, 80, 1, true), quad(2000, 0, -50, 80, 1, true);
    quad(-2000, 0, 0, 140, 4, true), quad(-2000, 0, 40, 90, 3, true), quad(-2000, 0, -40, 90, 3, true);
    const StarSystemLayout layout = readStarSystem(m);
    CHECK(layout.backdropSlots == std::vector<int>{2});
    CHECK(layout.bodies.size() == 3);
    int stars = 0;
    int ringed = 0;
    for (const auto &b : layout.bodies) {
        stars += b.star;
        if (b.ringSlot >= 0) {
            CHECK(b.ringSlot == 4 && b.slot == 3 && std::fabs(b.centre.x + 2000) < 1);
            ++ringed;
        }
    }
    CHECK(stars == 1 && ringed == 1);
    // Backs take their slice's number; the ring's back the ring's.
    CHECK(layout.faceSlot[0] == 2 && layout.faceSlot[3] == 1 && layout.faceSlot[4] == 1);
    CHECK(layout.faceSlot[m.faces.size() - 9] == 4 && layout.faceSlot[m.faces.size() - 8] == 4);
    CHECK(layout.faceBody[0] == -1 && layout.faceBody[1] >= 0);
    CHECK(starSystemTextures(layout, "ice", "bezouk")[0] == "sun3");
    const auto tex = starSystemTextures(layout, "ice");
    CHECK(tex.size() == 5 && tex[0] == "sun" && tex[1] == "ice" && tex[2] == "stars1");
    CHECK(tex[3] == "red" && tex[4] == "red_r");
    const int look = missionBody(layout);
    CHECK(look >= 0 && layout.bodies[size_t(look)].slot == 1);
}

} // namespace

static const reluva::test::Suite kSuite("newworlds.unit.front_end",
                                        {
                                            {"campaign", [](const std::filesystem::path &) { testCampaign(); }},
                                            {"front end", [](const std::filesystem::path &) { testFrontEnd(); }},
                                            {"briefing", [](const std::filesystem::path &) { testBriefing(); }},
                                            {"star system", [](const std::filesystem::path &) { testStarSystem(); }},
                                        });
