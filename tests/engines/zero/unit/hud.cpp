// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: what a battle's screens are given: the controls held,
// colours, names, the map, and how each soldier has done.

#include "engines/zero/interface/screens.h"
#include "engines/zero/swbf/battle_game.h"
#include "engines/zero/swbf/shell_state.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <map>
#include <optional>
#include <string>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::swbf;
using namespace reluva::zero::testing;

namespace {

PostSetup post(const std::string &name, float x, float z, int team) {
    PostSetup out{name, 0, 0, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, 0, z, 1}, {}};
    out.properties.emplace_back(hashName("Team"), std::to_string(team));
    out.properties.emplace_back(hashName("Label"), name);
    return out;
}

Battlefield makeField(const std::vector<PostSetup> &posts) {
    CollisionWorld world;
    world.finish();
    Battlefield out;
    out.take(std::move(world), {}, {}, posts);
    return out;
}

MissionSetup makeSetup() {
    MissionSetup setup;
    setup.teams[1].side = Side::kRepublic;
    setup.teams[2].side = Side::kCis;
    setup.teams[3].side = Side::kLocals;
    for (size_t team = 1; team <= 2; ++team) {
        setup.teams[team].classes = {{"man", 2}};
        setup.teams[team].units = 2;
        setup.teams[team].reinforcements = 20;
        setup.teams[team].relations.fill(Relation::kEnemy);
        setup.teams[team].relations[team] = Relation::kFriend;
    }
    setup.teams[1].relations[3] = Relation::kNeutral;
    return setup;
}

void testControls(const std::filesystem::path &) {
    using Action = HeldControls::Action;
    Profile profile;
    profile.keys[0][size_t(Action::kFire)] = {0x101, 0x21};
    profile.keys[0][size_t(Action::kJump)] = {0x39, kNoControl};
    HeldControls held;
    held.press(0x101);
    held.press(0x21);
    CHECK(held.holds(profile, Action::kFire) && held.pressed(profile, Action::kFire));
    CHECK(!held.holds(profile, Action::kJump));
    // Either key does it, until both are let go.
    held.release(0x101);
    CHECK(held.holds(profile, Action::kFire));
    held.release(0x21);
    CHECK(!held.holds(profile, Action::kFire) && held.pressed(profile, Action::kFire));
    held.forget();
    CHECK(!held.pressed(profile, Action::kFire));
    // One that's nothing isn't the empty place of another.
    held.press(kNoControl);
    CHECK(!held.holds(profile, Action::kJump));
    held.press(0x39);
    held.clear();
    CHECK(!held.holds(profile, Action::kJump) && !held.pressed(profile, Action::kJump));
    // In a flyer other keys count.
    profile.keys[size_t(HeldControls::Mode::kFlyer)][size_t(Action::kTurnLeft)] = {0x1e, kNoControl};
    profile.keys[0][size_t(Action::kLeft)] = {0x1e, kNoControl};
    profile.keys[size_t(HeldControls::Mode::kFlyer)][size_t(Action::kLeft)] = {};
    held.press(0x1e);
    CHECK(held.holds(profile, Action::kLeft) && !held.holds(profile, Action::kTurnLeft));
    held.setMode(HeldControls::Mode::kFlyer);
    CHECK(!held.holds(profile, Action::kLeft) && held.holds(profile, Action::kTurnLeft));
}

void testColors(const std::filesystem::path &) {
    const MissionSetup setup = makeSetup();
    const InterfaceColor green = colorOf(setup, 1, 1);
    const InterfaceColor red = colorOf(setup, 1, 2);
    CHECK(green[1] > green[0] && red[0] > red[1]);
    CHECK(colorOf(setup, 2, 2) == green && colorOf(setup, 2, 1) == red);
    CHECK(colorOf(setup, 1, 3) != green && colorOf(setup, 1, 3) != red);
}

void testNames(const std::filesystem::path &) {
    const std::map<std::string, std::u16string> texts = {
        {"entity.rep.inf_man", u"Trooper"},
        {"weapons.rep.weap.inf_rifle", u"Rifle"},
        {"common.sides.rep.name", u"Republic"},
        {"common.sides.rep.firstnames.01", u"Alpha"},
        {"common.sides.rep.firstnames.02", u"Beta"},
        {"common.sides.cis.lastnames.01", u"One"},
        {"level.naboo1.camp", u"Camp"},
        {"level.naboo1.locals", u"Gungans"},
        {"common.none", u"None"},
    };
    const FindText find = [&texts](const std::string &key) -> std::optional<std::u16string> {
        const auto found = texts.find(key);
        return found == texts.end() ? std::nullopt : std::optional(found->second);
    };
    const Catalog catalog;
    ClassBook book(catalog);
    const Battlefield field = makeField({post("camp", 0, 0, 1), post("other", 0, 9, 2)});
    const MissionSetup setup = makeSetup();
    Battle battle(book, field.world(), 1);
    const Conquest conquest(battle, field, setup, 0, 1);
    const BattleNames names(find, conquest, "naboo1");
    CHECK(names.unit("rep_inf_man") == u"Trooper" && names.unit("cis_inf_man") == u"cis_inf_man");
    CHECK(names.weapon("rep_weap_inf_rifle") == u"Rifle");
    CHECK(names.side(1) == u"Republic");
    MissionSetup withLocals = setup;
    withLocals.teams[2].side = Side::kLocals;
    const Conquest others(battle, field, withLocals, 0, 1);
    CHECK(BattleNames(find, others, "naboo1").side(2) == u"Gungans");
    CHECK(names.post(0) == u"Camp" && names.post(1) == u"None");
    for (size_t i = 0; i < conquest.characters().size(); ++i) {
        const std::u16string name = names.soldier(int(i));
        CHECK(name == names.soldier(int(i)));
        if (conquest.characters()[i].team == 1) {
            // A list of first names, then three digits.
            const std::u16string first = name.substr(0, name.find(u' '));
            CHECK((first == u"Alpha" || first == u"Beta") && name.size() == first.size() + 4);
        } else {
            // Two letters, then a list of last names.
            CHECK(name.size() == 6 && name.ends_with(u" One"));
        }
    }
}

