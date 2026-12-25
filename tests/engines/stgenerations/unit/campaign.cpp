// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Generations' unit tests: the campaign: its script run, the options
// menu's panels and controls, key maps, and a campaign saved during a
// combat.

#include "tests/engines/stgenerations/support.h"
#include "tests/support/damage.h"
#include "tests/support/native_binding_contract.h"

#include "common/bytes.h"

#include "common/serializer.h"
#include "engines/stgenerations/game/campaign.h"
#include "engines/stgenerations/game/controls.h"
#include "engines/stgenerations/game/optionsmenu.h"
#include "engines/stgenerations/game/generations.h"
#include <fstream>

using namespace reluva;
using namespace reluva::stgenerations;

namespace {

// A made-up script in the shape of the game's.
const char *const kScript = "[Start]\r\n"
                            "Intro\r\n"
                            "Jump NewGame\r\n"
                            "\r\n"
                            "[NewGame]\r\n"
                            "Movie 1\r\n"
                            "SetFlag 3 TRUE\t\t\t;a comment\r\n"
                            "ShowStellar\r\n"
                            "Jump Planet\r\n"
                            "[Planet]\r\n"
                            "OnTransport PlanetPlay\r\n"
                            "Jump Missed\r\n"
                            "[PlanetPlay]\r\n"
                            "ActionGame 4 PlanetWon PlanetLost\r\n"
                            "[PlanetLost]\r\n"
                            "IfNotFlag 3 Jump Missed\r\n"
                            "IfFlag 3 IfActionGamePlayed 4 Movie 7\r\n"
                            "Destroy Planet\r\n"
                            "IfSunsDestroyed 1 Jump Fight\r\n"
                            "Jump Missed\r\n"
                            "[PlanetWon]\r\n"
                            "AutoSave\r\n"
                            "JumpRandom Missed Fight\r\n"
                            "[Fight]\r\n"
                            "OnTactical FightPlay\r\n"
                            "Jump Won\r\n"
                            "[FightPlay]\r\n"
                            "SpaceCombat 2 Won Missed\r\n"
                            "[Won]\r\n"
                            "Movie 15\r\n"
                            "EndGame\r\n"
                            "[Missed]\r\n"
                            "ScrollText 1\r\n"
                            "Options\r\n";

Campaign::Action::Type next(Campaign &c, int *number = nullptr) {
    Campaign::Action a = c.next();
    if (number)
        *number = a.number;
    return a.type;
}

} // namespace

static void campaignRunsTheScript() {
    typedef Campaign::Action A;
    Campaign c;
    CHECK(!c.load("[Other]\nIntro\n"));
    CHECK(c.load(kScript));
    c.start("Start");
    int n = 0;
    CHECK_EQUAL(next(c), A::kIntro);
    CHECK_EQUAL(next(c, &n), A::kMovie);
    CHECK_EQUAL(n, 1);
    CHECK_EQUAL(next(c, &n), A::kActionGame);
    CHECK_EQUAL(n, 4);
    // Nothing runs while the mission does.
    CHECK_EQUAL(next(c), A::kNone);
    CHECK(c.isRunning());

    // Losing: the flags and the conditions, then a destroyed sun.
    c.missionEnded(false);
    CHECK_EQUAL(next(c, &n), A::kMovie);
    CHECK_EQUAL(n, 7);
    // No fleet is ever engaged: the section goes on.
    CHECK_EQUAL(next(c, &n), A::kMovie);
    CHECK_EQUAL(n, 15);
    CHECK_EQUAL(next(c), A::kEndGame);
    CHECK(!c.isRunning());
    CHECK_EQUAL(next(c), A::kNone);

    // Winning, then the second random choice.
    c.setRandom([](int count) { return count - 1; });
    c.start("NewGame");
    CHECK_EQUAL(next(c), A::kMovie);
    CHECK_EQUAL(next(c), A::kActionGame);
    c.missionEnded(true);
    CHECK_EQUAL(next(c), A::kAutoSave);

    // A save made here carries on the same way.
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    c.sync(save);
    Campaign d;
    d.load(kScript);
    d.setRandom([](int count) { return count - 1; });
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    d.sync(load);
    CHECK(!load.err());
    CHECK_EQUAL(d.getSection(), std::string("planetwon"));
    CHECK_EQUAL(next(d, &n), A::kMovie);
    CHECK_EQUAL(n, 15);

    c.setRandom([](int) { return 0; });
    CHECK_EQUAL(next(c, &n), A::kScrollText);
    CHECK_EQUAL(n, 1);
    CHECK_EQUAL(next(c), A::kOptions);
    CHECK(!c.isRunning());
}

