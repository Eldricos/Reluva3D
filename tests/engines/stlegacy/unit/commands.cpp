// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: the player's commands (game/commands.h)
// against values worked out by hand, and a made-up game taking them as a
// hosted run's trace gives them: the camera, the crosshair, the target
// key's timer, the context menu and the orders they give.

#include "engines/stlegacy/game/commands.h"
#include "engines/stlegacy/formats/key_map.h"
#include "engines/stlegacy/game/game.h"
#include "engines/stlegacy/game/world.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/missions/interface_trace.h"

#include "tests/engines/stlegacy/fixtures.h"
#include "tests/engines/stlegacy/mission_dlls.h"
#include "tests/support/test.h"

#include <array>
#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stlegacy;
using namespace reluva::stlegacy::testing;

namespace {

void writeText(const std::filesystem::path &file, const std::string &s) {
    put(file, std::vector<uint8_t>(s.begin(), s.end()));
}

bool near(float a, float b, float within = 1e-3f) {
    return std::fabs(a - b) <= within;
}

xml::Element readXml(const std::string &s) {
    xml::Document doc;
    CHECK(!xml::read(s, doc));
    return doc.root;
}

// A menu made up here, as hud/context_menu.xml lays one out: opened to
// 340 square at the middle; Scan in from its right, Hail at its middle
// right, one turned off, and the rules for Scan.
const char *const kMenu = R"(<ContextMenu name="ContextMenu">
  <Properties animation="Opener">
    <Region x="-80" y="-80" u="160" v="160" xDef="center" yDef="center" uDef="len" vDef="len"/>
    <ContextRules>
      <Scan><Object>
        <Exclude><Team>Player</Team><ClassType>Craft</ClassType><ClassTypeNot>Producer</ClassTypeNot></Exclude>
        <Include><Range>3000</Range></Include>
      </Object></Scan>
      <Hail><Object><Include><Sees>you</Sees></Include></Object></Hail>
    </ContextRules>
  </Properties>
  <Children>
    <StandardButton name="Scan" template="ContextButton">
      <Properties><Region x="118" y="48" xDef="max" yDef="min"/></Properties>
      <Events><Command><AI_COMMAND type="Scan">doUse</AI_COMMAND></Command></Events>
    </StandardButton>
    <StandardButton name="Hail" template="ContextButton">
      <Properties><Region x="90" y="-30" xDef="max" yDef="center"/></Properties>
      <Events><Command><AI_COMMAND type="Hail">doUse</AI_COMMAND></Command></Events>
    </StandardButton>
    <StandardButton_ name="Off" template="ContextButton">
      <Properties><Region x="0" y="0"/></Properties>
    </StandardButton_>
  </Children>
  <Templates>
    <ContextButton><StandardButton><Properties>
      <Region y="0" u="80" v="60" xDef="min" yDef="min" uDef="len" vDef="len"/>
    </Properties></StandardButton></ContextButton>
  </Templates>
  <UIAnimation name="Opener">
    <Start time="0"><Region x="-80" y="-80" u="160" v="160"/></Start>
    <Open time=".6"><Region x="-170" y="-170" u="340" v="340"/></Open>
  </UIAnimation>
</ContextMenu>)";

// The boxes as their Regions place them, by hand: min, center and max
// along each axis, a length or an inset, a template under the element's
// own, and a definition not known.
void testLayout(const std::filesystem::path &) {
    const UiBox screen{0, 0, kInterfaceW, kInterfaceH};
    const xml::Element r = readXml(R"(<Region x="-50" y="10" u="105" v="61" xDef="center" yDef="max"/>)");
    std::optional<UiBox> b = placeRegion(screen, &r);
    CHECK(b && b->left == 750 && b->top == 1190 && b->right == 855 && b->bottom == 1251);
    const xml::Element inset = readXml(R"(<Region x="5" y="0" u="20" v="0" uDef="max" vDef="max"/>)");
    b = placeRegion({100, 100, 300, 200}, &inset);
    CHECK(b && b->left == 105 && b->top == 100 && b->right == 280 && b->bottom == 200);
    const xml::Element own = readXml(R"(<Region x="118" y="48" xDef="max"/>)");
    const xml::Element base = readXml(R"(<Region x="7" u="80" v="60" xDef="min"/>)");
    b = placeRegion({630, 430, 970, 770}, &own, &base);
    CHECK(b && b->left == 852 && b->top == 478 && b->right == 932 && b->bottom == 538);
    const xml::Element pct = readXml(R"(<Region x="6" xDef="minPct"/>)");
    CHECK(!placeRegion(screen, &pct));
    const UiBox ten{0, 0, 10, 10};
    CHECK(ten.contains(0, 9.5f) && !ten.contains(10, 5));

    // Through the elements it's in, a container without a Region as big as its parent.
    const xml::Element file = readXml(R"(<StandardContainer name="Screen">
      <Properties><Region x="0" y="0" u="0" v="0" uDef="max" vDef="max"/></Properties>
      <Children>
        <StandardContainer name="Buttons"><Children>
          <StandardContainer name="B"><Properties><Region x="250" y="140" u="350" v="64" xDef="center" yDef="max"/></Properties>
            <Events><UI_SEND name="Close"/></Events>
            <Children><StandardButton name="Close" template="Wide"/></Children>
          </StandardContainer>
        </Children></StandardContainer>
      </Children>
      <Templates><Wide><StandardButton><Properties><Region u="350" v="70"/></Properties></StandardButton></Wide></Templates>
    </StandardContainer>)");
    b = layoutOf(file, "Close");
    CHECK(b && b->left == 1050 && b->top == 1060 && b->right == 1400 && b->bottom == 1130);
    CHECK(!layoutOf(file, "Nothing"));
    CHECK(findElement(file, "StandardContainer", "B") && !findElement(file, "StandardButton", "B"));
    CHECK(displayX(1590) == 1017 && displayY(1010) == 646 && displayX(892) == 570);
}

