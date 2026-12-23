// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The maps: a .zax read, its ground's textures blended by their values,
// the polygons laid on it, and the camera kept on the map.

#include "audio/mixer.h"
#include "common/zip.h"
#include "engines/stawayteam/formats/text_object.h"
#include "engines/stawayteam/game/ground_fractal.h"
#include "engines/stawayteam/game/map.h"
#include "engines/stawayteam/game/water_warp.h"
#include "engines/stawayteam/ui/animation.h"
#include "engines/stawayteam/ui/map_screen.h"

#include "tests/engines/stawayteam/support.h"
#include "tests/support/test.h"

#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <functional>
#include <string>
#include <tuple>

using namespace reluva;
using namespace reluva::stawayteam;

namespace {

// Draws the map once: what's picked is what was last drawn.
void drawOnce(MapScreen &screen, uint64_t now) {
    Surface view;
    view.create(640, 480, PixelFormat::kRGBA32);
    screen.draw(view, now);
}

// A 200 x 200 map, its view kept to 128 x 128: a 3 x 3 grid of values, so
// 2 x 2 cells; a model, and a black polygon over the first cell's top left.
const char *const kMap = "CLayerSaveData\n{\n\tWidth=200\n\tHeight=200\n\tView Position=100.000000,20.000000\n"
                         "\tCustom Map Properties=CStarTrekLayerSaveData\n\t{\n\t\tMinimap Image=Test map\n"
                         "\t\tMap Song=Song.ogg\n\t}\n"
                         "\tTree List=CSortList2D\n\t{\n"
                         "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tVisible=1\n\t\t\tModel=Things/Crate\n"
                         "\t\t\tPosition X=40.5\n\t\t\tPosition Y=60\n\t\t\tRendering Height=0\n"
                         "\t\t\tCur Sequence=Idle\n\t\t}\n"
                         "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tVisible=0\n"
                         "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CSpawnPointAI\n"
                         "\t\t\t\t{\n\t\t\t\t\tFacing Angle=90\n\t\t\t\t}\n\t\t\t}\n"
                         "\t\t\tModel=Editor/Spawn Point\n\t\t\tPosition X=20\n\t\t\tPosition Y=40\n\t\t}\n"
                         "\t\tLevel Part=CRenderablePolygon\n\t\t{\n\t\t\tVisible=1\n"
                         "\t\t\tPolygon=0, 0, 8, 0, 8, 8, 0, 8, 0, 0\n\t\t\tOn Ground=1\n\t\t\tRender Type=Black\n"
                         "\t\t\tStatic Texture=Red\n\t\t}\n"
                         "\t}\n"
                         "\tPlasma Ground=CPlasmaTileMap\n\t{\n\t\tBlending=1\n\t\tNum Textures=2\n"
                         "\t\tTexture 0=Red\n\t\tTexture 1=Blue\n"
                         "\t\tElevations Row 0=0040FF\n\t\tSeeds Row 0=000000\n"
                         "\t\tElevations Row 1=0040FF\n\t\tSeeds Row 1=000000\n"
                         "\t\tElevations Row 2=0040FF\n\t\tSeeds Row 2=000000\n\t}\n}\n";

void testRead() {
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(kMap, kMap + std::string(kMap).size());
    GameMap map;
    CHECK(loadMap(data, "Levels/Missing.zax", map));
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    CHECK(map.width == 200 && map.height == 200 && map.viewX == 100.0f && map.viewY == 20.0f);
    CHECK(map.minimap == "Test map" && map.song == "Song.ogg");
    CHECK(map.ground.blending == 1.0f && map.ground.textures.size() == 2 && map.ground.textures[1] == "Blue");
    CHECK(map.ground.width == 3 && map.ground.height == 3);
    CHECK(map.ground.values[1] == 0x40 && map.ground.values[8] == 0xff);
    CHECK(map.parts.size() == 3 && map.parts[0].model == "Things/Crate" && map.parts[0].x == 40.5f);
    CHECK(map.parts[1].name == "Away Team Spawn Point 1" && map.parts[1].facing == 90.0f && !map.parts[1].visible);
    CHECK(map.parts[2].renderType == "Black" && map.parts[2].polygon.size() == 5);
    CHECK(map.parts[2].polygon[2].first == 8.0f && map.parts[2].onGround);
}

void testGround() {
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(kMap, kMap + std::string(kMap).size());
    data.files["Cache/Textures/Red.frm16"] = solidFrame(4, 4, 0xf800);
    data.files["Cache/Textures/Blue.frm16"] = solidFrame(4, 4, 0x001f);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=64,64\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    MapScreen screen(data, rules, map, options, 0);
    // The polygon blacks out the corner; value 0 is all the first texture.
    const image::Image &cell = screen.groundCell(0, 0);
    CHECK(cell.w == 64 && cell.pixel(2, 2)[0] == 0);
    CHECK(cell.pixel(0, 32)[0] > 200 && cell.pixel(0, 32)[2] < 50);
    // 0x40: a quarter through the textures, half into the first's band:
    // half of each.
    const image::Image &next = screen.groundCell(1, 0);
    CHECK(next.pixel(0, 0)[0] > 100 && next.pixel(0, 0)[0] < 160);
    CHECK(next.pixel(0, 0)[2] > 100 && next.pixel(0, 0)[2] < 160);
    // 0xff: the last texture alone.
    CHECK(next.pixel(63, 63)[2] > 200 && next.pixel(63, 63)[0] < 60);
    // The camera keeps the view on the map.
    CHECK(screen.cameraX() == 96.0f && screen.cameraY() == 32.0f);
    screen.moveCamera(-50.0f, 70.0f);
    CHECK(screen.cameraX() == 32.0f && screen.cameraY() == 70.0f);
}

void testWarp() {
    // A 2 by 1 figure, a red pixel and a see-through one, its origin at its
    // right; a 2 by 2 noise of blue and green. All the way, its red is the
    // noise's from the origin, the see-through left; half way, between,
    // in 16-bit colour: red 15 of 31, green 31 of 63.
    Animation::Picture figure;
    figure.image.w = 2;
    figure.image.h = 1;
    figure.image.rgba = {255, 0, 0, 255, 0, 0, 0, 0};
    figure.originX = 1;
    image::Image noise;
    noise.w = 2;
    noise.h = 2;
    noise.rgba = {0, 0, 255, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255};
    const Animation::Picture all = warped(figure, noise, 1.0f);
    CHECK(all.image.pixel(0, 0)[1] == 255 && all.image.pixel(0, 0)[0] == 0 && all.image.pixel(1, 0)[3] == 0);
    const Animation::Picture half = warped(figure, noise, 0.5f);
    CHECK(half.image.pixel(0, 0)[0] == 123 && half.image.pixel(0, 0)[1] == 125);
    // Fade In holds it a quarter of the time, then it goes evenly to none.
    CHECK(warpAmount(0.4f, 2.0f, true) == 1.0f && warpAmount(1.25f, 2.0f, true) == 0.5f);
    CHECK(warpAmount(1.0f, 2.0f, false) == 0.5f && warpAmount(3.0f, 2.0f, false) == 0.0f);
    // With Fade In it's shown coming in with Warp In, going out without.
    CHECK(warpShown(0.4f, 2.0f, true, true) == 0.0f && warpShown(1.25f, 2.0f, true, true) == 0.5f);
    CHECK(warpShown(2.0f, 2.0f, true, true) == 1.0f && warpShown(2.0f, 2.0f, true, false) == 0.0f);
    CHECK(warpShown(0.4f, 2.0f, true, false) == 1.0f && warpShown(1.0f, 2.0f, false, false) == 1.0f);
}

void testWalkFrames() {
    // A walk of 4 frames, 12 pixels a cycle, its frames 0, 2, 6 and 9 into
    // it, shown 10 a second: each step goes as far as its frames do in the
    // time, interpolated between them, round the cycle, no further than
    // asked (0x5512e0).
    Animation walk;
    walk.frames.resize(4);
    walk.fps = 10.0f;
    walk.moves = {{12, 0}, {2, 0}, {6, 0}, {9, 0}};
    float travelled = 0.0f;
    float used = 0.0f;
    CHECK(std::abs(walk.walk(0, travelled, 0.1f, walk.fps, 100.0f, used) - 2.0f) < 0.001f && used == 0.1f);
    CHECK(std::abs(walk.walk(0, travelled, 0.15f, walk.fps, 100.0f, used) - 5.5f) < 0.001f);
    CHECK(std::abs(travelled - 7.5f) < 0.001f && std::abs(walk.frameAt(0, travelled) - 2.5f) < 0.001f);
    CHECK(std::abs(walk.walk(0, travelled, 1.0f, walk.fps, 1.0f, used) - 1.0f) < 0.001f &&
          std::abs(used - 1.0f / 30.0f) < 0.001f);
    travelled = 11.0f;
    CHECK(std::abs(walk.walk(0, travelled, 0.1f, walk.fps, 100.0f, used) - 7.0f / 3.0f) < 0.001f);
    CHECK(std::abs(travelled - 4.0f / 3.0f) < 0.001f);
    // Standing frames don't move: the caller's own pace.
    Animation still;
    still.frames.resize(2);
    still.fps = 10.0f;
    still.moves = {{0, 0}, {0, 0}};
    CHECK(still.walk(0, travelled, 0.1f, 10.0f, 100.0f, used) < 0.0f);
    // The way a cycle goes, whichever way it's aimed: the first frame's
    // whole cycle, 3 across, which the frames count leftward, and 4 down.
    Animation slant;
    slant.frames.resize(2);
    slant.moves = {{3, 4}, {1, 1}};
    float wx = 0.0f;
    float wy = 0.0f;
    CHECK(slant.cycleWay(0, wx, wy) && std::abs(wx + 0.6f) < 0.001f && std::abs(wy - 0.8f) < 0.001f);
    CHECK(!still.cycleWay(0, wx, wy));
}

void testPaths() {
    // A square's corners, its left side missing: round the other three.
    WayPoints w;
    w.points = {{0, 0, {1}}, {10, 0, {0, 2}}, {10, 10, {1, 3}}, {0, 10, {2}}};
    CHECK(w.nearest(1, 9) == 3 && w.nearest(9, -3) == 1);
    const auto path = w.path(-1, 1, 1, 11);
    CHECK(path.size() == 5 && path[1] == std::make_pair(10.0f, 0.0f) && path[4] == std::make_pair(1.0f, 11.0f));
    // Nowhere to go from a point without lines to the others.
    w.points.push_back({50, 50, {}});
    CHECK(w.path(0, 0, 50, 50).empty());
    CHECK(WayPoints{}.path(0, 0, 5, 5).empty());
    // An end with no point within four times MaxDistToConnect of it has no
    // way (0x52e86f): 29's 116.
    w.maxConnect = 29.0f;
    CHECK(w.reaches(-1, 1) && w.reaches(-100, 0) && !w.reaches(-120, 0));
    CHECK(w.path(-1, 1, -120, 0).empty() && !w.path(-1, 1, 1, 11).empty());
    MemoryArchive data;
    WayPoints none;
    CHECK(loadWayPoints(data, "Levels/Missing.way", none));
}

void testTeam() {
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(kMap, kMap + std::string(kMap).size());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=64,64\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember officer;
    officer.firstName = "Ann";
    std::vector<TeamMember> team = {officer};
    MapScreen screen(data, rules, map, options, 0, team);
    // At the first spawn point, facing it its way; no one chosen till the
    // player chooses.
    CHECK(screen.officers().size() == 1 && screen.selected() == -1);
    screen.apply(Command::choose(0));
    CHECK(screen.selected() == 0);
    CHECK(screen.officers()[0].x == 20.0f && screen.officers()[0].y == 40.0f);
    CHECK(screen.officers()[0].direction == 3);
    // Without waypoints, straight there; without a walk of their model's,
    // at the retail walk's pace: 36.4 pixels a second, facing right.
    screen.apply(Command::order(100.0f, 40.0f));
    screen.update(1000);
    CHECK(std::abs(screen.officers()[0].x - 56.4f) < 0.1f && screen.officers()[0].direction == 6);
    screen.update(4000);
    CHECK(screen.officers()[0].x == 100.0f && screen.officers()[0].path.empty());
    Surface surface;
    surface.create(640, 480, PixelFormat::kRGBA32);
    screen.draw(surface, 4000);
}

void testScripts() {
    // Pan 2 seconds to Pan Here, a line and the team beamed in there, a
    // second's wait; then at once to Home.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=100.000000,100.000000\n"
        "\tCustom Map Properties=CStarTrekLayerSaveData\n\t{\n\t\tCamera Script Manager=CCameraScriptManager\n\t\t{\n"
        "\t\t\tCamera Script Array=Array\n\t\t\t{\n\t\t\t\tArray Count=2\n"
        "\t\t\t\tArray Item=CCameraScript\n\t\t\t\t{\n\t\t\t\t\tWhere To Pan=Pan Here\n\t\t\t\t\tTime To Pan=2\n"
        "\t\t\t\t\tTime To Wait=1\n\t\t\t\t\tPan To Position=1\n"
        "\t\t\t\t\tDestination Action=CMultipleActionsAction\n\t\t\t\t\t{\n\t\t\t\t\t\tAction=Array\n\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\tItem Count=2\n\t\t\t\t\t\t\tAction=CInfoDialogAction\n\t\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\t\tScript=Test\n\t\t\t\t\t\t\t\tLine=Hello\n\t\t\t\t\t\t\t\tWho is speaking=Data\n"
        "\t\t\t\t\t\t\t}\n\t\t\t\t\t\t\tAction=CAddEffectToTeam\n\t\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\t\tWarp Behavior=CStarTrekTransporterEffectBehavior\n\t\t\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\t\t\tWarp Time=1.75\n\t\t\t\t\t\t\t\t}\n\t\t\t\t\t\t\t}\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n"
        "\t\t\t\t}\n"
        "\t\t\t\tArray Item=CCameraScript\n\t\t\t\t{\n\t\t\t\t\tWhere To Pan=Home\n\t\t\t\t\tTime To Pan=3\n"
        "\t\t\t\t\tTime To Wait=0\n\t\t\t\t\tPan To Position=0\n\t\t\t\t\tDestination Action=\n\t\t\t\t}\n"
        "\t\t\t}\n\t\t}\n\t}\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Pan Here\n\t\t\tVisible=0\n\t\t\tPosition X=500\n"
        "\t\t\tPosition Y=100\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Home\n\t\t\tVisible=0\n\t\t\tPosition X=500\n"
        "\t\t\tPosition Y=600\n\t\t}\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    const std::string hello = ":Hello\r\nHi\r\n";
    data.files["Levels/Test.RDS"] = std::vector<uint8_t>(hello.begin(), hello.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    CHECK(map.cameraScripts.size() == 2 && map.cameraScripts[0].where == "Pan Here");
    CHECK(map.cameraScripts[0].timeToPan == 2.0f && map.cameraScripts[0].panToPosition);
    CHECK(map.cameraScripts[0].action && map.cameraScripts[0].action->className == "CMultipleActionsAction");
    CHECK(!map.cameraScripts[1].action);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember officer;
    officer.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {officer});
    // The team is hidden until a script beams them in.
    CHECK(screen.scripted() && !screen.teamShown());
    // Half way through the pan: half way there, eased.
    screen.update(1000);
    CHECK(std::abs(screen.cameraX() - 300.0f) < 0.5f && screen.cameraY() == 100.0f);
    screen.update(2000);
    CHECK(screen.cameraX() == 500.0f && screen.dialogText() == "Hi" && screen.teamShown());
    // The wait, then Home at once, though it takes its Time To Pan.
    screen.update(3001);
    screen.update(3002);
    CHECK(screen.cameraY() == 600.0f && screen.scripted());
    screen.update(6100);
    screen.update(6101);
    CHECK(!screen.scripted());
    // The line goes after its time without a voice-over.
    screen.update(7000);
    CHECK(screen.dialogText().empty());
    // Skip In-game Movie half way through the first pan: on to the script's
    // last step, the view at Home at once, the first step's line and beam-in
    // passed over, the team left hidden, and the script done (0x478280).
    MapScreen skipped(data, rules, map, options, 0, {officer});
    skipped.update(1000);
    CHECK(skipped.apply(Command::plain(Command::Kind::kSkip)));
    CHECK(skipped.cameraX() == 500.0f && skipped.cameraY() == 600.0f && !skipped.scripted());
    CHECK(skipped.dialogText().empty() && !skipped.teamShown());
    CHECK(!skipped.apply(Command::plain(Command::Kind::kSkip)));
    // Skipped in the last step's wait, its action run: the script's done,
    // nothing run or moved again (0x478280).
    MapScreen late(data, rules, map, options, 0, {officer});
    for (const uint64_t t : {1000, 2000, 3001, 3002, 6050})
        late.update(t);
    CHECK(late.scripted() && late.cameraY() == 600.0f);
    late.moveCamera(400.0f, 300.0f);
    const float x = late.cameraX();
    const float y = late.cameraY();
    CHECK(late.apply(Command::plain(Command::Kind::kSkip)));
    CHECK(late.cameraX() == x && late.cameraY() == y && !late.scripted());
}

void testTriggers() {
    // An officer walking into Gate's oval relays to Lights, which turns the
    // arrow on and, a second later, off; Gate is done after once.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=100.000000,100.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Gate\n\t\t\tVisible=0\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CTouchingOvalTriggerAI\n\t\t\t\t{\n"
        "\t\t\t\t\tTrigger Only Once=1\n\t\t\t\t\tAuto-Flip Switch=1\n\t\t\t\t\tTriggered By Players=1\n"
        "\t\t\t\t\tEnter Action=CTriggerRelayAction\n\t\t\t\t\t{\n\t\t\t\t\t\tRelay Name=Nobody, Lights\n\t\t\t\t\t}\n"
        "\t\t\t\t\tX Radius=20\n\t\t\t\t\tYX Ratio=0.5\n\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tPosition X=200\n\t\t\tPosition Y=100\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Lights\n\t\t\tVisible=0\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CRelayAI\n\t\t\t\t{\n"
        "\t\t\t\t\tAction=CMultipleActionsAction\n\t\t\t\t\t{\n\t\t\t\t\t\tAction=Array\n\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\tItem Count=2\n\t\t\t\t\t\t\tAction=CActivateAction\n\t\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\t\tTarget Name=arrow\n\t\t\t\t\t\t\t}\n\t\t\t\t\t\t\tAction=CDelayAction\n\t\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\t\tNext Action=CDeactivateAction\n\t\t\t\t\t\t\t\t{\n\t\t\t\t\t\t\t\t\tTarget Name=Arrow\n"
        "\t\t\t\t\t\t\t\t}\n\t\t\t\t\t\t\t\tDelay=1\n\t\t\t\t\t\t\t}\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n"
        "\t\t\t\t\tTrigger Only Once=0\n\t\t\t\t}\n\t\t\t}\n\t\t}\n"
        "\t\tLevel Part=CRenderablePolygon\n\t\t{\n\t\t\tName=Arrow\n\t\t\tVisible=1\n\t\t\tActive=0\n"
        "\t\t\tPolygon=10, 10, 20, 10, 20, 20, 10\n\t\t\tRender Type=Trans Green\n\t\t}\n"
        "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    CHECK(map.parts.size() == 3 && map.parts[0].activities.size() == 1 && !map.parts[2].active);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember officer;
    officer.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {officer});
    screen.apply(Command::choose(0));
    Surface surface;
    surface.create(640, 480, PixelFormat::kRGBA32);
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    // Not there yet: nothing.
    screen.apply(Command::order(150.0f, 100.0f));
    run(1000);
    CHECK(!screen.partState(2).active);
    // In the oval: the arrow on, the gate off.
    screen.apply(Command::order(195.0f, 103.0f));
    while (now < 4000 && screen.partState(0).active)
        screen.update(now += 50);
    CHECK(screen.partState(2).active && !screen.partState(0).active);
    screen.draw(surface, now);
    // A second later, the arrow off; going out and back doesn't set it off
    // again.
    run(now + 1100);
    CHECK(!screen.partState(2).active);
    screen.apply(Command::order(100.0f, 100.0f));
    run(9000);
    screen.apply(Command::order(200.0f, 100.0f));
    run(13000);
    CHECK(!screen.partState(2).active);
    // A relay run by hand, as any action would.
    TextObject relay;
    CHECK(!readTextObject("CTriggerRelayAction\n{\n\tRelay Name=Lights\n}\n", relay));
    screen.runAction(&relay);
    CHECK(screen.partState(2).active);

    // An enemy's speech plays only while the options play voice-overs
    // (0x4c9140); other sounds always.
    std::vector<uint8_t> wav = {'R', 'I', 'F', 'F', 40,  0,   0,   0,   'W',  'A',  'V', 'E', 'f',  'm',  't', ' ',
                                16,  0,   0,   0,   1,   0,   1,   0,   0x22, 0x56, 0,   0,   0x44, 0xac, 0,   0,
                                2,   0,   16,  0,   'd', 'a', 't', 'a', 4,    0,    0,   0,   1,    0,    1,   0};
    data.files["Sounds/ENEMIES/Romulan/Intruder.ogg"] = wav;
    data.files["Sounds/Alarm.ogg"] = wav;
    audio::Mixer mixer(22050);
    options.playVoiceovers = false;
    MapScreen quiet(data, rules, map, options, 0, {officer}, {}, &mixer);
    TextObject speech;
    CHECK(!readTextObject("CPlaySoundAction\n{\n\tSound=ENEMIES/Romulan/Intruder.ogg\n}\n", speech));
    quiet.runAction(&speech);
    CHECK(!mixer.isTypePlaying(audio::SoundType::kEffects));
    TextObject alarm;
    CHECK(!readTextObject("CPlaySoundAction\n{\n\tSound=Alarm.wav\n}\n", alarm));
    quiet.runAction(&alarm);
    CHECK(mixer.isTypePlaying(audio::SoundType::kEffects));
    mixer.stopAll();
    options.playVoiceovers = true;
    quiet.runAction(&speech);
    CHECK(mixer.isTypePlaying(audio::SoundType::kEffects));
}

void testEnemies() {
    // A guard at (500, 500) facing left walks its route's two corners (its
    // polygon closed by the first again, as the game's are), then looks
    // about, its path's AI Done moving its series on; an officer coming into its sight alerts it, which sounds
    // the siren, and a second later it attacks.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=900.000000,900.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Guard\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
        "\t\t\t\t\tPatrol=CBorgStatePatrol\n\t\t\t\t\t{\n\t\t\t\t\t\tPatrol AI=CSeriesAI\n\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\tAIs=Array\n\t\t\t\t\t\t\t{\n\t\t\t\t\t\t\t\tItem Count=2\n"
        "\t\t\t\t\t\t\t\tAI=CFollowPathAI\n\t\t\t\t\t\t\t\t{\n\t\t\t\t\t\t\t\t\tPath Poly=Route\n"
        "\t\t\t\t\t\t\t\t\tOrder=Go To End\n\t\t\t\t\t\t\t\t}\n"
        "\t\t\t\t\t\t\t\tAI=CScanAreaAI\n\t\t\t\t\t\t\t\t{\n\t\t\t\t\t\t\t\t\tStarting Angle=0\n"
        "\t\t\t\t\t\t\t\t\tEnding Angle=-30\n\t\t\t\t\t\t\t\t\tTurning Speed=10\n"
        "\t\t\t\t\t\t\t\t\tStarting Facing Angle=-999\n\t\t\t\t\t\t\t\t}\n"
        "\t\t\t\t\t\t\t}\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n"
        "\t\t\t\t\tAlert=CBorgStateAlert\n\t\t\t\t\t{\n\t\t\t\t\t\tAlert Time=1\n"
        "\t\t\t\t\t\tStart Action=CActivateAction\n\t\t\t\t\t\t{\n\t\t\t\t\t\t\tTarget Name=Siren\n\t\t\t\t\t\t}\n"
        "\t\t\t\t\t}\n"
        "\t\t\t\t\tMax Distance=100\n\t\t\t\t\tVision Cone=90\n\t\t\t\t\tCurrent State=Patrol\n"
        "\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tModel=Characters/Guard\n\t\t\tPosition X=500\n\t\t\tPosition Y=500\n\t\t\tFacing Angle=0\n\t\t}\n"
        "\t\tLevel Part=CFreeRangePoly\n\t\t{\n\t\t\tName=Route\n\t\t\tVisible=1\n"
        "\t\t\tPolygon=500, 500, 400, 500, 500, 500\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Siren\n\t\t\tVisible=0\n\t\t\tActive=0\n\t\t}\n"
        "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember officer;
    officer.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {officer});
    screen.apply(Command::choose(0));
    CHECK(screen.enemies().size() == 1 && screen.enemies()[0].state == "Patrol");
    // At the route's first corner, where it stands; then along it at the
    // retail walk's pace: a second, 36 pixels.
    screen.update(1000);
    screen.update(2000);
    CHECK(std::abs(screen.enemies()[0].x - 463.6f) < 0.5f && screen.enemies()[0].walking);
    // At the route's end, then looking about: 3 seconds turn it 30 degrees.
    screen.update(4000);
    CHECK(screen.enemies()[0].x == 400.0f);
    screen.update(4001);
    screen.update(4002);
    screen.update(7100);
    CHECK(std::abs(screen.enemies()[0].angle + 0.5236f) < 0.01f);
    // An officer just to its left, in its sight: alerted, the siren on.
    screen.apply(Command::order(350.0f, 500.0f));
    screen.update(60000);
    CHECK(screen.enemies()[0].state == "Alert" && screen.partState(2).active);
    screen.update(61500);
    CHECK(screen.enemies()[0].state == "Attack" && screen.enemies()[0].target == 0);
}

void testOfficerHurt() {
    // An officer's hurt by the difficulty's share and less for more
    // Stamina (0x4a9ab0): on easy, 0.55 of 40, over 50 Stamina's 1.25;
    // healed by 20 over the same, so 16.
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=100.000000,100.000000\n"
                            "\tTree List=CSortList2D\n\t{\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n}\n", rules));
    GameOptions options;
    options.pauseWhenHit = false;
    TeamMember officer;
    officer.firstName = "Ann";
    officer.attributes = {{"Stamina", 50}};
    MapScreen screen(data, rules, map, options, 0, {officer});
    screen.setDifficulty(1);
    ItemDefinition phaser;
    phaser.weaponDamage = 40.0f;
    screen.hurtOfficer(0, phaser, false);
    CHECK(std::abs(screen.officers()[0].health - (100.0f - 17.6f)) < 0.01f);
    screen.setDifficulty(2);
    screen.hurtOfficer(0, phaser, false);
    CHECK(std::abs(screen.officers()[0].health - (100.0f - 17.6f - 32.0f)) < 0.01f);
}

void testWeaponEnergy() {
    // An energy weapon's shot needs its Energy Use of its 100 and spends
    // it (0x5d0980, 0x5d094b): five of 20, then none till it's back.
    ItemDefinition phaser;
    phaser.dischargeAction = "CShootEnergyWeaponAction";
    phaser.energyUse = 20.0f;
    float energy = 100.0f;
    int shots = 0;
    while (MapScreen::hasShot(phaser, energy) && shots < 10) {
        MapScreen::spendShot(phaser, energy);
        ++shots;
    }
    CHECK(shots == 5 && energy == 0.0f);
    ItemDefinition rifle;
    rifle.dischargeAction = "CShootProjectileWeaponAction";
    CHECK(MapScreen::hasShot(rifle, 0.0f));
}

void testEndGameHolds() {
    // The End Game Menu holds the game, as every window over the map does
    // (0x5b9de1), its time too; so does one outside the map, and the game
    // goes on as it closes.
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=100.000000,100.000000\n"
                            "\tTree List=CSortList2D\n\t{\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n}\n", rules));
    GameOptions options;
    TeamMember officer;
    officer.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {officer});
    screen.apply(Command::order(300.0f, 100.0f));
    screen.update(500);
    TextObject failed;
    CHECK(!readTextObject("CDisplayMissionFailedScreenAction\n{\n}\n", failed));
    screen.runAction(&failed);
    Surface surface;
    surface.create(640, 480, PixelFormat::kRGBA32);
    screen.draw(surface, 600);
    CHECK(screen.missionOver());
    const float x = screen.officers()[0].x;
    const float time = screen.missionTime();
    CHECK(screen.held());
    screen.update(1500);
    CHECK(screen.officers()[0].x == x && screen.missionTime() == time);

    MapScreen other(data, rules, map, options, 0, {officer});
    other.apply(Command::choose(0));
    other.apply(Command::order(300.0f, 100.0f));
    other.update(500);
    other.setHeld(true);
    other.update(1000);
    const float held = other.officers()[0].x;
    CHECK(other.held() && held < 300.0f);
    other.update(1500);
    CHECK(other.officers()[0].x == held);
    other.setHeld(false);
    other.update(2000);
    CHECK(other.officers()[0].x > held);
}

void testSavedMap() {
    // A guard partway along its route saved, and read back into the map
    // as it's first opened: the same to the byte, saved again, and going
    // on the same as the one saved.
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=900.000000,900.000000\n"
                            "\tTree List=CSortList2D\n\t{\n"
                            "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Guard\n\t\t\tVisible=1\n\t\t\tActive=1\n"
                            "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
                            "\t\t\t\t\tPatrol=CBorgStatePatrol\n\t\t\t\t\t{\n\t\t\t\t\t\tPatrol AI=CFollowPathAI\n"
                            "\t\t\t\t\t\t{\n\t\t\t\t\t\t\tPath Poly=Route\n\t\t\t\t\t\t\tOrder=Go To End\n"
                            "\t\t\t\t\t\t}\n\t\t\t\t\t}\n"
                            "\t\t\t\t\tMax Distance=100\n\t\t\t\t\tVision Cone=90\n\t\t\t\t\tCurrent State=Patrol\n"
                            "\t\t\t\t}\n\t\t\t}\n"
                            "\t\t\tModel=Characters/Guard\n\t\t\tPosition X=500\n\t\t\tPosition Y=500\n\t\t}\n"
                            "\t\tLevel Part=CFreeRangePoly\n\t\t{\n\t\t\tName=Route\n\t\t\tVisible=1\n"
                            "\t\t\tPolygon=500, 500, 300, 500\n\t\t}\n"
                            "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember officer;
    officer.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {officer});
    screen.update(1000);
    screen.update(2000);
    screen.apply(Command::order(700.0f, 800.0f));
    screen.update(2500);
    StateIo out;
    screen.stateRoots("Test|", out);
    screen.state(out);
    CHECK(out.missed() == 0);

    MapScreen back(data, rules, map, options, 2500, {officer}, {}, nullptr, true);
    StateIo in(out.data(), [&](const std::string &name) -> const TextObject * {
        return name.starts_with("Test|") ? back.stateRoot(name.substr(5)) : nullptr;
    });
    back.state(in);
    CHECK(!in.failed());
    StateIo again;
    back.stateRoots("Test|", again);
    back.state(again);
    CHECK(again.data() == out.data());
    CHECK(back.enemies()[0].x == screen.enemies()[0].x && back.officers()[0].present &&
          back.officers()[0].path == screen.officers()[0].path);
    screen.update(3500);
    back.update(3500);
    CHECK(back.enemies()[0].x == screen.enemies()[0].x && back.officers()[0].x == screen.officers()[0].x &&
          back.officers()[0].y == screen.officers()[0].y);
    // Something cut short fails.
    StateIo cut(std::vector<uint8_t>(out.data().begin(), out.data().begin() + 100), {});
    MapScreen spoilt(data, rules, map, options, 2500, {officer}, {}, nullptr, true);
    spoilt.state(cut);
    CHECK(cut.failed());
}

void testDrawingOrder() {
    // A red wall at (100, 100) cut at its middle, its right strip sorted
    // 100 further down; a blue crate standing at (100, 150) lifted 50 by its
    // Rendering Height, so drawn over the wall: the wall's left strip under
    // it, its right over it.
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=100.000000,100.000000\n"
                            "\tTree List=CSortList2D\n\t{\n"
                            "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tVisible=1\n\t\t\tModel=Things/Wall\n"
                            "\t\t\tPosition X=100\n\t\t\tPosition Y=100\n\t\t\tRendering Height=0\n\t\t}\n"
                            "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tVisible=1\n\t\t\tModel=Things/Crate\n"
                            "\t\t\tPosition X=100\n\t\t\tPosition Y=150\n\t\t\tRendering Height=50\n\t\t}\n"
                            "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    ModelLook wall;
    wall.colour = 0xf800;
    wall.size = 20;
    wall.cuts = {{0, 100}};
    data.files["Cache/Models/Things/Wall.mdl16"] = modelFile("Wall", 1, 1, 0.0f, {}, 0.0f, false, 0.0f, wall);
    ModelLook crate;
    crate.colour = 0x001f;
    crate.size = 40;
    data.files["Cache/Models/Things/Crate.mdl16"] = modelFile("Crate", 1, 1, 0.0f, {}, 0.0f, false, 0.0f, crate);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    MapScreen screen(data, rules, map, options, 0);
    CHECK(screen.cameraX() == 100.0f && screen.cameraY() == 100.0f);
    Surface surface;
    surface.create(200, 200, PixelFormat::kRGBA32);
    screen.draw(surface, 0);
    const auto pixel = [&](int x, int y) { return surface.row(y) + x * 4; };
    CHECK(pixel(95, 100)[2] > 200 && pixel(95, 100)[0] < 50);
    CHECK(pixel(105, 100)[0] > 200 && pixel(105, 100)[2] < 50);
    CHECK(pixel(85, 100)[2] > 200 && pixel(100, 150)[2] < 50);
    // Picked by what's drawn on top: the crate over the wall's left
    // strip, the wall's right strip over the crate, and the wall's own
    // picture where the crate isn't; the ground beside them, nothing.
    CHECK(screen.partAt(95.0f, 100.0f) == 1 && screen.partAt(105.0f, 100.0f) == 0);
    CHECK(screen.partAt(100.0f, 85.0f) == 1 && screen.partAt(100.0f, 112.0f) == 1);
    CHECK(screen.partAt(130.0f, 100.0f) == -1);
}

void testChainedSequences() {
    // A lift whose green sequence goes on to an editor's white handle and
    // then a blue piece sorted 100 further down (0x50f810): a red crate
    // standing at 150, lifted 50, covers the green but not the blue; the
    // handle, drawn last if at all, isn't.
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=100.000000,100.000000\n"
                            "\tTree List=CSortList2D\n\t{\n"
                            "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tVisible=1\n\t\t\tModel=Things/Lift\n"
                            "\t\t\tPosition X=100\n\t\t\tPosition Y=100\n\t\t\tCur Sequence=Idle 1\n\t\t}\n"
                            "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tVisible=1\n\t\t\tModel=Things/Crate\n"
                            "\t\t\tPosition X=100\n\t\t\tPosition Y=150\n\t\t\tRendering Height=50\n\t\t}\n"
                            "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    ModelLook lift;
    lift.sequence = "Idle 1";
    lift.colour = 0x07e0;
    lift.size = 20;
    lift.pieces = {{"Handle", 200, 0xffff, true}, {"Idle 2", 100, 0x001f, false}};
    data.files["Cache/Models/Things/Lift.mdl16"] = modelFile("Lift", 1, 1, 0.0f, {}, 0.0f, false, 0.0f, lift);
    ModelLook crate;
    crate.colour = 0xf800;
    crate.size = 40;
    data.files["Cache/Models/Things/Crate.mdl16"] = modelFile("Crate", 1, 1, 0.0f, {}, 0.0f, false, 0.0f, crate);
    Animation first;
    CHECK(!first.load(data, "Things/Lift", "Idle 1") && first.next == "Idle 2");
    Animation last;
    CHECK(!last.load(data, "Things/Lift", "Idle 2") && last.next.empty());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    MapScreen screen(data, rules, map, options, 0);
    Surface surface;
    surface.create(200, 200, PixelFormat::kRGBA32);
    screen.draw(surface, 0);
    const auto pixel = [&](int x, int y) { return surface.row(y) + x * 4; };
    CHECK(pixel(100, 100)[2] > 200 && pixel(100, 100)[0] < 50 && pixel(100, 100)[1] < 50);
    CHECK(pixel(85, 100)[0] > 200 && pixel(85, 100)[1] < 50);
}

void testStandingPolygons() {
    // A black polygon not on the ground, its foot at 90: over a crate
    // standing at 80, under one standing at 130 lifted 50 (0x54e9a3);
    // with a YSort of -60, its foot's taken as 30, under both.
    const auto zax = [](int ySort) {
        return "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=100.000000,100.000000\n"
               "\tTree List=CSortList2D\n\t{\n"
               "\t\tLevel Part=CRenderablePolygon\n\t\t{\n\t\t\tVisible=1\n\t\t\tActive=1\n"
               "\t\t\tPolygon=20, 40, 180, 40, 180, 90, 20, 90, 20, 40\n\t\t\tOn Ground=0\n"
               "\t\t\tRender Type=Black\n\t\t\tYSort=" +
               std::to_string(ySort) +
               "\n\t\t}\n"
               "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tVisible=1\n\t\t\tModel=Things/Crate\n"
               "\t\t\tPosition X=50\n\t\t\tPosition Y=80\n\t\t\tRendering Height=0\n\t\t}\n"
               "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tVisible=1\n\t\t\tModel=Things/Crate\n"
               "\t\t\tPosition X=150\n\t\t\tPosition Y=130\n\t\t\tRendering Height=50\n\t\t}\n"
               "\t}\n}\n";
    };
    for (int ySort : {0, -60}) {
        MemoryArchive data;
        const std::string text = zax(ySort);
        data.files["Levels/Test.zax"] = std::vector<uint8_t>(text.begin(), text.end());
        ModelLook crate;
        crate.colour = 0x001f;
        crate.size = 40;
        data.files["Cache/Models/Things/Crate.mdl16"] = modelFile("Crate", 1, 1, 0.0f, {}, 0.0f, false, 0.0f, crate);
        GameMap map;
        CHECK(!loadMap(data, "Levels/Test.zax", map));
        CHECK(!map.parts[0].onGround && map.parts[0].ySort == ySort);
        TextObject rules;
        CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                              "\t\tScreen Size=200,200\n\t}\n}\n",
                              rules));
        GameOptions options;
        MapScreen screen(data, rules, map, options, 0);
        Surface surface;
        surface.create(200, 200, PixelFormat::kRGBA32);
        screen.draw(surface, 0);
        const auto blue = [&](int x, int y) { return surface.row(y)[x * 4 + 2] > 200; };
        CHECK(blue(50, 70) == (ySort != 0));
        CHECK(blue(150, 70));
        CHECK(surface.row(50)[100 * 4 + 2] == 0 && surface.row(50)[100 * 4] == 0);
    }
}

void testGroundPolygonsOverGroundModels() {
    // A red polygon on the ground, its foot at 130, and a blue carpet
    // drawn on the ground standing at 100: in one list, by the same keys
    // (0x54e9a3, 0x54ed6f), the polygon covers it; with a YSort of -60,
    // its foot's taken as 70 and the carpet's over it.
    const auto zax = [](int ySort) {
        std::string rows;
        for (int r = 0; r < 9; ++r)
            rows += "\t\tElevations Row " + std::to_string(r) + "=" + std::string(18, '0') + "\n\t\tSeeds Row " +
                    std::to_string(r) + "=" + std::string(18, '0') + "\n";
        return "CLayerSaveData\n{\n\tWidth=513\n\tHeight=513\n\tView Position=100.000000,100.000000\n"
               "\tTree List=CSortList2D\n\t{\n"
               "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tVisible=1\n\t\t\tModel=Things/Carpet\n"
               "\t\t\tPosition X=100\n\t\t\tPosition Y=100\n\t\t}\n"
               "\t\tLevel Part=CRenderablePolygon\n\t\t{\n\t\t\tVisible=1\n\t\t\tActive=1\n"
               "\t\t\tPolygon=20, 40, 180, 40, 180, 130, 20, 130, 20, 40\n\t\t\tOn Ground=1\n"
               "\t\t\tRender Type=Textured\n\t\t\tStatic Texture=Red\n\t\t\tYSort=" +
               std::to_string(ySort) +
               "\n\t\t}\n\t}\n"
               "\tPlasma Ground=CPlasmaTileMap\n\t{\n\t\tBlending=1\n\t\tNum Textures=1\n\t\tTexture 0=None\n" +
               rows + "\t}\n}\n";
    };
    for (int ySort : {0, -60}) {
        MemoryArchive data;
        const std::string text = zax(ySort);
        data.files["Levels/Test.zax"] = std::vector<uint8_t>(text.begin(), text.end());
        data.files["Cache/Textures/Red.frm16"] = solidFrame(4, 4, 0xf800);
        ModelLook carpet;
        carpet.colour = 0x001f;
        carpet.size = 40;
        carpet.onGround = true;
        data.files["Cache/Models/Things/Carpet.mdl16"] = modelFile("Carpet", 1, 1, 0.0f, {}, 0.0f, false, 0.0f, carpet);
        GameMap map;
        CHECK(!loadMap(data, "Levels/Test.zax", map));
        CHECK(map.parts[1].onGround && map.ground.width == 9);
        TextObject rules;
        CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                              "\t\tScreen Size=200,200\n\t}\n}\n",
                              rules));
        GameOptions options;
        MapScreen screen(data, rules, map, options, 0);
        Surface surface;
        surface.create(200, 200, PixelFormat::kRGBA32);
        screen.draw(surface, 0);
        const uint8_t *carpetMiddle = surface.row(90) + 100 * 4;
        CHECK((carpetMiddle[2] > 200) == (ySort != 0));
        CHECK((carpetMiddle[0] > 200) == (ySort == 0));
        // The polygon beside the carpet, and the ground below it, as before.
        CHECK(surface.row(120)[40 * 4] > 200 && surface.row(150)[40 * 4] == 0);
    }
}

void testCommands() {
    // The player's input goes as commands (0x482ca0): to a sink when one
    // takes them, applied otherwise; a Move click on an officer chooses
    // them, on the ground sends those chosen there.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,500.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=500\n"
        "\t\t\tPosition Y=500\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 2\n\t\t\tPosition X=560\n"
        "\t\t\tPosition Y=500\n\t\t}\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Bodies/Body.mdl16"] =
        modelFile("Body", 1, 1, 100.0f, {{-8.0f, -8.0f}, {8.0f, -8.0f}, {8.0f, 8.0f}, {-8.0f, 8.0f}});
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.bodyModel = "Bodies/Body";
    TeamMember bo = ann;
    bo.firstName = "Bo";
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    const auto &o = screen.officers();
    uint64_t now = 0;
    screen.moveCamera(500.0f, 500.0f);
    drawOnce(screen, now);
    std::vector<Command> sent;
    screen.setCommandSink([&](const Command &c) { sent.push_back(c); });
    const auto click = [&](float x, float y, MouseButton button, uint16_t mods) {
        Event ev;
        ev.type = EventType::kMouseMove;
        ev.mouseX = int(x - screen.mapX(0));
        ev.mouseY = int(y - screen.mapY(0));
        screen.handleEvent(ev, nullptr, now);
        ev.type = EventType::kMouseDown;
        ev.button = button;
        ev.mods = mods;
        screen.handleEvent(ev, nullptr, now);
        ev.type = EventType::kMouseUp;
        screen.handleEvent(ev, nullptr, now);
    };
    const bool chosen = o[1].chosen;
    click(560.0f, 500.0f, MouseButton::kLeft, keymod::kShift);
    click(540.0f, 570.0f, MouseButton::kRight, 0);
    Event pause;
    pause.type = EventType::kKeyDown;
    pause.key = key::kReturn;
    pause.place = 0x28;
    screen.handleEvent(pause, nullptr, now);
    CHECK(sent.size() == 3 && sent[0].kind == Command::Kind::kMoveClick && sent[0].a == 1 && sent[0].b == 0);
    CHECK(std::abs(sent[0].x - 560.0f) <= 1.0f && std::abs(sent[0].y - 500.0f) <= 1.0f);
    CHECK(sent[1].kind == Command::Kind::kActionClick && sent[2] == Command::plain(Command::Kind::kPause));
    // Sent, not applied here.
    CHECK(o[1].chosen == chosen && !screen.paused());
    // Pause set in Game Controls: Enter, the game's own key for it, does
    // nothing; what it's bound to there presses it.
    size_t pauseAction = 0;
    while (gameActions()[pauseAction].name != std::string("Pause"))
        ++pauseAction;
    const size_t before = sent.size();
    options.controls.setLauncherOwned(pauseAction, true);
    screen.handleEvent(pause, nullptr, now);
    CHECK(sent.size() == before);
    screen.handleAction(pauseAction, true, 0);
    screen.handleAction(pauseAction, false, 0);
    CHECK(sent.size() == before + 1 && sent.back() == Command::plain(Command::Kind::kPause));
    options.controls.setLauncherOwned(pauseAction, false);
    sent.resize(before);
    // Applied: Bo added by the click on him, the two sent to the ground
    // clicked; nothing there to act on.
    screen.setCommandSink(nullptr);
    CHECK(screen.apply(Command::choose(0)) && screen.apply(sent[0]));
    CHECK(o[0].chosen && o[1].chosen);
    CHECK(screen.apply(Command::moveClick(540.0f, 570.0f, false, false)));
    CHECK(!o[0].path.empty() && !o[1].path.empty());
    CHECK(!screen.apply(sent[1]));
    CHECK(screen.apply(sent[2]) && screen.paused());

    // Two players, each with their own chosen officers and vision; the
    // input here is the local player's, 0.
    screen.setPlayers(2, 0);
    CHECK(screen.apply(Command::choose(0)) && o[0].chosen && !o[1].chosen);
    Command theirs = Command::choose(1);
    theirs.player = 1;
    screen.apply(theirs);
    CHECK(o[0].chosen && !o[1].chosen && screen.selected() == 0);
    // Their order moves their officer, Bo, not Ann.
    const auto annPath = o[0].path;
    const auto boPath = o[1].path;
    Command go = Command::order(450.0f, 450.0f);
    go.player = 1;
    screen.apply(go);
    CHECK(o[1].path != boPath && o[0].path == annPath);
    Command vision = Command::plain(Command::Kind::kPressVision);
    vision.player = 1;
    screen.apply(vision);
    CHECK(screen.visionState() == 0);
    screen.setCommandSink([&](const Command &c) { sent.push_back(c); });
    sent.clear();
    screen.setPlayers(2, 1);
    pause.key = key::kReturn;
    screen.handleEvent(pause, nullptr, now);
    CHECK(sent.size() == 1 && sent[0].player == 1 && o[1].chosen && !o[0].chosen);
}

void testHostedWorld() {
    // A network game's map: the other's commands carried out by the host,
    // and the host's state taken in by the other, who keeps their own
    // camera, chosen officers and windows.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,500.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=500\n"
        "\t\t\tPosition Y=500\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 2\n\t\t\tPosition X=560\n"
        "\t\t\tPosition Y=500\n\t\t}\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Bodies/Body.mdl16"] =
        modelFile("Body", 1, 1, 100.0f, {{-8.0f, -8.0f}, {8.0f, -8.0f}, {8.0f, 8.0f}, {-8.0f, 8.0f}});
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.bodyModel = "Bodies/Body";
    TeamMember bo = ann;
    bo.firstName = "Bo";
    GameMap hostMap;
    GameMap otherMap;
    CHECK(!loadMap(data, "Levels/Test.zax", hostMap) && !loadMap(data, "Levels/Test.zax", otherMap));
    const std::vector<uint8_t> wav = {
        'R',  'I',  'F', 'F', 40,   0,    0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0,
        0x22, 0x56, 0,   0,   0x44, 0xac, 0, 0, 2,   0,   16,  0,   'd', 'a', 't', 'a', 4,  0, 0, 0, 1, 0, 1, 0};
    data.files["Levels/Voice Overs/Hail.ogg"] = wav;
    data.files["Sounds/Voice Overs/Hail.ogg"] = wav;
    audio::Mixer hostMixer(22050);
    audio::Mixer otherMixer(22050);
    MapScreen host(data, rules, hostMap, options, 0, {ann, bo}, {}, &hostMixer);
    MapScreen other(data, rules, otherMap, options, 0, {ann, bo}, {}, &otherMixer);
    host.setPlayers(2, 0);
    other.setPlayers(2, 1);
    other.setFollowing(true);
    std::vector<Command> sent;
    other.setCommandSink([&](const Command &c) { sent.push_back(c); });
    // The other chooses Ann on their own copy, then sends Bo walking.
    Command mine = Command::choose(0);
    mine.player = 1;
    other.apply(mine);
    Command choose = Command::choose(1);
    choose.player = 1;
    Command go = Command::order(700.0f, 500.0f);
    go.player = 1;
    host.apply(choose);
    host.apply(go);
    host.apply(Command::choose(0));
    uint64_t now = 0;
    while (now < 2000)
        host.update(now += 50);
    other.moveCamera(900.0f, 900.0f);
    const float cameraX = other.cameraX();
    const auto sendWorld = [&] {
        StateIo w;
        host.stateRoots("m|", w);
        host.state(w);
        StateIo r(w.data(), [&](const std::string &name) -> const TextObject * {
            return name.rfind("m|", 0) == 0 ? other.stateRoot(name.substr(2)) : nullptr;
        });
        other.readWorld(r);
        return !r.failed();
    };
    // A dialog and a voice-over on both: the other hears the host's as
    // its world comes, once, and none of its own.
    TextObject dialog;
    TextObject voice;
    CHECK(!readTextObject("CInfoDialogAction\n{\n\tLine=Hail\n}\n", dialog));
    CHECK(!readTextObject("CPlaySoundAction\n{\n\tSound=Voice Overs/Hail.ogg\n}\n", voice));
    for (MapScreen *each : {&host, &other}) {
        each->runAction(&dialog);
        each->runAction(&voice);
    }
    CHECK(hostMixer.isTypePlaying(audio::SoundType::kSpeech) && hostMixer.isTypePlaying(audio::SoundType::kEffects));
    CHECK(!otherMixer.isTypePlaying(audio::SoundType::kSpeech) &&
          !otherMixer.isTypePlaying(audio::SoundType::kEffects));
    CHECK(sendWorld());
    CHECK(otherMixer.isTypePlaying(audio::SoundType::kSpeech) && otherMixer.isTypePlaying(audio::SoundType::kEffects));
    otherMixer.stopAll();
    CHECK(sendWorld());
    CHECK(!otherMixer.isTypePlaying(audio::SoundType::kSpeech) &&
          !otherMixer.isTypePlaying(audio::SoundType::kEffects));
    const auto &h = host.officers();
    const auto &o = other.officers();
    CHECK(h[1].x > 560.0f && o[1].x == h[1].x && o[1].y == h[1].y && o[0].x == h[0].x);
    CHECK(o[0].chosen && !o[1].chosen && other.cameraX() == cameraX);
    // The host's own choice is still Ann, and Bo's the other's.
    CHECK(h[0].chosen && !h[1].chosen);
}

void testScriptOnAnotherMap() {
    // A camera script's step naming another map: the script goes on there
    // from that step, the view panning to its part on it (0x477575,
    // 0x4775c6); the steps after it with no map stay on it. Parts are
    // found by name whatever its case (0x5dfea0). The other map's own
    // script never plays, only the mission's first map's (0x5c39dd):
    // Mission 10's Space Station has a copy of the Planet Surface's
    // opening.
    const auto step = [](const std::string &map, const std::string &where) {
        return "\t\tArray Item=CCameraScript\n\t\t{\n\t\t\tMap Name -- Blank for current=" + map +
               "\n\t\t\tWhere To Pan=" + where +
               "\n\t\t\tTime To Pan=0\n\t\t\tTime To Wait=1\n"
               "\t\t\tPan To Position=1\n\t\t}\n";
    };
    const auto zax = [&step](const std::string &part, int x) {
        return "CLayerSaveData\n{\n\tCustom Map Properties=CStarTrekLayerSaveData\n\t{\n"
               "\tCamera Script Manager=CCameraScriptManager\n\t{\n\tCamera Script Array=Array\n\t{\n"
               "\t\tArray Count=1\n" +
               step("", "Corner") +
               "\t}\n\t}\n\t}\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,500.000000\n"
               "\tTree List=CSortList2D\n\t{\n\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=" +
               part + "\n\t\t\tPosition X=" + std::to_string(x) +
               "\n\t\t\tPosition Y=900\n\t\t}\n"
               "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Corner\n\t\t\tPosition X=100\n"
               "\t\t\tPosition Y=100\n\t\t}\n\t}\n}\n";
    };
    MemoryArchive data;
    for (const auto &[name, part, x] : {std::tuple{"Deck", "Door", 600}, std::tuple{"Bay", "Vent Cam", 1200}}) {
        const std::string text = zax(part, x);
        data.files["Levels/" + std::string(name) + ".zax"] = std::vector<uint8_t>(text.begin(), text.end());
    }
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    GameMap deckMap;
    GameMap bayMap;
    CHECK(!loadMap(data, "Levels/Deck.zax", deckMap) && !loadMap(data, "Levels/Bay.zax", bayMap));
    MapScreen deck(data, rules, deckMap, options, 0, {});
    MapScreen bay(data, rules, bayMap, options, 0, {}, {}, nullptr, true);
    CHECK(deck.scripted() && !bay.scripted());
    std::string map;
    uint64_t now = 0;
    while (now < 1200)
        deck.update(now += 50);
    CHECK(deck.cameraX() == 100.0f && !deck.scripted());
    TextObject add;
    CHECK(!readTextObject("CAddCameraScriptAction\n{\n\tScript=CCameraScriptManager\n\t{\n"
                          "\tCamera Script Array=Array\n\t{\n\t\tArray Count=3\n" +
                              step("", "door") + step("Bay", "Vent Cam") + step("", "Vent Cam") + "\t}\n\t}\n}\n",
                          add));
    deck.runAction(&add);
    deck.update(now += 50);
    CHECK(deck.cameraX() == 600.0f && deck.takeScriptMove(map).empty());
    while (now < 2400)
        deck.update(now += 50);
    std::vector<CameraScript> steps = deck.takeScriptMove(map);
    CHECK(map == "Bay" && steps.size() == 2 && !deck.scripted());
    bay.playScriptsFirst(std::move(steps));
    bay.update(now += 50);
    CHECK(bay.cameraX() == 1200.0f && bay.scripted());
    while (now < 5200)
        bay.update(now += 50);
    CHECK(!bay.scripted() && bay.takeScriptMove(map).empty() && bay.cameraX() == 1200.0f);
}

void testTriggersBeforeBeamIn() {
    // While the opening pans, before the team's beamed in, a guard walking
    // into a trigger named for it still sets it off; the team's own, where
    // they stand hidden, waits for them.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=100.000000,100.000000\n"
        "\tCustom Map Properties=CStarTrekLayerSaveData\n\t{\n\t\tCamera Script Manager=CCameraScriptManager\n\t\t{\n"
        "\t\t\tCamera Script Array=Array\n\t\t\t{\n\t\t\t\tArray Count=1\n"
        "\t\t\t\tArray Item=CCameraScript\n\t\t\t\t{\n\t\t\t\t\tWhere To Pan=Home\n\t\t\t\t\tTime To Pan=20\n"
        "\t\t\t\t\tTime To Wait=0\n\t\t\t\t\tPan To Position=1\n"
        "\t\t\t\t\tDestination Action=CAddEffectToTeam\n\t\t\t\t\t{\n"
        "\t\t\t\t\t\tWarp Behavior=CStarTrekTransporterEffectBehavior\n\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\tWarp Time=1.75\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n\t\t\t\t}\n"
        "\t\t\t}\n\t\t}\n\t}\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Guard\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
        "\t\t\t\t\tPatrol=CBorgStatePatrol\n\t\t\t\t\t{\n\t\t\t\t\t\tPatrol AI=CPatrolPathAI\n\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\tPath Poly=Route\n\t\t\t\t\t\t\tOrder=Back and forth\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n"
        "\t\t\t\t\tMax Distance=1\n\t\t\t\t\tVision Cone=1\n\t\t\t\t\tCurrent State=Patrol\n"
        "\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tModel=Characters/Guard\n\t\t\tPosition X=300\n\t\t\tPosition Y=300\n\t\t}\n"
        "\t\tLevel Part=CFreeRangePoly\n\t\t{\n\t\t\tName=Route\n\t\t\tVisible=1\n"
        "\t\t\tPolygon=300, 300, 500, 300, 300, 300\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Pit\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CTouchingOvalTriggerAI\n\t\t\t\t{\n"
        "\t\t\t\t\tTriggered By Name=Guard\n\t\t\t\t\tEnter Action=CActivateAction\n\t\t\t\t\t{\n"
        "\t\t\t\t\t\tTarget Name=Lamp\n\t\t\t\t\t}\n\t\t\t\t\tX Radius=20\n\t\t\t\t\tYX Ratio=1\n"
        "\t\t\t\t}\n\t\t\t}\n\t\t\tPosition X=400\n\t\t\tPosition Y=300\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Mat\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CTouchingOvalTriggerAI\n\t\t\t\t{\n"
        "\t\t\t\t\tTriggered By Players=1\n\t\t\t\t\tEnter Action=CActivateAction\n\t\t\t\t\t{\n"
        "\t\t\t\t\t\tTarget Name=Bell\n\t\t\t\t\t}\n\t\t\t\t\tX Radius=40\n\t\t\t\t\tYX Ratio=1\n"
        "\t\t\t\t}\n\t\t\t}\n\t\t\tPosition X=100\n\t\t\tPosition Y=100\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Home\n\t\t\tVisible=0\n\t\t\tPosition X=600\n"
        "\t\t\tPosition Y=600\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Lamp\n\t\t\tVisible=0\n\t\t\tActive=0\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Bell\n\t\t\tVisible=0\n\t\t\tActive=0\n\t\t}\n"
        "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false;
    TeamMember officer;
    officer.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {officer});
    const auto lamp = static_cast<size_t>(
        std::find_if(map.parts.begin(), map.parts.end(), [](const MapPart &p) { return p.name == "Lamp"; }) -
        map.parts.begin());
    uint64_t now = 0;
    while (now < 10000 && !screen.partState(lamp).active)
        screen.update(now += 50);
    CHECK(screen.partState(lamp).active && !screen.teamShown());
    CHECK(!screen.partState(lamp + 1).active);
}

void testPatrolPath() {
    // A guard by its route's third corner, Back and forth: it starts at the
    // nearest (0x532d20), walks back to the first, runs its End of path
    // action there and turns about (0x532e20); deactivated and activated
    // again, it starts again at the corner nearest where it stands; its
    // CBorgAI taken off, it stops.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=900.000000,900.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Guard\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
        "\t\t\t\t\tPatrol=CBorgStatePatrol\n\t\t\t\t\t{\n\t\t\t\t\t\tPatrol AI=CPatrolPathAI\n\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\tPath Poly=Route\n\t\t\t\t\t\t\tOrder=Back and forth\n\t\t\t\t\t\t\tIgnore last point=0\n"
        "\t\t\t\t\t\t\tEnd of path action=CActivateAction\n\t\t\t\t\t\t\t{\n\t\t\t\t\t\t\t\tTarget Name=Lamp\n"
        "\t\t\t\t\t\t\t}\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n"
        "\t\t\t\t\tInactive=CBorgStateInactive\n\t\t\t\t\t{\n\t\t\t\t\t}\n"
        "\t\t\t\t\tMax Distance=1\n\t\t\t\t\tVision Cone=1\n\t\t\t\t\tCurrent State=Patrol\n"
        "\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tModel=Characters/Guard\n\t\t\tPosition X=310\n\t\t\tPosition Y=290\n\t\t}\n"
        "\t\tLevel Part=CFreeRangePoly\n\t\t{\n\t\t\tName=Route\n\t\t\tVisible=1\n"
        "\t\t\tPolygon=100, 100, 300, 100, 300, 300, 100, 300, 100, 100\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Lamp\n\t\t\tVisible=0\n\t\t\tActive=0\n\t\t}\n"
        "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    MapScreen screen(data, rules, map, options, 0, {});
    const MapScreen::Enemy &guard = screen.enemies()[0];
    const auto near = [&](float x, float y) { return std::hypot(guard.x - x, guard.y - y) < 2.0f; };
    uint64_t now = 0;
    const auto runUntil = [&](const std::function<bool()> &done, uint64_t limit) {
        while (now < limit && !done())
            screen.update(now += 50);
        return done();
    };
    // To (300, 300) first, then back to (300, 100), then (100, 100).
    CHECK(runUntil([&] { return near(300.0f, 300.0f); }, 2000));
    CHECK(runUntil([&] { return near(300.0f, 100.0f); }, 20000));
    CHECK(!screen.partState(2).active);
    CHECK(runUntil([&] { return near(100.0f, 100.0f); }, 40000));
    screen.update(now += 50);
    CHECK(screen.partState(2).active);
    // Turned about, on to (300, 100) again.
    CHECK(runUntil([&] { return guard.x > 120.0f; }, 60000) && std::abs(guard.y - 100.0f) < 2.0f);
    // Saved for the original now, its path AI is for (300, 100), its way
    // turned about, its walk to be begun again from where it stands.
    {
        ObjectIds ids;
        ids.avoid(*screen.map().object);
        OriginalGameState state;
        const std::unique_ptr<TextObject> layer = screen.originalLayer(ids, 0.0, "0x1", "0x2", state.on, nullptr);
        const TextObject *path = nullptr;
        for (const TextField &f : layer->object("Tree List")->fields)
            if (f.object && f.value == "CEntityWalking")
                path = f.object->object("Activity")->items()[0]->object->object("Patrol")->object("Patrol AI");
        CHECK(path && *path->value("Target Point") == "1" && *path->value("Order") == "Forth and back" &&
              *path->value("Revising Data") == "1" && *path->value("Revise Point") == "300.000000,100.000000");
    }
    // Put out and back in its Patrol past (180, 100) on its way on: it makes
    // for (100, 100) behind it, the nearest, not the one it was heading for.
    TextObject off;
    TextObject on;
    CHECK(!readTextObject("CSendDeactivateAIMessage\n{\n\tTarget=Guard\n}\n", off));
    CHECK(!readTextObject("CSendActivateAIMessage\n{\n\tTarget=Guard\n}\n", on));
    CHECK(runUntil([&] { return guard.x > 180.0f; }, 80000));
    screen.runAction(&off);
    screen.update(now += 50);
    CHECK(guard.state == "Inactive");
    screen.runAction(&on);
    CHECK(runUntil([&] { return near(100.0f, 100.0f); }, now + 4000));
    // Its CBorgAI taken off, it stands where it is, doing nothing of
    // itself, and isn't one whose sight can be shown.
    TextObject remove;
    CHECK(!readTextObject("CRemoveAIAction\n{\n\tTarget Name=Guard\n\tAI=CBorgAI\n}\n", remove));
    CHECK(runUntil([&] { return guard.x > 150.0f; }, now + 10000));
    screen.runAction(&remove);
    const float x = guard.x;
    const float y = guard.y;
    for (int i = 0; i < 100; ++i)
        screen.update(now += 50);
    CHECK(guard.x == x && guard.y == y && guard.aiRemoved && !guard.walking);
}

void testSavedParts() {
    // A map as a saved game has it: its characters' Cur Damage the hurt
    // they've taken (0x495220), their health their model's Hit Points less
    // it; one killed lying dead; a team member's part giving the officer
    // back their health, facing, move, muzzle, items and the place they
    // were ordered to.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,500.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityStarTrekTeamMember\n\t\t{\n\t\t\tName=Ann\n\t\t\tModel=Bodies/Body\n"
        "\t\t\tPosition X=600\n\t\t\tPosition Y=640\n\t\t\tCur Damage=40\n\t\t\tFacing Angle=3.14159\n"
        "\t\t\tTeam Member Info=Ann\n\t\t\tTeam Member Move State=2\n"
        "\t\t\tLastDischargePosX=26\n\t\t\tLastDischargePosY=-5.5\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CPlayerAI\n\t\t\t\t{\n"
        "\t\t\t\t\tAIs=Array\n\t\t\t\t\t{\n\t\t\t\t\t\tItem Count=1\n"
        "\t\t\t\t\t\tAI=CPlayerMoveToPos\n\t\t\t\t\t\t{\n\t\t\t\t\t\t\tFinal Pos=700.000000,640.000000\n"
        "\t\t\t\t\t\t}\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tInventory=CInventory\n\t\t\t{\n\t\t\t\tInventory List=Array\n\t\t\t\t{\n\t\t\t\t\tItem Count=2\n"
        "\t\t\t\t\tInventory Item=CStarTrekEnergyWeaponInventoryItem\n\t\t\t\t\t{\n"
        "\t\t\t\t\t\tDefinition Index=Phaser\n\t\t\t\t\t\tWeapon Setting=Stun\n\t\t\t\t\t\tCurrent Energy=60\n"
        "\t\t\t\t\t}\n\t\t\t\t\tInventory Item=CStarTrekCountInventoryItem\n\t\t\t\t\t{\n"
        "\t\t\t\t\t\tDefinition Index=Hypospray\n\t\t\t\t\t\tRounds=2\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Hurt\n\t\t\tModel=Bodies/Body\n\t\t\tPosition X=900\n"
        "\t\t\tPosition Y=900\n\t\t\tCur Damage=30\n\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n"
        "\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n\t\t\t\t\tCurrent State=Patrol\n\t\t\t\t}\n\t\t\t}\n\t\t}\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Whole\n\t\t\tModel=Bodies/Body\n\t\t\tPosition X=950\n"
        "\t\t\tPosition Y=900\n\t\t\tCur Damage=0\n\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n"
        "\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n\t\t\t\t\tCurrent State=Patrol\n\t\t\t\t}\n\t\t\t}\n\t\t}\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Killed\n\t\t\tModel=Bodies/Body\n\t\t\tPosition X=990\n"
        "\t\t\tPosition Y=900\n\t\t\tCur Damage=95\n\t\t\tCur Sequence=Dead\n\t\t\tActivity=Array\n\t\t\t{\n"
        "\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n\t\t\t\t\tCurrent State=Dead\n\t\t\t\t}\n"
        "\t\t\t}\n\t\t}\n"
        "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Bodies/Body.mdl16"] = modelFile("Body", 1, 1, 95.0f);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.id = "Ann";
    ann.firstName = "Ann";
    ann.bodyModel = "Bodies/Body";
    ann.inventory = {{"Tricorder", -1}};
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    MapScreen screen(data, rules, map, options, 0, {ann}, {}, nullptr, true);
    screen.restoreTeam();
    const MapScreen::Officer &o = screen.officers()[0];
    CHECK(o.present && o.x == 600.0f && o.y == 640.0f && o.health == 55.0f && o.maxHealth == 95.0f);
    CHECK(o.move == 1 && o.items.size() == 2 && o.items[0].name == "Phaser" && o.items[0].stun &&
          o.items[0].energy == 60.0f && o.items[1].name == "Hypospray" && o.items[1].count == 2);
    CHECK(o.muzzleForward == 26.0f && o.muzzleLateral == -5.5f);
    CHECK(!o.path.empty() && o.path.back().first == 700.0f && o.path.back().second == 640.0f);
    CHECK(screen.enemies().size() == 3 && screen.enemies()[0].health == 65.0f && screen.enemies()[1].health == 95.0f);
    CHECK(screen.enemies()[0].alive() && !screen.enemies()[2].alive() && screen.enemies()[2].health == 0.0f);
}

void testOriginalWithDeletedParts() {
    // A delay whose trigger, the Bin, is deleted while it waits: the Bin's
    // left out of the save, and the delay names no trigger part, not the
    // copy taken out.
    const std::string zax = "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nAction Queue=CActionQueue\n{\nItems=Array\n{\n"
                            "Item Count=0\n}\n}\nView Position=500.000000,500.000000\nTree List=CSortList2D\n{\n"
                            "Level Part=CEntityBase\n{\nName=Bin\nVisible=1\nActive=1\n}\n"
                            "Level Part=CEntityBase\n{\nName=Lamp\nVisible=1\nActive=0\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    MapScreen screen(data, rules, map, options, 0, {});
    TextObject wait;
    CHECK(!readTextObject("CDelayAction\n{\nDelay=5\nNext Action=CActivateAction\n{\nTarget Name=Lamp\n}\n}\n", wait));
    TextObject drop;
    CHECK(!readTextObject("CDeleteAction\n{\nTarget Name=Bin\n}\n", drop));
    screen.runAction(&wait, -1, 0);
    screen.runAction(&drop);
    CHECK(screen.partState(0).deleted);
    ObjectIds ids;
    ids.avoid(*screen.map().object);
    OriginalGameState state;
    const std::unique_ptr<TextObject> layer = screen.originalLayer(ids, 0.0, "0x1", "0x2", state.on, nullptr);
    bool bin = false;
    for (const TextField &f : layer->object("Tree List")->fields)
        bin = bin || (f.object && f.object->value("Name") && *f.object->value("Name") == "Bin");
    CHECK(!bin);
    const TextObject *items = layer->object("Action Queue")->object("Items");
    CHECK(items && items->items().size() == 1 && *items->items()[0]->object->value("TriggerPart") == "");
}

void testWrittenOriginal(const std::filesystem::path &tmp) {
    // A map written as the original program saves one and read back as
    // its saves are: the officer a part of their own, chosen and on the
    // team's list, the enemy in its state, the times and the picture, the
    // references' list where the holder says; an update monitor's entry for
    // a part that isn't there taken out; the map's old selection ring left
    // out and the officer's own written, linked to them and held by the
    // data's Temporary Entity Manager; the officer unhurt, Cur Damage 0;
    // the guard's hurt past its Hit Points kept, unhurtable as it began.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tAction Queue=CActionQueue\n\t{\n\t\tItems=Array\n"
        "\t\t{\n\t\t\tItem Count=0\n\t\t}\n\t}\n\tHas Begin Been Called=0\n"
        "\tView Position=500.000000,500.000000\n\tPartial File Name=Mission 01/Test\n"
        "\tMonitor=CUpdateMonitorList\n\t{\n\t\tMonitor List=Array\n\t\t{\n\t\t\tItem Count=1\n"
        "\t\t\tUpdate Monitor Item=CUpdateMonitorInfo\n\t\t\t{\n\t\t\t\tUpdate Part=0x0BADBAD0 (CEntityBase)\n"
        "\t\t\t}\n\t\t}\n\t}\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Guard\n\t\t\tModel=Bodies/Body\n\t\t\tPosition X=900\n"
        "\t\t\tPosition Y=900\n\t\t\tCur Damage=120\n\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n"
        "\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n\t\t\t\t\tCurrent State=End Recharge\n\t\t\t\t}\n\t\t\t}\n\t\t}\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Watcher\n\t\t\tModel=Bodies/Body\n\t\t\tPosition X=700\n"
        "\t\t\tPosition Y=900\n\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n"
        "\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n\t\t\t\t\tCurrent State=Alert\n\t\t\t\t}\n\t\t\t}\n\t\t}\n"
        "\t\tLevel Part=CEntityAnimatedClient\n\t\t{\n\t\t\tName=Temporary Entity\n"
        "\t\t\tModel=Interface/Selection\n\t\t}\n"
        "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Bodies/Body.mdl16"] = modelFile("Body", 1, 1, 95.0f);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.id = "Ann";
    ann.firstName = "Ann";
    ann.bodyModel = "Bodies/Body";
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    MapScreen screen(data, rules, map, options, 0, {ann});
    screen.apply(Command::choose(0));

    ObjectIds ids;
    ids.avoid(*screen.map().object);
    OriginalSaveOut out;
    out.holderId = ids.next();
    out.playersId = ids.next();
    OriginalGameState state;
    state.dataId = ids.next();
    out.maps.push_back(screen.originalLayer(ids, 100.0, out.playersId, state.dataId, state.on, &state.rings));
    CHECK(out.maps.back() != nullptr && state.on.count("Ann") == 1 && state.rings.size() == 1);
    out.players.push_back(state.on["Ann"]);
    state.roster = {ann};
    state.team = {"Ann"};
    state.chosen = {"Ann"};
    state.mission = "Mission 01/Mission 01";
    state.missionTime = 30.0f;
    state.clock = 100.0;
    state.campaign.score = 250;
    state.discovered = {true, false};
    // A rescue of "$instigator", whom it's of named by then.
    TextObject manager;
    TextObject rescue;
    CHECK(!readTextObject("CMissionObjectiveManager\n{\n}\n", manager));
    CHECK(!readTextObject("CRescueMissionObjective\n{\nObjective Name=Rescue\nWhoToRescue=$instigator\n}\n", rescue));
    state.objectiveManager = &manager;
    Objective rescueAnn;
    rescueAnn.source = &rescue;
    rescueAnn.who = "Ann";
    state.objectives = {rescueAnn};
    out.data = originalGameData(state, ids);
    out.description = "Ann's save";
    out.mission = state.mission;
    out.missionName = "Test";
    out.missionTime = 30.0f;
    out.clock = 100.0;
    out.picture.w = 4;
    out.picture.h = 3;
    out.picture.rgba.assign(4 * 3 * 4, 255);
    const std::filesystem::path dsc = freeOriginalSavePath(tmp);
    CHECK(dsc.filename() == "SaveGame01.DSC");
    CHECK(!writeOriginalGame(dsc, out));
    CHECK(freeOriginalSavePath(tmp).filename() == "SaveGame02.DSC");

    SaveGame save;
    CHECK(!readOriginalSave(dsc, save));
    CHECK(save.name == "Ann's save" && save.campaign.mission == 1 && std::abs(save.missionTime - 30.0f) < 0.01f &&
          std::abs(save.campaign.time - 70.0f) < 0.01f && save.picture.w == 129 && save.picture.h == 96);
    OriginalGame game;
    CHECK(!readOriginalGame(dsc, game));
    CHECK(game.maps.size() == 1 && game.data && game.data->integer("Score").value_or(0) == 250);
    const TextObject *goal = game.data->object("Current Objectives")->object("Objectives")->object("Objective");
    CHECK(goal && *goal->value("WhoToRescue") == "Ann");
    const TextObject &layer = *game.maps[0];
    CHECK(layer.integer("Has Begin Been Called").value_or(0) == 1);
    const TextObject *officer = nullptr;
    const TextObject *guard = nullptr;
    const TextObject *watcher = nullptr;
    const TextObject *ring = nullptr;
    for (const TextField &f : layer.object("Tree List")->fields)
        if (f.object && f.value == "CEntityStarTrekTeamMember")
            officer = f.object.get();
        else if (f.object && f.value == "CEntityWalking" && *f.object->value("Name") == "Watcher")
            watcher = f.object.get();
        else if (f.object && f.value == "CEntityWalking")
            guard = f.object.get();
        else if (f.object && f.value == "CEntityAnimatedClient" && !ring)
            ring = f.object.get();
        else if (f.object)
            CHECK(false);
    CHECK(officer && officer->value("Team Member Info") && *officer->value("Team Member Info") == "Ann");
    CHECK(officer->number("Cur Damage") == 0.0);
    const std::string officerRef = *officer->value("Object ID") + " (CEntityStarTrekTeamMember)";
    const std::string ringRef = ring ? *ring->value("Object ID") + " (CEntityAnimatedClient)" : std::string();
    CHECK(ring && ring->value("Created By") && *ring->value("Created By") == officerRef);
    bool heard = false;
    for (const TextField *f : officer->object("Broadcaster")->object("Listener")->items())
        heard = heard || f->value == ringRef;
    CHECK(heard);
    const TextObject *entities = game.data->object("Temporary Entity Manager")->object("Temporary Entities");
    CHECK(entities->items().size() == 1 && *entities->items()[0]->object->value("Temporary Part") == ringRef);
    const std::string entityRef = *entities->items()[0]->object->value("Object ID") + " (CTemporaryEntity)";
    CHECK(ring->object("Broadcaster")->object("Listener")->items()[0]->value == entityRef);
    const std::vector<std::string> chosen = originalChosen(game);
    CHECK(chosen.size() == 1 && chosen[0] == *officer->value("Object ID"));
    CHECK(guard && guard->number("Cur Damage") == 120.0);
    CHECK(guard->object("Activity")->items()[0]->object->value("Current State") &&
          *guard->object("Activity")->items()[0]->object->value("Current State") == "End Recharge");
    // One alerted is written patrolling, to look for its target again.
    CHECK(watcher && *watcher->object("Activity")->items()[0]->object->value("Current State") == "Patrol");
    CHECK(layer.object("Monitor")->object("Monitor List")->integer("Item Count").value_or(0) == 1);

    // The references' list where the holder says, naming the officer's part.
    std::ifstream in(std::filesystem::path(dsc).replace_extension(".sav"), std::ios::binary);
    const std::string sav((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<uint8_t> text;
    CHECK(sav.size() > 8 && !inflateZlib(reinterpret_cast<const uint8_t *>(sav.data()) + 8, sav.size() - 8,
                                         size_t(uint8_t(sav[4])) | size_t(uint8_t(sav[5])) << 8 |
                                             size_t(uint8_t(sav[6])) << 16 | size_t(uint8_t(sav[7])) << 24,
                                         text));
    const std::string written(text.begin(), text.end());
    const size_t at = written.find("Referenced Object List Location=");
    const size_t list = std::strtoul(written.c_str() + at + 32, nullptr, 16);
    CHECK(written.compare(list, 18, "Referenced Objects") == 0);
    CHECK(written.find(*officer->value("Object ID"), list) != std::string::npos);
}

void testSavedUnderway() {
    // What an original's save had under way: an action queued a second on
    // from its clock, a series at its second action, Ann standing in the
    // gate she's already set off, and Bob alone chosen.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=100.000000,100.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityStarTrekTeamMember\n\t\t{\n\t\t\tObject ID=0x10\n\t\t\tModel=Bodies/Body\n"
        "\t\t\tPosition X=200\n\t\t\tPosition Y=100\n\t\t\tTeam Member Info=Ann\n\t\t\tUpdates Since Relocate=100\n\t\t}\n"
        "\t\tLevel Part=CEntityStarTrekTeamMember\n\t\t{\n\t\t\tObject ID=0x11\n\t\t\tModel=Bodies/Body\n"
        "\t\t\tPosition X=400\n\t\t\tPosition Y=100\n\t\t\tTeam Member Info=Bob\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Gate\n\t\t\tVisible=0\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CTouchingOvalTriggerAI\n\t\t\t\t{\n"
        "\t\t\t\t\tTriggered By Players=1\n\t\t\t\t\tTouching LayerPart=0x10 (CEntityStarTrekTeamMember)\n"
        "\t\t\t\t\tEnter Action=CActivateAction\n\t\t\t\t\t{\n\t\t\t\t\t\tTarget Name=Bell\n\t\t\t\t\t}\n"
        "\t\t\t\t\tX Radius=20\n\t\t\t\t\tYX Ratio=0.5\n\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tPosition X=200\n\t\t\tPosition Y=100\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Steps\n\t\t\tVisible=0\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CRelayAI\n\t\t\t\t{\n"
        "\t\t\t\t\tAction=CSeriesAction\n\t\t\t\t\t{\n\t\t\t\t\t\tAction=Array\n\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\tItem Count=2\n\t\t\t\t\t\t\tAction=CActivateAction\n\t\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\t\tTarget Name=First\n\t\t\t\t\t\t\t}\n\t\t\t\t\t\t\tAction=CActivateAction\n\t\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\t\tTarget Name=Second\n\t\t\t\t\t\t\t}\n\t\t\t\t\t\t}\n"
        "\t\t\t\t\t\tNext Action Index=1\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n"
        "\t\tLevel Part=CRenderablePolygon\n\t\t{\n\t\t\tName=Arrow\n\t\t\tActive=0\n"
        "\t\t\tPolygon=10, 10, 20, 10, 20, 20, 10\n\t\t}\n"
        "\t\tLevel Part=CRenderablePolygon\n\t\t{\n\t\t\tName=Bell\n\t\t\tActive=0\n"
        "\t\t\tPolygon=10, 10, 20, 10, 20, 20, 10\n\t\t}\n"
        "\t\tLevel Part=CRenderablePolygon\n\t\t{\n\t\t\tName=First\n\t\t\tActive=0\n"
        "\t\t\tPolygon=10, 10, 20, 10, 20, 20, 10\n\t\t}\n"
        "\t\tLevel Part=CRenderablePolygon\n\t\t{\n\t\t\tName=Second\n\t\t\tActive=0\n"
        "\t\t\tPolygon=10, 10, 20, 10, 20, 20, 10\n\t\t}\n"
        "\t}\n"
        "\tAction Queue=CActionQueue\n\t{\n\t\tItems=Array\n\t\t{\n\t\t\tItem Count=1\n"
        "\t\t\tItem=CActionQueueItem\n\t\t\t{\n\t\t\t\tTime To Execute=101\n"
        "\t\t\t\tAction=CActivateAction\n\t\t\t\t{\n\t\t\t\t\tTarget Name=Arrow\n\t\t\t\t}\n"
        "\t\t\t\tInstigator=0x10 (CEntityStarTrekTeamMember)\n\t\t\t\tTriggerPart=\n\t\t\t}\n\t\t}\n\t}\n"
        "}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Bodies/Body.mdl16"] = modelFile("Body", 1, 1, 95.0f);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.id = ann.firstName = "Ann";
    ann.bodyModel = "Bodies/Body";
    TeamMember bob = ann;
    bob.id = bob.firstName = "Bob";
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    MapScreen screen(data, rules, map, options, 0, {ann, bob}, {}, nullptr, true);
    screen.restoreTeam();
    screen.restoreUnderway(100.0, {"0x11"});
    CHECK(!screen.officers()[0].chosen && screen.officers()[1].chosen && screen.selected() == 1);
    uint64_t now = 0;
    screen.update(now += 50);
    for (int i = 0; i < 10; ++i)
        screen.update(now += 50);
    CHECK(!screen.partState(4).active && !screen.partState(5).active);
    while (now < 1500)
        screen.update(now += 50);
    CHECK(screen.partState(4).active && !screen.partState(5).active);
    TextObject relay;
    CHECK(!readTextObject("CTriggerRelayAction\n{\n\tRelay Name=Steps\n}\n", relay));
    screen.runAction(&relay);
    CHECK(!screen.partState(6).active && screen.partState(7).active);
}

void testVoiceKept() {
    // A dialog's voice-over half played as the game's saved goes on from
    // there as it's loaded.
    std::vector<uint8_t> wav = {'R', 'I', 'F', 'F', 0,  0, 0,   0,   'W', 'A',  'V',  'E',  'f',  'm',  't',
                                ' ', 16,  0,   0,   0,  1, 0,   1,   0,   0x22, 0x56, 0,    0,    0x44, 0xac,
                                0,   0,   2,   0,   16, 0, 'd', 'a', 't', 'a',  0x88, 0x58, 0x01, 0};
    wav.resize(wav.size() + 22050 * 4, 1); // two seconds of mono 16-bit at 22050
    const uint32_t riff = uint32_t(wav.size() - 8);
    for (int i = 0; i < 4; ++i)
        wav[size_t(4 + i)] = uint8_t(riff >> (8 * i));
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tTree List=CSortList2D\n\t{\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Levels/Mission 01/Line1.ogg"] = wav;
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember officer;
    officer.firstName = "Ann";
    audio::Mixer mixer(22050);
    MapScreen screen(data, rules, map, options, 0, {officer}, {}, &mixer);
    TextObject dialog;
    CHECK(!readTextObject("CInfoDialogAction\n{\n\tScript=Mission 01/Mission 01\n\tLine=Line1\n"
                          "\tWho is speaking=Data\n}\n",
                          dialog));
    screen.runAction(&dialog);
    CHECK(mixer.isTypePlaying(audio::SoundType::kSpeech));
    std::vector<int16_t> out(size_t(22050 + 100) * 2); // stereo
    mixer.mix(out.data(), 22050);
    StateIo saved;
    screen.stateRoots("Test|", saved);
    screen.state(saved);

    audio::Mixer other(22050);
    MapScreen back(data, rules, map, options, 0, {officer}, {}, &other, true);
    StateIo in(saved.data(), [&](const std::string &name) -> const TextObject * {
        return name.starts_with("Test|") ? back.stateRoot(name.substr(5)) : nullptr;
    });
    back.state(in);
    CHECK(!in.failed() && other.isTypePlaying(audio::SoundType::kSpeech));
    // Half through: a second more ends it.
    other.mix(out.data(), 22050 + 100);
    CHECK(!other.isTypePlaying(audio::SoundType::kSpeech));
}

void testCharacterDialog() {
    // A line said by its instigator: Ann, in her own words and her own
    // recording (a second long) from the script and the sounds named after
    // her; Bob, with none of his own, the action's line and its voice-over
    // under Levels (two seconds), both with their heads (0x4df8e0).
    const auto wav = [](int samples) {
        std::vector<uint8_t> w = {'R', 'I', 'F', 'F', 0,  0, 0,   0,   'W', 'A',  'V',  'E', 'f', 'm',  't',
                                  ' ', 16,  0,   0,   0,  1, 0,   1,   0,   0x22, 0x56, 0,   0,   0x44, 0xac,
                                  0,   0,   2,   0,   16, 0, 'd', 'a', 't', 'a',  0,    0,   0,   0};
        const uint32_t bytes = uint32_t(samples) * 2;
        for (int i = 0; i < 4; ++i)
            w[size_t(40 + i)] = uint8_t(bytes >> (8 * i));
        w.resize(w.size() + bytes, 1);
        const uint32_t riff = uint32_t(w.size() - 8);
        for (int i = 0; i < 4; ++i)
            w[size_t(4 + i)] = uint8_t(riff >> (8 * i));
        return w;
    };
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tTree List=CSortList2D\n\t{\n\t}\n}\n";
    const std::string mission = ":Line1\r\nWe're pinned down.\r\n";
    const std::string own = ":Line1\r\nAnn here, pinned down.\r\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Levels/Mission 01/Mission 01.RDS"] = std::vector<uint8_t>(mission.begin(), mission.end());
    data.files["Levels/Ann Lee.RDS"] = std::vector<uint8_t>(own.begin(), own.end());
    data.files["Levels/Mission 01/Line1.ogg"] = wav(22050 * 2);
    data.files["Character/Sounds/Ann Lee/Missions/Mission 01/Line1.ogg"] = wav(22050);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.lastName = "Lee";
    TeamMember bob;
    bob.firstName = "Bob";
    audio::Mixer mixer(22050);
    MapScreen screen(data, rules, map, options, 0, {ann, bob}, {}, &mixer);
    TextObject dialog;
    CHECK(!readTextObject("CCharacterDialogAction\n{\n\tScript=Mission 01/Mission 01\n\tLine=Line1\n"
                          "\tWho is speaking=!None\n\tTarget=$Instigator\n}\n",
                          dialog));
    std::vector<int16_t> out(size_t(22050) * 2 * 2);
    const auto spokeFor = [&](int samples) {
        mixer.mix(out.data(), samples);
        return mixer.isTypePlaying(audio::SoundType::kSpeech);
    };
    screen.runAction(&dialog, 0);
    CHECK(screen.dialogText() == "Ann here, pinned down." && !spokeFor(22050 + 2205));
    screen.runAction(&dialog, 1);
    CHECK(screen.dialogText() == "We're pinned down." && spokeFor(22050 + 2205));
    // Nobody's: the action's own line, typed out at 90 characters a
    // second, time stopped or not, but not under a window (0x568d68,
    // 0x5b59a8).
    screen.update(1000);
    screen.runAction(&dialog, -1);
    CHECK(screen.dialogText() == "We're pinned down." && screen.dialogTyped() == 0);
    screen.update(1100);
    CHECK(screen.dialogTyped() == 9);
    screen.setPaused(true);
    screen.update(1150);
    CHECK(screen.dialogTyped() == 13);
    screen.setHeld(true);
    screen.update(1200);
    CHECK(screen.dialogTyped() == 13);
    screen.setHeld(false);
    screen.update(1300);
    CHECK(screen.dialogTyped() == 18);
}

void testOwnLines() {
    // Ann chosen by a click says a Select line (a second long), heard by
    // the player who chose her alone; hurt, a Damage line, none over it
    // while it plays, and none as she falls (0x481820, 0x481690).
    const auto wav = [](int samples) {
        std::vector<uint8_t> w = {'R', 'I', 'F', 'F', 0,  0, 0,   0,   'W', 'A',  'V',  'E', 'f', 'm',  't',
                                  ' ', 16,  0,   0,   0,  1, 0,   1,   0,   0x22, 0x56, 0,   0,   0x44, 0xac,
                                  0,   0,   2,   0,   16, 0, 'd', 'a', 't', 'a',  0,    0,   0,   0};
        const uint32_t bytes = uint32_t(samples) * 2;
        for (int i = 0; i < 4; ++i)
            w[size_t(40 + i)] = uint8_t(bytes >> (8 * i));
        w.resize(w.size() + bytes, 1);
        const uint32_t riff = uint32_t(w.size() - 8);
        for (int i = 0; i < 4; ++i)
            w[size_t(4 + i)] = uint8_t(riff >> (8 * i));
        return w;
    };
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tTree List=CSortList2D\n\t{\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Character/Sounds/Ann Lee/Select/Yes Sir.ogg"] = wav(22050);
    data.files["Character/Sounds/Ann Lee/Damage/Argh.ogg"] = wav(22050);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n}\n", rules));
    GameOptions options;
    options.pauseWhenHit = false;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.lastName = "Lee";
    audio::Mixer mixer(22050);
    MapScreen screen(data, rules, map, options, 0, {ann}, {}, &mixer);
    std::vector<int16_t> out(size_t(22050) * 2 * 2);
    const auto speaking = [&](int samples) {
        mixer.mix(out.data(), samples);
        return mixer.isTypePlaying(audio::SoundType::kSpeech);
    };
    screen.setPlayers(2, 0);
    Command theirs = Command::choose(0);
    theirs.player = 1;
    CHECK(screen.apply(theirs) && !speaking(1));
    CHECK(screen.apply(Command::choose(0)) && speaking(1) && !speaking(22050));
    ItemDefinition phaser;
    phaser.weaponDamage = 30.0f;
    screen.hurtOfficer(0, phaser, false);
    const audio::SoundHandle line = screen.officers()[0].hurtLine;
    CHECK(line != audio::kNoSound && speaking(1));
    screen.hurtOfficer(0, phaser, false);
    CHECK(screen.officers()[0].hurtLine == line);
    CHECK(!speaking(22050));
    screen.hurtOfficer(0, phaser, false);
    CHECK(screen.officers()[0].hurtLine != line && speaking(1) && !speaking(22050));
    // Falling, nothing.
    screen.hurtOfficer(0, phaser, false);
    CHECK(!screen.officers()[0].alive() && !speaking(1));
}

void testInfoAndFailLines() {
    // Ann's recording of an item, and her lines as she can't do what's
    // asked: her Science one, or for a class she has none for, her Generic
    // one; heard only while she's chosen (0x481460, 0x481370, 0x5b8d30).
    // Without voice-overs, her script's line, as long as the recording.
    const auto wav = [](int samples) {
        std::vector<uint8_t> w = {'R', 'I', 'F', 'F', 0,  0, 0,   0,   'W', 'A',  'V',  'E', 'f', 'm',  't',
                                  ' ', 16,  0,   0,   0,  1, 0,   1,   0,   0x22, 0x56, 0,   0,   0x44, 0xac,
                                  0,   0,   2,   0,   16, 0, 'd', 'a', 't', 'a',  0,    0,   0,   0};
        const uint32_t bytes = uint32_t(samples) * 2;
        for (int i = 0; i < 4; ++i)
            w[size_t(40 + i)] = uint8_t(bytes >> (8 * i));
        w.resize(w.size() + bytes, 1);
        const uint32_t riff = uint32_t(w.size() - 8);
        for (int i = 0; i < 4; ++i)
            w[size_t(4 + i)] = uint8_t(riff >> (8 * i));
        return w;
    };
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tTree List=CSortList2D\n\t{\n\t}\n}\n";
    const std::string own = ":Computer Systems\r\nAnn's notes on computers.\r\n:Science Not mine\r\nNot mine.\r\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Levels/Ann Lee.RDS"] = std::vector<uint8_t>(own.begin(), own.end());
    data.files["Character/Sounds/Ann Lee/Info/Computer Systems.ogg"] = wav(22050);
    data.files["Character/Sounds/Ann Lee/Fail/Science/Not mine.ogg"] = wav(22050);
    data.files["Character/Sounds/Ann Lee/Fail/Generic/Hmm.ogg"] = wav(22050);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n}\n", rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.lastName = "Lee";
    audio::Mixer mixer(22050);
    MapScreen screen(data, rules, map, options, 0, {ann}, {}, &mixer);
    screen.apply(Command::choose(0));
    std::vector<int16_t> out(size_t(22050) * 2 * 2);
    const auto speaking = [&](int samples) {
        mixer.mix(out.data(), samples);
        return mixer.isTypePlaying(audio::SoundType::kSpeech);
    };
    TextObject info;
    TextObject science;
    TextObject medical;
    CHECK(
        !readTextObject("CPlayItemInfoSoundAction\n{\n\tWho to Play=$Instigator\n\tItem=Computer Systems\n}\n", info));
    CHECK(!readTextObject("CPlayClassFailSoundAction\n{\n\tWho to Play=$Instigator\n\tClass=Science\n}\n", science));
    CHECK(!readTextObject("CPlayClassFailSoundAction\n{\n\tWho to Play=$Instigator\n\tClass=Medical\n}\n", medical));
    // Not chosen (taken away with Shift): nothing.
    screen.apply(Command::choose(0, true));
    screen.runAction(&info, 0);
    CHECK(!speaking(1));
    screen.apply(Command::choose(0));
    (void)speaking(22050 * 2);
    screen.runAction(&info, 0);
    CHECK(speaking(1) && !speaking(22050));
    screen.runAction(&science, 0);
    CHECK(speaking(1) && !speaking(22050));
    screen.runAction(&medical, 0);
    CHECK(speaking(1) && !speaking(22050) && screen.dialogText().empty());
    // Without voice-overs, written.
    options.playVoiceovers = false;
    MapScreen quiet(data, rules, map, options, 0, {ann}, {}, &mixer);
    quiet.apply(Command::choose(0));
    (void)speaking(22050 * 2);
    quiet.runAction(&info, 0);
    CHECK(quiet.dialogText() == "Ann's notes on computers." && !speaking(1));
    quiet.runAction(&science, 0);
    CHECK(quiet.dialogText() == "Not mine.");
}

void testNumberKeys() {
    // The keys 1 to 6 (0x5c8800): 2 chooses Bo alone, again brings the
    // view to him; Ctrl+1 keeps Ann and Bo as group 1, Shift+1 chooses it
    // again, kept in a save, Shift+2 (never kept) does nothing; a camera
    // script playing, nothing; nor for an officer another player has.
    // Ctrl+S asks for the keyboard's settings, a script playing or not
    // (0x5c8980).
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,500.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=500\n"
        "\t\t\tPosition Y=500\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 2\n\t\t\tPosition X=900\n"
        "\t\t\tPosition Y=800\n\t\t}\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bo = ann;
    bo.firstName = "Bo";
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    screen.apply(Command::choose(0));
    const auto &o = screen.officers();
    screen.moveCamera(500.0f, 500.0f);
    const float start = screen.cameraX();
    // The characters typed choose and call back; Ctrl goes by the key's
    // place, the top row's 1 at 0x1e, whatever it types.
    const auto type = [](MapScreen &on, char c) {
        Event ev;
        ev.type = EventType::kTextInput;
        ev.text[0] = c;
        on.handleEvent(ev, nullptr, 0);
    };
    const auto ctrl = [](MapScreen &on, int digit, uint32_t key) {
        Event ev;
        ev.type = EventType::kKeyDown;
        ev.key = key;
        ev.place = uint16_t(0x1e + digit - 1);
        ev.mods = keymod::kCtrl;
        on.handleEvent(ev, nullptr, 0);
        ev.type = EventType::kKeyUp;
        ev.mods = 0;
        on.handleEvent(ev, nullptr, 0);
    };
    CHECK(o[0].chosen && !o[1].chosen);
    type(screen, '2');
    CHECK(!o[0].chosen && o[1].chosen && screen.cameraX() == start);
    type(screen, '2');
    CHECK(o[1].chosen && screen.cameraX() != start);
    screen.apply(Command::choose(0, true));
    // A French layout's top-row 1 types &; with Ctrl it keeps group 1.
    ctrl(screen, 1, '&');
    screen.apply(Command::choose(0));
    type(screen, '@');
    CHECK(o[0].chosen && !o[1].chosen);
    type(screen, '!');
    CHECK(o[0].chosen && o[1].chosen);
    // The & itself, and a 1 typed with Ctrl still held, do nothing more.
    screen.apply(Command::choose(1));
    type(screen, '&');
    CHECK(!o[0].chosen && o[1].chosen);
    Event held;
    held.type = EventType::kKeyDown;
    held.key = key::kLCtrl;
    held.mods = keymod::kCtrl;
    screen.handleEvent(held, nullptr, 0);
    type(screen, '1');
    CHECK(!o[0].chosen && o[1].chosen);
    held.type = EventType::kKeyUp;
    held.mods = 0;
    screen.handleEvent(held, nullptr, 0);

    StateIo saved;
    screen.stateRoots("Test|", saved);
    screen.state(saved);
    MapScreen back(data, rules, map, options, 0, {ann, bo});
    StateIo in(saved.data(), [&](const std::string &name) -> const TextObject * {
        return name.starts_with("Test|") ? back.stateRoot(name.substr(5)) : nullptr;
    });
    back.state(in);
    CHECK(!in.failed());
    back.apply(Command::choose(1));
    type(back, '!');
    CHECK(back.officers()[0].chosen && back.officers()[1].chosen);

    // A camera script playing.
    screen.apply(Command::choose(0));
    TextObject script;
    CHECK(!readTextObject("CAddCameraScriptAction\n{\n\tScript=CCameraScriptManager\n\t{\n"
                          "\tCamera Script Array=Array\n\t{\n\t\tArray Count=1\n"
                          "\t\tArray Item=CCameraScript\n\t\t{\n\t\t\tWhere To Pan=Away Team Spawn Point 2\n"
                          "\t\t\tTime To Pan=5\n\t\t\tTime To Wait=1\n\t\t}\n\t}\n\t}\n}\n",
                          script));
    screen.runAction(&script);
    type(screen, '!');
    type(screen, '2');
    CHECK(o[0].chosen && !o[1].chosen);
    Event ctrlS;
    ctrlS.type = EventType::kKeyDown;
    ctrlS.key = 's';
    ctrlS.mods = keymod::kCtrl;
    CHECK(screen.handleEvent(ctrlS, nullptr, 0) == MapScreen::Choice::kKeyboard);
    CHECK(screen.apply(Command::plain(Command::Kind::kSkip)));
    ctrlS.mods = 0;
    CHECK(screen.handleEvent(ctrlS, nullptr, 0) == MapScreen::Choice::kNone);
    // Another player's Bo: neither his key nor the group takes him.
    screen.setPlayers(2, 0);
    Command theirs = Command::choose(1);
    theirs.player = 1;
    screen.apply(theirs);
    CHECK(!screen.apply(Command::numberKey(1)) && !o[1].chosen);
    type(screen, '!');
    CHECK(o[0].chosen && !o[1].chosen);
}

void testSpawnPoints() {
    // Ann, a scientist, at "science 1" before the away team's points,
    // which doesn't turn her (Set Facing Angle 0); Bob at Away Team Spawn
    // Point 1, turned to its 90 degrees, direction 3; Cy at point 2,
    // without a Facing Angle: 180, direction 6 (0x5bc2b0, 0x415c2d).
    const auto point = [](const std::string &name, int x, const std::string &ai) {
        return "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=" + name +
               "\n\t\t\tVisible=0\n\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n"
               "\t\t\t\tActivity=CSpawnPointAI\n\t\t\t\t{\n" +
               ai + "\t\t\t\t}\n\t\t\t}\n\t\t\tPosition X=" + std::to_string(x) + "\n\t\t\tPosition Y=500\n\t\t}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,500.000000\n"
        "\tTree List=CSortList2D\n\t{\n" +
        point("Away Team Spawn Point 1", 500, "\t\t\t\t\tFacing Angle=90\n\t\t\t\t\tSet Facing Angle=1\n") +
        point("Away Team Spawn Point 2", 550, "") +
        point("science 1", 600, "\t\t\t\t\tFacing Angle=270\n\t\t\t\t\tSet Facing Angle=0\n") + "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.field = "Science";
    TeamMember bob;
    bob.firstName = "Bob";
    bob.field = "Security";
    TeamMember cy;
    cy.firstName = "Cy";
    MapScreen screen(data, rules, map, options, 0, {ann, bob, cy});
    const auto &o = screen.officers();
    CHECK(o[0].x == 600.0f && o[0].direction == 0);
    CHECK(o[1].x == 500.0f && o[1].direction == 3);
    CHECK(o[2].x == 550.0f && o[2].direction == 6);
}

void testPauseWhenHit() {
    // Two officers, Ann at Away Team Spawn Point 1 in the view's middle,
    // Bea at her own spawn point far off it, not at point 2. The first
    // hit stops time and runs the First Hit Action, once; after it, a hit
    // in the view doesn't, and one out of it does.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,500.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tVisible=0\n"
        "\t\t\tPosition X=500\n\t\t\tPosition Y=500\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=bea Spawn Point\n\t\t\tVisible=0\n"
        "\t\t\tPosition X=1800\n\t\t\tPosition Y=1800\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 2\n\t\t\tVisible=0\n"
        "\t\t\tPosition X=520\n\t\t\tPosition Y=520\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Helped\n\t\t\tVisible=1\n\t\t\tActive=0\n\t\t}\n"
        "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n\tFirst Hit Action=CActivateAction\n\t{\n"
                          "\t\tTarget Name=Helped\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bea;
    bea.firstName = "Bea";
    MapScreen screen(data, rules, map, options, 0, {ann, bea});
    CHECK(screen.officers()[1].x == 1800.0f);
    screen.officerHit(0);
    CHECK(screen.paused() && !options.showPauseHelp && screen.partState(3).active);
    screen.setPaused(false);
    screen.officerHit(0);
    CHECK(!screen.paused());
    screen.officerHit(1);
    CHECK(screen.paused());
    options.pauseWhenHit = false;
    screen.setPaused(false);
    screen.officerHit(1);
    CHECK(!screen.paused());
}

void testFoes() {
    // A freed prisoner (Electronic Equipment, after Enemy) with a disruptor
    // sees a guard (Enemy, after the team) 200 away: alerted, then it shoots
    // the guard, which doesn't shoot back, its Valid Targets not naming
    // the prisoner.
    const auto guard = [](const std::string &name, int x, const std::string &category, const std::string &targets,
                          const std::string &weapon) {
        return "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=" + name +
               "\n\t\t\tVisible=1\n\t\t\tActive=1\n\t\t\tCategory=" + category +
               "\n\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
               "\t\t\t\t\tAlert=CBorgStateAlert\n\t\t\t\t\t{\n\t\t\t\t\t\tAlert Time=0.5\n\t\t\t\t\t}\n"
               "\t\t\t\t\tInactive=CBorgStateInactive\n\t\t\t\t\t{\n\t\t\t\t\t\tPlaySequenceBehavior=\n"
               "\t\t\t\t\t\t{\n\t\t\t\t\t\t\tSequence=shutdown\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n"
               "\t\t\t\t\tTargeting=CBorgSetClosestTarget\n\t\t\t\t\t{\n"
               "\t\t\t\t\t\tVision Cone=360\n\t\t\t\t\t\tValid Targets=" +
               targets + "\n\t\t\t\t\t}\n\t\t\t\t\tCurrent State=Patrol\n\t\t\t\t}\n\t\t\t}\n" +
               (weapon.empty() ? std::string()
                               : "\t\t\tInventory=CInventory\n\t\t\t{\n\t\t\t\tInventory List=Array\n\t\t\t\t{\n"
                                 "\t\t\t\t\tItem Count=1\n\t\t\t\t\tItem=CStarTrekEnergyWeaponInventoryItem\n"
                                 "\t\t\t\t\t{\n\t\t\t\t\t\tDefinition Index=" +
                                     weapon + "\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n") +
               "\t\t\tModel=Characters/Guard\n\t\t\tPosition X=" + std::to_string(x) +
               "\n\t\t\tPosition Y=500\n\t\t}\n";
    };
    const std::string zax = "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,500.000000\n"
                            "\tTree List=CSortList2D\n\t{\n" +
                            guard("Prisoner", 400, "Electronic Equipment", "Enemy", "Disruptor") +
                            guard("Guard", 600, "Enemy", "Player,Team Member", "Disruptor") + "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1, 100.0f);
    const std::string disruptor =
        "CStarTrekInventoryItemDefinition\n{\n\tWeapon Damage=30\n\tReuse Delay=1\n"
        "\tItem Range=375\n\tMax Shoot Angle=10\n\tDischarge Action=CShootEnergyWeaponAction\n\t{\n\t}\n}\n";
    data.files["Inventory/Item Definitions/Disruptor.txt"] = std::vector<uint8_t>(disruptor.begin(), disruptor.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    MapScreen screen(data, rules, map, options, 0);
    const auto &enemies = screen.enemies();
    uint64_t now = 0;
    screen.update(now += 50);
    CHECK(enemies[0].state == "Alert" && enemies[0].foe == 1 && enemies[1].state == "Patrol");
    while (now < 3000)
        screen.update(now += 50);
    CHECK(enemies[0].state == "Attack" && enemies[1].health < 100.0f && enemies[1].foe == -1);
    // Deactivated, the prisoner shuts down and stops; activated, it's back
    // in the state it was in.
    TextObject off;
    CHECK(!readTextObject("CSendDeactivateAIMessage\n{\nTarget=Prisoner\n}\n", off));
    screen.runAction(&off);
    CHECK(enemies[0].state == "Inactive" && enemies[0].foe == -1);
    const float health = enemies[1].health;
    while (now < 6000)
        screen.update(now += 50);
    CHECK(enemies[0].state == "Inactive" && enemies[1].health == health);
    TextObject on;
    CHECK(!readTextObject("CSendActivateAIMessage\n{\nTarget=Prisoner\n}\n", on));
    screen.runAction(&on);
    CHECK(enemies[0].state == "Attack");
    // Made to investigate, the guard looks about where it is.
    TextObject force;
    CHECK(!readTextObject("CForceStateChangeAction\n{\nTarget=Guard\nState=Investigate\n}\n", force));
    screen.runAction(&force);
    CHECK(enemies[1].state == "Investigate");
}

void testHostage() {
    // Bea's spawn point lays her out and gives her a process for a
    // hypospray, then takes her off the team: she stays where she is, a
    // part in her place. Ann with a hypospray uses it on her: she walks
    // over, uses one up, and Bea's back on the team where she lay.
    const std::string spawn =
        "Spawn Action=CMultipleActionsAction\n{\nAction=Array\n{\nItem Count=3\n"
        "Action=CAddAIAction\n{\nTarget Name=$instigator\nAI=CTemporaryTaskAI\n{\n"
        "Temporary AI=CBehaviorActivity\n{\nBehavior Queue=CEntityBehaviorQueue\n{\nBehavior=Array\n{\n"
        "Item Count=1\nBehavior=CEntityBehaviorPlaySequenceOnce\n{\nSequence=dead\nDone Sequence=dead\n}\n}\n}\n}\n}\n}\n"
        "Action=CAddAIAction\n{\nTarget Name=$Instigator\nAI=CProcessListAI\n{\nProcess=Array\n{\nItem Count=1\n"
        "Process=CProcess\n{\nProcess Type=Hypospray Use\nRequired Selected Item=Hypospray\n"
        "Required Item In Inventory=Hypospray\nProcess Activity=Array\n{\nItem Count=1\n"
        "Process Activity=CGotoRadiusAI\n{\nDestination=$trigger\nRadius=30\nDone action=CMultipleActionsAction\n{\n"
        "Action=Array\n{\nItem Count=2\nAction=CUseInventoryItemAction\n{\nInventory Item Definition=Hypospray\n"
        "Count=1\n}\nAction=CAddToTeamAction\n{\nWho To Add=$trigger\n}\n}\n}\n}\n}\n}\n}\n}\n}\n"
        "Action=CRemoveFromTeamAction\n{\nWho To Remove=$Instigator\n}\n}\n}\n";
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,500.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nVisible=0\nPosition X=400\nPosition Y=500\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 2\nVisible=0\nActivity=Array\n{\nItem Count=1\n"
        "Activity=CSpawnPointAI\n{\n" +
        spawn + "}\n}\nPosition X=600\nPosition Y=500\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    ModelLook laid;
    laid.sequence = "dead";
    data.files["Cache/Models/Characters/Body.mdl16"] = modelFile("Body", 1, 1, 100.0f, {}, 0.0f, false, 0.0f, laid);
    // Its Process Type is what a part's process for it is found by
    // (0x43d1be).
    const std::string hypospray = "CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\n"
                                  "Process=CProcess\n{\nProcess Type=Hypospray Use\n}\n"
                                  "Discharge Action=CGiveHealthWeaponAction\n{\nHealth action=CGiveHealthAction\n{\n"
                                  "Health=30\n}\n}\n}\n";
    data.files["Inventory/Item Definitions/Hypospray.txt"] = std::vector<uint8_t>(hypospray.begin(), hypospray.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Hypospray", 3}};
    TeamMember bea;
    bea.firstName = "Bea";
    bea.bodyModel = "Characters/Body";
    MapScreen screen(data, rules, map, options, 0, {ann, bea});
    const auto &officers = screen.officers();
    float x = 0.0f;
    float y = 0.0f;
    CHECK(!officers[1].present && officers[1].standIn >= 0 && screen.partPosition("Bea", x, y) && x == 600.0f);
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    drawOnce(screen, 0);
    CHECK(screen.apply(Command::useItem(600.0f, 500.0f)));
    uint64_t now = 0;
    while (now < 10000 && !officers[1].present)
        screen.update(now += 50);
    CHECK(officers[1].present && officers[1].x == 600.0f && officers[0].items[0].count == 2);
    CHECK(screen.partState(size_t(2)).deleted);
}

void testPickUp() {
    // The chip's process is its model's (Mission 11's isolinear chip, a
    // map part with no AIs of its own): clicked, Ann walks within its
    // Radius, is given the chip, and it goes. The cup's needs the cup
    // carried already: its Fail Pickup Action runs, and it stays.
    const auto pickUp = [](const std::string &item, bool mustHave) {
        return "CProcessListAI\n{\nProcess=Array\n{\nItem Count=1\nProcess=CProcess\n{\nProcess Type=Use\n"
               "Process Activity=Array\n{\nItem Count=1\nProcess Activity=CGotoRadiusAndGiveItemAI\n{\n"
               "Destination=$trigger\nRadius=20\nY to X Ratio=0.712766\nMust Have Item=" +
               std::string(mustHave ? "1" : "0") +
               "\nItem to Give=CGiveInventoryItemDefinitionAction\n{\nInventory Item Definition=" + item +
               "\nCount=1\n}\nTest Pickup Action=CCheckCategoryAction\n{\nWho to Check=$Instigator\n"
               "Category to Check=Player,Team Member\n}\n"
               "Fail Pickup Action=CDeleteAction\n{\nTarget Name=Failed\n}\n}\n}\n}\n}\n}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,500.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nVisible=0\nPosition X=400\nPosition Y=500\n}\n"
        "Level Part=CEntityAnimated\n{\nModel=Items/Chip\nPosition X=520\nPosition Y=500\n}\n"
        "Level Part=CEntityAnimated\n{\nModel=Items/Cup\nPosition X=480\nPosition Y=520\n}\n"
        "Level Part=CEntityBase\n{\nName=Failed\nVisible=0\nPosition X=0\nPosition Y=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Gate\nVisible=0\nPosition X=0\nPosition Y=0\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    ModelLook chip;
    chip.activity = {pickUp("Chip", false)};
    data.files["Cache/Models/Items/Chip.mdl16"] = modelFile("Chip", 1, 1, 0.0f, {}, 0.0f, false, 0.0f, chip);
    ModelLook cup;
    cup.activity = {pickUp("Cup", true)};
    data.files["Cache/Models/Items/Cup.mdl16"] = modelFile("Cup", 1, 1, 0.0f, {}, 0.0f, false, 0.0f, cup);
    for (const char *name : {"Chip", "Cup"}) {
        const std::string item = "CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\n}\n";
        data.files["Inventory/Item Definitions/" + std::string(name) + ".txt"] =
            std::vector<uint8_t>(item.begin(), item.end());
    }
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    const auto &officers = screen.officers();
    screen.apply(Command::choose(0));
    drawOnce(screen, 0);
    CHECK(screen.partAt(520.0f, 500.0f) == 1);
    CHECK(screen.apply(Command::actionClick(520.0f, 500.0f)));
    uint64_t now = 0;
    while (now < 10000 && !screen.partState(size_t(1)).deleted)
        screen.update(now += 50);
    const auto carries = [&](const std::string &name) {
        return std::any_of(officers[0].items.begin(), officers[0].items.end(),
                           [&](const auto &h) { return h.name == name; });
    };
    CHECK(screen.partState(size_t(1)).deleted && carries("Chip"));
    const float dx = officers[0].x - 520.0f;
    const float dy = (officers[0].y - 500.0f) / 0.712766f;
    CHECK(dx * dx + dy * dy <= 30.0f * 30.0f);
    drawOnce(screen, now);
    CHECK(screen.apply(Command::actionClick(480.0f, 520.0f)));
    while (now < 20000 && !screen.partState(size_t(3)).deleted)
        screen.update(now += 50);
    CHECK(screen.partState(size_t(3)).deleted && !screen.partState(size_t(2)).deleted && !carries("Cup"));
    // The gate asks what its $Instigator carries (Mission 11's): one chip
    // isn't two.
    const auto gate = [&](int count) {
        TextObject open;
        CHECK(!readTextObject("CConditionalAction\n{\nTry Action=CCheckForInventoryItemAction\n{\n"
                              "Inventory Item Definition=Chip\nCount=" +
                                  std::to_string(count) +
                                  "\n}\nSucceed Action=CDeleteAction\n{\nTarget Name=Gate\n}\n}\n",
                              open));
        screen.runAction(&open, 0);
        return screen.partState(size_t(4)).deleted;
    };
    CHECK(!gate(2) && gate(1));
}

void testReplaceTeam() {
    // The map's First Load Action makes the team anew: only Bo on it, the
    // others parts where they stand (Mission 06's Bridge, Marcus Refelian
    // alone). Asked for once, as the map first goes on.
    const std::string zax =
        "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=500.000000,500.000000\n"
        "First Load Action=CReplaceTeamAction\n{\nTeam List=Array\n{\nItem Count=1\nTeam Member=Bo\n}\n"
        "New Spawn Point Name=Bo Spawn Point\nDelete Old Team=0\n}\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=100\nPosition Y=100\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 2\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bo;
    bo.firstName = "Bo";
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    screen.update(50);
    std::vector<TeamReplacement> asked = screen.takeReplacements();
    CHECK(asked.size() == 1 && (asked[0].names == std::vector<std::string>{"Bo"}));
    CHECK(asked[0].spawnPoint == "Bo Spawn Point" && !asked[0].deleteOld);
    screen.update(100);
    CHECK(screen.takeReplacements().empty());
    // What the mission does with it: all off, from the last, then Bo back
    // where he stood; Ann a part in her place, off the bar.
    CHECK(screen.officerNamed("bo") == 1 && screen.officerNamed("Cy") < 0);
    screen.takeOffTeam(1, false);
    screen.takeOffTeam(0, false);
    CHECK((screen.progress()->offTeam == std::vector<int>{1, 0}));
    CHECK(screen.barOrder().empty() && screen.bringBack(1));
    CHECK((screen.barOrder() == std::vector<int>{1}));
    const auto &officers = screen.officers();
    CHECK(officers[1].present && officers[1].x == 300.0f && !officers[0].present && officers[0].standIn >= 0);
    CHECK((screen.progress()->offTeam == std::vector<int>{0}));
    // Added by name later, Ann's back where her part is (Mission 06's Ivan
    // Verov); one on the team already, nothing.
    TextObject add;
    CHECK(!readTextObject("CAddToTeamAction\n{\nWho To Add=Ann\n}\n", add));
    screen.runAction(&add);
    CHECK(officers[0].present && officers[0].standIn < 0 && officers[0].x == 100.0f);
    CHECK(screen.progress()->offTeam.empty());
    // Each put back at the bar's end, as in Mission 06's footage: Bo, then
    // Ann. The number keys go by the bar: 1 is Bo.
    CHECK((screen.barOrder() == std::vector<int>{1, 0}));
    Event one;
    one.type = EventType::kTextInput;
    one.text[0] = '1';
    screen.handleEvent(one, nullptr, 0);
    CHECK(officers[1].chosen && !officers[0].chosen);
    screen.runAction(&add);
    CHECK(officers[0].present);
    // Read back from a save, the map's already had it.
    MapScreen loaded(data, rules, map, options, 0, {ann, bo});
    loaded.skipFirstLoad();
    loaded.update(50);
    CHECK(loaded.takeReplacements().empty());
}

void testScreenPlay() {
    // Ann ("Ann Bee") and Sheila, whose roster file is "Boa Rand": the
    // screenplays name the roster's files, not the names shown.
    const std::string zax = "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nTree List=CSortList2D\n{\n}\n}\n";
    const std::string rds = ":L1\r\nOne.\r\n:L2\r\nTwo.\r\n:L2z\r\nZed.\r\n:L3\r\nThree.\r\n:Hi\r\nHello.\r\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Levels/Banter.RDS"] = std::vector<uint8_t>(rds.begin(), rds.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    const auto holder = [](const std::string &actor, int must, const std::string &line) {
        return "Array Item=CActorLineHolder\n{\nActor=" + actor + "\nMust Be On Team=" + std::to_string(must) +
               "\nScript=Banter\nLine=" + line + "\n}\n";
    };
    const auto required = [](const std::string &names) {
        return "Required Actor=CRequiredActor\n{\nActor=Array\n{\nItem Count=1\n" + names + "}\n}\n";
    };
    // Rules.txt's banters: the first needs Cy, who isn't on the team.
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=200,200\n}\n"
                          "Banter=CBanterManager\n{\nScreen Play=Array\n{\nItem Count=2\n"
                          "Screen Play=CScreenPlay\n{\nRequired Actor=Array\n{\nItem Count=1\n" +
                              required("Actor=Cy Ode\n") +
                              "}\nActor Lines=Array\n{\nItem Count=1\nActor Line=CActorLine\n{\nLine=Array\n{\n"
                              "Array Count=1\n" +
                              holder("Cy Ode", 1, "Hi") +
                              "}\n}\n}\n}\n"
                              "Screen Play=CScreenPlay\n{\nRequired Actor=Array\n{\nItem Count=0\n}\n"
                              "Actor Lines=Array\n{\nItem Count=1\nActor Line=CActorLine\n{\nLine=Array\n{\n"
                              "Array Count=1\n" +
                              holder("Ann Bee", 1, "Hi") + "}\n}\n}\n}\n}\n}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.id = "Ann Bee";
    ann.firstName = "Ann";
    TeamMember sheila;
    sheila.id = "Boa Rand";
    sheila.firstName = "Sheila";
    MapScreen screen(data, rules, map, options, 0, {ann, sheila});
    // Random banter: the first of Rules.txt's not played whose actors are
    // on the team, once a game; Space ends it.
    TextObject random;
    CHECK(!readTextObject("CDoRandomBanter\n{\nPercent Chance=100\n}\n", random));
    screen.runAction(&random);
    screen.update(50);
    CHECK(screen.screenPlaying() && screen.dialogText() == "Hello.");
    CHECK((screen.progress()->banterUsed == std::vector<int>{1}));
    CHECK(screen.apply(Command::plain(Command::Kind::kSkip)));
    CHECK(!screen.screenPlaying() && screen.dialogText().empty());
    screen.runAction(&random);
    screen.update(100);
    CHECK(!screen.screenPlaying());
    // A screenplay whose actors aren't all on the team plays nothing.
    const std::string lines = "Actor Lines=Array\n{\nItem Count=3\n"
                              "Actor Line=CActorLine\n{\nLine=Array\n{\nArray Count=1\n" +
                              holder("Boa Rand", 1, "L1") +
                              "}\n}\n"
                              "Actor Line=CActorLine\n{\nLine=Array\n{\nArray Count=2\n" +
                              holder("Zed Q", 1, "L2z") + holder("Ann Bee", 1, "L2") +
                              "}\n}\n"
                              "Actor Line=CActorLine\n{\nLine=Array\n{\nArray Count=1\n" +
                              holder("Data", 0, "L3") + "}\n}\n}\n";
    TextObject missing;
    CHECK(!readTextObject("CAddBanterAction\n{\nScreen Play=CScreenPlay\n{\nRequired Actor=Array\n{\nItem Count=1\n" +
                              required("Actor=Zed Q\n") + "}\n" + lines + "}\n}\n",
                          missing));
    screen.runAction(&missing);
    screen.update(150);
    CHECK(!screen.screenPlaying());
    // Each line said by the first who may: Sheila, Ann (Zed's not on the
    // team), then Data, who needn't be. Time's stopped while it plays;
    // each line stays its dialog's time, then the next. Its Finished
    // Action runs as it ends.
    TextObject add;
    CHECK(!readTextObject("CAddBanterAction\n{\nScreen Play=CScreenPlay\n{\nPause Game When Run=1\n"
                          "Finished Action=CDisplayMissionFailedScreenAction\n{\nScript=None\n"
                          "Mission Over Text=None\n}\nRequired Actor=Array\n{\nItem Count=2\n" +
                              required("Actor=Boa Rand\n") + required("Actor=Zed Q\nActor=Ann Bee\n") + "}\n" + lines +
                              "}\n}\n",
                          add));
    screen.runAction(&add);
    const float time = screen.progress()->time;
    uint64_t now = 200;
    screen.update(now);
    CHECK(screen.screenPlaying() && screen.dialogText() == "One.");
    std::vector<std::string> said = {screen.dialogText()};
    while (screen.screenPlaying() && now < 20000) {
        screen.update(now += 50);
        if (!screen.dialogText().empty() && screen.dialogText() != said.back())
            said.push_back(screen.dialogText());
    }
    CHECK((said == std::vector<std::string>{"One.", "Two.", "Three."}));
    // Time going on only as it ends, in its last frame.
    CHECK(now > 7000 && now < 8500 && screen.progress()->time - time < 0.06f);
    drawOnce(screen, now);
    CHECK(screen.missionOver());
    // Started on a map the team isn't watching, it's taken to the shown
    // one and plays there, its Finished Action run back on its own.
    MapScreen hidden(data, rules, map, options, 0, {ann, sheila});
    MapScreen shown(data, rules, map, options, 0, {ann, sheila});
    hidden.runAction(&add);
    const TextObject *taken = hidden.takeScreenPlay();
    CHECK(taken && !hidden.takeScreenPlay());
    shown.queueScreenPlay(taken, [&hidden](const TextObject *finished) { hidden.runAction(finished); });
    now = 100;
    hidden.update(now);
    shown.update(now);
    CHECK(!hidden.screenPlaying() && shown.screenPlaying() && shown.dialogText() == "One.");
    while (shown.screenPlaying() && now < 20000) {
        hidden.update(now += 50);
        shown.update(now);
    }
    drawOnce(hidden, now);
    drawOnce(shown, now);
    CHECK(hidden.missionOver() && !shown.missionOver());
}

void testSlotAction() {
    // Ann with a hypospray chosen, Bo 200 off; the team bar down the left,
    // the view to its right. Over Bo's slot, the hypospray's cursor as over
    // him; the Action Button (the right) there has her go and use it on
    // him, choosing no one else; the left still chooses him.
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,500.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=400\nPosition Y=500\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 2\nPosition X=600\nPosition Y=500\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Interface/Screens/Team Bar/Background.frm16"] = solidFrame(60, 300, 0x001f);
    const std::string hypospray = "CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\n"
                                  "Entity Hovering Cursor=Hypospray\n"
                                  "Process=CProcess\n{\nProcess Type=Hypospray Use\n}\n"
                                  "Discharge Action=CGiveHealthWeaponAction\n{\nHealth action=CGiveHealthAction\n{\n"
                                  "Health=30\n}\n}\n}\n";
    data.files["Inventory/Item Definitions/Hypospray.txt"] = std::vector<uint8_t>(hypospray.begin(), hypospray.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=100,0\nScreen Size=400,400\n"
                          "Team Pos=0,0\nTeam Icon Spacing=66\n}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Hypospray", 3}};
    TeamMember bo;
    bo.firstName = "Bo";
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    const MapScreen::Officer &a = screen.officers()[0];
    const MapScreen::Officer &b = screen.officers()[1];
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    drawOnce(screen, now);
    run(3000);
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    const auto mouse = [&](EventType type, MouseButton button) {
        Event ev;
        ev.type = type;
        ev.button = button;
        ev.mouseX = 10;
        ev.mouseY = 70;
        screen.handleEvent(ev, nullptr, now);
    };
    mouse(EventType::kMouseMove, MouseButton::kLeft);
    CHECK(screen.cursorName() == "Hypospray");
    mouse(EventType::kMouseDown, MouseButton::kRight);
    mouse(EventType::kMouseUp, MouseButton::kRight);
    CHECK(a.task == MapScreen::Officer::Task::kUseOn && a.taskOfficer == 1 && a.chosen && !b.chosen);
    run(now + 10000);
    CHECK(a.items[0].count == 2 && std::hypot(a.x - b.x, a.y - b.y) <= 30.0f);
    mouse(EventType::kMouseDown, MouseButton::kLeft);
    CHECK(b.chosen && !a.chosen);
    // Him chosen alone, his slot again moves the view to him (0x5c6806);
    // with Ann chosen too, it chooses him alone and the view stays.
    mouse(EventType::kMouseUp, MouseButton::kLeft);
    screen.moveCamera(1200.0f, 1200.0f);
    mouse(EventType::kMouseDown, MouseButton::kLeft);
    mouse(EventType::kMouseUp, MouseButton::kLeft);
    CHECK(screen.cameraX() == b.x && b.chosen);
    screen.apply(Command::choose(0, true));
    screen.moveCamera(1200.0f, 1200.0f);
    mouse(EventType::kMouseDown, MouseButton::kLeft);
    CHECK(screen.cameraX() == 1200.0f && b.chosen && !a.chosen);
}

void testClosest() {
    // A guard seeing all round, Ann 80 away and Bea 40: it goes for Bea,
    // the nearer, though Ann's first.
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=500.000000,500.000000\n"
                            "\tTree List=CSortList2D\n\t{\n"
                            "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Guard\n\t\t\tVisible=1\n\t\t\tActive=1\n"
                            "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
                            "\t\t\t\t\tAlert=CBorgStateAlert\n\t\t\t\t\t{\n\t\t\t\t\t\tAlert Time=1\n\t\t\t\t\t}\n"
                            "\t\t\t\t\tVision Cone=360\n\t\t\t\t\tCurrent State=Patrol\n"
                            "\t\t\t\t}\n\t\t\t}\n"
                            "\t\t\tModel=Characters/Guard\n\t\t\tPosition X=500\n\t\t\tPosition Y=500\n\t\t}\n"
                            "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tVisible=0\n"
                            "\t\t\tPosition X=580\n\t\t\tPosition Y=500\n\t\t}\n"
                            "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 2\n\t\t\tVisible=0\n"
                            "\t\t\tPosition X=500\n\t\t\tPosition Y=460\n\t\t}\n"
                            "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bea;
    bea.firstName = "Bea";
    MapScreen screen(data, rules, map, options, 0, {ann, bea});
    CHECK(screen.officers()[1].y == 460.0f);
    screen.update(100);
    CHECK(screen.enemies()[0].state == "Alert" && screen.enemies()[0].target == 1);
}

void testCombat() {
    // A guard at (500, 500) facing left with a disruptor, a wall between
    // it and the officers at (300, 500), 20 x 80 about (400, 500). Two
    // touching triggers about (420, 548), on the guard's line to (300,
    // 620): one answering to projectiles, one to nothing.
    const auto shotTrigger = [](const std::string &by, const std::string &lamp) {
        return "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tActive=1\n\t\t\tPosition X=420\n\t\t\tPosition Y=548\n"
               "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CTouchingOvalTriggerAI\n"
               "\t\t\t\t{\n\t\t\t\t\tX Radius=15\n\t\t\t\t\tYX Ratio=1\n\t\t\t\t\t" +
               by + "\n\t\t\t\t\tEnter Action=CActivateAction\n\t\t\t\t\t{\n\t\t\t\t\t\tTarget Name=" + lamp +
               "\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=300.000000,500.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Guard\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
        "\t\t\t\t\tAlert=CBorgStateAlert\n\t\t\t\t\t{\n\t\t\t\t\t\tAlert Time=0.5\n\t\t\t\t\t}\n"
        "\t\t\t\t\tMax Distance=300\n\t\t\t\t\tVision Cone=180\n\t\t\t\t\tCurrent State=Patrol\n"
        "\t\t\t\t\tTarget If Hit=1\n"
        "\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tInventory=CInventory\n\t\t\t{\n\t\t\t\tInventory List=Array\n\t\t\t\t{\n"
        "\t\t\t\t\tItem Count=1\n\t\t\t\t\tItem=CStarTrekEnergyWeaponInventoryItem\n\t\t\t\t\t{\n"
        "\t\t\t\t\t\tDefinition Index=Enemy Weapons/Disruptor\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tModel=Characters/Guard\n\t\t\tPosition X=500\n\t\t\tPosition Y=500\n\t\t\tFacing Angle=0\n"
        "\t\t\tDestroyed Action=CActivateAction\n\t\t\t{\n\t\t\t\tTarget Name=Trophy\n\t\t\t}\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Wall\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tModel=Walls/Wall\n\t\t\tPosition X=400\n\t\t\tPosition Y=500\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tVisible=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CSpawnPointAI\n\t\t\t\t{\n"
        "\t\t\t\t\tSpawn Action=CAddMissionObjectiveAction\n\t\t\t\t\t{\n"
        "\t\t\t\t\t\tObjective=CProtectMissionObjective\n\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\tObjective Name=Protect\n\t\t\t\t\t\t\tMission Status=Incomplete\n"
        "\t\t\t\t\t\t\tDisplay Status=Hidden\n\t\t\t\t\t\t\tWhoToProtect=$instigator\n"
        "\t\t\t\t\t\t\tFail Action=CActivateAction\n\t\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\t\tTarget Name=Flag\n\t\t\t\t\t\t\t}\n"
        "\t\t\t\t\t\t}\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tPosition X=300\n\t\t\tPosition Y=500\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Flag\n\t\t\tVisible=0\n\t\t\tActive=0\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Trophy\n\t\t\tVisible=0\n\t\t\tActive=0\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 2\n\t\t\tVisible=1\n"
        "\t\t\tPosition X=300\n\t\t\tPosition Y=480\n\t\t}\n" +
        shotTrigger("Triggered By Projectiles=1", "Shot Lamp") + shotTrigger("", "Other Lamp") +
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Shot Lamp\n\t\t\tActive=0\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Other Lamp\n\t\t\tActive=0\n\t\t}\n"
        "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1, 50.0f);
    data.files["Cache/Models/Walls/Wall.mdl16"] =
        modelFile("Wall", 1, 1, 0.0f, {{-10, -40}, {10, -40}, {10, 40}, {-10, 40}, {-10, -40}});
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    data.files["Inventory/Item Definitions/Enemy Weapons/Disruptor.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tWeapon Damage=30\n\tReuse Delay=1\n\tItem Range=375\n"
                "\tMax Shoot Angle=10\n\tDischarge Action=CShootEnergyWeaponAction\n\t{\n\t\tHeight=40\n\t}\n}\n");
    data.files["Inventory/Item Definitions/Phaser.txt"] = bytesOf(
        "CStarTrekInventoryItemDefinition\n{\n\tWeapon Damage=25\n\tReuse Delay=0.5\n\tItem Range=375\n"
        "\tDischarge Action=CShootEnergyWeaponAction\n\t{\n\t}\n\tDefault Inventory Item=CStarTrekEnergyWeaponInventoryItem\n\t{\n\t\tWeapon Setting=Kill\n"
        "\t}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bo;
    bo.firstName = "Bo";
    bo.inventory = {{"Phaser", 1}};
    // At 30, 45 and 60 frames a second, the range the shared frame cap is
    // offered, the same: Ann walks out past the wall as far, is seen, and
    // is shot as often.
    const auto at = [&](int fps) {
        MapScreen s(data, rules, map, options, 0, {ann, bo});
        uint64_t frame = 0;
        const auto until = [&](uint64_t ms) {
            while (frame * 1000 / uint64_t(fps) < ms)
                s.update(++frame * 1000 / uint64_t(fps));
        };
        until(2000);
        s.apply(Command::choose(0));
        s.apply(Command::order(300.0f, 620.0f));
        until(3500);
        const float x = s.officers()[0].x;
        const float y = s.officers()[0].y;
        until(8000);
        return std::tuple(x, y, s.officers()[0].health, s.enemies()[0].state);
    };
    const auto thirty = at(30);
    for (const int fps : {45, 60}) {
        const auto other = at(fps);
        CHECK(std::abs(std::get<0>(other) - std::get<0>(thirty)) < 1.0f &&
              std::abs(std::get<1>(other) - std::get<1>(thirty)) < 1.0f);
        CHECK(std::get<2>(other) == std::get<2>(thirty) && std::get<3>(other) == std::get<3>(thirty));
    }
    CHECK(std::get<2>(thirty) < 100.0f && std::get<3>(thirty) == "Attack");
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    // The wall's footprint, about where it stands, hides one side from the
    // other; past its end there's a clear line.
    CHECK(!screen.clearSight(300.0f, 500.0f, 500.0f, 500.0f));
    CHECK(screen.clearSight(300.0f, 600.0f, 500.0f, 500.0f));
    const MapScreen::Enemy &guard = screen.enemies()[0];
    CHECK(guard.health == 50.0f && guard.weapon && guard.weapon->weaponDamage == 30.0f);
    CHECK(screen.officers()[0].health == 100.0f && !screen.officers()[0].weapon && screen.officers()[1].weapon);
    // Behind the wall, unseen.
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    run(2000);
    CHECK(guard.state == "Patrol");
    // Ann walks out past the wall's end: seen, alerted, and shot each
    // second, 30 a shot, till she falls and can't be chosen.
    screen.apply(Command::choose(0));
    screen.apply(Command::order(300.0f, 620.0f));
    run(6000);
    CHECK(guard.state == "Attack" && guard.target == 0);
    CHECK(screen.officers()[0].health < 100.0f);
    // Its behavior leaves it no Current Target: its beam, from 40 up, goes
    // down to the ground 200 ahead the way it faces (0x561bea, 0x5c9675).
    while (screen.beams().empty() && now < 8000)
        screen.update(now += 50);
    CHECK(screen.beams().size() == 1);
    {
        const MapScreen::Beam &b = screen.beams()[0];
        const float ax = 500.0f - std::cos(guard.angle) * 200.0f - b.x0;
        const float ay = 500.0f + std::sin(guard.angle) * 200.0f - b.y0;
        const float along = std::hypot(ax, ay);
        CHECK(b.x0 == 500.0f && b.y0 == 460.0f && b.lift == 40.0f);
        CHECK(std::abs(b.ux - ax / along) < 1e-3f && std::abs(b.uy - ay / along) < 1e-3f);
    }
    // Its shots cross the triggers: the one answering to projectiles goes.
    CHECK(screen.partState(8).active && !screen.partState(9).active);
    run(12000);
    CHECK(!screen.officers()[0].alive() && screen.officers()[0].health == 0.0f && !screen.officers()[0].chosen);
    screen.apply(Command::choose(0));
    CHECK(screen.selected() == -1);
    // Her spawn point's Spawn Action made an objective to protect her: it
    // has failed, and run its Fail Action.
    CHECK(screen.objectives().size() == 1 && screen.objectives()[0].officer == 0 &&
          screen.objectives()[0].who == "Ann");
    CHECK(screen.objectives()[0].status == ObjectiveStatus::kFailed && screen.partState(3).active);
    // With her down it goes back to its patrol. Bo, sent to shoot it
    // behind the wall, has it in reach (his phaser needs no sight) and
    // fires where he stands, his line tried only to his muzzle (0x5603fc):
    // the wall stops his shots. Walked out past the wall, two of his
    // phaser's shots kill it, each making a noise of 200 where it hits.
    CHECK(screen.enemyAt(500.0f, 500.0f) == 0);
    screen.apply(Command::choose(1));
    screen.apply(Command::attack(0));
    run(now + 1000);
    CHECK(screen.officers()[1].attacking == 0 && screen.officers()[1].x == 300.0f && guard.alive());
    screen.apply(Command::order(300.0f, 640.0f));
    run(now + 3000);
    screen.apply(Command::attack(0));
    bool hitNoise = false;
    while (now < 20000) {
        screen.update(now += 50);
        for (const MapScreen::Noise &n : screen.noises())
            hitNoise = hitNoise || (n.radius == 200.0f && n.age == 1.5f && n.x == 500.0f && n.y == 500.0f);
    }
    CHECK(hitNoise);
    CHECK(!guard.alive() && guard.state == "Dead" && guard.health == 0.0f && screen.partState(4).active);
    CHECK(screen.enemyAt(500.0f, 500.0f) == -1 && screen.officers()[1].attacking == -1);
    // Dead, it's still of Enemy, so on the minimap.
    const std::vector<GameHud::Mark> marks = screen.minimapMarks();
    CHECK(std::any_of(marks.begin(), marks.end(), [](const GameHud::Mark &m) {
        return m.kind == GameHud::Mark::kEnemy && m.x == 500.0f && m.y == 500.0f;
    }));
    // A radius's action reaches the dead too, as they're still in its
    // categories (the enemies' beaming their dead away).
    TextObject wait;
    CHECK(!readTextObject("CDoOnAllWithinRadiusAction\n{\nTarget Entity=$Trigger\nWho To Affect=Enemy\n"
                          "Radius=50\nY To X Ratio=1\nTouching Action=CAssignOverrideTemporaryTaskAction\n{\n"
                          "Target=$instigator\nTemporary Task AI=CWaitAI\n{\nTime To Wait=5\n}\n}\n}\n",
                          wait));
    screen.runAction(&wait, -1, int(guard.part));
    CHECK(guard.held == 5.0f);
}

void testNoise() {
    // A guard at (500, 500) facing right, standing about on patrol, that
    // listens, a wall to its right; an officer far off, out of its sight.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=500.000000,500.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Guard\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
        "\t\t\t\t\tPatrol=CBorgStatePatrol\n\t\t\t\t\t{\n\t\t\t\t\t\tPatrol AI=CIdleAI\n\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t}\n\t\t\t\t\t}\n"
        "\t\t\t\t\tInvestigate=CBorgStateInvestigate\n\t\t\t\t\t{\n"
        "\t\t\t\t\t\tInvestigate AI=CChaseInvestigateAI\n\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\tTime To Investigate=2\n\t\t\t\t\t\t\tRun To Investigate=0\n"
        "\t\t\t\t\t\t}\n"
        "\t\t\t\t\t\tStart Action=CActivateAction\n\t\t\t\t\t\t{\n\t\t\t\t\t\t\tTarget Name=Lamp\n"
        "\t\t\t\t\t\t}\n\t\t\t\t\t}\n"
        "\t\t\t\t\tMax Distance=50\n\t\t\t\t\tVision Cone=90\n\t\t\t\t\tCurrent State=Patrol\n"
        "\t\t\t\t\tInvestigate Sounds=1\n"
        "\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tModel=Characters/Guard\n\t\t\tPosition X=500\n\t\t\tPosition Y=500\n"
        "\t\t\tFacing Angle=3.14159\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Wall\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tModel=Walls/Wall\n\t\t\tPosition X=560\n\t\t\tPosition Y=500\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Lamp\n\t\t\tVisible=0\n\t\t\tActive=0\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tVisible=1\n"
        "\t\t\tPosition X=100\n\t\t\tPosition Y=900\n\t\t}\n"
        "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Walls/Wall.mdl16"] =
        modelFile("Wall", 1, 1, 0.0f, {{-10, -40}, {10, -40}, {10, 40}, {-10, 40}, {-10, -40}});
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t\tCrouch Noise Modifier=0.25\n\t\tWalk Noise Modifier=3\n"
                          "\t\tRun Noise Modifier=6\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    ann.attributes = {{"Stealth", 30}};
    MapScreen screen(data, rules, map, options, 0, {ann});
    screen.apply(Command::choose(0));
    // A footstep's 100, by her Stealth 30 (0.85) and how she moves.
    const Animation::Noise step{2, 100.0f, 1.0f, "Stealth", {}};
    CHECK(std::abs(screen.footstepNoise(screen.officers()[0], step) - 255.0f) < 0.01f);
    screen.apply(Command::setMove(1));
    CHECK(std::abs(screen.footstepNoise(screen.officers()[0], step) - 510.0f) < 0.01f);
    screen.apply(Command::setMove(2));
    CHECK(std::abs(screen.footstepNoise(screen.officers()[0], step) - 21.25f) < 0.01f);
    // 200 above it is heard as 281 away: not with a radius of 250.
    const MapScreen::Enemy &guard = screen.enemies()[0];
    screen.makeNoise(500.0f, 300.0f, 250.0f, 1.0f);
    screen.update(100);
    CHECK(guard.state == "Patrol" && screen.noises().size() == 1);
    // One behind the wall isn't heard.
    screen.makeNoise(620.0f, 500.0f, 200.0f, 1.0f);
    screen.update(150);
    CHECK(guard.state == "Patrol");
    // A noise 100 to its left is heard: it goes to look, the Start Action
    // run; the first noise is gone after its second.
    screen.makeNoise(400.0f, 500.0f, 150.0f, 1.0f);
    screen.update(200);
    CHECK(guard.state == "Investigate" && screen.partState(2).active);
    uint64_t now = 200;
    while (now < 2500)
        screen.update(now += 50);
    CHECK(screen.noises().empty() && guard.x < 500.0f && guard.x > 400.0f && guard.walking);
    // There after 100 pixels at the walk's pace, then two seconds looking
    // about, then back on patrol.
    while (now < 3500)
        screen.update(now += 50);
    CHECK(guard.x == 400.0f && guard.state == "Investigate");
    while (now < 6000)
        screen.update(now += 50);
    CHECK(guard.state == "Patrol");
    // The sound button shows the noises: blue arcs to either side, none
    // above (0x5199b1, 0x519a00).
    CHECK(!screen.listening());
    screen.setListening(true);
    CHECK(screen.listening());
    screen.makeNoise(400.0f, 500.0f, 60.0f, 1.0f);
    screen.update(now += 500);
    screen.moveCamera(400.0f, 500.0f);
    Surface view;
    view.create(640, 480, PixelFormat::kRGBA32);
    screen.draw(view, now);
    const auto blue = [&](float x, float y) {
        const int sx = int(std::lround(x - screen.mapX(0)));
        const int sy = int(std::lround(y - screen.mapY(0)));
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx) {
                const uint8_t *p = view.row(sy + dy) + (sx + dx) * 4;
                if (p[0] == 0 && p[1] == 0 && p[2] == 255)
                    return true;
            }
        return false;
    };
    const float grown = 60.0f * std::sin(0.5f * 3.14159265f / 2.0f);
    CHECK(blue(400.0f + grown, 500.0f) && blue(400.0f - grown, 500.0f));
    CHECK(!blue(400.0f, 500.0f - grown * 0.712766f));
}

void testObjectives() {
    // A mission's objectives: two scientists to rescue, required; a band to
    // find, hidden and not. Its Win Action ends it.
    const std::string mds =
        "CMissionDescription\n{\n\tObjective=CMissionObjectiveManager\n\t{\n\t\tBase Score for Mission=100\n"
        "\t\tWin Action=CDisplayMissionCompletedScreenAction\n\t\t{\n\t\t\tScript=Mission Ending Messages\n"
        "\t\t\tMission Over Text=Both Scientists \n\t\t}\n"
        "\t\tObjectives=Array\n\t\t{\n\t\t\tItem Count=2\n"
        "\t\t\tObjective=CCountMissionObjective\n\t\t\t{\n\t\t\t\tObjective Name=Rescue Scientists\n"
        "\t\t\t\tMission Status=Incomplete\n\t\t\t\tDisplay Status=Visible\n"
        "\t\t\t\tRequired To End Mission=1\n\t\t\t\tObjective Script=Mission Objectives\n"
        "\t\t\t\tObjective Line=Rescue the two\n\t\t\t\tCount Before Success=2\n"
        "\t\t\t\tCurrent Count=0\n\t\t\t}\n"
        "\t\t\tObjective=CStandardMissionObjective\n\t\t\t{\n\t\t\t\tObjective Name=Band\n"
        "\t\t\t\tMission Status=Incomplete\n\t\t\t\tDisplay Status=Hidden\n"
        "\t\t\t\tRequired To End Mission=0\n\t\t\t}\n\t\t}\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(kMap, kMap + std::string(kMap).size());
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    data.files["Levels/Mission 01/Mission 01.MDS"] = bytesOf(mds);
    data.files["Levels/Mission Objectives.RDS"] =
        bytesOf(":Rescue the two\r\nRescue the two scientists. (%d of 2)\r\n");
    data.files["Levels/Mission Ending Messages.RDS"] =
        bytesOf(":Both Scientists \r\nBoth scientists have been beamed aboard.\r\n");
    Mission mission;
    CHECK(!loadMission(data, 1, mission) && mission.objectives);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=64,64\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    screen.setObjectives(readMissionObjectives(mission.objectives));
    const auto &objectives = screen.objectives();
    CHECK(objectives.size() == 2 && objectives[0].required && objectives[0].needed == 2);
    CHECK(!objectives[1].visible && !objectives[1].required);
    CHECK(screen.objectiveText(objectives[0]) == "Rescue the two scientists. (0 of 2)");
    // Named in any case, as Mission 02's maps name its "Stun" (0x50c960).
    TextObject show;
    CHECK(!readTextObject("CSetMissionObjectiveDisplayStatusAction\n{\n\tObjective Name=band\n"
                          "\tDisplay Status=Visible\n}\n",
                          show));
    screen.runAction(&show);
    CHECK(objectives[1].visible);
    // Each count adds one; at two it's complete, and with the only
    // required one complete, the Win Action ends the mission.
    TextObject count;
    CHECK(!readTextObject("CSetMissionObjectiveCountAction\n{\n\tObjective Name=Rescue Scientists\n"
                          "\tCount=1\n}\n",
                          count));
    screen.runAction(&count);
    CHECK(objectives[0].count == 1 && objectives[0].status == ObjectiveStatus::kIncomplete && !screen.missionOver());
    CHECK(screen.objectiveText(objectives[0]) == "Rescue the two scientists. (1 of 2)");
    TextObject next;
    CHECK(!readTextObject("CSetNextMissionAction\n{\n\tNext Mission=Mission 02/Mission 02\n}\n", next));
    screen.runAction(&next);
    screen.runAction(&count);
    CHECK(objectives[0].status == ObjectiveStatus::kComplete && screen.missionOver() && screen.missionCompleted());
    CHECK(screen.missionOverText() == "Both scientists have been beamed aboard.");
    CHECK(screen.nextMission() == "Mission 02/Mission 02");
    // A count past its target is held at it (0x50b100).
    screen.runAction(&count);
    CHECK(objectives[0].count == 2 && screen.objectiveText(objectives[0]) == "Rescue the two scientists. (2 of 2)");
    // The game's held still meanwhile; Esc doesn't leave it.
    Surface surface;
    surface.create(640, 480, PixelFormat::kRGBA32);
    screen.draw(surface, 100);
    Event esc;
    esc.type = EventType::kKeyDown;
    esc.key = key::kEscape;
    CHECK(screen.handleEvent(esc, nullptr, 200) == MapScreen::Choice::kNone && screen.missionOver());
}

void testEnemyAI() {
    // A guard that sees Ann calls the guards about it to look where it is,
    // itself its alert's instigator (0x42b8da);
    // its gun's set to stun. A guard to send after Bo, one that retreats to
    // its alarm when it's hurt, and their places.
    const auto guard = [](const std::string &name, int x, int y, float angle, const std::string &ai,
                          const std::string &rest) {
        return "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=" + name +
               "\n\t\t\tVisible=1\n\t\t\tActive=1\n\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n"
               "\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n\t\t\t\t\tCurrent State=Patrol\n" +
               ai + "\t\t\t\t}\n\t\t\t}\n" + rest +
               "\t\t\tModel=Characters/Guard\n\t\t\tPosition X=" + std::to_string(x) +
               "\n\t\t\tPosition Y=" + std::to_string(y) + "\n\t\t\tFacing Angle=" + std::to_string(angle) +
               "\n\t\t}\n";
    };
    const auto place = [](const std::string &name, int x, int y, bool active) {
        return "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=" + name +
               "\n\t\t\tVisible=1\n\t\t\tActive=" + (active ? "1" : "0") + "\n\t\t\tPosition X=" + std::to_string(x) +
               "\n\t\t\tPosition Y=" + std::to_string(y) + "\n\t\t}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,500.000000\n"
        "\tTree List=CSortList2D\n\t{\n" +
        guard("Guard", 500, 500, 0.0f,
              "\t\t\t\t\tMax Distance=300\n\t\t\t\t\tVision Cone=180\n"
              "\t\t\t\t\tAlert=CBorgStateAlert\n\t\t\t\t\t{\n\t\t\t\t\t\tAlert Time=0.5\n"
              "\t\t\t\t\t\tStart Action=CDoOnAllWithinRadiusAction\n\t\t\t\t\t\t{\n"
              "\t\t\t\t\t\t\tTarget Entity=$Trigger\n"
              "\t\t\t\t\t\t\tTouching Action=CSendInvestigateHereMessageAction\n\t\t\t\t\t\t\t{\n"
              "\t\t\t\t\t\t\t\tTarget=$Trigger\n\t\t\t\t\t\t\t}\n"
              "\t\t\t\t\t\t\tWho To Ignore=Guard 4\n\t\t\t\t\t\t\tName Filter=GUARD 2\n"
              "\t\t\t\t\t\t\tWho To Affect=Enemy\n\t\t\t\t\t\t\tRadius=400\n\t\t\t\t\t\t\tY To X Ratio=1\n"
              "\t\t\t\t\t\t}\n\t\t\t\t\t}\n",
              "\t\t\tInventory=CInventory\n\t\t\t{\n\t\t\t\tInventory List=Array\n\t\t\t\t{\n"
              "\t\t\t\t\tItem Count=1\n\t\t\t\t\tItem=CStarTrekEnergyWeaponInventoryItem\n\t\t\t\t\t{\n"
              "\t\t\t\t\t\tDefinition Index=Enemy Weapons/Borg Gun\n\t\t\t\t\t\tWeapon Setting=Stun\n"
              "\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n") +
        guard("Guard 2", 500, 800, 3.14159f,
              "\t\t\t\t\tMax Distance=50\n\t\t\t\t\tInvestigate=CBorgStateInvestigate\n\t\t\t\t\t{\n"
              "\t\t\t\t\t\tInvestigate AI=CChaseInvestigateAI\n\t\t\t\t\t\t{\n"
              "\t\t\t\t\t\t\tTime To Investigate=1\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n",
              "") +
        guard("Guard 3", 900, 900, 0.0f,
              "\t\t\t\t\tMax Distance=50\n\t\t\t\t\tPursue=CBorgStatePursue\n\t\t\t\t\t{\n"
              "\t\t\t\t\t\tMove Mode=Run\n\t\t\t\t\t\tPursue AI=CChasePursueAI\n\t\t\t\t\t\t{\n"
              "\t\t\t\t\t\t}\n\t\t\t\t\t}\n",
              "") +
        guard("Guard 4", 500, 200, 3.14159f,
              "\t\t\t\t\tMax Distance=50\n\t\t\t\t\tRetreat At Percent=80\n"
              "\t\t\t\t\tRetreat=CBorgStateRetreat\n\t\t\t\t\t{\n\t\t\t\t\t\tMove Mode=Run\n"
              "\t\t\t\t\t\tRetreat AI=CGoToAI\n\t\t\t\t\t\t{\n\t\t\t\t\t\t\tDestination=Alarm Spot\n"
              "\t\t\t\t\t\t\tDone action=CActivateAction\n\t\t\t\t\t\t\t{\n"
              "\t\t\t\t\t\t\t\tTarget Name=Alarm\n\t\t\t\t\t\t\t}\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n",
              "") +
        place("Alarm Spot", 900, 200, true) + place("Alarm", 0, 0, false) +
        place("Away Team Spawn Point 1", 350, 500, true) + place("Away Team Spawn Point 2", 300, 200, true) +
        "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    data.files["Inventory/Item Definitions/Enemy Weapons/Borg Gun.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tWeapon Damage=40\n\tReuse Delay=1\n\tItem Range=375\n"
                "\tMax Shoot Angle=10\n\tStun Duration=5\n\tDischarge Action=CShootEnergyWeaponAction\n\t{\n\t}\n}\n");
    data.files["Inventory/Item Definitions/Phaser.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tWeapon Damage=25\n\tReuse Delay=0.5\n\tItem Range=375\n"
                "\tDischarge Action=CShootEnergyWeaponAction\n\t{\n\t}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    CHECK(map.parts[0].stuns && !map.parts[1].stuns);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bo;
    bo.firstName = "Bo";
    bo.inventory = {{"Phaser", 1}};
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    const auto &enemies = screen.enemies();
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    // The guard sees Ann: its alert calls Guard 2, in its radius and named
    // its Name Filter in full, any case, to look where it is, but not
    // Guard 3, out of it, nor Guard 4, named otherwise. Then
    // it shoots her with its stun gun: down, unhurt, and she can't walk.
    run(1000);
    CHECK(enemies[1].state == "Investigate" && enemies[1].heardX == 500.0f && enemies[1].heardY == 500.0f);
    CHECK(enemies[2].state == "Patrol" && enemies[3].state == "Patrol");
    const MapScreen::Officer &a = screen.officers()[0];
    CHECK(a.stunned > 0.0f && a.health == 100.0f && a.alive());
    screen.apply(Command::choose(0));
    screen.apply(Command::order(350.0f, 700.0f));
    run(2000);
    CHECK(a.x == 350.0f && a.y == 500.0f);
    // Bo shoots Guard 4 once, the bolt flying to it: at 75 of its 100 it
    // retreats, running to its Alarm Spot, sets off the alarm there and
    // waits, its health still under its Retreat At Percent (0x4300e0).
    screen.apply(Command::choose(1));
    screen.apply(Command::attack(3));
    run(2050);
    CHECK(enemies[3].health == 100.0f && screen.boltsFlying() == 1);
    run(2500);
    CHECK(enemies[3].health == 75.0f && enemies[3].state == "Retreat");
    screen.apply(Command::order(300.0f, 150.0f));
    run(16000);
    CHECK(enemies[3].retreated && enemies[3].state == "Retreat" && enemies[3].x == 900.0f);
    CHECK(screen.partState(5).active);
    // Guard 3, sent after Bo: in its sight but past its Max Distance, it
    // pursues him (0x42b069).
    TextObject message;
    CHECK(!readTextObject("CSendInvestigateTargetMessageAction\n{\n\tTarget=Guard 3\n}\n", message));
    screen.runAction(&message, 1);
    CHECK(enemies[2].state == "Attack" && enemies[2].target == 1);
    const float before = std::hypot(enemies[2].x - 300.0f, enemies[2].y - 150.0f);
    run(19000);
    CHECK(enemies[2].state == "Pursue" && enemies[2].walking && enemies[2].running);
    CHECK(std::hypot(enemies[2].x - 300.0f, enemies[2].y - 150.0f) < before - 50.0f);
}

void testItems() {
    // Ann carries two concussion grenades, a frag grenade and a hypospray;
    // Bo stands beside her. A guard 300 off, looking away, and one far off.
    const auto part = [](const std::string &name, int x, int y, const std::string &rest) {
        return "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=" + name + "\n\t\t\tVisible=1\n\t\t\tActive=1\n" +
               rest + "\t\t\tPosition X=" + std::to_string(x) + "\n\t\t\tPosition Y=" + std::to_string(y) + "\n\t\t}\n";
    };
    const std::string guardAI =
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
        "\t\t\t\t\tCurrent State=Patrol\n\t\t\t\t\tMax Distance=50\n\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tModel=Characters/Guard\n\t\t\tFacing Angle=3.14159\n";
    const std::string zax = "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,500.000000\n"
                            "\tTree List=CSortList2D\n\t{\n" +
                            part("Guard A", 600, 500, guardAI) + part("Guard B", 1200, 500, guardAI) +
                            part("Away Team Spawn Point 1", 300, 500, "") +
                            part("Away Team Spawn Point 2", 300, 420, "") + "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Shots/Concussion.mdl16"] =
        modelFile("Concussion", 1, 1, 50.0f, {}, 150.0f, true, 400.0f, grenadeLook());
    data.files["Cache/Models/Shots/Frag.mdl16"] =
        modelFile("Frag", 1, 1, 50.0f, {}, 40.0f, false, 400.0f, grenadeLook());
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto grenade = [&](const std::string &damage, const std::string &projectile) {
        return bytesOf(
            "CStarTrekInventoryItemDefinition\n{\n\tDisplay In Inventory=1\n\tWeapon Damage=" + damage +
            "\n\tStun Duration=30\n\tItem Range=500\n\tDischarge Sequence=Throw\n\tProjectile=" + projectile +
            "\n\tDischarge Action=CThrowProjectileWeaponAction\n\t{\n\t\tHeight=31\n\t\tVelocity Factor=0.725\n"
            "\t\tGravity AI=CThrowGravityAI\n\t\t{\n\t\t\tGravity=17\n\t\t}\n\t}\n"
            "\tDefault Inventory Item=CStarTrekProjectileWeaponInventoryItem\n\t{\n"
            "\t\tRounds=3\n\t}\n}\n");
    };
    data.files["Inventory/Item Definitions/Concussion Grenade.txt"] = grenade("0", "Shots/Concussion");
    data.files["Inventory/Item Definitions/Frag Grenade.txt"] = grenade("30", "Shots/Frag");
    data.files["Inventory/Item Definitions/Hypospray.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tDisplay In Inventory=1\n\tCan Use On Self=1\n"
                "\tDefault Inventory Item=CStarTrekCountInventoryItem\n\t{\n\t\tRounds=5\n\t}\n"
                "\tProcess=CProcess\n\t{\n\t\tProcess Type=Hypospray Use\n\t}\n"
                "\tDischarge Action=CGiveHealthWeaponAction\n\t{\n\t\tHealth action=CGiveHealthAction\n\t\t{\n"
                "\t\t\tHealth=40\n\t\t}\n\t}\n}\n");
    data.files["Inventory/Item Definitions/Weapon Enhancement.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tDisplay In Inventory=1\n\tCan Use On Self=1\n"
                "\tDefault Inventory Item=CStarTrekCountInventoryItem\n\t{\n\t\tRounds=5\n\t}\n"
                "\tProcess=CProcess\n\t{\n\t\tProcess Type=Weapon Enhancement\n\t}\n"
                "\tDischarge Action=CExecuteActionWeaponAction\n\t{\n\t\tAction=CEnhanceInventoryAction\n\t\t{\n"
                "\t\t\tTarget=$trigger\n\t\t\tTime To Enhance=60\n\t\t}\n\t}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Concussion Grenade", 2}, {"Frag Grenade", 1}, {"Hypospray", -1}, {"Weapon Enhancement", -1}};
    TeamMember bo;
    bo.firstName = "Bo";
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    const MapScreen::Officer &a = screen.officers()[0];
    const MapScreen::Officer &b = screen.officers()[1];
    // Her counts as the roster gives them, or the item's Rounds for -1.
    CHECK(a.items.size() == 4 && a.items[0].count == 2 && a.items[1].count == 1 && a.items[2].count == 5);
    CHECK(a.item == -1 && !screen.apply(Command::useItem(600.0f, 500.0f)));
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    // A concussion grenade thrown at the guard, in range: three seconds on
    // its blast kills Guard A, in its 150, twice that at its middle; not
    // Guard B.
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    CHECK(screen.apply(Command::useItem(600.0f, 500.0f)));
    run(100);
    CHECK(a.items[0].count == 1 && screen.thrown().size() == 1 && a.discharge == "Throw");
    // Thrown at 45 degrees at 0.725 of what would land it there, it comes
    // down about half way, then skips on along the ground toward it.
    float top = 0.0f;
    float landed = 0.0f;
    while (now < 1300) {
        run(now + 50);
        top = std::max(top, screen.thrown()[0].z);
        if (landed == 0.0f && screen.thrown()[0].z == 0.0f)
            landed = screen.thrown()[0].x;
    }
    CHECK(top > 60.0f && landed > 450.0f && landed < 520.0f);
    run(3000);
    CHECK(screen.thrown()[0].x > 580.0f && screen.thrown()[0].x < 640.0f && screen.thrown()[0].y == 500.0f);
    run(3200);
    CHECK(screen.thrown().empty() && !screen.enemies()[0].alive());
    CHECK(screen.enemies()[1].state == "Patrol");
    // The frag grenade thrown a little toward Bo skips on near his feet:
    // he's hurt, by twice its 40 at its middle, less the further off; Ann,
    // further off, isn't; then there's none left.
    screen.apply(Command::chooseItem(0, 1));
    CHECK(screen.apply(Command::useItem(300.0f, 465.0f)));
    run(7000);
    CHECK(b.health >= 70.0f && b.health < 100.0f && a.health == 100.0f && a.items[1].count == 0);
    CHECK(!screen.apply(Command::useItem(300.0f, 400.0f)));
    // The hypospray on Bo: she goes to him and heals him, up to his whole.
    screen.apply(Command::chooseItem(0, 2));
    CHECK(screen.apply(Command::useItem(300.0f, 420.0f)));
    run(12000);
    CHECK(b.health == 100.0f && a.items[2].count == 4 && std::hypot(a.x - b.x, a.y - b.y) <= 30.0f);
    // The enhancement on Bo: for its 60 seconds his weapons do a quarter
    // more; then as before.
    screen.apply(Command::chooseItem(0, 3));
    CHECK(screen.apply(Command::useItem(b.x, b.y)));
    run(now + 3000);
    CHECK(a.items[3].count == 4 && b.enhanced > 55.0f && b.enhanced <= 60.0f);
    ItemDefinition phaser;
    phaser.weaponDamage = 20.0f;
    screen.hurtEnemy(1, phaser, 1, false);
    CHECK(screen.enemies()[1].health == 75.0f);
    run(now + 60000);
    screen.hurtEnemy(1, phaser, 1, false);
    CHECK(b.enhanced == 0.0f && screen.enemies()[1].health == 55.0f);
}

void testOverload() {
    // Ann's phaser set to overload, a guard 100 off: ten seconds on it goes
    // off where she is, its projectile's blast hurting both (twice its 150
    // at her, 100 at the guard), and it's gone. Bo's, set and thrown at a
    // guard 300 off, goes off there when its time's up.
    const auto part = [](const std::string &name, int x, int y, const std::string &rest) {
        return "Level Part=CEntityWalking\n{\nName=" + name + "\nVisible=1\nActive=1\n" + rest +
               "Position X=" + std::to_string(x) + "\nPosition Y=" + std::to_string(y) + "\n}\n";
    };
    const std::string guardAI = "Activity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\nCurrent State=Patrol\n"
                                "Max Distance=50\n}\n}\nModel=Characters/Guard\nFacing Angle=3.14159\n";
    const std::string zax = "CLayerSaveData\n{\nWidth=3000\nHeight=2000\nView Position=500.000000,500.000000\n"
                            "Tree List=CSortList2D\n{\n" +
                            part("Guard A", 400, 500, guardAI) + part("Guard B", 1600, 1500, guardAI) +
                            part("Away Team Spawn Point 1", 300, 500, "") +
                            part("Away Team Spawn Point 2", 1300, 1500, "") + "}\n}\n";
    const auto bytesOf = [](const std::string &text) { return std::vector<uint8_t>(text.begin(), text.end()); };
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Shots/Concussion.mdl16"] =
        modelFile("Concussion", 1, 1, 50.0f, {}, 150.0f, false, 400.0f, grenadeLook());
    data.files["Inventory/Item Definitions/Phaser.txt"] = bytesOf(
        "CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\nWeapon Damage=40\nItem Range=375\n"
        "Discharge Action=CShootEnergyWeaponAction\n{\n}\nOverload Discharge Action=CThrowProjectileWeaponAction\n"
        "{\nVelocity Factor=0.725\nGravity AI=CThrowGravityAI\n{\nGravity=17\n}\n}\nOverload Discharge Sequence=Throw\n"
        "Is Overloadable=1\nOverload Projectile=Shots/Concussion\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(
        !readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=200,200\n}\n}\n", rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Phaser", -1}};
    TeamMember bo;
    bo.firstName = "Bo";
    bo.inventory = {{"Phaser", -1}};
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    const MapScreen::Officer &a = screen.officers()[0];
    const MapScreen::Officer &b = screen.officers()[1];
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    screen.apply(Command::plain(Command::Kind::kToggleOverload));
    CHECK(a.items[0].overload == MapScreen::kOverloadTime);
    screen.apply(Command::plain(Command::Kind::kToggleOverload));
    CHECK(a.items[0].overload < 0.0f);
    screen.apply(Command::plain(Command::Kind::kToggleOverload));
    run(9000);
    CHECK(a.items.size() == 1 && screen.enemies()[0].health == 100.0f);
    run(11000);
    CHECK(a.items.empty() && a.weapon == nullptr && screen.enemies()[0].health < 100.0f && !a.alive());
    // Bo's thrown: it's gone from him as it's thrown, and goes off by the guard.
    screen.apply(Command::choose(1));
    screen.apply(Command::chooseItem(1, 0));
    screen.apply(Command::plain(Command::Kind::kToggleOverload));
    CHECK(screen.apply(Command::useItem(1600.0f, 1500.0f)));
    run(now + 1000);
    CHECK(b.items.empty() && screen.thrown().size() == 1 && screen.thrown()[0].model == "Shots/Concussion");
    run(now + 10000);
    CHECK(screen.thrown().empty() && screen.enemies()[1].health < 100.0f && b.health == 100.0f);
}

void testGroundSight() {
    // Two guards seeing all round 300 away, Ann 250 from each on the view:
    // across from one, and below the other, 350 away on the ground.
    const auto guard = [](const std::string &name, int x, int y) {
        return "Level Part=CEntityWalking\n{\nName=" + name +
               "\nVisible=1\nActive=1\nCategory=Enemy\n"
               "Activity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\nCurrent State=Patrol\n"
               "Vision Cone=360\nMax Distance=300\n}\n}\nModel=Characters/Guard\nPosition X=" +
               std::to_string(x) + "\nPosition Y=" + std::to_string(y) + "\n}\n";
    };
    const std::string zax = "CLayerSaveData\n{\nWidth=3000\nHeight=2000\nView Position=500.000000,500.000000\n"
                            "Tree List=CSortList2D\n{\n" +
                            guard("Across", 750, 500) + guard("Below", 500, 250) +
                            "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=500\n"
                            "Position Y=500\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1, 100.0f);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(
        !readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=200,200\n}\n}\n", rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    uint64_t now = 0;
    while (now < 1000)
        screen.update(now += 50);
    CHECK(screen.enemies()[0].state != "Patrol");
    CHECK(screen.enemies()[1].state == "Patrol");
}

void testMeld() {
    // Slovaak's Psychic Rack, three guards: A, armed, 200 off; B, 300 past
    // it, unarmed; C, Immune to Psyche Displacement.
    const auto part = [](const std::string &name, int x, const std::string &category, const std::string &rest) {
        return "Level Part=CEntityWalking\n{\nName=" + name + "\nVisible=1\nActive=1\nCategory=" + category +
               "\nActivity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\nCurrent State=Patrol\nVision Cone=360\nMax Distance=500\n}\n}\n" +
               rest + "Model=Characters/Guard\nFacing Angle=3.14159\nPosition X=" + std::to_string(x) +
               "\nPosition Y=500\n}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=3000\nHeight=2000\nView Position=500.000000,500.000000\n"
        "Tree List=CSortList2D\n{\n" +
        part("Guard A", 500, "Enemy",
             "Inventory=CInventory\n{\nInventory List=Array\n{\nItem Count=1\n"
             "Item=CStarTrekEnergyWeaponInventoryItem\n{\nDefinition Index=Disruptor\n}\n}\n}\n") +
        part("Guard B", 800, "Enemy", "") + part("Guard C", 400, "Enemy,Immune to Psyche Displacement", "") +
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=500\n}\n}\n}\n";
    const auto bytesOf = [](const std::string &text) { return std::vector<uint8_t>(text.begin(), text.end()); };
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1, 100.0f);
    data.files["Inventory/Item Definitions/Disruptor.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\nWeapon Damage=30\nReuse Delay=1\nItem Range=375\n"
                "Max Shoot Angle=10\nDischarge Action=CShootEnergyWeaponAction\n{\n}\n}\n");
    data.files["Inventory/Item Definitions/Psychic Rack.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\nItem Range=300\nEnergy Use=3\n"
                "Energy Recharge=0.03\nDefault Inventory Item=CStarTrekPsycheDisplacementInventoryItem\n{\n"
                "Current Energy=100\nController Item=Psyche Displacement Controller\n}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(
        !readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=200,200\n}\n}\n", rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember slovaak;
    slovaak.firstName = "Slovaak";
    slovaak.inventory = {{"Psychic Rack", -1}};
    MapScreen screen(data, rules, map, options, 0, {slovaak});
    const MapScreen::Officer &s = screen.officers()[0];
    const auto &enemies = screen.enemies();
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    // The immune one can't be taken: nothing happens but its Fail Sound.
    CHECK(screen.apply(Command::useItem(400.0f, 500.0f)));
    run(500);
    CHECK(screen.melded() == -1 && s.task == MapScreen::Officer::Task::kNone);
    // A is: of the team for the while, not chosen till it's clicked
    // (0x43bc50); he stands.
    CHECK(screen.apply(Command::useItem(500.0f, 500.0f)));
    run(1000);
    CHECK(screen.melded() == 0 && screen.melder() == 0 && !screen.meldChosen());
    screen.apply(Command::plain(Command::Kind::kChooseMelded));
    CHECK(screen.meldChosen() && !s.chosen);
    CHECK(enemies[0].state == "Controlled" && screen.map().parts[enemies[0].part].category == "Enemy,Team Member");
    const float sx = s.x;
    // Sent after B, in its weapon's reach, A shoots it; its charge goes
    // down 3 a second.
    screen.apply(Command::orderMelded(800.0f, 500.0f));
    run(5000);
    CHECK(enemies[1].health < 100.0f && enemies[2].health == 100.0f && s.x == sx);
    // B, whose Valid Targets name the team, goes after it.
    CHECK(enemies[1].foe == 0);
    CHECK(s.items[0].energy > 86.0f && s.items[0].energy < 90.0f);
    // A hurt, Slovaak's hurt as much, at most half what he has.
    ItemDefinition hit;
    hit.weaponDamage = 20.0f;
    screen.hurtEnemy(0, hit, -1, false);
    CHECK(enemies[0].health == 80.0f && s.health == 80.0f);
    hit.weaponDamage = 60.0f;
    screen.hurtEnemy(0, hit, -1, false);
    CHECK(enemies[0].health == 20.0f && s.health == 40.0f);
    // Let go, A's an enemy as before, told to look where Slovaak stands
    // (0x438320), and Slovaak's chosen alone (0x43bb8c).
    screen.apply(Command::plain(Command::Kind::kBreakMeld));
    CHECK(screen.melded() == -1 && enemies[0].state == "Investigate" && !s.items[0].on);
    CHECK(s.chosen && screen.selected() == 0);
    CHECK(enemies[0].heardX == s.x && enemies[0].heardY == s.y);
    CHECK(screen.map().parts[enemies[0].part].category == "Enemy");
    // Taken again, the charge runs out and it ends by itself.
    screen.apply(Command::choose(0));
    CHECK(screen.apply(Command::useItem(enemies[0].x, enemies[0].y)));
    run(now + 1000);
    CHECK(screen.melded() == 0);
    run(now + 40000);
    CHECK(screen.melded() == -1 && s.items[0].energy < 1.0f);
}

void testRogueCaptain() {
    // Mission 02's brig: the captain, hidden, beamed in; given a CBorgAI
    // while a script holds the actors, he patrols his area, sees the
    // scientist (a Decoy) and his Attack's Start Action kills him; the
    // scientist's death takes the captain's AI away and gives him the meld,
    // a process the Psychic Rack is used for, not a taking over.
    const std::string zax =
        "CLayerSaveData\n{\nWidth=3000\nHeight=2000\nView Position=500.000000,500.000000\n"
        "Tree List=CSortList2D\n{\n"
        "Level Part=CEntityWalking\n{\nName=Captain\nVisible=0\nActive=1\nHas Hit Points=1\nCategory=Enemy\n"
        "Model=Characters/Guard\nFacing Angle=3.14159\nPosition X=600\nPosition Y=500\n}\n"
        "Level Part=CEntityWalking\n{\nName=Scientist\nVisible=1\nActive=1\nHas Hit Points=1\nCategory=Decoy\n"
        "Cur Damage=-9999\nDestroyed Action=CMultipleActionsAction\n{\nAction=Array\n{\nItem Count=2\n"
        "Action=CRemoveAIAction\n{\nTarget Name=Captain\nAI=CBorgAI\n}\n"
        "Action=CAddAIAction\n{\nTarget Name=Captain\nAI=CProcessListAI\n{\nProcess=Array\n{\nItem Count=1\n"
        "Process=CProcess\n{\nProcess Type=Item use\nRequired Selected Item=Psychic Rack\n"
        "Required Item In Inventory=Psychic Rack\nProcess Activity=Array\n{\nItem Count=1\n"
        "Process Activity=CGotoRadiusAI\n{\nDestination=$trigger\nRadius=400\nY to X Ratio=1\n"
        "Done action=CActivateAction\n{\nTarget Name=Melded\n}\n}\n}\n}\n}\n}\n}\n}\n}\n"
        "Model=Characters/Guard\nPosition X=640\nPosition Y=500\n}\n"
        "Level Part=CEntityBase\n{\nName=Melded\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=500\n}\n}\n}\n";
    const auto bytesOf = [](const std::string &text) { return std::vector<uint8_t>(text.begin(), text.end()); };
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    ModelLook look; // a picture, for the click to find him by
    look.colour = 0xf800;
    look.size = 40;
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1, 100.0f, {}, 0.0f, false, 0.0f, look);
    data.files["Inventory/Item Definitions/Psychic Rack.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\nItem Range=600\nEnergy Use=3\n"
                "Default Inventory Item=CStarTrekPsycheDisplacementInventoryItem\n{\nCurrent Energy=100\n}\n"
                "Process=CProcess\n{\nProcess Type=Item use\n}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(
        !readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=200,200\n}\n}\n", rules));
    GameOptions options;
    options.pauseWhenHit = false;
    TeamMember slovaak;
    slovaak.firstName = "Slovaak";
    slovaak.inventory = {{"Psychic Rack", -1}};
    MapScreen screen(data, rules, map, options, 0, {slovaak});
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    const auto index = [&](const char *name) {
        for (size_t i = 0; i < screen.map().parts.size(); ++i)
            if (screen.map().parts[i].name == name)
                return i;
        return size_t(0);
    };
    const size_t captain = index("Captain");
    const size_t scientist = index("Scientist");
    // Beamed in: shown as the warp starts (0x583984).
    TextObject warp;
    CHECK(!readTextObject("CAddEffectAction\n{\nWho To Warp=Captain\nWarp Behavior=CStarTrekTransporterEffectBehavior\n"
                          "{\nWarp In=1\nFade In=1\nWarp Time=1\n}\n}\n",
                          warp));
    screen.runAction(&warp);
    CHECK(screen.partState(captain).visible);
    // His AI, a while after (the scientist out of sight, behind him at
    // first: only the patrol turns him).
    TextObject ai;
    CHECK(!readTextObject(
        "CAddAIAction\n{\nTarget Name=Captain\nAI=CBorgAI\n{\nCurrent State=Patrol\n"
        "Targeting=CBorgSetClosestTarget\n{\nValid Targets=Decoy\nVision Cone=90\nMax Distance=300\n}\n"
        "Patrol=CBorgStatePatrol\n{\nPatrol AI=CPatrolAreaAI\n{\nRadius=60\n}\n}\n"
        "Alert=CBorgStateAlert\n{\nAlert Time=0.5\n}\n"
        "Attack=CBorgStateAttack\n{\nStart Action=CPainAction\n{\nHit Points=12000\nDamage Type=Unavoidable\n"
        "Target=Scientist\n}\n}\n}\n}\n",
        ai));
    screen.runAction(&ai);
    CHECK(screen.enemies().size() == 1 && screen.enemies()[0].part == captain);
    run(30000);
    CHECK(screen.map().parts[scientist].sequence == "Dead" || screen.map().parts[scientist].sequence == "Death");
    CHECK(screen.enemies()[0].aiRemoved);
    // The rack used on him: his process, Slovaak in its radius, done.
    Surface surface;
    surface.create(200, 200, PixelFormat::kRGBA32);
    screen.moveCamera(screen.enemies()[0].x, screen.enemies()[0].y);
    screen.draw(surface, now);
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    CHECK(screen.apply(Command::useItem(screen.enemies()[0].x, screen.enemies()[0].y)));
    run(now + 2000);
    CHECK(screen.melded() == -1 && screen.partState(index("Melded")).active);
}

void testTeamBar() {
    // Ann, Bea and Cy on the bar, 66 apart; Bea taken off the team, Cy
    // moves up into her slot.
    MemoryArchive data;
    data.files["Cache/Interface/Screens/Team Bar/Background.frm16"] = solidFrame(60, 300, 0x001f);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=640,480\n"
                          "Team Pos=0,0\nTeam Icon Spacing=66\n}\n}\n",
                          rules));
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bea;
    bea.firstName = "Bea";
    TeamMember cy;
    cy.firstName = "Cy";
    GameHud hud(data, rules, {ann, bea, cy}, "", 1000, 1000);
    const auto click = [&](int y) {
        Event ev;
        ev.type = EventType::kMouseDown;
        ev.button = MouseButton::kLeft;
        ev.mouseX = 10;
        ev.mouseY = y;
        return hud.handleEvent(ev, 0).select;
    };
    CHECK(click(70) == 1 && click(140) == 2);
    // The slot under the pointer, told as it moves, chosen or not.
    Event move;
    move.type = EventType::kMouseMove;
    move.mouseX = 10;
    move.mouseY = 140;
    const GameHud::Result over = hud.handleEvent(move, 0);
    CHECK(over.slot == 2 && over.select == -1);
    hud.setBar({0, 2});
    CHECK(click(10) == 0 && click(70) == 2 && click(140) == -1);
}

void testHealthBar() {
    // Ann's health bar at (20, 20) of her slot, 10 high, her health 0.55:
    // the foreground's bottom 5 rows over the background, 5.5 of 10 with
    // the half dropped (0x5e2f50).
    MemoryArchive data;
    data.files["Cache/Interface/Screens/Team Bar/Health Bar Background.frm16"] = solidFrame(4, 10, 0xf800);
    data.files["Cache/Interface/Screens/Team Bar/Health Bar Foreground.frm16"] = solidFrame(4, 10, 0x07e0);
    data.files["Cache/Sequences/Static Overlay.seq16"] = sequenceFile({solidFrame(6, 6, 0xffff)}, 10.0f);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=640,480\n"
                          "Team Pos=0,0\nTeam Icon Spacing=66\nTeam Health Offset=20,20\nTeam Icon Offset=40,30\n"
                          "}\n}\n",
                          rules));
    TeamMember ann;
    ann.firstName = "Ann";
    GameHud hud(data, rules, {ann}, "", 1000, 1000);
    hud.setHealth({0.55f});
    Surface s;
    s.create(640, 480, PixelFormat::kRGBA32);
    hud.draw(s, 0, 0, 500.0f, 500.0f, 400, 400);
    const auto green = [&](int y) { return s.row(y)[21 * 4 + 1] > 200 && s.row(y)[21 * 4] < 50; };
    CHECK(!green(24) && green(25) && green(29) && !green(30));
    // With none left, the Static Overlay over her head (0x5e3080), and no
    // foreground.
    const auto white = [&](int x, int y) { return s.row(y)[x * 4] > 200 && s.row(y)[x * 4 + 2] > 200; };
    CHECK(!white(40, 30));
    hud.setHealth({0.0f});
    hud.draw(s, 0, 0, 500.0f, 500.0f, 400, 400);
    CHECK(white(40, 30) && !green(29));
}

void testTeamBarHeads() {
    // Ann's head, red, at (40, 30): from full colour to none, half as
    // bright, over a quarter second while she's not chosen, and back once
    // she is. Hurt, Damage Background blinks over it at Team Hover Pos, a
    // quarter second on and off till 2 s after; the pointer over her on
    // the map fades Hover Background in and out at 4 a second.
    MemoryArchive data;
    data.files["Cache/Character/Character Icons/Ann.frm16"] = solidFrame(8, 8, 0xf800);
    data.files["Cache/Interface/Screens/Team Bar/Damage Background.frm16"] = solidFrame(4, 4, 0xffff);
    data.files["Cache/Interface/Screens/Team Bar/Hover Background.frm16"] = solidFrame(4, 4, 0x001f);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=640,480\n"
                          "Team Pos=0,0\nTeam Icon Spacing=66\nTeam Icon Offset=40,30\nTeam Hover Pos=60,30\n"
                          "}\n}\n",
                          rules));
    TeamMember ann;
    ann.firstName = "Ann";
    ann.headIcon = "Ann";
    ann.id = "Ann";
    GameHud hud(data, rules, {ann}, "", 1000, 1000);
    Surface s;
    s.create(640, 480, PixelFormat::kRGBA32);
    // In colour while no one's been chosen yet (0x5c6170).
    hud.setChosen({false});
    hud.setHealth({1.0f});
    hud.draw(s, 900, -1, 500.0f, 500.0f, 400, 400);
    const uint8_t *head = s.row(30) + 40 * 4;
    hud.draw(s, 960, -1, 500.0f, 500.0f, 400, 400);
    CHECK(head[0] > 240 && head[1] < 10);
    hud.setChosen({true});
    hud.draw(s, 1000, -1, 500.0f, 500.0f, 400, 400);
    CHECK(head[0] > 240 && head[1] < 10);
    hud.setChosen({false});
    hud.draw(s, 1125, -1, 500.0f, 500.0f, 400, 400);
    CHECK(head[0] > 130 && head[0] < 155 && head[1] > 35 && head[1] < 60);
    hud.draw(s, 1300, -1, 500.0f, 500.0f, 400, 400);
    CHECK(head[0] > 55 && head[0] < 70 && head[1] > 55 && head[1] < 70);
    hud.setChosen({true});
    hud.draw(s, 1310, -1, 500.0f, 500.0f, 400, 400);
    CHECK(head[0] < 240);
    hud.draw(s, 1600, -1, 500.0f, 500.0f, 400, 400);
    CHECK(head[0] > 240 && head[1] < 10);

    // Drawn every 125 ms (a step a float keeps exactly) up to `until`.
    uint64_t now = 1600;
    const auto run = [&](uint64_t until) {
        while (now < until) {
            now += 125;
            std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(0));
            hud.draw(s, now, -1, 500.0f, 500.0f, 400, 400);
        }
    };
    const auto hurt = [&](uint64_t until) {
        run(until);
        const uint8_t *p = s.row(30) + 60 * 4;
        return p[0] > 240 && p[1] > 240;
    };
    CHECK(!hurt(1975));
    hud.setHealth({0.5f});
    CHECK(hurt(2100) && hurt(2225) && !hurt(2350) && !hurt(2475) && hurt(2600) && hurt(3725) && !hurt(3850));
    CHECK(hurt(4100) && !hurt(4225));
    // Hurt to none, no blinking.
    hud.setHealth({0.0f});
    CHECK(!hurt(4350));
    hud.setHealth({1.0f});

    const auto lit = [&](uint64_t until) {
        run(until);
        return int(s.row(30)[60 * 4 + 2]);
    };
    hud.setHovered(0);
    const int part = lit(4475);
    CHECK(part > 100 && part < 155 && lit(4600) > 240);
    hud.setHovered(-1);
    const int out = lit(4725);
    CHECK(out > 100 && out < 155 && lit(4850) < 10);

    // The next mission's bar: her head as this one left it, grey, till
    // someone's chosen (0x5b8df7), and her field's icon at Team Class
    // Offset by its top left, whether she's chosen or not (0x5e2a72).
    ann.field = "Medical";
    data.files["Cache/Interface/Screens/Team Bar/Medical Icon.frm16"] = solidFrame(4, 4, 0x07e0);
    TextObject classRules;
    CHECK(!readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=640,480\n"
                          "Team Pos=0,0\nTeam Icon Pos=3,9\nTeam Icon Spacing=66\nTeam Icon Offset=37,21\n"
                          "Team Class Offset=0,36\n}\n}\n",
                          classRules));
    GameHud next(data, classRules, {ann}, "", 1000, 1000);
    next.setHeadColours(hud.headColours());
    CHECK(next.headColours().at("Ann") >= 1.0f);
    hud.setChosen({false});
    run(5000);
    next.setHeadColours(hud.headColours());
    CHECK(next.headColours().at("Ann") <= 0.0f);
    std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(0));
    next.setChosen({false});
    next.draw(s, 100, -1, 500.0f, 500.0f, 400, 400);
    next.draw(s, 900, -1, 500.0f, 500.0f, 400, 400);
    CHECK(head[0] > 55 && head[0] < 70 && head[1] > 55 && head[1] < 70);
    const auto icon = [&](int x, int y) { return s.row(y)[x * 4 + 1] > 240 && s.row(y)[x * 4] < 10; };
    CHECK(icon(3, 45) && icon(6, 48) && !icon(2, 45) && !icon(3, 44) && !icon(7, 48));
    next.setChosen({true});
    next.draw(s, 1200, -1, 500.0f, 500.0f, 400, 400);
    CHECK(head[0] > 240 && head[1] < 10 && icon(3, 45));
}

void testPauseClock() {
    // The pause button at the right end of the Pause Indicator's 100-wide
    // strip from Pause Pos (0x5c3db1), and the strip's beat: 0.4 to 1 and
    // back once a second (0x5be0a1).
    MemoryArchive data;
    data.files["Cache/Sequences/Pause Indicator.seq16"] = sequenceFile({solidFrame(100, 18, 0xf800)}, 10.0f);
    data.files["Cache/Interface/Screens/Pause Time Button/Pause Time Default.frm16"] = solidFrame(20, 18, 0x07e0);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=640,480\n"
                          "Pause Pos=10,400\nTimeOffset Pos=2,1\n}\n}\n",
                          rules));
    GameHud hud(data, rules, {}, "", 1000, 1000);
    Surface s;
    s.create(640, 480, PixelFormat::kRGBA32);
    hud.draw(s, 0, -1, 500.0f, 500.0f, 400, 400);
    const auto green = [&](int x) { return s.row(405)[x * 4 + 1] > 200; };
    CHECK(!green(89) && green(90) && green(109) && !green(110));
    CHECK(std::abs(pauseBrightness(0) - 0.7f) < 0.01f && std::abs(pauseBrightness(250) - 1.0f) < 0.01f &&
          std::abs(pauseBrightness(750) - 0.4f) < 0.01f && std::abs(pauseBrightness(1000) - 0.7f) < 0.01f);
}

void testFullInventory() {
    // The bar with two places: a phaser, and two grenades. Right-clicked,
    // the second place's both show over it; a click on one chooses it, and
    // it closes 1.5 seconds after the mouse goes.
    MemoryArchive data;
    data.files["Cache/Interface/Screens/Inventory/Background.frm16"] = solidFrame(320, 60, 0x001f);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=640,480\n"
                          "Inventory Pos=300,400\nInventory Bar Offset=37,12\nInventory Icon Size=34,34\n"
                          "Inventory Icon Spacing=2\nInventory Next Button Pos=287,12\n}\n}\n",
                          rules));
    TeamMember ann;
    ann.firstName = "Ann";
    GameHud hud(data, rules, {ann}, "", 1000, 1000);
    hud.setInventory({{"Phaser", -1}, {"Concussion Grenade", 3}, {"Frag Grenade", 2}}, {{0, 1, {0}}, {1, 2, {1, 2}}},
                     0);
    Surface s;
    s.create(640, 480, PixelFormat::kRGBA32);
    const auto drawn = [&](uint64_t now) {
        std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(255));
        hud.draw(s, now, 0, 500.0f, 500.0f, 400, 400);
    };
    const auto mouse = [&](EventType type, int x, int y, MouseButton button, uint64_t now) {
        Event ev;
        ev.type = type;
        ev.button = button;
        ev.mouseX = x;
        ev.mouseY = y;
        return hud.handleEvent(ev, now);
    };
    // The second place's column: x 373, its items from 376 up.
    drawn(1000);
    CHECK(!hud.fullInventory() && s.row(345)[380 * 4] == 255);
    mouse(EventType::kMouseDown, 340, 420, MouseButton::kRight, 1000);
    CHECK(hud.fullInventory());
    drawn(1100);
    CHECK(s.row(345)[380 * 4] == 0 && s.row(380)[380 * 4] == 0 && s.row(345)[340 * 4] == 255);
    const GameHud::Result chosen = mouse(EventType::kMouseDown, 380, 345, MouseButton::kLeft, 1200);
    CHECK(chosen.used && chosen.item == 2 && !hud.fullInventory());
    mouse(EventType::kMouseDown, 340, 420, MouseButton::kRight, 2000);
    mouse(EventType::kMouseMove, 100, 100, MouseButton::kLeft, 2000);
    drawn(3000);
    CHECK(hud.fullInventory());
    drawn(3600);
    CHECK(!hud.fullInventory());
}

void testDetonateButton() {
    // The remote mine chosen, its panel on the bar at (0, 420): DETONATE at
    // (140, 434), blue (Default) till pressed on, red (Press) while held
    // over it, going off only as it's let go over it.
    MemoryArchive data;
    data.files["Cache/Interface/Screens/Info Bar/Remote Mine/Detonate Default.frm16"] = solidFrame(60, 20, 0x001f);
    data.files["Cache/Interface/Screens/Info Bar/Remote Mine/Detonate Press.frm16"] = solidFrame(60, 20, 0xf800);
    const std::string mine = "CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\n"
                             "Info Renderer=CDetonateInfoRenderer\n{\nDetonate Button Pos=140,14\n}\n}\n";
    data.files["Inventory/Item Definitions/Remote Mine.txt"] = std::vector<uint8_t>(mine.begin(), mine.end());
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=640,480\n"
                          "Info Pos=0,480\n}\n}\n",
                          rules));
    TeamMember ann;
    ann.firstName = "Ann";
    GameHud hud(data, rules, {ann}, "", 1000, 1000);
    hud.setInventory({{"Remote Mine", 2}}, {{0, 1, {0}}}, 0);
    Surface s;
    s.create(640, 480, PixelFormat::kRGBA32);
    const auto red = [&] {
        std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(0));
        hud.draw(s, 0, 0, 500.0f, 500.0f, 400, 400);
        return s.row(440)[150 * 4] > 200 && s.row(440)[150 * 4 + 2] < 50;
    };
    const auto mouse = [&](EventType type, int x) {
        Event ev;
        ev.type = type;
        ev.button = MouseButton::kLeft;
        ev.mouseX = x;
        ev.mouseY = 440;
        return hud.handleEvent(ev, 0).detonate;
    };
    CHECK(!red());
    CHECK(!mouse(EventType::kMouseMove, 150) && !red());
    CHECK(!mouse(EventType::kMouseDown, 150) && red());
    CHECK(!mouse(EventType::kMouseMove, 300) && !red());
    CHECK(!mouse(EventType::kMouseUp, 300) && !red());
    CHECK(!mouse(EventType::kMouseDown, 150));
    CHECK(mouse(EventType::kMouseUp, 150) && !red());
}

void testDecoyWave() {
    // The audio decoy chosen, its panel at the bar's corner (0, 420), its
    // Sound Background, see-through, 40x20 at (10, 5) from it: a green dot
    // a column across its 32 inside, within 1.5 of its middle row (435).
    // Noisy for 2 seconds after it's put down, then smooth again.
    MemoryArchive data;
    const std::vector<std::vector<uint8_t>> clear(20, std::vector<uint8_t>{0x80 | 40});
    data.files["Cache/Interface/Screens/Info Bar/Audio Decoy/Sound Background.frm16"] =
        frameFile(40, 20, 0, 0, 0x2024, {clear});
    const std::string decoy = "CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\n"
                              "Info Renderer=CAudioDecoyInfoRenderer\n{\nSound Background Pos=10,5\n}\n}\n";
    data.files["Inventory/Item Definitions/Audio Decoy.txt"] = std::vector<uint8_t>(decoy.begin(), decoy.end());
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=640,480\n"
                          "Info Pos=0,480\n}\n}\n",
                          rules));
    TeamMember ann;
    ann.firstName = "Ann";
    GameHud hud(data, rules, {ann}, "", 1000, 1000);
    hud.setInventory({{"Audio Decoy", 2}}, {{0, 1, {0}}}, 0);
    Surface s;
    s.create(640, 480, PixelFormat::kRGBA32);
    // How far from the middle row the wave goes, -1 if a column hasn't one dot.
    const auto spread = [&](uint64_t now) {
        std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(0));
        hud.draw(s, now, 0, 500.0f, 500.0f, 400, 400);
        int most = 0;
        for (int x = 14; x < 46; ++x) {
            int dots = 0;
            for (int y = 420; y < 450; ++y)
                if (s.row(y)[x * 4 + 1] == 255 && s.row(y)[x * 4] == 0) {
                    ++dots;
                    most = std::max(most, std::abs(y - 435));
                }
            if (dots != 1)
                return -1;
        }
        return most;
    };
    CHECK(spread(1000) >= 1 && spread(1000) <= 2 && spread(1300) <= 2);
    hud.noisePanel();
    int noisy = 0;
    for (uint64_t t = 1350; t < 1600; t += 50)
        noisy = std::max(noisy, spread(t));
    CHECK(noisy >= 3);
    CHECK(spread(3300) <= 2);
}

void testMinePlace() {
    // Ann at (300, 500), a wall 100 to her right. A mine sent onto open
    // ground goes there; one sent onto the wall goes off it, on her side,
    // where she can reach it (0x48ec3e).
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,500.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityBase\n{\nName=Wall\nVisible=1\nActive=1\nCollideable=1\nModel=Walls/Wall\n"
        "Position X=400\nPosition Y=500\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=500\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Walls/Wall.mdl16"] =
        modelFile("Wall", 1, 1, 0.0f, {{-10, -80}, {10, -80}, {10, 80}, {-10, 80}, {-10, -80}});
    data.files["Cache/Models/Shots/Mine.mdl16"] =
        modelFile("Mine", 1, 1, 1.0f, {{-5, -4}, {5, -4}, {5, 4}, {-5, 4}, {-5, -4}});
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n}\n", rules));
    TeamMember ann;
    ann.firstName = "Ann";
    GameOptions options;
    MapScreen screen(data, rules, map, options, 0, {ann});
    const auto open = screen.placeFor(0, "Shots/Mine", 200.0f, 500.0f);
    CHECK(open.first == 200.0f && open.second == 500.0f);
    const auto [x, y] = screen.placeFor(0, "Shots/Mine", 400.0f, 500.0f);
    CHECK(x <= 385.0f && std::hypot(x - 400.0f, y - 500.0f) <= 58.0f);
}

void testThrowRange() {
    // Ann at (300, 500), a wall 100 to her right. A grenade needs no clear
    // line: she throws over it from where she stands. One that Needs LOS
    // isn't thrown, nor does she walk round. Its range is on the ground, the map's
    // foreshortening undone: 340 up the map is 477 away, in its 500; 380
    // up is 533, out of it.
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,500.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityBase\n{\nName=Wall\nVisible=1\nActive=1\nCollideable=1\nModel=Walls/Wall\n"
        "Position X=400\nPosition Y=500\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=500\n}\n}\n}\n";
    const auto bytesOf = [](const std::string &text) { return std::vector<uint8_t>(text.begin(), text.end()); };
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Walls/Wall.mdl16"] =
        modelFile("Wall", 1, 1, 0.0f, {{-10, -80}, {10, -80}, {10, 80}, {-10, 80}, {-10, -80}});
    data.files["Cache/Models/Shots/Grenade.mdl16"] =
        modelFile("Grenade", 1, 1, 1.0f, {}, 0.0f, false, 400.0f, grenadeLook());
    const auto grenade = [&](const std::string &more) {
        return bytesOf("CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\nItem Range=500\n" + more +
                       "Projectile=Shots/Grenade\nDischarge Action=CThrowProjectileWeaponAction\n{\n"
                       "Velocity Factor=0.725\nGravity AI=CThrowGravityAI\n{\nGravity=17\n}\n}\n"
                       "Default Inventory Item=CStarTrekProjectileWeaponInventoryItem\n{\nRounds=9\n}\n}\n");
    };
    data.files["Inventory/Item Definitions/Grenade.txt"] = grenade("Need LOS=0\n");
    data.files["Inventory/Item Definitions/Sighted Grenade.txt"] = grenade("Need LOS=1\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(
        !readTextObject("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=200,200\n}\n}\n", rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Grenade", -1}, {"Sighted Grenade", -1}};
    MapScreen screen(data, rules, map, options, 0, {ann});
    const MapScreen::Officer &a = screen.officers()[0];
    uint64_t now = 0;
    const auto run = [&](uint64_t ms) {
        for (uint64_t t = 0; t < ms; t += 20)
            screen.update(now += 20);
    };
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    CHECK(screen.apply(Command::useItem(600.0f, 500.0f)));
    run(100);
    CHECK(screen.thrown().size() == 1 && a.x == 300.0f && a.y == 500.0f);
    run(5000);
    CHECK(screen.thrown().empty());
    screen.apply(Command::chooseItem(0, 1));
    CHECK(screen.apply(Command::useItem(600.0f, 500.0f)));
    run(100);
    CHECK(screen.thrown().empty() && a.path.empty() && a.x == 300.0f);
    // The first grenade up the map, out of its reach: nor that (0x5c6cd2).
    screen.apply(Command::chooseItem(0, 0));
    CHECK(screen.apply(Command::useItem(300.0f, 120.0f)));
    run(100);
    CHECK(screen.thrown().empty() && a.path.empty() && a.y == 500.0f);
    CHECK(screen.apply(Command::useItem(300.0f, 160.0f)));
    run(100);
    CHECK(screen.thrown().size() == 1 && std::hypot(a.x - 300.0f, a.y - 500.0f) < 1.0f);
}

void testMaps() {
    // A mission's two maps: on the first, Ann and Bo, and a door's polygon
    // round Ann; on the second, a landing.
    const auto zaxOf = [](const std::string &parts) {
        const std::string s = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=500.000000,500.000000\n"
                              "\tTree List=CSortList2D\n\t{\n" +
                              parts + "\t}\n}\n";
        return std::vector<uint8_t>(s.begin(), s.end());
    };
    MemoryArchive data;
    data.files["Levels/Test A.zax"] = zaxOf(
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=100\n"
        "\t\t\tPosition Y=100\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 2\n\t\t\tPosition X=300\n"
        "\t\t\tPosition Y=300\n\t\t}\n"
        "\t\tLevel Part=CFreeRangePoly\n\t\t{\n\t\t\tName=Door\n\t\t\tPolygon=50, 50, 150, 50, 150, 150, 50, 150, 50, 50\n"
        "\t\t}\n");
    data.files["Levels/Test B.zax"] =
        zaxOf("\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Landing\n\t\t\tPosition X=700\n\t\t\tPosition Y=600\n"
              "\t\t}\n");
    GameMap a;
    GameMap b;
    CHECK(!loadMap(data, "Levels/Test A.zax", a) && !loadMap(data, "Levels/Test B.zax", b));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bo;
    bo.firstName = "Bo";
    MapScreen first(data, rules, a, options, 0, {ann, bo});
    MapScreen second(data, rules, b, options, 0, {ann, bo}, {}, nullptr, true);
    second.shareProgress(first.progress());
    // The later map has no one on it till they're sent there.
    CHECK(first.officers()[0].present && !second.officers()[0].present && !second.officers()[1].present);
    // A relocation through the door sends Ann, inside it, not Bo.
    TextObject move;
    CHECK(!readTextObject("CStarTrekRelocateTeamAction\n{\n\tNew Map Name=Test B.zax\n\tNew Location=Landing\n"
                          "\tWho To Switch=$Instigator\n\tTouching Poly=Door\n\tMake this map active=1\n"
                          "\tOnly Relocated Selected Members=0\n}\n",
                          move));
    first.runAction(&move, 0);
    const std::vector<Relocation> moves = first.takeRelocations();
    CHECK(moves.size() == 1 && moves[0].map == "Test B.zax" && moves[0].show);
    CHECK((moves[0].officers == std::vector<int>{0}) && first.takeRelocations().empty());
    // Without a polygon, the team: only Bo, chosen, with Only Relocated
    // Selected Members, and those on the other maps too without Only on
    // this map. Who To Switch isn't read.
    TextObject team;
    CHECK(!readTextObject("CStarTrekRelocateTeamAction\n{\n\tNew Map Name=Test B.zax\n\tNew Location=Landing\n"
                          "\tWho To Switch=$Instigator\n\tTouching Poly=\n\tOnly on this map=0\n"
                          "\tOnly Relocated Selected Members=1\n}\n",
                          team));
    first.apply(Command::choose(1));
    first.runAction(&team, 0);
    const std::vector<Relocation> teamMoves = first.takeRelocations();
    CHECK(teamMoves.size() == 1 && (teamMoves[0].officers == std::vector<int>{1}));
    CHECK(teamMoves[0].everyMap && teamMoves[0].chosenOnly);
    // A group's: those in its movement group, none here.
    TextObject group;
    CHECK(!readTextObject("CStarTrekRelocateGroupAction\n{\n\tNew Map Name=Test B.zax\n\tNew Location=Landing\n"
                          "\tWho To Switch=$Instigator\n\tGroup Name=Door Team\n}\n",
                          group));
    first.runAction(&group, 0);
    const std::vector<Relocation> groupMoves = first.takeRelocations();
    CHECK(groupMoves.size() == 1 && groupMoves[0].officers.empty() && groupMoves[0].group == "Door Team");
    // An action for another map is kept for it, by the same instigator,
    // its own action to run there (0x579f10).
    TextObject other;
    CHECK(!readTextObject("COtherMapAction\n{\n\tAction=CTriggerRelayAction\n\t{\n\t\tRelay Name=far relay\n"
                          "\t}\n\tOther Map Name=Test B.zax\n}\n",
                          other));
    first.runAction(&other, 1);
    const std::vector<MapScreen::OtherMapAction> sent = first.takeOtherMapActions();
    CHECK(sent.size() == 1 && sent[0].map == "Test B.zax" && sent[0].instigator == 1);
    CHECK(sent[0].action && sent[0].action->className == "CTriggerRelayAction" && first.takeOtherMapActions().empty());
    // A place named whole, else the first free numbered one, else the
    // team's spawn points: "Landing" on the second; a list of names, none
    // a part's, the first spawn point on the first.
    float x = 0.0f;
    float y = 0.0f;
    CHECK(second.arrivalPlace(0, "Landing", x, y) && x == 700.0f && y == 600.0f);
    CHECK(first.arrivalPlace(1, "space1,space2", x, y) && x == 100.0f && y == 100.0f);
    // She leaves the first and arrives at the landing, as she was.
    CHECK(second.arrivalPlace(0, moves[0].location, x, y) && x == 700.0f && y == 600.0f);
    first.apply(Command::choose(0));
    const int chooser = first.chooserOf(0);
    second.arrive(0, first.officers()[0], x, y);
    first.depart(0);
    CHECK(!first.officers()[0].present && second.officers()[0].present && second.officers()[0].x == 700.0f);
    // Chosen there still by the player who had her chosen (0x5cad71).
    CHECK(chooser == 0 && !second.officers()[0].chosen);
    second.keepChosen(0, chooser);
    CHECK(second.officers()[0].chosen);
    // Chosen on the first map's team bar, she's on the other map.
    first.apply(Command::choose(0));
    CHECK(!first.officers()[0].chosen);
    // The mission's progress is the same on both: ended on one, it's over
    // on the other.
    TextObject end;
    CHECK(!readTextObject("CDisplayMissionFailedScreenAction\n{\n\tScript=None\n\tMission Over Text=None\n}\n", end));
    second.runAction(&end);
    Surface surface;
    surface.create(640, 480, PixelFormat::kRGBA32);
    first.draw(surface, 100);
    CHECK(first.missionOver() && !first.missionCompleted());
}

void testInterface() {
    // Ann at (100, 100); a guard at (300, 300) facing left, seeing 100
    // ahead, 90 degrees across.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=300.000000,300.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Guard\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
        "\t\t\t\t\tCurrent State=Patrol\n\t\t\t\t\tMax Distance=100\n\t\t\t\t\tVision Cone=90\n"
        "\t\t\t\t}\n\t\t\t}\n\t\t\tModel=Characters/Guard\n\t\t\tPosition X=300\n\t\t\tPosition Y=300\n"
        "\t\t\tFacing Angle=0\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=100\n"
        "\t\t\tPosition Y=100\n\t\t}\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=400,400\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    screen.apply(Command::choose(0));
    const MapScreen::Officer &a = screen.officers()[0];
    // Time stopped: an order's given, but she doesn't move till it goes on.
    screen.setPaused(true);
    screen.apply(Command::order(100.0f, 200.0f));
    screen.update(1000);
    CHECK(a.y == 100.0f && !a.path.empty());
    screen.setPaused(false);
    screen.update(2000);
    CHECK(a.y > 100.0f);
    // Cancel Orders: she stops where she is.
    screen.apply(Command::plain(Command::Kind::kCancelOrders));
    const float y = a.y;
    screen.update(3000);
    CHECK(a.path.empty() && a.y == y);
    // The vision button: choosing, then showing, nobody watched yet
    // (0x5b6bfc); Cycle Vision Cones then watches the guard, the only
    // one in the view (0x5b6c90); then off.
    CHECK(screen.visionState() == 0);
    screen.apply(Command::plain(Command::Kind::kPressVision));
    CHECK(screen.visionState() == 1 && screen.visionEnemy() == -1);
    screen.apply(Command::plain(Command::Kind::kPressVision));
    CHECK(screen.visionState() == 2 && screen.visionEnemy() == -1);
    screen.moveCamera(300.0f, 300.0f);
    screen.apply(Command::cycleVision(false));
    CHECK(screen.visionState() == 2 && screen.visionEnemy() == 0);
    // Back, with Shift, round to the last: the same one (0x5b6df3).
    screen.apply(Command::cycleVision(true));
    CHECK(screen.visionState() == 2 && screen.visionEnemy() == 0);
    // Its sight's blue added inside the cone, as a Trans Blue polygon's, red
    // and green as they were (0x5429e4); behind it nothing's drawn.
    Surface shown;
    shown.create(640, 480, PixelFormat::kRGBA32);
    screen.draw(shown, 3000);
    screen.apply(Command::plain(Command::Kind::kPressVision));
    CHECK(screen.visionState() == 0);
    Surface hidden;
    hidden.create(640, 480, PixelFormat::kRGBA32);
    screen.draw(hidden, 3000);
    const auto px = [](const Surface &s, int x, int y) { return s.row(y)[x * 4]; };
    int tinted = 0;
    bool blue = true;
    for (int y = 0; y < 480; ++y)
        for (int x = 0; x < 640; ++x)
            if (std::memcmp(shown.row(y) + x * 4, hidden.row(y) + x * 4, 3) != 0) {
                ++tinted;
                const uint8_t *a = shown.row(y) + x * 4;
                const uint8_t *b = hidden.row(y) + x * 4;
                blue = blue && a[0] == b[0] && a[1] == b[1] && a[2] == std::min(255, b[2] + 82);
            }
    CHECK(tinted > 1000 && blue);
    CHECK(px(shown, 260, 200) == px(hidden, 260, 200));
    // Esc opens the escape menu; Esc again goes back.
    Event esc;
    esc.type = EventType::kKeyDown;
    esc.key = key::kEscape;
    CHECK(screen.handleEvent(esc, nullptr, 3000) == MapScreen::Choice::kNone && screen.escapeShown());
    CHECK(screen.escapeShown());
    Surface s;
    s.create(640, 480, PixelFormat::kRGBA32);
    screen.draw(s, 3100);
    screen.handleEvent(esc, nullptr, 3200);
    CHECK(!screen.escapeShown());
    // Its RESTART MISSION, said yes to, begins the mission again from its
    // beginning (0x5bb085), where the End Game Menu's goes back to its maps.
    screen.handleEvent(esc, nullptr, 3210);
    Event restart;
    restart.type = EventType::kKeyDown;
    restart.key = 'm';
    restart.mods = keymod::kAlt;
    CHECK(screen.handleEvent(restart, nullptr, 3220) == MapScreen::Choice::kNone);
    restart.mods = 0;
    restart.key = key::kLeft;
    CHECK(screen.handleEvent(restart, nullptr, 3225) == MapScreen::Choice::kNone);
    restart.key = key::kReturn;
    CHECK(screen.handleEvent(restart, nullptr, 3230) == MapScreen::Choice::kBeginAgain);
    if (screen.escapeShown())
        screen.handleEvent(esc, nullptr, 3240);
    // A joystick's button bound to Pause stops time, as its key does.
    options.controls.bindJoystick(7, 1);
    Event joy;
    joy.type = EventType::kJoyButtonDown;
    joy.joyButton = 1;
    screen.handleEvent(joy, nullptr, 3250);
    CHECK(screen.paused());
    screen.handleEvent(joy, nullptr, 3260);
    CHECK(!screen.paused());
    // O opens the objectives, and O again closes them.
    Event o;
    o.type = EventType::kKeyDown;
    o.key = 'o';
    screen.handleEvent(o, nullptr, 3300);
    CHECK(screen.objectivesShown());
    screen.handleEvent(o, nullptr, 3400);
    CHECK(!screen.objectivesShown());
}

void testGadgets() {
    // Ann with a phaser that can stun, remote mines and a tricorder; a
    // guard 200 off, looking away.
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,300.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Guard\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n"
        "\t\t\t\t\tCurrent State=Patrol\n\t\t\t\t\tMax Distance=50\n\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tModel=Characters/Guard\n\t\t\tPosition X=500\n\t\t\tPosition Y=300\n\t\t\tFacing Angle=3.14159\n"
        "\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=300\n"
        "\t\t\tPosition Y=300\n\t\t}\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1);
    data.files["Cache/Models/Shots/Remote.mdl16"] = modelFile("Remote", 1, 1, 1.0f, {}, 40.0f, false, 0.0f);
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    data.files["Levels/Model Descriptions.RDS"] = bytesOf(":A test model\r\nA guard, armed.\r\n");
    data.files["Inventory/Item Definitions/Phaser.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tDisplay In Inventory=1\n\tWeapon Damage=25\n"
                "\tReuse Delay=0.5\n\tItem Range=375\n\tStun Duration=15\n\tHas Multiple Settings=1\n"
                "\tDischarge Action=CShootEnergyWeaponAction\n\t{\n\t}\n"
                "\tDefault Inventory Item=CStarTrekEnergyWeaponInventoryItem\n\t{\n\t\tWeapon Setting=Kill\n\t}\n"
                "\tInfo Renderer=CPhaserInfoRenderer\n\t{\n\t\tStun Pos=155,39\n\t}\n}\n");
    data.files["Inventory/Item Definitions/Remote Mine.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tDisplay In Inventory=1\n\tWeapon Damage=60\n"
                "\tDefault Inventory Item=CStarTrekRemoteMineInventoryItem\n\t{\n\t\tRounds=2\n\t}\n"
                "\tProcess=CProcess\n\t{\n\t\tProcess Type=Shoot\n\t\tProcess Activity=CDropItemAI\n\t\t{\n"
                "\t\t\tDestination Action=CDropItemAtTargetAction\n\t\t\t{\n"
                "\t\t\t\tModel to Create=Shots/Remote\n\t\t\t\tDeploy Sequence=Deploy\n\t\t\t}\n\t\t}\n\t}\n"
                "\tInfo Renderer=CDetonateInfoRenderer\n\t{\n\t\tDetonate Button Pos=140,14\n\t}\n}\n");
    data.files["Inventory/Item Definitions/Tricorder.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tDisplay In Inventory=1\n\tItem Range=450\n"
                "\tProcess=CProcess\n\t{\n\t\tProcess Type=Scan\n\t}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Phaser", -1}, {"Remote Mine", -1}, {"Tricorder", -1}};
    MapScreen screen(data, rules, map, options, 0, {ann});
    const MapScreen::Officer &a = screen.officers()[0];
    const MapScreen::Enemy &guard = screen.enemies()[0];
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    // The phaser, set to kill as it comes, switched to stun: the guard's
    // stunned, not hurt.
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    CHECK(!a.items[0].stun);
    screen.apply(Command::plain(Command::Kind::kToggleStun));
    CHECK(a.items[0].stun);
    screen.apply(Command::attack(0));
    run(500);
    CHECK(guard.state == "Stun" && guard.health == 100.0f);
    // A remote mine put down by the guard; she walks off, and it goes
    // when it's set off: the guard, 20 off, hurt by half of twice its 40.
    screen.apply(Command::chooseItem(0, 1));
    CHECK(a.items[1].count == 2 && screen.apply(Command::useItem(480.0f, 300.0f)));
    run(8000);
    CHECK(screen.mines().size() == 1 && a.items[1].count == 1);
    CHECK(screen.mines()[0].item->deploySequence == "Deploy");
    screen.apply(Command::order(250.0f, 300.0f));
    run(16000);
    // It goes a quarter second after DETONATE.
    screen.apply(Command::plain(Command::Kind::kDetonate));
    run(16200);
    CHECK(screen.mines().size() == 1);
    run(16300);
    CHECK(screen.mines().empty() && guard.health >= 40.0f && guard.health < 100.0f && a.health == 100.0f);
    // The tricorder on the guard: the description of its model.
    screen.apply(Command::chooseItem(0, 2));
    drawOnce(screen, now);
    CHECK(screen.apply(Command::useItem(500.0f, 300.0f)));
    run(17000);
    CHECK(screen.scanText() == "A guard, armed.");
}

void testScansPerOfficer() {
    // Ann and Bob, each with a tricorder, and a crate: each officer's
    // tricorder keeps what it last said (0x55d410).
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=400.000000,300.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Crate\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tModel=Props/Crate\n\t\t\tPosition X=500\n\t\t\tPosition Y=300\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=300\n"
        "\t\t\tPosition Y=300\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 2\n\t\t\tPosition X=300\n"
        "\t\t\tPosition Y=360\n\t\t}\n\t}\n}\n";
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Props/Crate.mdl16"] = modelFile("Crate", 1, 1);
    data.files["Levels/Model Descriptions.RDS"] = bytesOf(":A test model\r\nA crate.\r\n");
    data.files["Inventory/Item Definitions/Tricorder.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tDisplay In Inventory=1\n\tItem Range=450\n"
                "\tProcess=CProcess\n\t{\n\t\tProcess Type=Scan\n\t}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Tricorder", -1}};
    TeamMember bob = ann;
    bob.firstName = "Bob";
    MapScreen screen(data, rules, map, options, 0, {ann, bob});
    uint64_t now = 0;
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    drawOnce(screen, now);
    CHECK(screen.apply(Command::useItem(500.0f, 300.0f)));
    while (now < 3000)
        screen.update(now += 50);
    CHECK(screen.scanText() == "A crate.");
    screen.apply(Command::choose(1));
    CHECK(screen.scanText().empty());
    screen.apply(Command::choose(0));
    CHECK(screen.scanText() == "A crate.");
}

void testStunSwitch() {
    // Ann and Bob, both chosen, each with a phaser: the panel's switch
    // sets both phasers, as it does every chosen officer's (0x5b6390).
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=400.000000,300.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=300\n"
        "\t\t\tPosition Y=300\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 2\n\t\t\tPosition X=300\n"
        "\t\t\tPosition Y=360\n\t\t}\n\t}\n}\n";
    const auto bytesOf = [](const std::string &text) { return std::vector<uint8_t>(text.begin(), text.end()); };
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Inventory/Item Definitions/Phaser.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tDisplay In Inventory=1\n\tHas Multiple Settings=1\n"
                "\tDefault Inventory Item=CStarTrekEnergyWeaponInventoryItem\n\t{\n\t\tWeapon Setting=Kill\n\t}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n}\n", rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Phaser", -1}};
    TeamMember bob = ann;
    bob.firstName = "Bob";
    MapScreen screen(data, rules, map, options, 0, {ann, bob});
    screen.apply(Command::chooseItem(0, 0));
    screen.apply(Command::chooseItem(1, 0));
    screen.apply(Command::chooseAll());
    screen.apply(Command::plain(Command::Kind::kToggleStun));
    CHECK(screen.officers()[0].items[0].stun && screen.officers()[1].items[0].stun);
    screen.apply(Command::plain(Command::Kind::kToggleStun));
    CHECK(!screen.officers()[0].items[0].stun && !screen.officers()[1].items[0].stun);
}

void testBorgShields() {
    // Two Borg with shields: phaser hits adapt both (0.2, then 0.33 for the
    // same type again), and once at 1 a phaser does nothing; the sniper
    // rifle's Unavoidable damage always gets through (0x43de10).
    const std::string borg = "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=2\n"
                             "\t\t\t\tActivity=CBorgAI\n\t\t\t\t{\n\t\t\t\t\tCurrent State=Patrol\n"
                             "\t\t\t\t\tStun State=Attack\n\t\t\t\t}\n"
                             "\t\t\t\tActivity=CShieldAI\n\t\t\t\t{\n"
                             "\t\t\t\t\tRender Effect=CModelRenderEffect\n\t\t\t\t\t{\n"
                             "\t\t\t\t\t\tModel=Special Effects/Shield\n\t\t\t\t\t\tSequence=Hit\n"
                             "\t\t\t\t\t}\n\t\t\t\t\tWho To Adapt=Enemy\n\t\t\t\t}\n\t\t\t}\n"
                             "\t\t\tModel=Characters/Borg\n";
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,300.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Borg 1\n\t\t\tVisible=1\n\t\t\tActive=1\n" +
        borg +
        "\t\t\tPosition X=900\n\t\t\tPosition Y=300\n\t\t}\n"
        "\t\tLevel Part=CEntityWalking\n\t\t{\n\t\t\tName=Borg 2\n\t\t\tVisible=1\n\t\t\tActive=1\n" +
        borg +
        "\t\t\tPosition X=900\n\t\t\tPosition Y=600\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=300\n"
        "\t\t\tPosition Y=300\n\t\t}\n\t}\n}\n";
    const auto bytesOf = [](const std::string &text) { return std::vector<uint8_t>(text.begin(), text.end()); };
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Characters/Borg.mdl16"] = modelFile("Borg", 1, 1);
    data.files["Damage Types/Unavoidable.txt"] = bytesOf("CDamageTypeDefinition\n{\n\tUnavoidable damage=1\n}\n");
    data.files["Damage Types/Phaser Type 2.txt"] = bytesOf("CDamageTypeDefinition\n{\n\tUnavoidable damage=0\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n}\n", rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    ItemDefinition phaser;
    phaser.weaponDamage = 5.0f;
    phaser.damageType = "Phaser Type 2";
    ItemDefinition rifle = phaser;
    rifle.damageType = "Unavoidable";
    const MapScreen::Enemy &one = screen.enemies()[0];
    const MapScreen::Enemy &two = screen.enemies()[1];
    CHECK(one.health == 100.0f);
    for (int hit = 0; hit < 4; ++hit)
        screen.hurtEnemy(0, phaser, -1, false);
    // 0.2, 0.53, 0.86, 1.19: four hits through, shared with the other.
    CHECK(one.health == 80.0f && two.adapted.at("Phaser Type 2") >= 1.0f);
    screen.hurtEnemy(0, phaser, -1, false);
    screen.hurtEnemy(1, phaser, -1, false);
    CHECK(one.health == 80.0f && two.health == 100.0f);
    screen.hurtEnemy(1, rifle, -1, false);
    CHECK(two.health == 95.0f);
}

void testNumberedTargets() {
    // A door whose process sends both chosen through "Spot #1-2#", in the
    // movement group Pair: each to the first spot they fit at, the second
    // there choosing again, so they end at one each.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto spot = [](int n, int x) {
        return "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Spot " + std::to_string(n) +
               "\n\t\t\tPosition X=" + std::to_string(x) + "\n\t\t\tPosition Y=500\n\t\t}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,300.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Door\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CProcessListAI\n\t\t\t\t{\n"
        "\t\t\t\t\tProcess=Array\n\t\t\t\t\t{\n\t\t\t\t\t\tItem Count=1\n\t\t\t\t\t\tProcess=CProcess\n"
        "\t\t\t\t\t\t{\n\t\t\t\t\t\t\tProcess Type=Use\n\t\t\t\t\t\t\tProcess Cursor=Generic Use\n"
        "\t\t\t\t\t\t\tRequired Selected Item=!None\n\t\t\t\t\t\t\tRequired Item In Inventory=!None\n"
        "\t\t\t\t\t\t\tAllow Multiple Members=1\n\t\t\t\t\t\t\tProcess Activity=Array\n\t\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\t\tItem Count=1\n\t\t\t\t\t\t\t\tProcess Activity=CGotoTargetsAI\n\t\t\t\t\t\t\t\t{\n"
        "\t\t\t\t\t\t\t\t\tTarget=Spot #1-2#\n\t\t\t\t\t\t\t\t\tMovment Group Name=Pair\n"
        "\t\t\t\t\t\t\t\t}\n\t\t\t\t\t\t\t}\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n"
        "\t\t\tModel=Props/Console\n\t\t\tPosition X=600\n\t\t\tPosition Y=300\n\t\t}\n" +
        spot(1, 300) + spot(2, 400) +
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=300\n"
        "\t\t\tPosition Y=300\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 2\n\t\t\tPosition X=340\n"
        "\t\t\tPosition Y=300\n\t\t}\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Props/Console.mdl16"] = modelFile("Console", 1, 1);
    data.files["Cache/Models/Bodies/Body.mdl16"] =
        modelFile("Body", 1, 1, 100.0f, {{-8.0f, -8.0f}, {8.0f, -8.0f}, {8.0f, 8.0f}, {-8.0f, 8.0f}});
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.bodyModel = "Bodies/Body";
    TeamMember bo = ann;
    bo.firstName = "Bo";
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    const MapScreen::Officer &a = screen.officers()[0];
    const MapScreen::Officer &b = screen.officers()[1];
    uint64_t now = 0;
    screen.apply(Command::choose(0));
    screen.apply(Command::choose(1, true));
    screen.moveCamera(600.0f, 300.0f);
    drawOnce(screen, now);
    Event click;
    click.type = EventType::kMouseMove;
    click.mouseX = int(600.0f - screen.mapX(0));
    click.mouseY = int(300.0f - screen.mapY(0));
    screen.handleEvent(click, nullptr, now);
    click.type = EventType::kMouseDown;
    click.button = MouseButton::kRight;
    screen.handleEvent(click, nullptr, now);
    click.type = EventType::kMouseUp;
    screen.handleEvent(click, nullptr, now);
    CHECK(a.task == MapScreen::Officer::Task::kProcess && b.task == MapScreen::Officer::Task::kProcess);
    screen.update(now += 50);
    CHECK(a.group == "Pair" && b.group == "Pair");
    while (now < 30000)
        screen.update(now += 50);
    // Their process over, they're out of the group.
    CHECK(a.task == MapScreen::Officer::Task::kNone && b.task == MapScreen::Officer::Task::kNone);
    CHECK(a.group.empty() && b.group.empty());
    const auto at = [](const MapScreen::Officer &o, float x) { return std::hypot(o.x - x, o.y - 500.0f) <= 5.0f; };
    // Both chose Spot 1, free as they set off; the one there second finds
    // it taken and gives up beside it, without the Done Action (0x437a00,
    // 0x437ae4).
    CHECK((at(a, 300.0f) || at(b, 300.0f)) && !at(a, 400.0f) && !at(b, 400.0f));
    // Sent again, the other fits only at Spot 2 and goes there.
    const bool annOn = std::hypot(a.x - 300.0f, a.y - 500.0f) < std::hypot(b.x - 300.0f, b.y - 500.0f);
    screen.apply(Command::choose(annOn ? 1 : 0));
    click.type = EventType::kMouseMove;
    screen.handleEvent(click, nullptr, now);
    click.type = EventType::kMouseDown;
    screen.handleEvent(click, nullptr, now);
    click.type = EventType::kMouseUp;
    screen.handleEvent(click, nullptr, now);
    while (now < 60000)
        screen.update(now += 50);
    CHECK((at(a, 300.0f) && at(b, 400.0f)) || (at(a, 400.0f) && at(b, 300.0f)));
}

void testProcesses() {
    // A console whose process, used with nothing chosen, walks the officer
    // to it and puts a line on the tricorder's panel and the crate on the
    // minimap; a guard with a scan of its own for the tricorder.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const std::string process = [] {
        return std::string("\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CProcessListAI\n"
                           "\t\t\t\t{\n\t\t\t\t\tProcess=Array\n\t\t\t\t\t{\n\t\t\t\t\t\tItem Count=2\n");
    }();
    const auto use = [](const std::string &type, const std::string &item, const std::string &line,
                        const std::string &more) {
        return "\t\t\t\t\t\tProcess=CProcess\n\t\t\t\t\t\t{\n\t\t\t\t\t\t\tProcess Type=" + type +
               "\n\t\t\t\t\t\t\tProcess Cursor=Generic Use\n\t\t\t\t\t\t\tRequired Selected Item=" + item +
               "\n\t\t\t\t\t\t\tRequired Item In Inventory=!None\n\t\t\t\t\t\t\tProcess Activity=Array\n"
               "\t\t\t\t\t\t\t{\n\t\t\t\t\t\t\t\tItem Count=2\n\t\t\t\t\t\t\t\tProcess Activity=CGoToAI\n"
               "\t\t\t\t\t\t\t\t{\n\t\t\t\t\t\t\t\t\tDestination=$trigger\n\t\t\t\t\t\t\t\t}\n"
               "\t\t\t\t\t\t\t\tProcess Activity=CActionAI\n\t\t\t\t\t\t\t\t{\n"
               "\t\t\t\t\t\t\t\t\tAction=CMultipleActionsAction\n\t\t\t\t\t\t\t\t\t{\n"
               "\t\t\t\t\t\t\t\t\t\tAction=Array\n\t\t\t\t\t\t\t\t\t\t{\n\t\t\t\t\t\t\t\t\t\t\tItem Count=2\n"
               "\t\t\t\t\t\t\t\t\t\t\tAction=CTricorderDialogAction\n\t\t\t\t\t\t\t\t\t\t\t{\n"
               "\t\t\t\t\t\t\t\t\t\t\t\tScript=Test\n\t\t\t\t\t\t\t\t\t\t\t\tLine=" +
               line + "\n\t\t\t\t\t\t\t\t\t\t\t}\n" + more +
               "\t\t\t\t\t\t\t\t\t\t}\n\t\t\t\t\t\t\t\t\t}\n\t\t\t\t\t\t\t\t}\n\t\t\t\t\t\t\t}\n\t\t\t\t\t\t}\n";
    };
    const std::string poi = "\t\t\t\t\t\t\t\t\t\t\tAction=CAddAIAction\n\t\t\t\t\t\t\t\t\t\t\t{\n"
                            "\t\t\t\t\t\t\t\t\t\t\t\tTarget Name=Crate\n"
                            "\t\t\t\t\t\t\t\t\t\t\t\tAI=CMiniMapPointOfInterestAI\n\t\t\t\t\t\t\t\t\t\t\t\t{\n"
                            "\t\t\t\t\t\t\t\t\t\t\t\t}\n\t\t\t\t\t\t\t\t\t\t\t}\n";
    const std::string none = "\t\t\t\t\t\t\t\t\t\t\tAction=CDelayAction\n\t\t\t\t\t\t\t\t\t\t\t{\n"
                             "\t\t\t\t\t\t\t\t\t\t\t}\n";
    const std::string zax =
        "CLayerSaveData\n{\n\tWidth=2000\n\tHeight=2000\n\tView Position=500.000000,300.000000\n"
        "\tTree List=CSortList2D\n\t{\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Console\n\t\t\tVisible=1\n\t\t\tActive=1\n" +
        process + use("Use", "!None", "Console", poi) + use("Scan", "Tricorder", "Scanned", none) +
        "\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t\tModel=Props/Console\n\t\t\tPosition X=600\n\t\t\tPosition Y=300\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Crate\n\t\t\tVisible=1\n\t\t\tActive=1\n"
        "\t\t\tPosition X=900\n\t\t\tPosition Y=900\n\t\t}\n"
        "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Away Team Spawn Point 1\n\t\t\tPosition X=300\n"
        "\t\t\tPosition Y=300\n\t\t}\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Props/Console.mdl16"] = modelFile("Console", 1, 1);
    data.files["Levels/Test.RDS"] = bytesOf(":Console\r\nAccess granted.\r\n:Scanned\r\nA console.\r\n");
    data.files["Inventory/Item Types/!None.txt"] = bytesOf("CInventoryTypeDefinition\n{\n}\n");
    data.files["Inventory/Item Types/Gadget.txt"] = bytesOf("CInventoryTypeDefinition\n{\n}\n");
    data.files["Inventory/Item Types/Primary.txt"] = bytesOf("CInventoryTypeDefinition\n{\n}\n");
    const auto item = [&](const std::string &name, const std::string &type, const std::string &more) {
        data.files["Inventory/Item Definitions/" + name + ".txt"] =
            bytesOf("CStarTrekInventoryItemDefinition\n{\n\tDisplay In Inventory=1\n\tInventory Type=" + type + "\n" +
                    more + "}\n");
    };
    item("Phaser", "Primary",
         "\tWeapon Damage=25\n\tDischarge Action=CShootEnergyWeaponAction\n\t{\n\t}\n"
         "\tProcess=CProcess\n\t{\n\t\tProcess Type=Shoot\n\t\tProcess Cursor=Phaser\n\t}\n"
         "\tEntity Hovering Cursor=Phaser Active\n");
    item("Tricorder", "Gadget",
         "\tItem Range=450\n\tProcess=CProcess\n\t{\n\t\tProcess Type=Scan\n"
         "\t\tProcess Cursor=Tricorder Active\n\t\tCan't Use Cursor=Tricorder Inactive\n\t}\n"
         "\tEntity Hovering Cursor=Tricorder Active\n\tOnly Execute If Hovering=1\n");
    item("Hypospray", "Gadget", "");
    item("Rifle", "Gadget",
         "\tItem Range=50\n\tProcess=CProcess\n\t{\n\t\tProcess Type=Shoot\n\t\tProcess Cursor=Rifle\n"
         "\t\tCan't Use Cursor=Rifle Inactive\n\t}\n\tEntity Hovering Cursor=Rifle Active\n"
         "\tShow Obscured Cursor=1\n\tObscured Cursor=Rifle Obscured\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Tricorder", -1}, {"Phaser", -1}, {"Hypospray", 3}, {"Rifle", -1}};
    MapScreen screen(data, rules, map, options, 0, {ann});
    const MapScreen::Officer &a = screen.officers()[0];
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    screen.apply(Command::choose(0));
    // The bar: a place for each type, in the types' order, the
    // Tricorder, Hypospray and Rifle sharing the gadgets'.
    const std::vector<std::vector<int>> places = screen.itemPlaces(a);
    CHECK(places.size() == 2 && (places[0] == std::vector<int>{0, 2, 3}) && places[1] == std::vector<int>{1});
    // Inventory Next: along the gadgets, then on to the phaser; Prev back.
    screen.apply(Command::chooseItem(0, 0));
    screen.apply(Command::stepItem(0, 1));
    CHECK(a.item == 2);
    screen.apply(Command::stepItem(0, 1));
    CHECK(a.item == 3);
    screen.apply(Command::stepItem(0, 1));
    CHECK(a.item == 1);
    screen.apply(Command::stepItem(0, -1));
    CHECK(a.item == 3);
    // The pointer: the edge's arrow, the phaser's over the map, the
    // console's process cursor.
    Event mv;
    mv.type = EventType::kMouseMove;
    mv.mouseX = 100;
    mv.mouseY = 1;
    screen.handleEvent(mv, nullptr, now);
    CHECK(screen.cursorName() == "Move Up");
    screen.apply(Command::chooseItem(0, 1));
    mv.mouseX = 180;
    mv.mouseY = 100;
    screen.handleEvent(mv, nullptr, now);
    CHECK(screen.cursorName() == "Phaser");
    screen.moveCamera(600.0f, 300.0f);
    drawOnce(screen, now);
    mv.mouseX = int(600.0f - screen.mapX(0));
    mv.mouseY = int(300.0f - screen.mapY(0));
    screen.handleEvent(mv, nullptr, now);
    CHECK(screen.cursorName() == "Generic Use");
    // The Move Button (the left) there only sends her there; the Action
    // Button (the right) has her go through its process: she walks to the
    // console; its line's on the tricorder's panel, and the crate's on the
    // minimap.
    Event click;
    click.type = EventType::kMouseDown;
    click.button = MouseButton::kLeft;
    click.mouseX = mv.mouseX;
    click.mouseY = mv.mouseY;
    screen.handleEvent(click, nullptr, now);
    click.type = EventType::kMouseUp;
    screen.handleEvent(click, nullptr, now);
    CHECK(a.task == MapScreen::Officer::Task::kNone && !a.path.empty());
    click.type = EventType::kMouseDown;
    click.button = MouseButton::kRight;
    screen.handleEvent(click, nullptr, now);
    click.type = EventType::kMouseUp;
    screen.handleEvent(click, nullptr, now);
    CHECK(a.task == MapScreen::Officer::Task::kProcess);
    run(10000);
    CHECK(a.task == MapScreen::Officer::Task::kNone && std::hypot(a.x - 600.0f, a.y - 300.0f) <= 30.0f);
    CHECK(screen.scanText() == "Access granted.");
    const std::vector<GameHud::Mark> marks = screen.minimapMarks();
    CHECK(marks.size() == 2 && marks[1].kind == GameHud::Mark::kInterest && marks[1].x == 900.0f);
    // The tricorder chosen: the console's scan for it.
    screen.apply(Command::chooseItem(0, 0));
    CHECK(screen.cursorName() == "Generic Use");
    CHECK(screen.apply(Command::useItem(600.0f, 300.0f)));
    run(12000);
    CHECK(screen.scanText() == "A console.");
    // Reversed, the right button's the Move Button.
    const float backX = a.x;
    const float backY = a.y;
    options.controls.scheme = 1;
    click.button = MouseButton::kRight;
    click.mouseX = int(a.x - screen.mapX(0));
    click.mouseY = int(a.y + 60.0f - screen.mapY(0));
    click.type = EventType::kMouseDown;
    screen.handleEvent(click, nullptr, now);
    click.type = EventType::kMouseUp;
    screen.handleEvent(click, nullptr, now);
    CHECK(!a.path.empty() && a.task == MapScreen::Officer::Task::kNone);
    options.controls.scheme = 0;
    screen.apply(Command::order(backX, backY));
    run(16000);
    // Over the ground the tricorder, used only on something, can't be; the
    // rifle out of its reach shows its Obscured Cursor, and over the
    // console in reach, the console's Use process's.
    const auto pointAt = [&](float px, float py) {
        mv.mouseX = int(px - screen.mapX(0));
        mv.mouseY = int(py - screen.mapY(0));
        screen.handleEvent(mv, nullptr, now);
    };
    pointAt(a.x, a.y + 80.0f);
    CHECK(screen.cursorName() == "Tricorder Inactive");
    screen.apply(Command::chooseItem(0, 3));
    CHECK(screen.cursorName() == "Rifle Obscured");
    pointAt(600.0f, 300.0f);
    CHECK(screen.cursorName() == "Generic Use");

    // Reach is any chosen officer's whose chosen item is of the same kind:
    // a place beyond Ann's rifle but by Bob's is in reach once he's chosen
    // too with his rifle (0x5b6580).
    TeamMember bob;
    bob.firstName = "Bob";
    bob.inventory = {{"Rifle", -1}};
    MapScreen pair(data, rules, map, options, 0, {ann, bob});
    const MapScreen::Officer &a2 = pair.officers()[0];
    const MapScreen::Officer &b2 = pair.officers()[1];
    pair.apply(Command::choose(0));
    pair.apply(Command::chooseItem(0, 3));
    pair.apply(Command::chooseItem(1, 0));
    const float far = b2.x - a2.x > 0.0f ? b2.x + 20.0f : b2.x - 20.0f;
    CHECK(std::abs(far - a2.x) > 70.0f);
    pair.moveCamera(far, b2.y);
    mv.mouseX = int(far - pair.mapX(0));
    mv.mouseY = int(b2.y - pair.mapY(0));
    pair.handleEvent(mv, nullptr, now);
    CHECK(pair.cursorName() == "Rifle Obscured");
    pair.apply(Command::choose(1, true));
    pair.handleEvent(mv, nullptr, now);
    CHECK(pair.cursorName() == "Rifle");
    // Zoom Out held a second shows 30 steps more of the map, then no more
    // than 1.5 times; Reset; Zoom In held a little, let go, eases back.
    screen.holdZoom(-1, true);
    run(now + 1000);
    CHECK(std::abs(1.0f / screen.zoom() - 1.3f) < 0.02f);
    run(now + 5000);
    CHECK(std::abs(1.0f / screen.zoom() - 1.5f) < 0.001f);
    screen.holdZoom(-1, false);
    screen.holdZoom(0, true);
    CHECK(screen.zoom() == 1.0f && screen.mapX(0) == screen.cameraX() - 100.0f);
    screen.holdZoom(1, true);
    run(now + 200);
    screen.holdZoom(1, false);
    CHECK(1.0f / screen.zoom() < 0.97f);
    run(now + 2000);
    CHECK(screen.zoom() == 1.0f);
    // A scroll key and Zoom In held as the focus goes, or the game's paused:
    // both let go, the view slowing to a stop and the zoom staying where
    // it's got to, as if they'd been let go.
    Event held;
    held.type = EventType::kKeyDown;
    held.key = key::kLeft;
    held.place = keyPlace(0x14b);
    const float beforeHeld = screen.cameraX();
    screen.handleEvent(held, nullptr, now);
    screen.holdZoom(1, true);
    run(now + 500);
    CHECK(screen.cameraX() < beforeHeld && screen.zoom() > 1.0f);
    screen.letGo();
    run(now + 8000);
    const float letGoX = screen.cameraX();
    const float letGoZoom = screen.zoom();
    run(now + 1000);
    CHECK(screen.cameraX() == letGoX && screen.zoom() == letGoZoom);
    screen.holdZoom(0, true);
    CHECK(screen.cameraX() == letGoX && screen.zoom() == 1.0f);
    // The mouse at the view's right edge a second: the scrolling gaining
    // 15 a frame to 450 a second, about 232 pixels; moved off, it slows by
    // 0.9 a frame, 135 pixels more, and stops.
    const float startX = screen.cameraX();
    Event move;
    move.type = EventType::kMouseMove;
    move.mouseX = 199;
    move.mouseY = 50;
    screen.handleEvent(move, nullptr, now);
    run(now + 1000);
    const float moved = screen.cameraX() - startX;
    CHECK(moved > 215.0f && moved < 250.0f);
    move.mouseX = 100;
    screen.handleEvent(move, nullptr, now);
    run(now + 4000);
    const float stopped = screen.cameraX();
    run(now + 1000);
    CHECK(screen.cameraX() == stopped && std::abs(stopped - startX - moved - 135.0f) < 5.0f);
}

void testPolygonProcesses() {
    // A gas cloud's polygon about (450, 300): the tricorder's scan of it runs
    // as the pointer goes over it, the medical tricorder's once clicked. A
    // panel at (800, 300) used only by its hot spot, a polygon to its right.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto process = [](const std::string &type, const std::string &item, bool hovering, const std::string &lamp) {
        return "Process=CProcess\n{\nProcess Type=" + type + "\nRequired Selected Item=" + item +
               "\nRequired Item In Inventory=!None\nExecute if Hovering=" + (hovering ? "1" : "0") +
               "\nProcess Activity=Array\n{\nItem Count=1\nProcess Activity=CActionAI\n{\n"
               "Action=CActivateAction\n{\nTarget Name=" +
               lamp + "\n}\n}\n}\n}\n";
    };
    const auto lamp = [](const std::string &name) {
        return "Level Part=CEntityBase\n{\nName=" + name + "\nVisible=1\nActive=0\n}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=450.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CRenderablePolygon\n{\nVisible=1\nActive=1\nCollideable=0\nActivity=Array\n{\nItem Count=1\n"
        "Activity=CProcessListAI\n{\nProcess=Array\n{\nItem Count=2\n" +
        process("Scan", "Tricorder", true, "Gas Lamp") +
        process("Medical Scan", "Medical Tricorder", false, "Med Lamp") +
        "}\n}\n}\nPolygon=400, 250, 500, 250, 500, 350, 400, 350, 400, 250\n}\n"
        "Level Part=CEntityBase\n{\nName=Panel\nVisible=1\nActive=1\nActivity=Array\n{\nItem Count=1\n"
        "Activity=CProcessListAI\n{\nHot Spot=Panel Spot\nProcess=Array\n{\nItem Count=1\n" +
        process("Use", "!None", false, "Panel Lamp") +
        "}\n}\n}\nModel=Props/Panel\nPosition X=800\nPosition Y=300\n}\n"
        "Level Part=CFreeRangePoly\n{\nName=Panel Spot\nVisible=1\nActive=1\nActivity=Array\n{\nItem Count=1\n"
        "Activity=CProcessListAI\n{\nProcess=Array\n{\nItem Count=0\n}\n}\n}\n"
        "Polygon=840, 280, 880, 280, 880, 320, 840, 320, 840, 280\n}\n" +
        lamp("Gas Lamp") + lamp("Med Lamp") + lamp("Panel Lamp") +
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Props/Panel.mdl16"] = modelFile("Panel", 1, 1);
    for (const std::string name : {"Tricorder", "Medical Tricorder"})
        data.files["Inventory/Item Definitions/" + name + ".txt"] =
            bytesOf("CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\nItem Range=450\n"
                    "Process=CProcess\n{\nProcess Type=" +
                    std::string(name == "Tricorder" ? "Scan" : "Medical Scan") + "\n}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Tricorder", -1}, {"Medical Tricorder", -1}};
    MapScreen screen(data, rules, map, options, 0, {ann});
    const MapScreen::Officer &a = screen.officers()[0];
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    const auto point = [&](float x, float y) {
        Event mv;
        mv.type = EventType::kMouseMove;
        mv.mouseX = int(x - screen.mapX(0));
        mv.mouseY = int(y - screen.mapY(0));
        screen.handleEvent(mv, nullptr, now);
    };
    run(1000);
    screen.apply(Command::choose(0));
    screen.moveCamera(450.0f, 300.0f);
    // The tricorder over the gas: scanned, no click needed; still over it,
    // not again.
    screen.apply(Command::chooseItem(0, 0));
    point(450.0f, 300.0f);
    CHECK(a.task == MapScreen::Officer::Task::kProcess);
    run(now + 3000);
    CHECK(screen.partState(3).active && a.task == MapScreen::Officer::Task::kNone);
    point(460.0f, 310.0f);
    CHECK(a.task == MapScreen::Officer::Task::kNone);
    // The medical tricorder over it does nothing till it's clicked.
    screen.apply(Command::chooseItem(0, 1));
    point(360.0f, 300.0f);
    point(450.0f, 300.0f);
    CHECK(a.task == MapScreen::Officer::Task::kNone && !screen.partState(4).active);
    CHECK(screen.apply(Command::useItem(450.0f, 300.0f)));
    run(now + 3000);
    CHECK(screen.partState(4).active);
    // The panel isn't where it stands, but in its hot spot.
    CHECK(!screen.apply(Command::useItem(800.0f, 300.0f)));
    CHECK(screen.apply(Command::useItem(860.0f, 300.0f)));
    run(now + 3000);
    CHECK(screen.partState(5).active);
}

void testGoingToAPolygon() {
    // A console's Use walks Ann to a polygon, which has no place of its own:
    // she goes to its corners' box's middle (600, 300), and its Done action
    // lights the lamp there.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=400.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CRenderablePolygon\n{\nVisible=1\nActive=1\nCollideable=0\nActivity=Array\n{\nItem Count=1\n"
        "Activity=CProcessListAI\n{\nProcess=Array\n{\nItem Count=1\nProcess=CProcess\n{\nProcess Type=Use\n"
        "Required Selected Item=!None\nRequired Item In Inventory=!None\nProcess Activity=Array\n{\nItem Count=1\n"
        "Process Activity=CGoToAI\n{\nDestination=Spot\nDone action=CActivateAction\n{\nTarget Name=Lamp\n}\n}\n"
        "}\n}\n}\n}\n}\nPolygon=380, 280, 420, 280, 420, 320, 380, 320, 380, 280\n}\n"
        "Level Part=CFreeRangePoly\n{\nName=Spot\nVisible=1\nActive=1\n"
        "Polygon=580, 280, 620, 280, 620, 320, 580, 320, 580, 280\n}\n"
        "Level Part=CEntityBase\n{\nName=Lamp\nVisible=1\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    const MapScreen::Officer &a = screen.officers()[0];
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    run(1000);
    screen.apply(Command::choose(0));
    CHECK(screen.apply(Command::actionClick(400.0f, 300.0f)));
    run(now + 8000);
    CHECK(screen.partState(2).active);
    CHECK(std::hypot(a.x - 600.0f, a.y - 300.0f) <= 30.0f);
}

void testStandingInTheWay() {
    // Ann sent east along waypoints at 300, 400 and 500, Bo standing 8
    // pixels from the middle one. With a way round by (400, 360) she takes
    // it, the way past Bo costing five times its length; without, she goes
    // through him. Bo doesn't move either way.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=400.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 2\nPosition X=392\nPosition Y=297\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bo;
    bo.firstName = "Bo";
    for (const bool wayRound : {true, false}) {
        WayPoints way;
        way.points = {{300.0f, 300.0f, {1}}, {400.0f, 300.0f, {0, 2}}, {500.0f, 300.0f, {1}}};
        if (wayRound) {
            way.points.push_back({400.0f, 360.0f, {0, 2}});
            way.points[0].neighbours.push_back(3);
            way.points[2].neighbours.push_back(3);
        }
        GameOptions options;
        MapScreen screen(data, rules, map, options, 0, {ann, bo}, way);
        const MapScreen::Officer &a = screen.officers()[0];
        const MapScreen::Officer &b = screen.officers()[1];
        uint64_t now = 0;
        screen.update(now += 50);
        screen.apply(Command::choose(0));
        screen.apply(Command::order(500.0f, 300.0f));
        float nearest = 1e9f;
        while (now < 20000) {
            screen.update(now += 50);
            nearest = std::min(nearest, std::hypot(a.x - b.x, a.y - b.y));
        }
        CHECK(std::hypot(a.x - 500.0f, a.y - 300.0f) < 2.0f && a.path.empty());
        CHECK(std::hypot(b.x - 392.0f, b.y - 297.0f) < 1.0f);
        CHECK(wayRound ? nearest > 40.0f : nearest < 10.0f);
    }
    // With outlines 6 across, Ann's swept along the middle line misses
    // Bo's 12 pixels off it (0x438d90): straight through, by him.
    const std::string zax2 =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=400.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 2\nPosition X=400\nPosition Y=312\n}\n}\n}\n";
    data.files["Levels/Test2.zax"] = bytesOf(zax2);
    data.files["Cache/Models/Characters/Body.mdl16"] =
        modelFile("Body", 1, 1, 100.0f, {{-3.0f, -3.0f}, {3.0f, -3.0f}, {3.0f, 3.0f}, {-3.0f, 3.0f}});
    GameMap map2;
    CHECK(!loadMap(data, "Levels/Test2.zax", map2));
    ann.bodyModel = "Characters/Body";
    bo.bodyModel = "Characters/Body";
    WayPoints way;
    way.points = {
        {300.0f, 300.0f, {1, 3}}, {400.0f, 300.0f, {0, 2}}, {500.0f, 300.0f, {1, 3}}, {400.0f, 360.0f, {0, 2}}};
    GameOptions options;
    MapScreen screen(data, rules, map2, options, 0, {ann, bo}, way);
    const MapScreen::Officer &a = screen.officers()[0];
    const MapScreen::Officer &b = screen.officers()[1];
    uint64_t now = 0;
    screen.update(now += 50);
    screen.apply(Command::choose(0));
    screen.apply(Command::order(500.0f, 300.0f));
    float nearest = 1e9f;
    while (now < 20000) {
        screen.update(now += 50);
        nearest = std::min(nearest, std::hypot(a.x - b.x, a.y - b.y));
    }
    CHECK(std::hypot(a.x - 500.0f, a.y - 300.0f) < 2.0f && nearest < 20.0f);
}

void testScriptsHoldActors() {
    // A script whose manager has Pause Actors, waiting 3 seconds: Ann,
    // sent off meanwhile, stays where she is till it's over, then goes. The
    // view goes to the middle of the polygon it names (0x4fd4d0).
    const std::string zax =
        "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=300.000000,300.000000\n"
        "Custom Map Properties=CStarTrekLayerSaveData\n{\nCamera Script Manager=CCameraScriptManager\n{\n"
        "Pause Game=0\nPause Actors=1\nCamera Script Array=Array\n{\nArray Count=1\n"
        "Array Item=CCameraScript\n{\nWhere To Pan=Spot\nTime To Pan=0\nTime To Wait=3\nPan To Position=0\n}\n}\n}\n}\n"
        "Tree List=CSortList2D\n{\n"
        "Level Part=CFreeRangePoly\n{\nName=Spot\nVisible=0\n"
        "Polygon=550, 250, 650, 250, 650, 350, 550, 350, 550, 250\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    CHECK(map.cameraScripts.size() == 1 && map.cameraScripts[0].holdsActors);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    const MapScreen::Officer &a = screen.officers()[0];
    uint64_t now = 0;
    screen.update(now += 50);
    CHECK(screen.cameraX() == 600.0f && screen.cameraY() == 300.0f);
    screen.apply(Command::choose(0));
    screen.apply(Command::order(400.0f, 300.0f));
    while (now < 2500)
        screen.update(now += 50);
    CHECK(screen.scripted() && a.x == 300.0f);
    while (now < 8000)
        screen.update(now += 50);
    CHECK(!screen.scripted() && std::abs(a.x - 400.0f) < 1.0f);
}

void testScriptsHoldGame() {
    // A script whose manager has Pause Game, waiting 3 seconds, stops the
    // game's time as the pause button does: the clock stands and Ann,
    // sent off meanwhile, stays put; the script plays on and ends, and
    // time goes on.
    const std::string zax =
        "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=300.000000,300.000000\n"
        "Custom Map Properties=CStarTrekLayerSaveData\n{\nCamera Script Manager=CCameraScriptManager\n{\n"
        "Pause Game=1\nPause Actors=0\nCamera Script Array=Array\n{\nArray Count=1\n"
        "Array Item=CCameraScript\n{\nWhere To Pan=Spot\nTime To Pan=0\nTime To Wait=3\nPan To Position=0\n}\n}\n}\n}\n"
        "Tree List=CSortList2D\n{\n"
        "Level Part=CFreeRangePoly\n{\nName=Spot\nVisible=0\n"
        "Polygon=550, 250, 650, 250, 650, 350, 550, 350, 550, 250\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    CHECK(map.cameraScripts.size() == 1 && map.cameraScripts[0].holdsGame);
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    const MapScreen::Officer &a = screen.officers()[0];
    uint64_t now = 0;
    screen.update(now += 50);
    CHECK(screen.cameraX() == 600.0f && screen.cameraY() == 300.0f);
    screen.apply(Command::choose(0));
    screen.apply(Command::order(400.0f, 300.0f));
    while (now < 2500)
        screen.update(now += 50);
    CHECK(screen.scripted() && a.x == 300.0f && screen.missionTime() < 0.1f);
    while (now < 8000)
        screen.update(now += 50);
    CHECK(!screen.scripted() && std::abs(a.x - 400.0f) < 1.0f && screen.missionTime() > 4.0f);
}

void testOwnGoTo() {
    // A character with hit points and a CGoToAI of its own, no CBorgAI,
    // goes to its Destination once active, then runs its Done action:
    // here while a script holding the actors plays, it let go by a
    // CUnpauseActorAction naming it among others.
    const std::string zax =
        "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=300.000000,300.000000\n"
        "Custom Map Properties=CStarTrekLayerSaveData\n{\nCamera Script Manager=CCameraScriptManager\n{\n"
        "Pause Game=0\nPause Actors=1\nCamera Script Array=Array\n{\nArray Count=1\n"
        "Array Item=CCameraScript\n{\nWhere To Pan=Spot\nTime To Pan=0\nTime To Wait=10\nPan To Position=0\n"
        "Destination Action=CMultipleActionsAction\n{\nAction=Array\n{\nItem Count=2\n"
        "Action=CActivateAction\n{\nTarget Name=Leader\n}\n"
        "Action=CUnpauseActorAction\n{\nTarget=Nobody, Leader\n}\n}\n}\n}\n}\n}\n}\n"
        "Tree List=CSortList2D\n{\n"
        "Level Part=CEntityWalking\n{\nName=Leader\nVisible=1\nActive=0\nHas Hit Points=1\n"
        "Activity=Array\n{\nItem Count=1\nActivity=CGoToAI\n{\nDestination=Spot\n"
        "Done action=CActivateAction\n{\nTarget Name=Flag\n}\n}\n}\n"
        "Model=Characters/Guard\nPosition X=500\nPosition Y=500\n}\n"
        "Level Part=CFreeRangePoly\n{\nName=Spot\nVisible=0\n"
        "Polygon=390, 490, 410, 490, 410, 510, 390, 510, 390, 490\n}\n"
        "Level Part=CEntityBase\n{\nName=Flag\nVisible=0\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    CHECK(screen.enemies().size() == 1);
    const auto flag =
        std::find_if(map.parts.begin(), map.parts.end(), [](const MapPart &p) { return p.name == "Flag"; });
    const size_t flagPart = size_t(flag - map.parts.begin());
    uint64_t now = 0;
    while (now < 8000)
        screen.update(now += 50);
    CHECK(screen.scripted() && screen.partState(flagPart).active);
    CHECK(std::hypot(screen.enemies()[0].x - 400.0f, screen.enemies()[0].y - 500.0f) < 2.0f);
}

void testTeamActions() {
    // Ann carries a psychic rack, Bo two vials; Ann stands in the lava,
    // Bo beside it. Actions run on each of the team, on a target, any of
    // several tried, parts copied, and the lava hurting those in it.
    const std::string zax =
        "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=300.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityBase\n{\nName=Lamp\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Ender\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Spot A\nPosition X=600\nPosition Y=600\n}\n"
        "Level Part=CEntityBase\n{\nName=Spot B\nPosition X=700\nPosition Y=600\n}\n"
        "Level Part=CEntityWalking\n{\nName=Guard\nActive=0\nActivity=Array\n{\nItem Count=1\n"
        "Activity=CBorgAI\n{\nCurrent State=Patrol\n}\n}\nModel=Characters/Guard\n"
        "Position X=900\nPosition Y=900\n}\n"
        "Level Part=CFreeRangePoly\n{\nName=Lava\nVisible=0\n"
        "Polygon=280, 280, 320, 280, 320, 320, 280, 320, 280, 280\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 2\nPosition X=400\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Psychic Rack", 1}};
    TeamMember bo;
    bo.firstName = "Bo";
    bo.inventory = {{"Vial", 2}};
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    const auto act = [&](const std::string &text) {
        TextObject action;
        CHECK(!readTextObject(text, action));
        screen.runAction(&action);
    };
    const auto partNamed = [&](const std::string &name) {
        std::vector<size_t> found;
        for (size_t i = 0; i < screen.map().parts.size(); ++i)
            if (screen.map().parts[i].name == name)
                found.push_back(i);
        return found;
    };
    // Any of the team with a rack or a serum lights the lamp; no one has
    // a phaser or a tricorder, so the ender stays off.
    const auto onTeam = [](const std::string &first, const std::string &second, const std::string &target) {
        return "CExecuteActionOnTeamAction\n{\nAction=CConditionalAction\n{\nTry Action=COrAction\n{\n"
               "Action=Array\n{\nItem Count=2\nAction=CCheckForInventoryItemAction\n{\n"
               "Inventory Item Definition=" +
               first + "\nCount=1\n}\nAction=CCheckForInventoryItemAction\n{\nInventory Item Definition=" + second +
               "\nCount=1\n}\n}\nEarly Exit=0\n}\nSucceed Action=CActivateAction\n{\nTarget Name=" + target +
               "\n}\n}\n}\n";
    };
    act(onTeam("Phaser", "Tricorder", "Ender"));
    CHECK(!screen.partState(partNamed("Ender")[0]).active);
    act(onTeam("Vial of Borg Serum", "Psychic Rack", "Lamp"));
    CHECK(screen.partState(partNamed("Lamp")[0]).active);
    // Another map's check passes when that map's open, whatever it finds
    // there: nothing named Nobody, yet the ender lights.
    const std::string elsewhere = "CConditionalAction\n{\nTry Action=COtherMapAction\n{\n"
                                  "Action=CCheckExistenceAction\n{\nName To Check For=Nobody\n"
                                  "Desired Minimum Count=1\n}\nOther Map Name=Mission 04/Other.zax\n}\n"
                                  "Succeed Action=CActivateAction\n{\nTarget Name=Ender\n}\n}\n";
    act(elsewhere);
    CHECK(!screen.partState(partNamed("Ender")[0]).active);
    screen.setMapOpen([](const std::string &name) { return name == "Mission 04/Other.zax"; });
    act(elsewhere);
    CHECK(screen.partState(partNamed("Ender")[0]).active);
    act("CDeactivateAction\n{\nTarget Name=Ender\n}\n");
    // A CSucceedAction tried always succeeds.
    act("CConditionalAction\n{\nTry Action=CSucceedAction\n{\nAction=\n}\n"
        "Succeed Action=CActivateAction\n{\nTarget Name=Ender\n}\n}\n");
    CHECK(screen.partState(partNamed("Ender")[0]).active);
    // Bo uses up one of his vials.
    act("CExecuteActionOnTarget\n{\nTarget=Bo\nAction=CUseInventoryItemAction\n{\n"
        "Inventory Item Definition=Vial\nCount=1\n}\n}\n");
    CHECK(screen.officers()[1].items.size() == 1 && screen.officers()[1].items[0].count == 1);
    // The lamp copied to both spots, each copy active; the guard copied
    // is one more enemy.
    act("CCloneAction\n{\nNew Location=Spot A, Spot B\nSource Name=Lamp\nNew Name=Lamp Copy\n}\n");
    const std::vector<size_t> copies = partNamed("Lamp Copy");
    CHECK(copies.size() == 2 && screen.map().parts[copies[0]].x == 600.0f &&
          screen.map().parts[copies[1]].x == 700.0f && screen.partState(copies[1]).active);
    const size_t enemies = screen.enemies().size();
    act("CCloneAction\n{\nNew Location=Spot A\nSource Name=Guard\nNew Name=Guard Copy\n}\n");
    CHECK(screen.enemies().size() == enemies + 1 && screen.enemies().back().x == 600.0f);
    // The lava hurts Ann, in it, not Bo.
    const float annBefore = screen.officers()[0].health;
    const float boBefore = screen.officers()[1].health;
    act("CDoOnAllTouchingPolygonAction\n{\nTarget Entity=Lava\nTouching Action=CPainAction\n{\n"
        "Hit Points=10\nDamage Type=Unavoidable\nTarget=$Instigator\n}\nWho To Affect=Player,Team Member\n}\n");
    CHECK(screen.officers()[0].health == annBefore - 10.0f && screen.officers()[1].health == boBefore);
}

void testDoorWays() {
    // A door across the way at 400, 300, its outline 20 by 80, and a way
    // round it by 400, 380. Locked, Ann's way goes round; unlocked and
    // Triggered By Players, it's planned through, as it'll open for her.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    TeamMember ann;
    ann.firstName = "Ann";
    for (const bool locked : {true, false}) {
        const std::string zax =
            "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=400.000000,300.000000\nTree List=CSortList2D\n{\n"
            "Level Part=CEntityAnimated\n{\nName=Door\nCollideable=1\nActivity=Array\n{\nItem Count=1\n"
            "Activity=CDoorAI\n{\nIs Locked=" +
            std::string(locked ? "1" : "0") +
            "\nTriggered By Players=1\nTriggered By Enemies=1\n}\n}\n"
            "Model=Props/Door\nCur Sequence=Closed\nPosition X=400\nPosition Y=300\n}\n"
            "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
        MemoryArchive data;
        data.files["Levels/Test.zax"] = bytesOf(zax);
        data.files["Cache/Models/Props/Door.mdl16"] =
            modelFile("Door", 1, 1, 0.0f, {{-10, -40}, {10, -40}, {10, 40}, {-10, 40}, {-10, -40}});
        GameMap map;
        CHECK(!loadMap(data, "Levels/Test.zax", map));
        WayPoints way;
        way.points = {
            {300.0f, 300.0f, {1, 3}}, {400.0f, 300.0f, {0, 2}}, {500.0f, 300.0f, {1, 3}}, {400.0f, 380.0f, {0, 2}}};
        GameOptions options;
        MapScreen screen(data, rules, map, options, 0, {ann}, way);
        const MapScreen::Officer &a = screen.officers()[0];
        uint64_t now = 0;
        screen.update(now += 50);
        screen.apply(Command::choose(0));
        screen.apply(Command::order(500.0f, 300.0f));
        float lowest = 0.0f;
        while (now < 15000) {
            screen.update(now += 50);
            lowest = std::max(lowest, a.y);
        }
        CHECK(std::hypot(a.x - 500.0f, a.y - 300.0f) < 2.0f);
        CHECK(locked ? lowest > 370.0f : lowest < 310.0f);
    }
}

void testShotLines() {
    // Ann at 300, Bo at 400, guard B at 450 and guard A at 500, all about
    // y 500: a shot meets the first standing on its line, an officer's
    // passing the officers.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto guard = [](const std::string &name, int x, int y) {
        return "Level Part=CEntityWalking\n{\nName=" + name +
               "\nActivity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\nCurrent State=Patrol\n}\n}\n"
               "Model=Characters/Guard\nPosition X=" +
               std::to_string(x) + "\nPosition Y=" + std::to_string(y) + "\n}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=400.000000,500.000000\nTree List=CSortList2D\n{\n" +
        guard("A", 500, 500) + guard("B", 450, 502) +
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=500\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 2\nPosition X=400\nPosition Y=505\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bo;
    bo.firstName = "Bo";
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    const int a = MapScreen::kEnemyInstigator;
    const int b = MapScreen::kEnemyInstigator - 1;
    // Ann at guard A: past Bo, guard B's in the way.
    CHECK(screen.firstInLine(300.0f, 500.0f, 500.0f, 500.0f, 0) == b);
    // Guard A at Ann: guard B first; guard B at Ann: Bo first.
    CHECK(screen.firstInLine(500.0f, 500.0f, 300.0f, 500.0f, a) == b);
    CHECK(screen.firstInLine(450.0f, 502.0f, 300.0f, 500.0f, b) == 1);
    // Ann at no one, down the map: nothing met.
    CHECK(screen.firstInLine(300.0f, 500.0f, 300.0f, 700.0f, 0) == MapScreen::kNobody);
}

void testKit() {
    // Ann with the cloaking band, a decoy to put down, a phaser and a
    // grenade; a guard looking away from her, one in a stasis field's oval, one of
    // Electronic Equipment, and one to shoot whose body's then of Dead Bodies.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto guard = [](const std::string &name, int x, int y, float angle, const std::string &more) {
        return "Level Part=CEntityWalking\n{\nName=" + name +
               "\nActivity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\nCurrent State=Patrol\nMax Distance=400\n"
               "Vision Cone=90\n}\n}\nModel=Characters/Guard\nPosition X=" +
               std::to_string(x) + "\nPosition Y=" + std::to_string(y) + "\nFacing Angle=" + std::to_string(angle) +
               "\n" + more + "}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,300.000000\nTree List=CSortList2D\n{\n" +
        guard("Watcher", 500, 300, 3.14159f, "") + guard("Trapped", 900, 900, 0.0f, "Updates Since Relocate=890\n") +
        guard("Camera", 900, 300, 0.0f, "Category=Electronic Equipment,Enemy\n") +
        guard("Target", 300, 600, 1.5708f, "Default Death Type=Test\n") +
        "Level Part=CEntityBase\n{\nName=Field\nActivity=Array\n{\nItem Count=1\n"
        "Activity=CEveryTouchingOvalTriggerAI\n{\nTriggered by=Enemy,Player,Team Member\nX Radius=40\nYX Ratio=1\n"
        "Enter Action=CConditionalAction\n{\nTry Action=CCheckForItemAction\n{\nWho To Check=$Instigator\n"
        "Inventory Definition=Field\n}\nFail Action=CAssignTemporaryTaskAction\n{\nTarget=$Instigator\n"
        "Temporary Task AI=CDoNothingAI\n{\n}\n}\n}\n}\n}\nPosition X=900\nPosition Y=900\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n"
        "Level Part=CEntityBase\n{\nName=Console\nCategory=Electronic Equipment\nModel=Props/Box\n"
        "Position X=1800\nPosition Y=1800\n}\n"
        "Level Part=CEntityBase\n{\nName=Crate\nModel=Props/Box\nPosition X=1800\nPosition Y=1700\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1);
    data.files["Cache/Models/Props/Box.mdl16"] = modelFile("Box", 1, 1);
    data.files["Cache/Models/Shots/Grenade.mdl16"] =
        modelFile("Grenade", 1, 1, 1.0f, {}, 0.0f, false, 400.0f, grenadeLook());
    data.files["Death Behaviors/Test.txt"] =
        bytesOf("CDeathBehaviorDefinition\n{\nDeath Behaviors=CEntityBehaviorExecuteAction\n{\n"
                "Action=CSetCategoryAction\n{\nWho to Set=$trigger\nCategory to Set=Dead Bodies\n}\n}\n}\n");
    const auto item = [&](const std::string &name, const std::string &body) {
        data.files["Inventory/Item Definitions/" + name + ".txt"] =
            bytesOf("CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\n" + body + "}\n");
    };
    item("Band", "Default Inventory Item=CStarTrekInvisBandInventoryItem\n{\n}\nEnergy Use=4.5\nEnergy Recharge=0\n"
                 "Process=CProcess\n{\nProcess Type=!None\n}\n");
    item("Decoy",
         "Item Range=400\nProcess=CProcess\n{\nProcess Type=Item use\nProcess Activity=Array\n{\n"
         "Item Count=1\nProcess Activity=CDropItemAI\n{\nDestination Action=CMultipleActionsAction\n{\n"
         "Action=Array\n{\nItem Count=2\nAction=CDropItemAtTargetAction\n{\nModel to Create=Props/Box\n"
         "New Name=Decoy 1\nDeploy Sequence=Idle\n}\nAction=CUseItemOnTargetAction\n{\n"
         "Inventory Item Definition=Decoy\n}\n}\n}\n}\n}\n}\nDefault Inventory Item=CStarTrekCountInventoryItem\n"
         "{\nRounds=2\n}\n");
    item("Phaser",
         "Weapon Damage=200\nReuse Delay=0.5\nItem Range=375\nDischarge Action=CShootEnergyWeaponAction\n{\n}\n");
    item("Grenade", "Item Range=500\nProjectile=Shots/Grenade\nDischarge Action=CThrowProjectileWeaponAction\n{\n"
                    "Height=30\nGravity AI=CThrowGravityAI\n{\nGravity=17\n}\n}\n"
                    "Default Inventory Item=CStarTrekProjectileWeaponInventoryItem\n{\nRounds=1\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Band", -1}, {"Decoy", 2}, {"Phaser", -1}, {"Grenade", 1}};
    MapScreen screen(data, rules, map, options, 0, {ann});
    const MapScreen::Officer &a = screen.officers()[0];
    const auto &enemies = screen.enemies();
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    // Cloaked, the band drains at its Energy Use a second, and she fades
    // to a quarter.
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    screen.apply(Command::plain(Command::Kind::kToggleCharge));
    run(2000);
    CHECK(a.items[0].on && std::abs(a.items[0].energy - 91.0f) < 0.5f && a.opacity == 0.25f);
    CHECK(enemies[0].state == "Patrol");
    // The stasis field's oval holds the guard in it till it's told it's
    // done; Ann's own doesn't hold her.
    CHECK(enemies[1].held == MapScreen::kHeldForever);
    TextObject done;
    CHECK(!readTextObject("CSendAIDoneMessage\n{\nTarget=Trapped\n}\n", done));
    screen.runAction(&done);
    CHECK(enemies[1].held == 0.0f);
    // A radius's action on Electronic Equipment, as an EM pulse's: the
    // camera's held 15 seconds, the others not.
    TextObject pulse;
    CHECK(!readTextObject("CDoOnAllWithinRadiusAction\n{\nTarget Entity=Camera\nWho To Affect=Electronic Equipment\n"
                          "Radius=2000\nY To X Ratio=1\nTouching Action=CAssignOverrideTemporaryTaskAction\n{\n"
                          "Target=$instigator\nTemporary Task AI=CWaitAI\n{\nTime To Wait=15\n}\n}\n}\n",
                          pulse));
    screen.runAction(&pulse);
    CHECK(enemies[2].held == 15.0f && enemies[0].held == 0.0f && enemies[3].held == 0.0f);
    run(3000);
    CHECK(std::abs(enemies[2].held - 14.0f) < 0.01f);
    // It reaches the parts of those categories that aren't enemies too,
    // each its own $instigator: the console, not the crate.
    TextObject off;
    CHECK(!readTextObject("CDoOnAllWithinRadiusAction\n{\nTarget Entity=Camera\nWho To Affect=Electronic Equipment\n"
                          "Name Filter=Console\nRadius=2000\nY To X Ratio=1\nTouching Action=CDeactivateAction\n{\n"
                          "Target Name=$instigator\n}\n}\n",
                          off));
    screen.runAction(&off);
    CHECK(!screen.partState(size_t(6)).active && screen.partState(size_t(7)).active);
    // Faded, she walks round in front of the watcher unseen.
    screen.apply(Command::order(700.0f, 420.0f));
    run(18000);
    CHECK(std::abs(a.x - 700.0f) < 2.0f && std::abs(a.y - 420.0f) < 2.0f && enemies[0].state == "Patrol");
    // The decoy put down where it's used, within its range, one used up.
    screen.apply(Command::chooseItem(0, 1));
    CHECK(screen.apply(Command::useItem(600.0f, 360.0f)));
    run(21000);
    float x = 0.0f;
    float y = 0.0f;
    CHECK(screen.partPosition("Decoy 1", x, y) && x == 600.0f && y == 360.0f && a.items[1].count == 1);
    // Off, she's unseen till she shows more than 0.35 of herself.
    screen.apply(Command::chooseItem(0, 0));
    screen.apply(Command::plain(Command::Kind::kToggleCharge));
    run(21100);
    CHECK(!a.items[0].on && enemies[0].state == "Patrol");
    // Seen, but the decoy, made a hologram's Decoy and Player as she
    // shows, is nearer the watcher: it goes for that.
    TextObject hologram;
    CHECK(!readTextObject("CMultipleActionsAction\n{\nAction=Array\n{\nItem Count=2\nAction=CSetCategoryAction\n{\n"
                          "Who to Set=Decoy 1\nCategory to Set=Decoy\n}\nAction=CSetCategoryAction\n{\n"
                          "Who to Set=Decoy 1\nCategory to Set=Player\n}\n}\n}\n",
                          hologram));
    screen.runAction(&hologram);
    // A Player, it's marked on the minimap as the officers are.
    const std::vector<GameHud::Mark> marks = screen.minimapMarks();
    CHECK(std::any_of(marks.begin(), marks.end(), [](const GameHud::Mark &m) {
        return m.kind == GameHud::Mark::kOfficer && m.x == 600.0f && m.y == 360.0f;
    }));
    run(21150);
    CHECK(a.opacity > 0.35f && enemies[0].state == "Attack" && enemies[0].target == -1 && enemies[0].decoy >= 0);
    run(23000);
    CHECK(a.opacity == 1.0f && enemies[0].state != "Patrol");
    // A grenade flies up and comes down where it's thrown.
    screen.apply(Command::chooseItem(0, 3));
    CHECK(screen.apply(Command::useItem(300.0f, 500.0f)));
    float highest = 0.0f;
    for (int k = 0; k < 40; ++k) {
        run(now + 50);
        if (!screen.thrown().empty())
            highest = std::max(highest, screen.thrown()[0].z);
    }
    CHECK(highest > 30.0f);
}

void testProjectiles() {
    // A grenade thrown east at a wall: it passes a trigger answering to
    // anything, collideable as that is, which turns a lamp on, and is turned back off the wall, low
    // and unseen as that is, high as the grenade flies, by its model's
    // bounce. A touching trigger
    // answering to anything turns a second lamp on as it comes in, and off
    // as it goes off; one answering to projectiles doesn't answer to it.
    // Ann stands in a collideable outline, which lets the grenade out.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=300.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CFreeRangePoly\n{\nName=Wall\nVisible=0\nActive=1\nCollideable=1\nFull Height=0\n"
        "Polygon=400, 100, 420, 100, 420, 500, 400, 500, 400, 100\n}\n"
        "Level Part=CFreeRangePoly\n{\nVisible=1\nActive=1\nCollideable=1\nActivity=Array\n{\nItem Count=1\n"
        "Activity=CPassThroughTriggerAI\n{\nTriggered By Anything=1\n"
        "Action=CActivateAction\n{\nTarget Name=Lamp\n}\n}\n}\n"
        "Polygon=340, 100, 380, 100, 380, 500, 340, 500, 340, 100\n}\n"
        "Level Part=CEntityBase\n{\nName=Lamp\nVisible=1\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nPosition X=360\nPosition Y=300\nActivity=Array\n{\nItem Count=2\n"
        "Activity=CTouchingOvalTriggerAI\n{\nTriggered By Anything=1\nX Radius=30\nYX Ratio=10\n"
        "Enter Action=CActivateAction\n{\nTarget Name=Second Lamp\n}\n"
        "Exit Action=CDeactivateAction\n{\nTarget Name=Second Lamp\n}\n}\n"
        "Activity=CTouchingOvalTriggerAI\n{\nTriggered By Projectiles=1\nX Radius=30\nYX Ratio=10\n"
        "Enter Action=CActivateAction\n{\nTarget Name=Third Lamp\n}\n}\n}\n}\n"
        "Level Part=CEntityBase\n{\nName=Second Lamp\nVisible=1\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Third Lamp\nVisible=1\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n"
        "Level Part=CFreeRangePoly\n{\nVisible=1\nActive=1\nCollideable=1\nFull Height=1\n"
        "Polygon=280, 280, 320, 280, 320, 320, 280, 320, 280, 280\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Shots/Grenade.mdl16"] =
        modelFile("Grenade", 1, 1, 1.0f, {}, 0.0f, false, 400.0f, grenadeLook());
    data.files["Inventory/Item Definitions/Grenade.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\nDisplay In Inventory=1\nItem Range=500\n"
                "Projectile=Shots/Grenade\nDischarge Action=CThrowProjectileWeaponAction\n{\nHeight=30\n"
                "Gravity AI=CThrowGravityAI\n{\nGravity=17\n}\n}\n"
                "Default Inventory Item=CStarTrekProjectileWeaponInventoryItem\n{\nRounds=1\n}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Grenade", 1}};
    MapScreen screen(data, rules, map, options, 0, {ann});
    uint64_t now = 0;
    screen.apply(Command::choose(0));
    screen.apply(Command::chooseItem(0, 0));
    CHECK(screen.apply(Command::useItem(600.0f, 300.0f)));
    float furthest = 0.0f;
    bool lit = false;
    float before = 0.0f;
    float after = 0.0f;
    for (int k = 0; k < 60; ++k) {
        const float was = screen.thrown().empty() ? 0.0f : screen.thrown()[0].vx;
        screen.update(now += 50);
        if (!screen.thrown().empty()) {
            furthest = std::max(furthest, screen.thrown()[0].x);
            if (was > 0.0f && screen.thrown()[0].vx < 0.0f) {
                before = was;
                after = screen.thrown()[0].vx;
            }
        }
        lit = lit || screen.partState(4).active;
    }
    CHECK(furthest > 340.0f && furthest <= 400.0f && screen.partState(2).active); // stopped at the wall's face
    // Met head on, it's turned back at its Bounce Factor of its speed.
    CHECK(before > 0.0f && std::abs(after + 0.6f * before) < 0.01f * before);
    CHECK(lit && !screen.partState(5).active);
    for (int k = 0; k < 200 && !screen.thrown().empty(); ++k)
        screen.update(now += 50);
    CHECK(screen.thrown().empty() && !screen.partState(4).active);
}

void testStates() {
    // Guards whose states' actions and transitions turn relays' arrows
    // on: one stunned (its Stun's transition), one with no Valid Targets,
    // one that sees a body, one recharging, one beamed out by its own
    // alarm, one going home to recharge, and one recharging for good
    // beside Ann.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto guard = [](const std::string &name, int x, int y, float angle, const std::string &ai,
                          const std::string &more) {
        return "Level Part=CEntityWalking\n{\nName=" + name +
               "\nActivity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\nMax Distance=400\nVision Cone=360\n" + ai +
               "}\n}\nModel=Characters/Guard\nPosition X=" + std::to_string(x) + "\nPosition Y=" + std::to_string(y) +
               "\nFacing Angle=" + std::to_string(angle) + "\n" + more + "}\n";
    };
    const auto lamp = [](const std::string &name) {
        return "Level Part=CEntityBase\n{\nName=" + name + "\nActive=0\nPosition X=0\nPosition Y=0\n}\n";
    };
    const auto activate = [](const std::string &name) { return "CActivateAction\n{\nTarget Name=" + name + "\n}\n"; };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=3000\nHeight=3000\nView Position=500.000000,300.000000\nTree List=CSortList2D\n{\n" +
        guard("Stunned", 1500, 1500, 0.0f,
              "Current State=Patrol\nStun=CBorgStateStun\n{\nNext State=Investigate\nStart Action=" +
                  activate("Stun Start") +
                  "}\nTransitions=CBorgTransitionHolder\n{\nTransition=Array\n{\n"
                  "Item Count=1\nTransition=CBorgTransition\n{\nTrigger=Every Time\nFrom State=Stun\nTo State=Any\n"
                  "Action=" +
                  activate("Stun Over") + "}\n}\n}\n",
              "") +
        guard("Prisoner", 400, 300, 0.0f,
              "Current State=Patrol\nTargeting=CBorgSetClosestTarget\n{\nValid Targets=\n}\n", "") +
        guard("Looker", 2500, 2500, 0.0f,
              "Current State=Patrol\nGotATarget=CBorgStateGotATarget\n{\nDead Body=Investigate Dead Body\n}\n"
              "InvestigateDeadBody=CBorgStateInvestigateDeadBody\n{\nStart Action=" +
                  activate("Body Found") +
                  "Investigate Dead Body AI=CChaseInvestigateAI\n{\nTime To Investigate=1\n}\n}\n",
              "") +
        guard("Body", 2600, 2500, 0.0f, "Current State=Patrol\n", "Category=Dead Bodies\n") +
        guard("Sleeper", 2500, 500, 0.0f,
              "Current State=Recharge\nRecharge=CBorgStateRecharge\n{\nTime To Recharge=2\n}\n"
              "EndRecharge=CBorgStateEndRecharge\n{\nEnd Recharge AI=CGoForwardAI\n{\nDist to Move=50\n}\n}\n",
              "") +
        guard("Homer", 500, 2500, 0.0f,
              "Current State=Patrol\nPatrol=CBorgStatePatrol\n{\nTime to Patrol=1\n"
              "Patrol AI=CGoForwardAI\n{\nDist to Move=60\n}\n}\n",
              "") +
        guard("Dozer", 350, 300, 0.0f, "Current State=Recharge\nRecharge=CBorgStateRecharge\n{\n}\n", "") +
        lamp("Stun Start") + lamp("Stun Over") + lamp("Body Found") +
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    const auto &enemies = screen.enemies();
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    const auto lit = [&](const char *name) {
        for (size_t i = 0; i < map.parts.size(); ++i)
            if (map.parts[i].name == name)
                return screen.partState(i).active;
        return false;
    };
    // The prisoner, Ann beside it, doesn't take her for a target.
    run(1000);
    CHECK(enemies[1].state == "Patrol" && enemies[1].target < 0);
    CHECK(enemies[5].state == "Patrol" && std::abs(enemies[5].x - 500.0f) > 20.0f);
    // Recharging, the dozer looks for no one, Ann within its sight
    // (0x427e70).
    CHECK(enemies[6].state == "Recharge" && enemies[6].target < 0);
    // Stunned by Ann: its Stun's Start Action; up again, the transition
    // from Stun and its Next State, Investigate, going to where she shot
    // from.
    ItemDefinition stunner;
    stunner.stunDuration = 1.0f;
    screen.hurtEnemy(0, stunner, 0, true);
    CHECK(enemies[0].state == "Stun" && lit("Stun Start") && !lit("Stun Over"));
    run(2500);
    CHECK(lit("Stun Over") && enemies[0].state == "Investigate");
    CHECK(enemies[0].heardX == 300.0f && enemies[0].heardY == 300.0f);
    // The looker sees the body: Investigate Dead Body, its Start Action,
    // then back on patrol, not looking at it again.
    CHECK(lit("Body Found"));
    run(8000);
    CHECK(enemies[2].state == "Patrol" && enemies[2].bodiesSeen.size() == 1);
    // The sleeper recharges its two seconds and patrols, its End Recharge
    // AI (going 50 forward) run only one update (0x426dc0).
    CHECK(enemies[4].state == "Patrol" && std::abs(enemies[4].x - 2500.0f) < 10.0f);
    // The homer patrols its second away from home, then walks back, turns
    // as it began and recharges (0x4297d0).
    CHECK(enemies[5].state == "Recharge" && std::abs(enemies[5].x - 500.0f) < 1.0f &&
          std::abs(enemies[5].y - 2500.0f) < 1.0f && enemies[5].angle == 0.0f);
    // Beamed out by an action naming it its instigator: gone once its warp
    // time's done.
    TextObject beam;
    CHECK(!readTextObject(
        "CAddEffectAction\n{\nWho To Warp=$Instigator\nWarp Behavior=CStarTrekTransporterEffectBehavior\n"
        "{\nWarp Time=1\nDelete When Finished=1\n}\n}\n",
        beam));
    screen.runAction(&beam, MapScreen::kEnemyInstigator - 4);
    run(8500);
    CHECK(!screen.partState(enemies[4].part).deleted);
    run(9500);
    CHECK(screen.partState(enemies[4].part).deleted);
}

void testGoTo() {
    // A guard patrolling by a CGoToAI to a post, then idling there: its
    // Starting Action as it sets off, its Done action there.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto lamp = [](const std::string &name) {
        return "Level Part=CEntityBase\n{\nName=" + name + "\nActive=0\nPosition X=0\nPosition Y=0\n}\n";
    };
    const auto activate = [](const std::string &name) { return "CActivateAction\n{\nTarget Name=" + name + "\n}\n"; };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=3000\nHeight=3000\nView Position=500.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityWalking\n{\nName=Walker\nActivity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\n"
        "Max Distance=400\nVision Cone=360\nCurrent State=Patrol\nPatrol=CBorgStatePatrol\n{\n"
        "Patrol AI=CSeriesAI\n{\nAIs=Array\n{\nItem Count=2\nAI=CGoToAI\n{\nDestination=Post\n"
        "Offset=0.000000,0.000000\nStarting Action=" +
        activate("Set Off") + "Done action=" + activate("Arrived") +
        "}\nAI=CIdleAI\n{\nIdle Behavior=CEntityBehaviorIdle\n{\nNum Seconds=100\n}\n}\n}\n}\n}\n}\n}\n"
        "Model=Characters/Guard\nPosition X=2500\nPosition Y=2500\nFacing Angle=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Post\nPosition X=2500\nPosition Y=2300\n}\n" +
        lamp("Set Off") + lamp("Arrived") +
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    const auto lit = [&](const char *name) {
        for (size_t i = 0; i < map.parts.size(); ++i)
            if (map.parts[i].name == name)
                return screen.partState(i).active;
        return false;
    };
    uint64_t now = 0;
    for (int i = 0; i < 4; ++i)
        screen.update(now += 50);
    const auto &walker = screen.enemies()[0];
    CHECK(lit("Set Off") && !lit("Arrived") && walker.y > 2400.0f);
    for (int i = 0; i < 400 && !lit("Arrived"); ++i)
        screen.update(now += 50);
    CHECK(lit("Arrived") && std::abs(walker.y - 2300.0f) < 10.0f && std::abs(walker.x - 2500.0f) < 10.0f);
}

void testLinkedMaps() {
    // The maps a map's relocate actions name, however deep, each once.
    TextObject map;
    CHECK(!readTextObject(
        "CLayerSaveData\n{\nTree List=CSortList2D\n{\nLevel Part=CEntityBase\n{\nName=Lift\nAction=CMultipleActionsAction\n"
        "{\nAction=Array\n{\nItem Count=3\nAction=CStarTrekRelocateTeamAction\n{\nNew Map Name=Mission 15/15 Deck 09.zax\n}\n"
        "Action=CStarTrekRelocateAction\n{\nNew Map Name=Mission 15/15 Bridge.zax\n}\n"
        "Action=CStarTrekRelocateGroupAction\n{\nNew Map Name=Mission 15/15 Deck 09.zax\n}\n}\n}\n}\n"
        "Level Part=CEntityBase\n{\nName=Other\nAction=COtherMapAction\n{\nOther Map Name=Mission 15/15 Start\n}\n}\n}\n}\n",
        map));
    CHECK((linkedMaps(map) == std::vector<std::string>{"Mission 15/15 Deck 09.zax", "Mission 15/15 Bridge.zax"}));
}

void testDoors() {
    // A door that opens for anyone near (its anything-touching trigger,
    // Enemy and Player) and closes half a second after they've gone; a
    // trigger set off by enemies; a crate to bump into; the team's square.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityAnimated\n{\nName=Door\nCollideable=1\nActivity=Array\n{\nItem Count=2\n"
        "Activity=CDoorAI\n{\nAfter Opened=CActivateAction\n{\nTarget Name=Opened\n}\n}\n"
        "Activity=CAnyTouchingOvalTriggerAI\n{\nTriggered by=Enemy,Player\nX Radius=120\nYX Ratio=1\n"
        "Enter Action=COpenDoorAction\n{\nDoor Name=$trigger\n}\nExit Action=CCloseDoorAction\n{\nDoor Name=$trigger\n}\n"
        "Exit Action Delay=0.5\n}\n}\nModel=Props/Door\nCur Sequence=Closed\nPosition X=400\nPosition Y=300\n}\n"
        "Level Part=CEntityBase\n{\nName=Tripwire\nActivity=Array\n{\nItem Count=1\nActivity=CTouchingOvalTriggerAI\n{\n"
        "Triggered By Enemies=1\nX Radius=40\nYX Ratio=1\nEnter Action=CActivateAction\n{\nTarget Name=Tripped\n}\n}\n}\n"
        "Position X=1500\nPosition Y=1500\n}\n"
        "Level Part=CEntityBase\n{\nName=Crate\nActivity=Array\n{\nItem Count=1\nActivity=CollideTriggerAI\n{\n"
        "Triggered By Players=1\nAction=CActivateAction\n{\nTarget Name=Bumped\n}\n}\n}\n"
        "Position X=300\nPosition Y=600\n}\n"
        "Level Part=CRenderablePolygon\n{\nName=Square\nPolygon=250, 850, 350, 850, 350, 950, 250, 950, 250, 850\n"
        "Activity=Array\n{\nItem Count=1\nActivity=CTeamTouchingPolygonTriggerAI\n{\nTrigger Only Once=1\n"
        "Action=CActivateAction\n{\nTarget Name=Gathered\n}\n}\n}\n}\n"
        "Level Part=CEntityWalking\n{\nName=Walker\nActivity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\n"
        "Current State=Patrol\nMax Distance=10\nInvestigate=CBorgStateInvestigate\n{\nInvestigate AI=CChaseInvestigateAI\n{\n"
        "Time To Investigate=1\n}\n}\n}\n}\nModel=Props/Door\nPosition X=1400\nPosition Y=1500\n}\n"
        "Level Part=CEntityBase\n{\nName=Opened\nActive=0\n}\nLevel Part=CEntityBase\n{\nName=Tripped\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Bumped\nActive=0\n}\nLevel Part=CEntityBase\n{\nName=Gathered\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Props/Door.mdl16"] = modelFile("Door", 1, 1);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {ann});
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    const auto part = [&](const char *name) {
        for (size_t i = 0; i < map.parts.size(); ++i)
            if (map.parts[i].name == name)
                return i;
        return size_t(0);
    };
    // Ann's 100 off the door: it opens, in the way till it's done
    // opening, then out of it, After Opened run.
    CHECK(screen.partState(part("Door")).collideable);
    run(50);
    CHECK(screen.partState(part("Door")).collideable && !screen.partState(part("Opened")).active);
    run(500);
    CHECK(!screen.partState(part("Door")).collideable && screen.partState(part("Opened")).active);
    // She walks off: half a second on, it's closed.
    screen.apply(Command::choose(0));
    screen.apply(Command::order(300.0f, 600.0f));
    run(10000);
    CHECK(screen.partState(part("Door")).collideable);
    // She went by the crate, but the team never collides, so it's not
    // set off; the walker's not on its wire.
    CHECK(!screen.partState(part("Bumped")).active && !screen.partState(part("Tripped")).active);
    // The walker sent onto the wire sets it off.
    TextObject send;
    CHECK(!readTextObject("CSendInvestigateHereMessageAction\n{\nTarget=Walker\n}\n", send));
    screen.runAction(&send, -1, int(part("Tripwire")));
    run(14000);
    CHECK(screen.partState(part("Tripped")).active);
    // The team in its square.
    screen.apply(Command::order(300.0f, 900.0f));
    run(24000);
    CHECK(screen.partState(part("Gathered")).active);
}

void testStopAnimation() {
    // A light of two frames, 10 a second; told to stop at its first frame
    // a quarter of a second in, it plays on to the end of its time through
    // and holds its last frame; told to start, it plays again.
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=100.000000,100.000000\n"
                            "\tTree List=CSortList2D\n\t{\n"
                            "\t\tLevel Part=CEntityAnimated\n\t\t{\n\t\t\tName=Light\n\t\t\tModel=Things/Light\n"
                            "\t\t\tPosition X=100\n\t\t\tPosition Y=100\n\t\t\tRendering Height=0\n\t\t}\n"
                            "\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    ModelLook light;
    light.colour = 0xf800;
    light.size = 10;
    data.files["Cache/Models/Things/Light.mdl16"] = modelFile("Light", 1, 2, 0.0f, {}, 0.0f, false, 0.0f, light);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    MapScreen screen(data, rules, map, options, 0);
    Surface surface;
    surface.create(200, 200, PixelFormat::kRGBA32);
    // Frame 1 is a pixel wider than frame 0: its right column shows only
    // while it's drawn.
    const auto wide = [&](uint64_t now) {
        screen.draw(surface, now);
        return surface.row(100)[105 * 4] > 200;
    };
    CHECK(!wide(50) && wide(150) && !wide(250));
    TextObject stop;
    CHECK(!readTextObject("CSendMessageAction\n{\nMessage=stop animation\nTarget=Light\n}\n", stop));
    screen.runAction(&stop);
    CHECK(!wide(250) && wide(350) && wide(1000));
    TextObject start;
    CHECK(!readTextObject("CSendMessageAction\n{\nMessage=Start Animation\nTarget=Light\n}\n", start));
    screen.runAction(&start);
    CHECK(!wide(1050));
}

void testTriesToCollide() {
    // Two guards sent past a crate each: the one that Tries To Collide
    // stops against it, setting off its collide trigger, then, stopped
    // again within its Disallow Retrigger, its Action for Failed Retrigger;
    // the other walks through, setting off nothing.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto guard = [](const std::string &name, int y, int tries) {
        return "Level Part=CEntityWalking\n{\nName=" + name +
               "\nActivity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\nCurrent State=Patrol\nMax Distance=10\n"
               "Investigate=CBorgStateInvestigate\n{\nInvestigate AI=CChaseInvestigateAI\n{\nTime To Investigate=30\n}\n}\n"
               "}\n}\nModel=Characters/Guard\nPosition X=100\nPosition Y=" +
               std::to_string(y) + "\nTries To Collide=" + std::to_string(tries) + "\n}\n";
    };
    const auto at = [](const std::string &name, const std::string &model, int x, int y) {
        return "Level Part=CEntityBase\n{\nName=" + name + "\n" + model + "Position X=" + std::to_string(x) +
               "\nPosition Y=" + std::to_string(y) + "\n}\n";
    };
    const auto bumped = [](const std::string &name) {
        return "Model=Props/Box\nActivity=Array\n{\nItem Count=1\nActivity=CollideTriggerAI\n{\n"
               "Triggered By Enemies=1\nDisallow Retrigger=100\nAction=CActivateAction\n{\nTarget Name=" +
               name + "\n}\nAction for Failed Retrigger=CActivateAction\n{\nTarget Name=" + name + " Again\n}\n}\n}\n";
    };
    const auto off = [](const std::string &name) {
        return "Level Part=CEntityBase\n{\nName=" + name + "\nActive=0\n}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,300.000000\nTree List=CSortList2D\n{\n" +
        guard("Careful", 300, 1) + guard("Ghost", 600, 0) + at("Crate", bumped("Bumped"), 300, 300) +
        at("Crate 2", bumped("Passed"), 300, 600) + at("Spot", "", 500, 300) + at("Spot 2", "", 500, 600) +
        off("Bumped") + off("Bumped Again") + off("Passed") + off("Passed Again") + "}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Characters/Guard.mdl16"] =
        modelFile("Guard", 1, 1, 100.0f, {{-5.0f, -5.0f}, {5.0f, -5.0f}, {5.0f, 5.0f}, {-5.0f, 5.0f}});
    data.files["Cache/Models/Props/Box.mdl16"] =
        modelFile("Box", 1, 1, 100.0f, {{-20.0f, -20.0f}, {20.0f, -20.0f}, {20.0f, 20.0f}, {-20.0f, 20.0f}});
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    MapScreen screen(data, rules, map, options, 0);
    TextObject send;
    CHECK(!readTextObject("CSendInvestigateHereMessageAction\n{\nTarget=Careful\n}\n", send));
    screen.runAction(&send, -1, 4);
    TextObject send2;
    CHECK(!readTextObject("CSendInvestigateHereMessageAction\n{\nTarget=Ghost\n}\n", send2));
    screen.runAction(&send2, -1, 5);
    uint64_t now = 0;
    while (now < 10000)
        screen.update(now += 50);
    const auto &enemies = screen.enemies();
    CHECK(enemies[0].x < 276.0f && enemies[0].x > 200.0f);
    CHECK(enemies[1].x > 400.0f);
    CHECK(screen.partState(6).active && screen.partState(7).active);
    CHECK(!screen.partState(8).active && !screen.partState(9).active);
}

void testCompany() {
    // Ann and Bo; a prisoner to rescue, another to join the team, a third
    // held still; a lamp lit for a scientist.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    // Only a CEntityStarTrekTeamMember can join the team (0x57a9f9).
    const auto character = [](const std::string &name, int x, int y) {
        return "Level Part=" + std::string(name == "Helper" ? "CEntityStarTrekTeamMember" : "CEntityWalking") +
               "\n{\nName=" + name +
               "\nActivity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\nCurrent State=Patrol\n"
               "Targeting=CBorgSetClosestTarget\n{\nValid Targets=\n}\n}\n}\nModel=Characters/Guard\nPosition X=" +
               std::to_string(x) + "\nPosition Y=" + std::to_string(y) + "\n}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,300.000000\nTree List=CSortList2D\n{\n" +
        character("Prisoner", 1500, 1500) + character("Helper", 1200, 300) + character("Sleeper", 1500, 300) +
        "Level Part=CEntityBase\n{\nName=Lamp\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 2\nPosition X=400\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Levels/Test.RDS"] = bytesOf(":Rescue\r\nRescue %s.\r\n");
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    ann.field = "Science";
    TeamMember bo;
    bo.firstName = "Bo";
    bo.inventory = {{"Phaser", 1}};
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    const auto &officers = screen.officers();
    const auto &enemies = screen.enemies();
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    const auto act = [&](const std::string &text) {
        TextObject action;
        CHECK(!readTextObject(text, action));
        screen.runAction(&action);
    };
    // With no waypoints to go round by, Ann walks to the far side of Bo
    // through him, one character not stopping another; sent onto his
    // spot, she goes onto it.
    screen.apply(Command::choose(0));
    screen.apply(Command::order(500.0f, 300.0f));
    float nearest = 1e9f;
    for (int k = 0; k < 200; ++k) {
        run(now + 50);
        nearest = std::min(nearest, std::hypot(officers[0].x - officers[1].x, officers[0].y - officers[1].y));
    }
    CHECK(std::hypot(officers[0].x - 500.0f, officers[0].y - 300.0f) < 2.0f && nearest < 2.0f);
    screen.apply(Command::order(officers[1].x, officers[1].y));
    run(now + 6000);
    CHECK(officers[0].path.empty() && std::hypot(officers[0].x - officers[1].x, officers[0].y - officers[1].y) < 2.0f);
    // The prisoner's rescue, its words naming them; killed, it fails.
    act("CAddMissionObjectiveAction\n{\nObjective=CRescueMissionObjective\n{\nObjective Name=Rescue\n"
        "Mission Status=Incomplete\nDisplay Status=Visible\nObjective Script=Test\nObjective Line=Rescue\n"
        "WhoToRescue=Prisoner\n}\n}\n");
    CHECK(screen.objectiveLines().size() == 1 && screen.objectiveLines()[0].text == "Rescue Prisoner.");
    ItemDefinition blast;
    blast.weaponDamage = 1000.0f;
    screen.hurtEnemy(0, blast, -1, false);
    CHECK(screen.objectives()[0].status == ObjectiveStatus::kFailed);
    // The helper, to be rescued too, joins the team where it stands, its
    // part gone: its rescue's done. A need-item objective for Bo's
    // phaser holds while Bo lives, and fails as Bo dies, no one else
    // having one.
    act("CAddMissionObjectiveAction\n{\nObjective=CRescueMissionObjective\n{\nObjective Name=Rescue Helper\n"
        "Mission Status=Incomplete\nWhoToRescue=Helper\n}\n}\n");
    act("CAddMissionObjectiveAction\n{\nObjective=CNeedItemMissionObjective\n{\nObjective Name=Keep\n"
        "Mission Status=Incomplete\nItem Needed=Phaser\n}\n}\n");
    // Hurt by 30 before, it's still so after: the program keeps the same
    // character, and its model (0x5be8e0).
    ItemDefinition hit;
    hit.weaponDamage = 30.0f;
    screen.hurtEnemy(1, hit, -1, false);
    act("CAddToTeamAction\n{\nWho To Add=Helper\n}\n");
    CHECK(officers.size() == 3 && screen.team()[officers[2].member].name() == "Helper" && officers[2].x == 1200.0f &&
          screen.partState(enemies[1].part).deleted);
    CHECK(officers[2].health == officers[2].maxHealth - 30.0f &&
          screen.team()[officers[2].member].bodyModel == "Characters/Guard");
    CHECK(screen.objectives()[1].status == ObjectiveStatus::kComplete);
    screen.hurtEnemy(2, blast, -1, false);
    CHECK(screen.objectives()[2].status == ObjectiveStatus::kIncomplete);
    screen.hurtOfficer(1, blast, false);
    CHECK(!officers[1].alive() && screen.objectives()[2].status == ObjectiveStatus::kFailed);
    // The sleeper paused and let go.
    act("CPauseActorAction\n{\nTarget=Sleeper\n}\n");
    CHECK(enemies[2].held == MapScreen::kHeldForever);
    act("CUnpauseActorAction\n{\nTarget=Sleeper\n}\n");
    CHECK(enemies[2].held == 0.0f);
    // Ann, of Science, lights the lamp; Bo doesn't.
    act("CConditionalAction\n{\nTry Action=CCheckForClassAction\n{\nWho To Check=Bo\nClass=Science\n}\n"
        "Succeed Action=CActivateAction\n{\nTarget Name=Lamp\n}\n}\n");
    CHECK(!screen.partState(3).active);
    act("CConditionalAction\n{\nTry Action=CCheckForClassAction\n{\nWho To Check=Ann\nClass=Science\n}\n"
        "Succeed Action=CActivateAction\n{\nTarget Name=Lamp\n}\n}\n");
    CHECK(screen.partState(3).active);
}

void testLift() {
    // Ann in a lift's polygon, Bo outside it; the lift's door closed, a
    // spot to walk to, a lamp.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CFreeRangePoly\n{\nName=Lift\nPolygon=250, 250, 350, 250, 350, 350, 250, 350, 250, 250\n}\n"
        "Level Part=CEntityBase\n{\nName=Lift Door\nCur Sequence=closed\n}\n"
        "Level Part=CEntityBase\n{\nName=Spot 1\nPosition X=700\nPosition Y=300\n}\n"
        "Level Part=CEntityBase\n{\nName=Lamp\nActive=0\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 2\nPosition X=400\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bo;
    bo.firstName = "Bo";
    GameOptions options;
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    const auto &officers = screen.officers();
    const auto act = [&](const std::string &text, int instigator) {
        TextObject action;
        CHECK(!readTextObject(text, action));
        screen.runAction(&action, instigator);
    };
    const size_t lamp = 3;
    // Bo isn't in the lift; Ann is.
    const std::string touching = "CConditionalAction\n{\nTry Action=CCheckTouchingAction\n{\nTarget=$instigator\n"
                                 "Target Polygon=Lift\n}\nSucceed Action=CActivateAction\n{\nTarget Name=Lamp\n}\n}\n";
    act(touching, 1);
    CHECK(!screen.partState(lamp).active);
    act(touching, 0);
    CHECK(screen.partState(lamp).active);
    // The door shows "closed", whatever the case it's asked in.
    act("CConditionalAction\n{\nTry Action=CCheckCurSequenceAction\n{\nTarget Name=Lift Door\nAnimation=open\n}\n"
        "Succeed Action=CDeactivateAction\n{\nTarget Name=Lamp\n}\n}\n",
        0);
    CHECK(screen.partState(lamp).active);
    act("CConditionalAction\n{\nTry Action=CCheckCurSequenceAction\n{\nTarget Name=Lift Door\nAnimation=Closed\n}\n"
        "Succeed Action=CDeactivateAction\n{\nTarget Name=Lamp\n}\n}\n",
        0);
    CHECK(!screen.partState(lamp).active);
    // Bo given a walk of his own to the spot goes there; Ann stays.
    // The process stays the action's, as a map's actions stay the map's.
    TextObject walk;
    CHECK(!readTextObject("CAddProcessAIAction\n{\nTarget=$instigator\nProcess AI=CGotoTargetsAI\n{\n"
                          "Target=Spot #1-1#\n}\n}\n",
                          walk));
    screen.runAction(&walk, 1);
    uint64_t now = 0;
    while (now < 10000)
        screen.update(now += 50);
    CHECK(std::hypot(officers[1].x - 700.0f, officers[1].y - 300.0f) <= 4.0f &&
          officers[1].task == MapScreen::Officer::Task::kNone);
    CHECK(officers[0].x == 300.0f && officers[0].y == 300.0f);
}

void testBeams() {
    // Ann's phaser, a beam weapon, at a guard.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityWalking\n{\nName=Guard\nActivity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\n"
        "Current State=Patrol\nMax Distance=10\n}\n}\nModel=Characters/Guard\nPosition X=500\nPosition Y=300\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = bytesOf(zax);
    data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1, 1000.0f);
    data.files["Inventory/Item Definitions/Phaser.txt"] = bytesOf(
        "CStarTrekInventoryItemDefinition\n{\nWeapon Damage=1\nReuse Delay=5\nItem Range=375\nShot Duration=0.5\n"
        "Discharge Action=CShootEnergyWeaponAction\n{\nForward Position=20\nLateral Position=-5\nHeight=30\n"
        "Outside Color=255,83,0\nMiddle Color=255,255,0\n}\n}\n");
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember ann;
    ann.firstName = "Ann";
    ann.inventory = {{"Phaser", -1}};
    MapScreen screen(data, rules, map, options, 0, {ann});
    uint64_t now = 0;
    // No muzzle offsets before her first shot (0x4a6ade); then her
    // phaser's, kept (0x4a7d75).
    CHECK(screen.officers()[0].muzzleForward == 0.0f && screen.officers()[0].muzzleLateral == 0.0f);
    screen.apply(Command::choose(0));
    screen.apply(Command::attack(0));
    for (int k = 0; k < 10 && screen.beams().empty(); ++k)
        screen.update(now += 50);
    CHECK(screen.officers()[0].muzzleForward == 20.0f && screen.officers()[0].muzzleLateral == -5.0f);
    // From her muzzle, 20 on towards the guard and 5 across, shortened as
    // the map is, 30 up, its head going out at 1500 a second toward the
    // guard as high, he being her Current Target, in its colours
    // (0x4a7e2a, 0x5c95d0, 0x535c00).
    CHECK(screen.beams().size() == 1);
    const MapScreen::Beam &b = screen.beams()[0];
    CHECK(b.x0 == 320.0f && std::abs(b.y0 - (300.0f - 5.0f * 0.7127659f - 30.0f)) < 1e-3f && b.x1 < 500.0f);
    CHECK((b.outside == std::array<uint8_t, 3>{255, 83, 0}) && (b.middle == std::array<uint8_t, 3>{255, 255, 0}));
    // Its head's furthest the phaser's Item Range (0x5c98a5, 0x5cdf00).
    CHECK(b.reach == 375.0f);
    // Its head stops on the guard, the bolt meeting him; its tail stays at
    // the muzzle for its Shot Duration.
    const uint64_t shot = now;
    while (now < shot + 300)
        screen.update(now += 50);
    CHECK(screen.beams().size() == 1);
    CHECK(std::abs(b.x1 - 500.0f) < 1.0f && std::abs(b.y1 - 270.0f) < 1.0f && b.x0 == 320.0f);
    // Its Ending Flash shown on its head as it meets him (0x535e6e).
    CHECK(b.hit);
    // Then its tail follows at the same pace, and it's gone.
    while (now < shot + 750)
        screen.update(now += 50);
    CHECK(screen.beams().empty());
}

void testOccupant() {
    // A touching trigger with an Enter Action switching Lamp on and an
    // Exit Action switching Out on; Ann and Bo outside it.
    const auto marker = [](const std::string &name) {
        return "Level Part=CEntityBase\n{\nName=" + name + "\nVisible=0\nActive=0\n}\n";
    };
    const auto spawn = [](int n, int x) {
        return "Level Part=CEntityBase\n{\nName=Away Team Spawn Point " + std::to_string(n) +
               "\nPosition X=" + std::to_string(x) + "\nPosition Y=500\n}\n";
    };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=500.000000,500.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityBase\n{\nName=Pad\nActive=1\nActivity=Array\n{\nItem Count=1\n"
        "Activity=CTouchingOvalTriggerAI\n{\nTriggered By Players=1\nX Radius=60\nYX Ratio=1\n"
        "Enter Action=CActivateAction\n{\nTarget Name=Lamp\n}\nExit Action=CActivateAction\n{\nTarget Name=Out\n}\n"
        "}\n}\nPosition X=500\nPosition Y=500\n}\n" +
        marker("Lamp") + marker("Out") + spawn(1, 300) + spawn(2, 250) + "}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember ann;
    ann.firstName = "Ann";
    TeamMember bo;
    bo.firstName = "Bo";
    MapScreen screen(data, rules, map, options, 0, {ann, bo});
    uint64_t now = 0;
    const auto run = [&](uint64_t until) {
        while (now < until)
            screen.update(now += 50);
    };
    // Ann in: its Enter Action. Lamp put off by hand, Bo in after her
    // doesn't run it again.
    screen.apply(Command::choose(0));
    screen.apply(Command::order(500.0f, 500.0f));
    run(10000);
    CHECK(screen.partState(1).active && !screen.partState(2).active);
    TextObject off;
    CHECK(!readTextObject("CDeactivateAction\n{\nTarget Name=Lamp\n}\n", off));
    screen.runAction(&off);
    screen.apply(Command::choose(1));
    screen.apply(Command::order(480.0f, 500.0f));
    run(20000);
    CHECK(!screen.partState(1).active && !screen.partState(2).active);
    // Ann out, Bo still in: no Exit Action; Bo out too: it runs.
    screen.apply(Command::choose(0));
    screen.apply(Command::order(300.0f, 500.0f));
    run(30000);
    CHECK(!screen.partState(2).active);
    screen.apply(Command::choose(1));
    screen.apply(Command::order(250.0f, 500.0f));
    run(40000);
    CHECK(screen.partState(2).active && !screen.partState(1).active);
}

void testSearchOrder() {
    // Ann at (530, 560) and Bo at (470, 450), both in an oval trigger as
    // the map starts. The grid's search (0x569f00) goes down its 64-pixel
    // rows: Bo's row first, though Ann's the first officer. An
    // anything-touching trigger's instigator is the first found, Bo; a
    // touching one holds the last, Ann, each Repeat Action hers.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto spawn = [](int n, int x, int y) {
        return "Level Part=CEntityBase\n{\nName=Away Team Spawn Point " + std::to_string(n) +
               "\nPosition X=" + std::to_string(x) + "\nPosition Y=" + std::to_string(y) + "\n}\n";
    };
    const std::string say = "CTricorderDialogAction\n{\nScript=Test\nLine=Hi\n}\n";
    for (const bool any : {true, false}) {
        const std::string trigger =
            any ? "Activity=CAnyTouchingOvalTriggerAI\n{\nTriggered by=Player\nX Radius=150\nYX Ratio=1\n"
                  "Enter Action=" +
                      say + "}\n"
                : "Activity=CTouchingOvalTriggerAI\n{\nTriggered By Players=1\nX Radius=150\nYX Ratio=1\n"
                  "Repeat Every=1\nRepeat Action=" +
                      say + "}\n";
        const std::string zax = "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=500.000000,500.000000\n"
                                "Tree List=CSortList2D\n{\n"
                                "Level Part=CEntityBase\n{\nName=Pad\nActive=1\nActivity=Array\n{\nItem Count=1\n" +
                                trigger + "}\nPosition X=500\nPosition Y=500\n}\n" + spawn(1, 530, 560) +
                                spawn(2, 470, 450) + "}\n}\n";
        MemoryArchive data;
        data.files["Levels/Test.zax"] = bytesOf(zax);
        data.files["Levels/Test.RDS"] = bytesOf(":Hi\r\nHello.\r\n");
        GameMap map;
        CHECK(!loadMap(data, "Levels/Test.zax", map));
        TextObject rules;
        CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                              "\t\tScreen Size=200,200\n\t}\n}\n",
                              rules));
        GameOptions options;
        TeamMember ann;
        ann.firstName = "Ann";
        TeamMember bo;
        bo.firstName = "Bo";
        MapScreen screen(data, rules, map, options, 0, {ann, bo});
        uint64_t now = 0;
        while (now < 1500)
            screen.update(now += 50);
        screen.apply(Command::choose(0));
        const bool annTold = !screen.scanText().empty();
        screen.apply(Command::choose(1));
        const bool boTold = !screen.scanText().empty();
        CHECK(annTold == !any && boTold == any);
    }
}

void testTeamCount() {
    // A team-touching square about (500, 500) with Ann in it, Bo killed.
    // Outside it, he still counts in the team (0x516b10), so it doesn't
    // go; in it, lying there still Active (Main Players' death
    // behaviours), he counts there too, and it goes.
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto spawn = [](int n, int x) {
        return "Level Part=CEntityBase\n{\nName=Away Team Spawn Point " + std::to_string(n) +
               "\nPosition X=" + std::to_string(x) + "\nPosition Y=500\n}\n";
    };
    for (const bool boIn : {false, true}) {
        const std::string zax =
            "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,500.000000\n"
            "Tree List=CSortList2D\n{\n"
            "Level Part=CRenderablePolygon\n{\nName=Square\nPolygon=400, 400, 600, 400, 600, 600, 400, 600, 400, 400\n"
            "Activity=Array\n{\nItem Count=1\nActivity=CTeamTouchingPolygonTriggerAI\n{\nTrigger Only Once=1\n"
            "Action=CActivateAction\n{\nTarget Name=Gathered\n}\n}\n}\n}\n"
            "Level Part=CEntityBase\n{\nName=Gathered\nActive=0\n}\n" +
            spawn(1, 500) + spawn(2, boIn ? 550 : 900) + "}\n}\n";
        MemoryArchive data;
        data.files["Levels/Test.zax"] = bytesOf(zax);
        GameMap map;
        CHECK(!loadMap(data, "Levels/Test.zax", map));
        TextObject rules;
        CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                              "\t\tScreen Size=200,200\n\t}\n}\n",
                              rules));
        GameOptions options;
        options.pauseWhenHit = false;
        TeamMember ann;
        ann.firstName = "Ann";
        TeamMember bo;
        bo.firstName = "Bo";
        MapScreen screen(data, rules, map, options, 0, {ann, bo});
        ItemDefinition blast;
        blast.weaponDamage = 1000.0f;
        screen.hurtOfficer(1, blast, false);
        uint64_t now = 0;
        while (now < 2000)
            screen.update(now += 50);
        CHECK(!screen.officers()[1].alive() && screen.partState(1).active == boIn);
    }
}

void testStunning() {
    // A guard and Ann, each stunned by a weapon of Stun Duration 2: on
    // easy for 1.66 of it, on normal all of it, a level above three
    // quarters of it (0x5dae70). Their models have no Death or GetUp, so
    // they lie for all of it. Lying, the guard's out of the way, its
    // Collideable put back as it's up (0x5e0e9a, 0x5e1008).
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const std::string zax =
        "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,300.000000\nTree List=CSortList2D\n{\n"
        "Level Part=CEntityWalking\n{\nName=Guard\nCollideable=1\nActivity=Array\n{\nItem Count=1\nActivity=CBorgAI\n{\n"
        "Current State=Patrol\nMax Distance=10\n}\n}\nModel=Characters/Guard\nPosition X=900\nPosition Y=300\n}\n"
        "Level Part=CEntityBase\n{\nName=Away Team Spawn Point 1\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    for (const int difficulty : {1, 2, 3}) {
        MemoryArchive data;
        data.files["Levels/Test.zax"] = bytesOf(zax);
        data.files["Cache/Models/Characters/Guard.mdl16"] = modelFile("Guard", 1, 1, 1000.0f);
        GameMap map;
        CHECK(!loadMap(data, "Levels/Test.zax", map));
        TextObject rules;
        CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                              "\t\tScreen Size=200,200\n\t}\n}\n",
                              rules));
        GameOptions options;
        options.pauseWhenHit = false;
        TeamMember ann;
        ann.firstName = "Ann";
        MapScreen screen(data, rules, map, options, 0, {ann});
        screen.setDifficulty(difficulty);
        ItemDefinition stunner;
        stunner.stunDuration = 2.0f;
        screen.hurtOfficer(0, stunner, true);
        // Stunned by Ann (a stun with no instigator doesn't put it down,
        // 0x42cdd6).
        screen.hurtEnemy(0, stunner, -1, true);
        CHECK(screen.enemies()[0].stunned == 0.0f);
        screen.hurtEnemy(0, stunner, 0, true);
        const float expected = difficulty == 1 ? 3.32f : difficulty == 2 ? 2.0f : 1.5f;
        CHECK(std::abs(screen.officers()[0].stunned - expected) < 0.001f);
        CHECK(std::abs(screen.enemies()[0].stunned - expected) < 0.001f);
        uint64_t now = 0;
        screen.update(now += 50);
        const size_t guard = screen.enemies()[0].part;
        CHECK(!screen.partState(guard).collideable);
        while (now < 4000)
            screen.update(now += 50);
        CHECK(screen.officers()[0].stunned == 0.0f && screen.enemies()[0].stunned == 0.0f);
        CHECK(screen.partState(guard).collideable);
    }
}

void testProcessMembers() {
    // A console with a Use process that waits there; Ann and Bo both
    // chosen. Not Allowing Multiple Members, it's given to the first
    // chosen in the team's order (0x5b69c0); allowing them, to both
    // (0x5c71f8).
    const auto bytesOf = [](const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); };
    const auto spawn = [](int n, int x) {
        return "Level Part=CEntityBase\n{\nName=Away Team Spawn Point " + std::to_string(n) +
               "\nPosition X=" + std::to_string(x) + "\nPosition Y=500\n}\n";
    };
    for (const int multiple : {0, 1}) {
        const std::string zax =
            "CLayerSaveData\n{\nWidth=2000\nHeight=2000\nView Position=500.000000,500.000000\n"
            "Tree List=CSortList2D\n{\n"
            "Level Part=CEntityBase\n{\nName=Console\nVisible=1\nActive=1\nActivity=Array\n{\nItem Count=1\n"
            "Activity=CProcessListAI\n{\nProcess=Array\n{\nItem Count=1\nProcess=CProcess\n{\nProcess Type=Use\n"
            "Allow Multiple Members=" +
            std::to_string(multiple) +
            "\nProcess Activity=Array\n{\nItem Count=1\nProcess Activity=CGoToAI\n{\nDestination=$trigger\n}\n}\n"
            "}\n}\n}\n}\nModel=Props/Console\nPosition X=470\nPosition Y=500\n}\n" +
            spawn(1, 380) + spawn(2, 400) + "}\n}\n";
        MemoryArchive data;
        data.files["Levels/Test.zax"] = bytesOf(zax);
        data.files["Cache/Models/Props/Console.mdl16"] = modelFile("Console", 1, 1);
        GameMap map;
        CHECK(!loadMap(data, "Levels/Test.zax", map));
        TextObject rules;
        CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                              "\t\tScreen Size=200,200\n\t}\n}\n",
                              rules));
        GameOptions options;
        TeamMember ann;
        ann.firstName = "Ann";
        TeamMember bo;
        bo.firstName = "Bo";
        MapScreen screen(data, rules, map, options, 0, {ann, bo});
        uint64_t now = 0;
        while (now < 3000)
            screen.update(now += 50);
        screen.apply(Command::choose(1));
        screen.apply(Command::choose(0, true));
        drawOnce(screen, now);
        // The Action Button on the console.
        Event click;
        click.type = EventType::kMouseMove;
        click.mouseX = int(470.0f - screen.mapX(0));
        click.mouseY = int(500.0f - screen.mapY(0));
        screen.handleEvent(click, nullptr, 0);
        click.type = EventType::kMouseDown;
        click.button = MouseButton::kRight;
        click.mouseX = int(470.0f - screen.mapX(0));
        click.mouseY = int(500.0f - screen.mapY(0));
        screen.handleEvent(click, nullptr, 0);
        click.type = EventType::kMouseUp;
        screen.handleEvent(click, nullptr, 0);
        const auto &o = screen.officers();
        CHECK(o[0].task == MapScreen::Officer::Task::kProcess);
        CHECK((o[1].task == MapScreen::Officer::Task::kProcess) == (multiple != 0));
    }
}

void testChoosing() {
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(kMap, kMap + std::string(kMap).size());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=64,64\n\t}\n}\n",
                          rules));
    GameOptions options;
    options.pauseWhenHit = false; // the hits here don't stop time
    TeamMember a;
    a.firstName = "Ann";
    TeamMember b;
    b.firstName = "Bob";
    MapScreen screen(data, rules, map, options, 0, {a, b});
    // No one chosen to start with; both at the one spawn point there is
    // being only for the first, the second where the view starts.
    CHECK(screen.selected() == -1 && !screen.officers()[0].chosen && !screen.officers()[1].chosen);
    screen.apply(Command::chooseAll());
    CHECK(screen.officers()[0].chosen && screen.officers()[1].chosen);
    // Shift-click takes one away; a box about the other chooses them alone.
    screen.apply(Command::choose(0, true));
    CHECK(!screen.officers()[0].chosen && screen.selected() == 1);
    screen.apply(Command::chooseBox(10, 30, 30, 50));
    CHECK(screen.officers()[0].chosen && !screen.officers()[1].chosen && screen.selected() == 0);
    // A box with no one in it leaves who's chosen; with Ctrl, one about her
    // takes her away, and again chooses her; with Shift, it adds.
    screen.apply(Command::chooseBox(500, 500, 520, 520));
    CHECK(screen.officers()[0].chosen && !screen.officers()[1].chosen);
    screen.apply(Command::chooseBox(10, 30, 30, 50, int(MapScreen::BoxMode::kToggle)));
    CHECK(!screen.officers()[0].chosen);
    screen.apply(Command::chooseBox(10, 30, 30, 50, int(MapScreen::BoxMode::kToggle)));
    CHECK(screen.officers()[0].chosen);
    screen.apply(Command::choose(1));
    screen.apply(Command::chooseBox(10, 30, 30, 50, int(MapScreen::BoxMode::kAdd)));
    CHECK(screen.officers()[0].chosen && screen.officers()[1].chosen);
    // Sent together: each to the place itself (0x5b8050).
    screen.apply(Command::chooseAll());
    screen.apply(Command::order(60.0f, 60.0f));
    screen.update(10000);
    CHECK(screen.officers()[0].x == 60.0f && screen.officers()[0].y == 60.0f);
    CHECK(std::abs(screen.officers()[1].x - 60.0f) < 1.0f && std::abs(screen.officers()[1].y - 60.0f) < 1.0f);
    // How they move, all at once.
    screen.apply(Command::setMove(1));
    CHECK(screen.officers()[0].move == 1 && screen.officers()[1].move == 1);
    // Sent with Ctrl, crouching ones run there, and crouch again once
    // there (0x5b6650, 0x4a9fa0).
    screen.apply(Command::setMove(2));
    screen.apply(Command::order(20.0f, 20.0f, true));
    CHECK(screen.officers()[0].move == 1);
    screen.update(20000);
    CHECK(screen.officers()[0].x == 20.0f && screen.officers()[0].move == 2 && screen.officers()[1].move == 2);
}

void testWater() {
    TextObject o;
    CHECK(!readTextObject("CWaterWarpEffectFrame\n{\n\tH1 Wave=CWaterWaveFormData\n\t{\n\t\tNum Waves=1\n"
                          "\t\tAmplitude=2\n\t\tPixels Per Second=10\n\t}\n\tRender Type=Horizontal\n"
                          "\tStatic Texture=Planet1/Water 5\n}\n",
                          o));
    const WaterWarp warp = readWaterWarp(o);
    CHECK(warp.order == WaterWarp::Order::kHorizontal && warp.texture == "Planet1/Water 5");
    // A cosine once over the 128: 2 at the start, -2 halfway, 0 a quarter.
    CHECK(warp.h1.shift[0] == 2 && warp.h1.shift[64] == -2 && warp.h1.shift[32] == 0);
    CHECK(warp.v1.shift[0] == 0);

    // Each pixel's red its column: row 0 is shifted 2 along at the start,
    // and by a second at 10 pixels a second, row 0 is as row 10 was.
    image::Image tex;
    tex.w = 128;
    tex.h = 128;
    tex.rgba.assign(size_t(128) * 128 * 4, 255);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x)
            tex.pixel(x, y)[0] = uint8_t(x);
    image::Image out;
    warpWater(warp, tex, 0.0, out);
    CHECK(out.w == 128 && out.pixel(0, 0)[0] == 2 && out.pixel(127, 0)[0] == 1);
    CHECK(out.pixel(5, 64)[0] == 3);
    warpWater(warp, tex, 1.0, out);
    CHECK(out.pixel(0, 0)[0] == uint8_t(warp.h1.shift[10]));
}

void testFractal() {
    // Copies of a generator give the same numbers; another seed others.
    R250 a = groundGenerator(7);
    R250 b = groundGenerator(7);
    R250 c = groundGenerator(8);
    bool same = true;
    bool differs = false;
    for (int i = 0; i < 1000; ++i) {
        const uint32_t x = a.next();
        same = same && x == b.next();
        differs = differs || x != c.next();
    }
    CHECK(same && differs);

    // Two cells side by side share their edge, made by the same seeds;
    // their corners are the map's.
    GroundMap g;
    g.width = 3;
    g.height = 2;
    g.values = {10, 200, 90, 250, 40, 128};
    g.seeds = {0, 5, 9, 3, 0, 7};
    const std::vector<uint8_t> left = groundFractal(g, 0, 0);
    const std::vector<uint8_t> right = groundFractal(g, 1, 0);
    const size_t side = kGroundCell + 1;
    CHECK(left.size() == side * side && left[0] == 10 && left[kGroundCell] == 200);
    CHECK(left[side * kGroundCell] == 250 && left[side * kGroundCell + kGroundCell] == 40);
    bool shared = true;
    bool filled = true;
    for (size_t y = 0; y < side; ++y)
        shared = shared && left[y * side + kGroundCell] == right[y * side];
    for (size_t i = 0; i < left.size(); ++i)
        filled = filled && left[i] != 0;
    CHECK(shared && filled);
    CHECK(groundFractal(g, 0, 0) == left);
}

void testCameras() {
    // A camera that doesn't turn, facing left, switched on with an officer
    // in its arc and reach: its Saw Someone Action at once, its Alert
    // Action after Time Before Alert, and its All Clear Action once she's
    // out of its reach, its up and down counted 1.403 times (0x55a100).
    // Another turns all round and back, easing in and out, and runs its
    // End Turn Action only after the turn back (0x556550).
    const auto action = [](const char *key, const char *target) {
        return std::string("\t\t\t\t\t") + key + "=CActivateAction\n\t\t\t\t\t{\n\t\t\t\t\t\tTarget Name=" + target +
               "\n\t\t\t\t\t}\n";
    };
    const auto camera = [&](const char *name, const char *active, const char *x, const char *y, const char *speed,
                            const char *targets, const std::string &actions) {
        return std::string("\t\tLevel Part=CEntityAnimated\n\t\t{\n\t\t\tName=") + name +
               "\n\t\t\tVisible=1\n\t\t\tActive=" + active +
               "\n\t\t\tActivity=Array\n\t\t\t{\n\t\t\t\tItem Count=1\n\t\t\t\tActivity=CSecurityCameraAI\n"
               "\t\t\t\t{\n\t\t\t\t\tMax Distance=200\n\t\t\t\t\tVision Arc=1\n\t\t\t\t\tValid Targets=" +
               targets + "\n\t\t\t\t\tTurning Speed=" + speed +
               "\n\t\t\t\t\tTime Between Turning=1\n\t\t\t\t\tTime Before Alert=2\n" + actions +
               "\t\t\t\t\tCur State=Scanning\n\t\t\t\t\tScanning AI=CScanAreaAI\n\t\t\t\t\t{\n"
               "\t\t\t\t\t\tReset Each Begin=1\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n"
               "\t\t\tPosition X=" +
               x + "\n\t\t\tPosition Y=" + y + "\n\t\t\tFacing Angle=0\n\t\t}\n";
    };
    const auto marker = [](const char *name) {
        return std::string("\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=") + name +
               "\n\t\t\tVisible=0\n\t\t\tActive=0\n\t\t}\n";
    };
    const std::string zax = "CLayerSaveData\n{\n\tWidth=1000\n\tHeight=1000\n\tView Position=400.000000,400.000000\n"
                            "\tTree List=CSortList2D\n\t{\n" +
                            camera("Watch", "0", "500", "500", "0", "Dead Bodies,Player",
                                   action("Saw Someone Action", "Seen") + action("Alert Action", "Alarm") +
                                       action("All Clear Action", "Clear")) +
                            marker("Seen") + marker("Alarm") + marker("Clear") +
                            camera("Sweep", "1", "100", "950", "30", "", action("End Turn Action", "Turned")) +
                            marker("Turned") +
                            "\t\tLevel Part=CEntityBase\n\t\t{\n\t\t\tName=Base\n\t\t\tVisible=1\n\t\t\tActive=1\n"
                            "\t\t\tModel=Things/Base\n\t\t\tPosition X=500\n\t\t\tPosition Y=500\n\t\t}\n\t}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    data.files["Cache/Models/Things/Base.mdl16"] =
        modelFile("Base", 1, 1, 0.0f, {{-20, -20}, {20, -20}, {20, 20}, {-20, 20}, {-20, -20}});
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tScreen Pos=0,0\n"
                          "\t\tScreen Size=200,200\n\t}\n}\n",
                          rules));
    GameOptions options;
    TeamMember officer;
    officer.firstName = "Ann";
    MapScreen screen(data, rules, map, options, 0, {officer});
    screen.apply(Command::choose(0));
    CHECK(screen.cameras().size() == 2);
    const auto angle = [&](size_t part) { return screen.map().parts[part].angle; };
    // The sweep: 360 degrees at 30 a second, 12 seconds, half way round
    // at half time.
    screen.update(0);
    screen.update(6000);
    CHECK(std::abs(angle(4) - 3.14159f) < 0.01f);
    screen.update(3000 + 6000);
    CHECK(std::abs(angle(4) - 3.14159f * 1.5f) > 0.05f); // eased: not yet three quarters
    screen.apply(Command::order(400.0f, 500.0f));
    for (uint64_t t = 9100; t <= 40000; t += 100)
        screen.update(t);
    CHECK(screen.officers()[0].x == 400.0f && screen.officers()[0].y == 500.0f);
    // Round, a second's wait, back, and a second's wait: 26 seconds.
    CHECK(screen.partState(5).active);
    CHECK(screen.cameras()[1].state == 0 && screen.cameras()[1].officer == -1);
    // The Watch stands within the Base's outline: a side stops sight only
    // going in (0x53d091), so it sees out, but not she in.
    CHECK(screen.clearSight(500.0f, 500.0f, 400.0f, 500.0f));
    CHECK(!screen.clearSight(400.0f, 500.0f, 500.0f, 500.0f));
    CHECK(!screen.clearSight(400.0f, 500.0f, 600.0f, 500.0f));
    CHECK(!screen.clearSight(600.0f, 500.0f, 400.0f, 500.0f));
    // On, it sees her at once.
    CHECK(!screen.partState(1).active);
    CHECK(!readTextObject("CActivateAction\n{\n\tTarget Name=Watch\n}\n", rules));
    screen.runAction(&rules);
    screen.update(40100);
    CHECK(screen.cameras()[0].state == 1 && screen.cameras()[0].officer == 0);
    CHECK(screen.partState(1).active && !screen.partState(2).active);
    screen.update(42000);
    CHECK(screen.cameras()[0].state == 1 && !screen.partState(2).active);
    screen.update(42200);
    CHECK(screen.cameras()[0].state == 2 && screen.partState(2).active);
    // 150 below it is 210 away as it measures: out of its reach.
    screen.apply(Command::order(500.0f, 650.0f));
    for (uint64_t t = 42300; t <= 60000; t += 100)
        screen.update(t);
    CHECK(screen.cameras()[0].state == 0 && screen.partState(3).active);
    // Its sight's shown, chosen with the vision button as an enemy's is.
    screen.apply(Command::plain(Command::Kind::kPressVision));
    screen.apply(Command::moveClick(500.0f, 500.0f, false, false));
    CHECK(screen.visionState() == 2 && screen.visionCamera() == 0 && screen.visionEnemy() < -1);
}

} // namespace

static const reluva::test::Suite
    kSuite("stawayteam.unit.maps",
           {
               {"read", [](const std::filesystem::path &) { testRead(); }},
               {"ground", [](const std::filesystem::path &) { testGround(); }},
               {"paths", [](const std::filesystem::path &) { testPaths(); }},
               {"team", [](const std::filesystem::path &) { testTeam(); }},
               {"scripts", [](const std::filesystem::path &) { testScripts(); }},
               {"triggers", [](const std::filesystem::path &) { testTriggers(); }},
               {"enemies", [](const std::filesystem::path &) { testEnemies(); }},
               {"cameras", [](const std::filesystem::path &) { testCameras(); }},
               {"saved map", [](const std::filesystem::path &) { testSavedMap(); }},
               {"end game holds", [](const std::filesystem::path &) { testEndGameHolds(); }},
               {"officer hurt", [](const std::filesystem::path &) { testOfficerHurt(); }},
               {"weapon energy", [](const std::filesystem::path &) { testWeaponEnergy(); }},
               {"closest", [](const std::filesystem::path &) { testClosest(); }},
               {"foes", [](const std::filesystem::path &) { testFoes(); }},
               {"hostage", [](const std::filesystem::path &) { testHostage(); }},
               {"pick-up", [](const std::filesystem::path &) { testPickUp(); }},
               {"slot action", [](const std::filesystem::path &) { testSlotAction(); }},
               {"detonate button", [](const std::filesystem::path &) { testDetonateButton(); }},
               {"decoy wave", [](const std::filesystem::path &) { testDecoyWave(); }},
               {"walk frames", [](const std::filesystem::path &) { testWalkFrames(); }},
               {"spawn points", [](const std::filesystem::path &) { testSpawnPoints(); }},
               {"commands", [](const std::filesystem::path &) { testCommands(); }},
               {"hosted world", [](const std::filesystem::path &) { testHostedWorld(); }},
               {"pause when hit", [](const std::filesystem::path &) { testPauseWhenHit(); }},
               {"projectiles", [](const std::filesystem::path &) { testProjectiles(); }},
               {"drawing order", [](const std::filesystem::path &) { testDrawingOrder(); }},
               {"chained sequences", [](const std::filesystem::path &) { testChainedSequences(); }},
               {"standing polygons", [](const std::filesystem::path &) { testStandingPolygons(); }},
               {"ground polygons over ground models",
                [](const std::filesystem::path &) { testGroundPolygonsOverGroundModels(); }},
               {"choosing", [](const std::filesystem::path &) { testChoosing(); }},
               {"occupant", [](const std::filesystem::path &) { testOccupant(); }},
               {"search order", [](const std::filesystem::path &) { testSearchOrder(); }},
               {"team count", [](const std::filesystem::path &) { testTeamCount(); }},
               {"stunning", [](const std::filesystem::path &) { testStunning(); }},
               {"process members", [](const std::filesystem::path &) { testProcessMembers(); }},
               {"combat", [](const std::filesystem::path &) { testCombat(); }},
               {"noise", [](const std::filesystem::path &) { testNoise(); }},
               {"objectives", [](const std::filesystem::path &) { testObjectives(); }},
               {"enemy AI", [](const std::filesystem::path &) { testEnemyAI(); }},
               {"items", [](const std::filesystem::path &) { testItems(); }},
               {"overload", [](const std::filesystem::path &) { testOverload(); }},
               {"throw range", [](const std::filesystem::path &) { testThrowRange(); }},
               {"meld", [](const std::filesystem::path &) { testMeld(); }},
               {"ground sight", [](const std::filesystem::path &) { testGroundSight(); }},
               {"rogue captain", [](const std::filesystem::path &) { testRogueCaptain(); }},
               {"maps", [](const std::filesystem::path &) { testMaps(); }},
               {"replaceteam", [](const std::filesystem::path &) { testReplaceTeam(); }},
               {"screenplay", [](const std::filesystem::path &) { testScreenPlay(); }},
               {"interface", [](const std::filesystem::path &) { testInterface(); }},
               {"warp", [](const std::filesystem::path &) { testWarp(); }},
               {"stop animation", [](const std::filesystem::path &) { testStopAnimation(); }},
               {"tries to collide", [](const std::filesystem::path &) { testTriesToCollide(); }},
               {"team bar", [](const std::filesystem::path &) { testTeamBar(); }},
               {"health bar", [](const std::filesystem::path &) { testHealthBar(); }},
               {"team bar heads", [](const std::filesystem::path &) { testTeamBarHeads(); }},
               {"pause clock", [](const std::filesystem::path &) { testPauseClock(); }},
               {"full inventory", [](const std::filesystem::path &) { testFullInventory(); }},
               {"gadgets", [](const std::filesystem::path &) { testGadgets(); }},
               {"scans per officer", [](const std::filesystem::path &) { testScansPerOfficer(); }},
               {"mine place", [](const std::filesystem::path &) { testMinePlace(); }},
               {"stun switch", [](const std::filesystem::path &) { testStunSwitch(); }},
               {"borg shields", [](const std::filesystem::path &) { testBorgShields(); }},
               {"processes", [](const std::filesystem::path &) { testProcesses(); }},
               {"numbered targets", [](const std::filesystem::path &) { testNumberedTargets(); }},
               {"polygon processes", [](const std::filesystem::path &) { testPolygonProcesses(); }},
               {"going to a polygon", [](const std::filesystem::path &) { testGoingToAPolygon(); }},
               {"original with deleted parts", [](const std::filesystem::path &) { testOriginalWithDeletedParts(); }},
               {"standing in the way", [](const std::filesystem::path &) { testStandingInTheWay(); }},
               {"scripts hold actors", [](const std::filesystem::path &) { testScriptsHoldActors(); }},
               {"scripts hold game", [](const std::filesystem::path &) { testScriptsHoldGame(); }},
               {"own go to", [](const std::filesystem::path &) { testOwnGoTo(); }},
               {"team actions", [](const std::filesystem::path &) { testTeamActions(); }},
               {"door ways", [](const std::filesystem::path &) { testDoorWays(); }},
               {"shot lines", [](const std::filesystem::path &) { testShotLines(); }},
               {"kit", [](const std::filesystem::path &) { testKit(); }},
               {"states", [](const std::filesystem::path &) { testStates(); }},
               {"go to", [](const std::filesystem::path &) { testGoTo(); }},
               {"linked maps", [](const std::filesystem::path &) { testLinkedMaps(); }},
               {"doors", [](const std::filesystem::path &) { testDoors(); }},
               {"company", [](const std::filesystem::path &) { testCompany(); }},
               {"lift", [](const std::filesystem::path &) { testLift(); }},
               {"beams", [](const std::filesystem::path &) { testBeams(); }},
               {"water", [](const std::filesystem::path &) { testWater(); }},
               {"fractal", [](const std::filesystem::path &) { testFractal(); }},
               {"script on another map", [](const std::filesystem::path &) { testScriptOnAnotherMap(); }},
               {"triggers before beam-in", [](const std::filesystem::path &) { testTriggersBeforeBeamIn(); }},
               {"patrol path", [](const std::filesystem::path &) { testPatrolPath(); }},
               {"saved parts", [](const std::filesystem::path &) { testSavedParts(); }},
               {"saved under way", [](const std::filesystem::path &) { testSavedUnderway(); }},
               {"written original", [](const std::filesystem::path &tmp) { testWrittenOriginal(tmp); }},
               {"voice kept", [](const std::filesystem::path &) { testVoiceKept(); }},
               {"character dialog", [](const std::filesystem::path &) { testCharacterDialog(); }},
               {"own lines", [](const std::filesystem::path &) { testOwnLines(); }},
               {"info and fail lines", [](const std::filesystem::path &) { testInfoAndFailLines(); }},
               {"number keys", [](const std::filesystem::path &) { testNumberKeys(); }},
           });