static void optionsMenuPanels() {
    typedef OptionsMenu M;
    ResourceManager resources;
    M menu(resources); // no pictures: the logic works without them
    std::vector<int> sounds;
    menu.setSoundCallback([&](int id) { sounds.push_back(id); });
    GameSettings settings;
    menu.open(settings, false, false, true);
    CHECK_EQUAL(sounds.back(), 1000);
    auto click = [&](int x, int y) {
        menu.mouseDown(x, y);
        menu.mouseUp(x, y);
    };

    // Nothing to return to, nothing to save.
    click(400, 400);
    click(150, 70);
    CHECK_EQUAL(menu.getPanel(), M::kPanelMain);
    CHECK_EQUAL(menu.takeResult(), M::kNone);

    // Settings: the difficulty steps round; Accept keeps it.
    click(150, 160);
    CHECK_EQUAL(menu.getPanel(), M::kPanelSettings);
    click(227 + 190, 29 + 195);
    click(227 + 110 + 212, 29 + 130); // past the slider's end: no change
    click(227 + 106 + 70, 29 + 130);  // a third of the way along
    click(400, 400);
    CHECK_EQUAL(menu.getPanel(), M::kPanelMain);
    CHECK(menu.takeSettingsChanged());
    CHECK_EQUAL(menu.getSettings().difficulty, 2);
    CHECK_EQUAL(menu.getSettings().effectsVolume, 9);

    // Load: an empty slot can't be picked.
    std::vector<M::Slot> slots(M::kAutoSaveSlot + 1);
    slots[1] = {true, "Before the door", "10/22 14:05"};
    menu.setSlots(slots);
    click(150, 40);
    click(300, 29 + 33 + 10);
    CHECK_EQUAL(sounds.back(), 1002);
    click(300, 29 + 33 + 30 + 10);
    click(400, 400);
    CHECK_EQUAL(menu.takeResult(), M::kLoad);
    CHECK_EQUAL(menu.getSlot(), 1);

    // Quit asks first; Cancel goes back.
    click(150, 130);
    CHECK_EQUAL(menu.getPanel(), M::kPanelQuit);
    menu.keyDown(KeyState(key::kEscape));
    CHECK_EQUAL(sounds.back(), 2000);
    CHECK_EQUAL(menu.takeResult(), M::kNone);
    click(150, 100);
    menu.keyDown(KeyState(key::kReturn));
    CHECK_EQUAL(menu.takeResult(), M::kNewGame);

    // In a game: Return, and Save with a name typed in.
    menu.open(settings, true, true, false);
    click(150, 70);
    click(300, 29 + 33 + 10);
    menu.keyDown(KeyState('a', 'a'));
    menu.keyDown(KeyState('b', 'b'));
    menu.keyDown(KeyState(key::kBackspace));
    click(400, 400);
    CHECK_EQUAL(menu.takeResult(), M::kSave);
    CHECK_EQUAL(menu.getSlot(), 0);
    CHECK_EQUAL(menu.getSaveName(), std::string("a"));
    click(400, 400);
    CHECK_EQUAL(menu.takeResult(), M::kReturn);
}