void testMap(const std::filesystem::path &) {
    const Catalog catalog;
    ClassBook book(catalog);
    const Battlefield field = makeField({post("west", -100, 0, 1), post("east", 100, 0, 2)});
    const MissionSetup setup = makeSetup();
    Battle battle(book, field.world(), 1);
    const Conquest conquest(battle, field, setup, 0, 1);
    BattleMap map(catalog, battle, conquest, setup, 0);
    CHECK(map.postAt(400, 300, 800, 600) == -1); // nothing drawn yet
    map.draw({1, -1, -1, BattleMap::Size::kWhole});
    // The whole of it is 360 across, over the posts and 100 metres round them.
    CHECK(map.postAt(400, 300, 800, 600) == -1);
    const int left = map.postAt(310, 300, 800, 600);
    const int right = map.postAt(490, 300, 800, 600);
    CHECK(left >= 0 && right >= 0 && left != right);
    CHECK(map.postAt(490, 340, 800, 600) == -1);
}

void testStats(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir);
    ScriptHost host;
    InterfaceScreens screens(host);
    ShellState state(dir, dir);
    addBattleFunctions(host, state, screens);
    state.battle.rows = {{u"Ann", 1, false, 2, 5, 0},
                         {u"Bob", 1, true, 7, 1, 3},
                         {u"Cy", 2, false, 4, 4, 1},
                         {u"Di", 1, false, 7, 0, 0}};
    CHECK(!host.runText(R"(
        me = ScriptCB_GetTeamstats(0)
        best = teamstats_listbox_contentsL[1].labelustr
        count = getn(teamstats_listbox_contentsL)
        ScriptCB_GetTeamstats(1)
        other = teamstats_listbox_contentsR[1].val1str
        ScriptCB_SetTeamStatsSortMode(1)
        ScriptCB_GetTeamstats(0)
        died = teamstats_listbox_contentsL[1].val2str
        ScriptCB_QuitFromStats()
    )"));
    CHECK(host.problems().empty());
    // Those alike stay as they were: the player before the other with 7.
    CHECK(host.global("me").number == 0 && host.global("count").number == 3);
    CHECK(host.global("other").text == "4" && host.global("died").text == "5");
    CHECK(state.battle.statsDone && !state.battle.restarting);
}

// The lists of what one soldier did, and of who did the most.
void testAwards(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir);
    ScriptHost host;
    InterfaceScreens screens(host);
    ShellState state(dir, dir);
    addBattleFunctions(host, state, screens);
    state.battle.rows = {{.name = u"Ann", .team = 1, .longestStay = 75, .nemesis = {u"Di", 2}},
                         {.name = u"Bob",
                          .team = 1,
                          .player = true,
                          .kills = 3,
                          .vehicles = 2,
                          .longestLife = 125,
                          .unit = {u"CLONE\nPILOT", 61}},
                         {.name = u"Di", .team = 2, .vehicles = 2, .longestStay = 74}};
    CHECK(!host.runText(R"(
        starts = {}
        function ifs_awardstats_seticonstartside(at) tinsert(starts, at) end
        ScriptCB_GetPersonalStats(1, 1)
        count = getn(stats_listbox_contents)
        class = stats_listbox_contents[5].contentsustr
        life = stats_listbox_contents[8].contentsustr
        nobody = stats_listbox_contents[11].contentsustr
        ScriptCB_GetPersonalStats(1, 2)
        nemesis = stats_listbox_contents[11].contentsustr
        ScriptCB_GetAwardStats(2)
        awards = getn(stats_listbox_contents)
        tanks = stats_listbox_contents[3].contentsustr
        camper = stats_listbox_contents[5].contentsustr
        traitor = stats_listbox_contents[7].contentsustr
    )"));
    CHECK(host.problems().empty());
    CHECK(host.global("count").number == 12 && host.global("awards").number == 10);
    CHECK(host.global("class").wideText() == u"CLONE PILOT (1:01)" && host.global("life").wideText() == u"2:05");
    CHECK(host.global("nobody").wideText().empty() && host.global("nemesis").wideText() == u"Di (2)");
    // The first of those alike has it.
    CHECK(host.global("tanks").wideText() == u"Bob (2)" && host.global("camper").wideText() == u"Ann (1:15)");
    CHECK(host.global("traitor").wideText().empty());
    const std::vector<ScriptValue> starts = host.global("starts").items;
    CHECK(starts.size() == 2 && starts[0].number == 1 && starts[1].number == 3);
}

} // namespace

static const reluva::test::Suite kSuite("zero.unit.hud", {
                                                             {"controls", testControls},
                                                             {"colours", testColors},
                                                             {"names", testNames},
                                                             {"map", testMap},
                                                             {"stats", testStats},
                                                             {"awards", testAwards},
                                                         });