// The camera turned by the pointer: right and up by 0.2532 degrees a
// pixel; its direction, and one along a direction.
void testCamera(const std::filesystem::path &) {
    FreeCamera c;
    turnCamera(c, 339, -35);
    CHECK(near(c.yaw, 85.8348f) && near(c.pitch, 8.862f));
    turnCamera(c, 0, 1000);
    CHECK(c.pitch == -89);
    const std::array<float, 3> f = cameraForward({90, 0});
    CHECK(near(f[0], 1) && near(f[1], 0) && near(f[2], 0));
    const std::array<float, 3> g = cameraForward({0, 30});
    CHECK(near(g[0], 0) && near(g[1], 0.5f) && near(g[2], 0.8660254f));
    const FreeCamera along = cameraAlong({0, 1, 1});
    CHECK(near(along.yaw, 0) && near(along.pitch, 45));
    const FreeCamera behind = cameraAlong({-1, 0, -1});
    CHECK(near(behind.yaw, -135) && near(behind.pitch, 0));
    CHECK(cameraAlong({0, 0, 0}).yaw == 0);
}

// The crosshair: at 0.9 radians up and down a 768 high display, a unit
// across at 1000 ahead is 0.79493 pixels; within 16 of the middle, or
// the sphere's seen radius, the nearest the middle, a tie the later one's.
void testCrosshair(const std::filesystem::path &) {
    CrosshairView v;
    // 15 across is 11.92 pixels off; 30, 23.85.
    std::vector<Pickable> objects = {{1, {30, 0, 1000}, 1}, {2, {15, 0, 1000}, 1}};
    CHECK(pickUnderCrosshair(v, 16, objects) == 2);
    objects = {{1, {30, 0, 1000}, 1}};
    CHECK(pickUnderCrosshair(v, 16, objects) == 0);
    // Its sphere, 25 across, is seen 19.87 pixels: within sqrt(16^2 + 19.87^2) = 25.51.
    objects = {{1, {30, 0, 1000}, 25}};
    CHECK(pickUnderCrosshair(v, 16, objects) == 1);
    // Up is up: 15 above, 11.92 off, as across.
    objects = {{3, {0, 15, 1000}, 0}, {4, {0, -15, 1000}, 0}};
    CHECK(pickUnderCrosshair(v, 16, objects) == 4);
    // Behind the eye, never; turned to it, yes.
    objects = {{5, {0, 0, -1000}, 500}};
    CHECK(pickUnderCrosshair(v, 16, objects) == 0);
    v.camera.yaw = 180;
    CHECK(pickUnderCrosshair(v, 16, objects) == 5);
    // Turned right, what's to the right is ahead.
    v.camera = {90, 0};
    v.eye = {100, 0, 0};
    objects = {{6, {1100, 0, 15}, 0}, {7, {1100, 0, 40}, 0}};
    CHECK(pickUnderCrosshair(v, 16, objects) == 6);
}

// The target key: let go within 0.4 s, the default command; held to it,
// the menu, which letting go shuts.
void testTargetKey(const std::filesystem::path &) {
    TargetKey k(0.4f);
    CHECK(k.press() == TargetKey::Event::kNone && k.held());
    CHECK(k.step(0.3f) == TargetKey::Event::kNone);
    CHECK(k.release() == TargetKey::Event::kCommand && !k.held());
    CHECK(k.release() == TargetKey::Event::kNone);
    k.press();
    CHECK(k.step(0.3f) == TargetKey::Event::kNone && !k.menu());
    CHECK(k.step(0.1f) == TargetKey::Event::kMenu && k.menu());
    CHECK(k.step(1) == TargetKey::Event::kNone);
    CHECK(k.release() == TargetKey::Event::kMenuShut && !k.menu());
    // Pressed and let go before a cycle, a command.
    k.press();
    CHECK(k.release() == TargetKey::Event::kCommand);
}