// The Controls screen's actions as the launcher's, play's maps, and the
// two kept in step over the game's settings file.
static void controls(const std::filesystem::path &tmp) {
    using Tokens = std::vector<std::string>;
    const auto actions = controlActions();
    CHECK_EQUAL(actions.size(), size_t(KeyMap::kAwayActions + KeyMap::kStarshipActions));
    auto defaultsOf = [&](const std::string &context, const std::string &id) {
        for (const auto &action : actions)
            if (action.context == context && action.id == id)
                return action.defaultBindings;
        return Tokens{"missing"};
    };
    // The game's defaults the launcher can name, in virtual-key order; keypad keys aren't.
    CHECK(defaultsOf("away", "forward") == Tokens({"key:UpArrow"}));
    CHECK(defaultsOf("away", "attack") == Tokens({"mouse:left", "key:Insert"}));
    CHECK(defaultsOf("away", "crouch") == Tokens({"key:LeftCtrl", "key:RightCtrl"}));
    CHECK(defaultsOf("away", "slide_left").empty());
    CHECK(defaultsOf("starship", "dive") == Tokens({"key:UpArrow"}));
    CHECK(defaultsOf("starship", "helm_full_stop") == Tokens({"key:4"}));
    CHECK_EQUAL(tokenVirtualKey("key:RightShift"), 0x10);
    CHECK_EQUAL(tokenVirtualKey("pad:GamepadFaceDown"), -1);

    // Play's map: an overridden action takes its new keys, keypad ones dropped.
    const std::map<std::string, std::string> overrides{{"binding.away.forward", "key:W;pad:GamepadDpadUp"},
                                                       {"binding.away.run", ""},
                                                       {"binding.starship.dive", "key:S"}};
    const KeyMap away = playKeyMap(KeyMap::awayDefaults(), "away", overrides);
    CHECK_EQUAL(away.get('W'), (int)KeyMap::kAwayForward);
    CHECK_EQUAL(away.get(0x26), (int)KeyMap::kNone);
    CHECK_EQUAL(away.get(0x10), (int)KeyMap::kNone);
    CHECK_EQUAL(away.get(0x2D), (int)KeyMap::kAwayAttack);
    CHECK_EQUAL(away.get('S'), (int)KeyMap::kNone); // the starship's override isn't the away map's
    const KeyMap ship = playKeyMap(KeyMap::starshipDefaults(), "starship", overrides);
    CHECK_EQUAL(ship.get('S'), (int)KeyMap::kShipDive);
    CHECK_EQUAL(ship.get(0x68), (int)KeyMap::kNone);

    // The sync adapter, over a settings file with another setting in it.
    const auto folder = tmp / "controls";
    std::filesystem::create_directories(folder);
    KeyMapBindingAdapter missing(folder);
    const auto initial = missing.readBindings();
    CHECK(initial.at("binding.away.forward") == Tokens({"key:UpArrow"}));
    std::ofstream(folder / "settings.ini") << "difficulty=2\n";
    KeyMapBindingAdapter native(folder);
    const auto before = native.readBindings();
    CHECK(before == initial);
    const std::string forward = "binding.away.forward";
    const std::string jump = "binding.away.jump";
    const std::string look = "binding.away.mouse_look";
    CHECK(!native.applyBindings(before, {{jump, {"key:UpArrow"}}}));                 // forward's
    CHECK(!native.applyBindings(before, {{look, {"key:M"}}}));                       // buttons only
    CHECK(!native.applyBindings(before, {{forward, {"key:LeftShift"}}}));            // half of Shift
    CHECK(!native.applyBindings(before, {{forward, {"pad:GamepadDpadUp"}}}));        // no key for it
    CHECK(!native.applyBindings(before, {{forward, {"key:W"}}, {jump, {"key:W"}}})); // twice
    CHECK(native.applyBindings(before, {{forward, {"key:W"}}, {jump, {"key:UpArrow"}}, {look, {"mouse:middle"}}}) ==
          false);
    CHECK(native.applyBindings(before, {{forward, {"key:W"}}, {jump, {"key:UpArrow"}}, {look, {"mouse:left"}}}) ==
          false); // the left button is Attack's
    CHECK(native.applyBindings(before, {{forward, {"key:W"}}, {jump, {"key:UpArrow"}}}));
    const auto after = native.readBindings();
    CHECK(after.at(forward) == Tokens({"key:W"}) && after.at(jump) == Tokens({"key:UpArrow"}));
    KeyMapBindingAdapter reread(folder);
    CHECK(reread.readBindings() == after);
    std::ifstream in(folder / "settings.ini");
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(text.find("difficulty=2\n") != std::string::npos);
    KeyMap written;
    const auto at = text.find("away_keys=");
    CHECK(at != std::string::npos && written.fromString(text.substr(at + 10, text.find('\n', at) - at - 10)));
    CHECK_EQUAL(written.get(0x6F), (int)KeyMap::kAwaySlideLeft); // Num / kept
    // The same keys come back in the launcher's order.
    reread.preferOrder({{"binding.away.attack", {"key:Insert", "mouse:left"}}});
    CHECK(reread.readBindings().at("binding.away.attack") == Tokens({"key:Insert", "mouse:left"}));
    // Changed behind its back, or unreadable: nothing is written.
    std::ofstream(folder / "settings.ini", std::ios::app) << "subtitles=1\n";
    CHECK(!native.storageUnchanged());
    CHECK(!native.applyBindings(after, {{forward, {"key:E"}}}));
    std::ofstream(folder / "settings.ini") << "away_keys=bad\n";
    KeyMapBindingAdapter unreadable(folder);
    CHECK(unreadable.readBindings().empty());
}

// The checks every native adapter passes, over a settings file of the test's own.
static void controlsContract(const std::filesystem::path &tmp) {
    const auto folder = tmp / "controls-contract";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "settings.ini") << "difficulty=2\n";
    test::NativeBindingFixture f;
    f.name = "stgenerations";
    f.actions = controlActions();
    f.open = [folder] { return std::make_unique<KeyMapBindingAdapter>(folder); };
    f.stored = [folder] {
        std::ifstream in(folder / "settings.ini", std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    };
    f.action = "binding.away.forward";
    f.setBehind = [folder, action = f.action](const std::vector<std::string> &keys) {
        KeyMapBindingAdapter menu(folder);
        CHECK(menu.applyBindings(menu.readBindings(), {{action, keys}}));
    };
    f.freeKeys = {"key:W"};
    f.otherFreeKeys = {"key:K", "key:J"};
    f.takenKeys = {"key:Insert"}; // Attack's
    test::checkNativeAdapter(f);
    test::checkNativeSynchronization(tmp, f);
}

static void keyMaps() {
    KeyMap away = KeyMap::awayDefaults();
    CHECK_EQUAL(away.get(0x26), (int)KeyMap::kAwayForward);
    CHECK_EQUAL(away.get(0x02), (int)KeyMap::kAwayMouseLook);
    CHECK_EQUAL(away.get('W'), (int)KeyMap::kNone);
    // Two keys: the panel shows the higher one first.
    int first;
    int second;
    away.findKeys(KeyMap::kAwayAttack, first, second);
    CHECK_EQUAL(first, 0x2D);
    CHECK_EQUAL(second, 0x01);
    away.findKeys(KeyMap::kAwayRun, first, second);
    CHECK_EQUAL(first, 0x10);
    CHECK_EQUAL(second, -1);
    KeyMap ship = KeyMap::starshipDefaults();
    CHECK_EQUAL(ship.get(0x65), KeyMap::kShipHelm + 3);
    CHECK_EQUAL(ship.get('7'), KeyMap::kShipHelm + 6);

    // Through the configuration and back.
    KeyMap read;
    CHECK(read.fromString(away.toString()));
    CHECK(read == away);
    CHECK(!read.fromString("26:1,zz"));
    CHECK(read == away);
    CHECK(read.fromString(""));
    CHECK_EQUAL(read.get(0x26), (int)KeyMap::kNone);

    CHECK_EQUAL(KeyMap::virtualKey('w'), 'W');
    CHECK_EQUAL(KeyMap::virtualKey(reluva::key::kKpPlus), 0x6B);
    CHECK_EQUAL(KeyMap::virtualKey(reluva::key::kRCtrl), 0x11);
    CHECK_EQUAL(KeyMap::keyName('W'), std::string("W"));
    CHECK_EQUAL(KeyMap::keyName(0x64), std::string("num 4"));
    CHECK_EQUAL(KeyMap::keyName(0x7A), std::string("F11"));
    CHECK_EQUAL(KeyMap::keyName(0x02), std::string("mb 2"));
    CHECK_EQUAL(KeyMap::keyName(0x1B), std::string("?!?"));
}