// Where the commands send the player's craft: beside a craft, the two
// spheres apart; the warp key 80000 along the craft's forward.
void testOrderPoint(const std::filesystem::path &) {
    CHECK(warpKeyPoint({1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 2, 3}) == (std::array<float, 3>{1, 2, 80003}));
    CHECK(warpKeyPoint({0.8f, 0, -0.6f, 0, 1, 0, 0.6f, 0, 0.8f, 10, 20, 30}) ==
          (std::array<float, 3>{48010, 20, 64030}));
    const std::array<float, 3> b = besideTarget({0, 0, 100}, 10, {0, 0, 0}, 20);
    CHECK(b == (std::array<float, 3>{0, 0, 30}));
    CHECK(besideTarget({1, 2, 3}, 10, {1, 2, 3}, 20) == (std::array<float, 3>{1, 2, 3}));
}

// The context menu: its box once open, (630, 430) to (970, 770); Scan at
// (852, 478), 80 by 60, offered by its rules; a rule not known offers nothing.
void testMenu(const std::filesystem::path &) {
    ContextMenu menu;
    CHECK(menu.read(readXml(kMenu)));
    CHECK(menu.buttons().size() == 2);
    MenuTarget planet;
    planet.planet = true;
    planet.range = 2138;
    const MenuButton *b = menu.at(892, 508, planet);
    CHECK(b && b->name == "Scan" && b->command == "doUse" && b->type == "Scan");
    CHECK(b && b->box.left == 852 && b->box.top == 478 && b->box.right == 932 && b->box.bottom == 538);
    CHECK(!menu.at(851, 508, planet) && !menu.at(892, 540, planet));
    MenuTarget far = planet;
    far.range = 3001;
    CHECK(!menu.at(892, 508, far));
    MenuTarget own;
    own.playerTeam = own.friendly = own.craft = true;
    CHECK(!menu.offers("Scan", own));
    own.craft = false;
    CHECK(menu.offers("Scan", own));
    // Hail at (880, 570): its rule names what isn't known.
    CHECK(!menu.at(900, 600, planet) && !menu.offers("Hail", planet) && menu.offers("Other", planet));
}