static void optionsMenuControls() {
    typedef OptionsMenu M;
    ResourceManager resources;
    M menu(resources);
    GameSettings settings;
    menu.open(settings, false, false, true);
    auto click = [&](int x, int y) {
        menu.mouseDown(x, y);
        menu.mouseUp(x, y);
    };
    // The middle of a key cell: two to an action, down two columns.
    auto cell = [&](int action, int which) {
        int x = 227 + (action < 10 ? 84 : 252) + 34 * which + 16;
        int y = 29 + 37 + 30 * (action % 10) + 13;
        click(x, y);
    };
    auto press = [&](uint32_t key) { menu.keyDown(KeyState(key)); };
    click(150, 195);
    CHECK_EQUAL(menu.getPanel(), M::kPanelControls);

    // W for Forward in place of Up.
    cell(1, 0);
    press('w');
    // Then W for Jump: it leaves Forward.
    cell(7, 1);
    press((reluva::key::kF1 + 4)); // not the function keys
    press('w');
    // Mouse Look takes only the left and right buttons; Escape gives up.
    cell(13, 0);
    press('k');
    menu.mouseDown(10, 10, 4);
    press(reluva::key::kEscape);
    CHECK_EQUAL(menu.getPanel(), M::kPanelControls);
    click(400, 400);
    CHECK(menu.takeSettingsChanged());
    const KeyMap &keys = menu.getSettings().awayKeys;
    CHECK_EQUAL(keys.get('W'), (int)KeyMap::kAwayJump);
    CHECK_EQUAL(keys.get(0x26), (int)KeyMap::kNone);
    CHECK_EQUAL(keys.get(0x0D), (int)KeyMap::kAwayJump);
    CHECK_EQUAL(keys.get('K'), (int)KeyMap::kNone);
    CHECK_EQUAL(keys.get(0x02), (int)KeyMap::kAwayMouseLook);

    // The starship page; Cancel keeps the old keys.
    click(150, 195);
    click(227 + 200, 29 + 10);
    cell(0, 0);
    press('f');
    menu.keyDown(KeyState(reluva::key::kEscape));
    CHECK_EQUAL(menu.getPanel(), M::kPanelMain);
    CHECK(!menu.takeSettingsChanged());
    CHECK_EQUAL(menu.getSettings().starshipKeys.get('F'), (int)KeyMap::kNone);
    click(150, 195);
    click(227 + 200, 29 + 10);
    cell(0, 1);
    menu.mouseDown(10, 10, 2);
    click(400, 400);
    CHECK_EQUAL(menu.getSettings().starshipKeys.get(0x02), (int)KeyMap::kShipPhasers);
    CHECK_EQUAL(menu.getSettings().starshipKeys.get(0x10), (int)KeyMap::kShipPhasers); // the other cell keeps Shift
}

namespace {

// A bridge that is never shown: the script runs straight on.
struct HiddenBridge : CampaignWorld {
    void bridgeCommand(const std::string &, const std::vector<std::string> &) override {}
    bool isBridgeShown() const override { return false; }
    bool isEnterpriseAt(const std::string &) const override { return false; }
    bool getObjectFlag(const std::string &, int) const override { return false; }
    double getStardate() const override { return 0; }
    bool isAudioQueueEmpty() const override { return true; }
    bool isWarping() const override { return false; }
    bool isZooming() const override { return false; }
    bool isEnterpriseIdle() const override { return true; }
};

} // namespace

static void campaignSavedInACombatStartsItAgain() {
    typedef Campaign::Action A;
    HiddenBridge bridge;
    Campaign c;
    c.load("[Start]\nMovie 1\nSpaceCombat 5 Won Lost\n[Won]\nMovie 2\n[Lost]\nMovie 3\n");
    c.setWorld(&bridge);
    c.start("Start");
    int n = 0;
    CHECK_EQUAL(next(c), A::kMovie);
    CHECK_EQUAL(next(c, &n), A::kSpaceCombat);
    CHECK_EQUAL(n, 5);
    CHECK_EQUAL(c.getCombat(), 5);

    // Saved during the fight: loading starts the fight again, not the section.
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    c.sync(save);
    Campaign d;
    d.load("[Start]\nMovie 1\nSpaceCombat 5 Won Lost\n[Won]\nMovie 2\n[Lost]\nMovie 3\n");
    d.setWorld(&bridge);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    d.sync(load);
    CHECK(!load.err());
    d.restartSection();
    CHECK_EQUAL(next(d, &n), A::kSpaceCombat);
    CHECK_EQUAL(n, 5);
    CHECK_EQUAL(next(d), A::kNone);
    d.combatEnded(Campaign::kCombatWon);
    CHECK_EQUAL(next(d, &n), A::kMovie);
    CHECK_EQUAL(n, 2);
}