// A made-up game: the ship at the middle, a planet ahead, the key map's
// target and warp keys, and the interface's files; the inputs as a trace
// gives them, a cycle after their pass, and the commands a cycle and two after.
void testDispatch(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeText(game / "odf" / "ships" / "ship.odf", "classLabel = \"Craft\"\r\n");
    writeText(game / "odf" / "other" / "rock.odf", "classLabel = \"planet\"\r\nradius = 1000\r\n");
    writeText(game / "input.map", "DoTarget {\r\n+ keyboard F\r\n}\r\nthrottle_warp {\r\n+ keyboard Q\r\n}\r\n");
    writeText(game / "ui" / "controls.xml", R"(<Modes><TargetingMode name="FreeTargeting">
      <Properties reticuleRadius="16"/></TargetingMode>
      <UIAnimation name="CommandTimer"><End time=".4"/></UIAnimation></Modes>)");
    writeText(game / "ui" / "hud" / "context_menu.xml", kMenu);
    writeText(game / "ui" / "scriptinterface.xml", R"(<UIMode name="ScriptInterfaceMode"><Children>
      <ObjectTracker name="Tracker1"/></Children></UIMode>)");
    const Map map =
        makeMap(3021, false, {{"ship.odf", 0x101, 1, "ship", {0, 0, 0}}, {"rock.odf", 0x102, 0, "rock", {0, 0, 2500}}});
    put(game / "sol" / "made.sol", map.out.data);
    GameFiles files;
    CHECK(!files.open(game));
    Game g;
    CHECK(!g.open(files, "made.sol"));
    const int32_t rock = int32_t(0x80000102);
    g.cycle(0.05f);
    // The camera starts along +z: the planet's under the crosshair.
    CHECK(g.crosshair() == rock);

    // Inputs not known give nothing.
    CHECK(!giveTracedInput(g, "jump") && !giveTracedInput(g, "key nosuchkey down") && !giveTracedInput(g, "move 1;2") &&
          !giveTracedInput(g, "button sideways"));
    // A tap of F: the default command, dispatched the next cycle, carried out the one after.
    CHECK(giveTracedInput(g, "key f down") && giveTracedInput(g, "key f up"));
    g.cycle(0.05f);
    g.cycle(0.05f);
    const GameObject *ship = g.player();
    CHECK(ship && ship->order.kind == CraftOrder::Kind::kNone);
    g.cycle(0.05f);
    // On a planet, to orbit it.
    CHECK(ship && ship->order.kind == CraftOrder::Kind::kObject && ship->order.type == CraftOrder::kOrbitOrder &&
          ship->order.target == rock);
    // The warp key orders it to warp to a point 80000 ahead of it as the
    // key is taken, the next cycle.
    CHECK(giveTracedInput(g, "key q down") && giveTracedInput(g, "key q up"));
    g.cycle(0.05f);
    CHECK(ship && ship->order.type == CraftOrder::kOrbitOrder);
    const std::array<float, 3> ahead = ship ? warpKeyPoint(ship->transform) : std::array<float, 3>{};
    g.cycle(0.05f);
    CHECK(ship && ship->order.kind == CraftOrder::Kind::kPoint && ship->order.type == CraftOrder::kWarpOrder &&
          ship->order.to == ahead);

    // The pointer turns the camera from where it was: 790 across is 505
    // pixels, the planet behind it.
    CHECK(giveTracedInput(g, "move 800,600") && giveTracedInput(g, "move 1590,600"));
    g.cycle(0.05f);
    CHECK(near(g.freeCamera().yaw, 505 * kTurnPerPixel) && g.crosshair() == 0);
    // Back on the planet, held: the menu at 0.4 s, which holds the camera
    // on it; Scan clicked, the use made two cycles after the button's let go.
    giveTracedInput(g, "move 800,600");
    g.cycle(0.05f);
    CHECK(g.crosshair() == rock);
    giveTracedInput(g, "key f down");
    for (int i = 0; i < 7; ++i)
        g.cycle(0.05f);
    CHECK(!g.menuOpen());
    g.cycle(0.05f);
    g.cycle(0.05f);
    CHECK(g.menuOpen());
    // The pointer moved with the menu open doesn't turn the camera.
    giveTracedInput(g, "move 892,508");
    giveTracedInput(g, "button down");
    g.cycle(0.05f);
    CHECK(g.menuOpen() && near(g.freeCamera().yaw, 0) && near(g.freeCamera().pitch, 0));
    giveTracedInput(g, "button up");
    giveTracedInput(g, "key f up");
    g.cycle(0.05f);
    const GameObject *planet = g.world().find(rock);
    CHECK(!g.menuOpen() && planet && !planet->uses[1].made);
    g.cycle(0.05f);
    CHECK(planet && !planet->uses[1].made);
    g.cycle(0.05f);
    CHECK(planet && planet->uses[1].made && ship && planet->uses[1].by == ship->id);
    // The menu shut by letting go gives no command.
    CHECK(ship && ship->order.type == CraftOrder::kWarpOrder);
}

// A trace's inputs, each with the count of passes before it: 0 for the
// shell's; and its planets' turning, by id.
void testTraceInputs(const std::filesystem::path &) {
    CHECK(traceSpinLine(int32_t(0x80028001), -0.25f) == "spin 0x80028001 -0.25");
    const InterfaceTrace spun = readTrace("spin 0x80028001 -0.25\nspin 0x80000005 0.0526363589\npass 1 0.05\n");
    CHECK(spun.spins.size() == 2 && spun.spins.at(int32_t(0x80028001)) == -0.25f);
    CHECK(spun.spins.size() == 2 && spun.spins.at(int32_t(0x80000005)) == 0.0526363589f);
    CHECK(traceInputLine("key f down") == "input key f down");
    const InterfaceTrace t = readTrace("input key esc down\npass 1 0.05\ninput move 892,508\ninput button down\n"
                                       "pass 2 0.05\npass 3 0.05\ninput key q up\n");
    CHECK(t.passes.size() == 3 && t.inputs.size() == 4);
    CHECK(t.inputs.size() == 4 && t.inputs[0].pass == 0 && t.inputs[0].what == "key esc down");
    CHECK(t.inputs.size() == 4 && t.inputs[1].pass == 1 && t.inputs[1].what == "move 892,508");
    CHECK(t.inputs.size() == 4 && t.inputs[2].pass == 1 && t.inputs[3].pass == 3 && t.inputs[3].what == "key q up");
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.commands", {
                                                                      {"the interface's boxes", testLayout},
                                                                      {"the free camera", testCamera},
                                                                      {"the crosshair", testCrosshair},
                                                                      {"the target key", testTargetKey},
                                                                      {"the commands' points", testOrderPoint},
                                                                      {"the context menu", testMenu},
                                                                      {"the commands given", testDispatch},
                                                                      {"a trace's inputs", testTraceInputs},
                                                                  });