static void campaignRefusesDamagedSaves() {
    const char *const script = "[Start]\nCall Fight\nMovie 2\n[Fight]\nSpaceCombat 5 Won Start\n[Won]\nReturn\n";
    Campaign c;
    HiddenBridge bridge;
    c.load(script);
    c.setWorld(&bridge);
    c.start("Start");
    CHECK_EQUAL(next(c), Campaign::Action::kSpaceCombat);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    c.sync(save);
    const std::vector<uint8_t> sound = out.data();
    // Plays what loads to its end.
    auto plays = [&](const std::vector<uint8_t> &bytes) {
        Campaign d;
        d.load(script);
        d.setWorld(&bridge);
        MemoryReadStream in(bytes);
        Serializer load(&in, nullptr);
        d.sync(load);
        if (load.err())
            return false;
        d.restartSection();
        for (int i = 0; i < 20 && d.isRunning(); i++) {
            if (d.next().type == Campaign::Action::kSpaceCombat)
                d.combatEnded(Campaign::kCombatWon);
        }
        return true;
    };
    auto with = [&](size_t at, uint32_t value) {
        std::vector<uint8_t> bytes = sound;
        writeLE32(&bytes[at], value);
        return bytes;
    };
    CHECK(plays(sound));
    // The line it's on, after its section's name; one past the last is its end.
    const size_t line = 4 + 5;
    CHECK_EQUAL(readLE32(&sound[line]), (uint32_t)1);
    CHECK(!plays(with(line, 2)));
    // The fight, after the mission: its number is counted from 100 once it's over.
    const size_t combat = line + 4 + 1 + 4;
    CHECK_EQUAL(readLE32(&sound[combat]), (uint32_t)5);
    CHECK(!plays(with(combat, INT32_MAX)));
    // The line to return to, before the clue, two names that are empty and
    // the wait's stardate.
    const size_t back = sound.size() - 8 - 4 - 4 - 1 - 4;
    CHECK_EQUAL(readLE32(&sound[back]), (uint32_t)0);
    for (uint32_t bad : {3u, 0x7FFFFFFFu, 0xFFFFFFFFu})
        CHECK(!plays(with(back, bad)));
    // A stardate that isn't a number never comes.
    CHECK(!plays(with(sound.size() - 4, 0x7FF80000)));

    for (size_t at = 0; at + 4 <= sound.size(); at++) {
        for (uint32_t bad : {0u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu})
            plays(with(at, bad));
    }
    reluva::test::eachDamaged(sound, 500, plays);
    CHECK(plays(sound));
}

static void resumeDiscovery(const std::filesystem::path &tmp) {
    CHECK(Generations::localSaves(tmp).empty());
    CHECK(Generations::resumeSlot("stg.s00") == 0);
    CHECK(Generations::resumeSlot("stg.s09") == OptionsMenu::kAutoSaveSlot);
    CHECK(Generations::resumeSlot("../stg.s00") == -1);
    CHECK(Generations::resumeSlot("stg.s10") == -1);
    auto fixture = [&](int slot, uint32_t version, bool campaign) {
        std::ofstream out(tmp / Generations::getSaveFileName(slot), std::ios::binary);
        out.write("STGS", 4);
        auto number = [&](uint32_t n, unsigned bytes) {
            for (unsigned i = 0; i < bytes; ++i)
                out.put(char(n >> (8 * i)));
        };
        number(version, 4);
        number(4, 2);
        out.write("Test", 4);
        number(0, 2);
        number(0, 4);
        number(0, 4);
        out.put(campaign ? 1 : 0);
        out.put(0);
    };
    fixture(0, kSaveVersion, true);
    fixture(1, kSaveVersion + 1, true);
    fixture(2, kSaveVersion, false);
    fixture(3, kFirstBridgeSaveVersion - 1, true);
    fixture(9, kSaveVersion, true);
    std::ofstream(tmp / "stg.s04") << "STGS";
    const auto saves = Generations::localSaves(tmp);
    CHECK(saves.size() == 2);
    for (const auto &save : saves)
        CHECK((save.id == "stg.s00" || save.id == "stg.s09") && save.label == "Test");
}

static const reluva::test::Suite
    kSuite("stgenerations.unit.campaign",
           {
               {"campaign runs the script", [](const std::filesystem::path &) { campaignRunsTheScript(); }},
               {"resume discovery", resumeDiscovery},
               {"options menu panels", [](const std::filesystem::path &) { optionsMenuPanels(); }},
               {"key maps", [](const std::filesystem::path &) { keyMaps(); }},
               {"control actions and their sync", controls},
               {"control sync contract", controlsContract},
               {"options menu controls", [](const std::filesystem::path &) { optionsMenuControls(); }},
               {"campaign saved in a combat starts it again",
                [](const std::filesystem::path &) { campaignSavedInACombatStartsItAgain(); }},
               {"campaign refuses damaged saves", [](const std::filesystem::path &) { campaignRefusesDamagedSaves(); }},
           });
