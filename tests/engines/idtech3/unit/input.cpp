// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// id Tech 3 unit tests: input and settings: the joystick, key bindings,
// video settings.

#include "common/fs.h"
#include "engines/idtech3/client/bindings.h"
#include "engines/idtech3/client/console_drawer.h"
#include "engines/idtech3/client/console_state.h"
#include "engines/idtech3/render/world_effects.h"
#include "engines/idtech3/client/joystick_input.h"
#include "engines/idtech3/client/player_input.h"
#include "engines/idtech3/jk2/console_commands.h"
#include "engines/idtech3/jk2/game_info.h"
#include "engines/idtech3/jk2/immersion_forces.h"
#include "engines/idtech3/raven/feel_forces.h"
#include "common/headless_system.h"
#include "engines/idtech3/botlib/aas.h"
#include "engines/idtech3/botlib/bot_library.h"
#include "engines/idtech3/botlib/bot_script.h"
#include "engines/idtech3/botlib/character.h"
#include "engines/idtech3/formats/bsp.h"
#include "engines/idtech3/collision.h"
#include "engines/idtech3/cvars.h"
#include "engines/idtech3/eliteforce/cgame_host.h"
#include "engines/idtech3/eliteforce/game_host.h"
#include "engines/idtech3/eliteforce/game_info.h"
#include "engines/idtech3/eliteforce/net_client.h"
#include "engines/idtech3/raven/random.h"
#include "engines/idtech3/raven/savegame.h"
#include "engines/idtech3/server/server_world.h"
#include "engines/idtech3/eliteforce/net_fields.h"
#include "engines/idtech3/eliteforce/net_server.h"
#include "engines/idtech3/eliteforce/sp_game_host.h"
#include "engines/idtech3/eliteforce/ui_host.h"
#include "engines/idtech3/formats/entities.h"
#include "engines/idtech3/filesystem.h"
#include "engines/idtech3/info_string.h"
#include "tests/support/native_binding_contract.h"
#include "engines/idtech3/games.h"
#include "engines/idtech3/jk2/patched_keys.h"
#include "engines/idtech3/formats/lexer.h"
#include "engines/idtech3/formats/marks.h"
#include "engines/idtech3/render/light_grid.h"
#include "engines/idtech3/formats/md3.h"
#include "engines/idtech3/render/model_cache.h"
#include "engines/idtech3/wire/message.h"
#include "engines/idtech3/wire/netchan.h"
#include "engines/idtech3/render/patch.h"
#include "engines/idtech3/formats/player_animation.h"
#include "engines/idtech3/pure.h"
#include "engines/idtech3/vm/qvm.h"
#include "engines/idtech3/client/server_browser.h"
#include "backends/networking/sockets/socket_net.h"
#include "engines/idtech3/formats/shader.h"
#include "engines/idtech3/raven/ambient_sets.h"
#include "engines/idtech3/audio/sound_system.h"
#include "engines/idtech3/audio/sounds.h"
#include "engines/idtech3/client/page.h"
#include "audio/wav.h"
#include "common/md4.h"
#include "common/zip.h"
#include "engines/registry.h"
#include "tests/engines/idtech3/data/qvm/fake_cgame_qvm.h"
#include "tests/engines/idtech3/data/qvm/fake_game_qvm.h"
#include "tests/engines/idtech3/data/qvm/fake_ui_qvm.h"
#include "tests/engines/idtech3/data/qvm/test_vm_qvm.h"
#include "engines/idtech3/vm/vm_services.h"
#include "tests/engines/idtech3/fixtures.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <memory>
#include <thread>
#include <tuple>
#include <chrono>
#include <set>
#include <string>

using namespace reluva;
using namespace reluva::idtech3;
namespace q3 = reluva::idtech3;
using namespace reluva::idtech3::fixtures;

static void testNativeConfigFile(const std::filesystem::path &dir) {
    const auto path = dir / "reluva.cfg";
    bool exists = false;
    std::string bytes;
    auto read = [&] {
        std::ifstream in(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    auto external = [&](const std::string &text) {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << text;
    };
    external("external");
    CHECK(!saveConfigFile(path, "first", exists, bytes));
    CHECK(read() == "external" && !exists && bytes.empty());
    std::filesystem::remove(path);
    CHECK(saveConfigFile(path, "first", exists, bytes));
    CHECK(exists && bytes == "first" && read() == "first");
    CHECK(saveConfigFile(path, "second", exists, bytes));
    CHECK(bytes == "second" && read() == "second");
    external("changed");
    CHECK(!saveConfigFile(path, "third", exists, bytes));
    CHECK(bytes == "second" && read() == "changed");
    std::filesystem::remove(path);
    CHECK(!saveConfigFile(path, "third", exists, bytes));
    CHECK(!std::filesystem::exists(path) && exists && bytes == "second");
    std::filesystem::create_directory(path);
    CHECK(!saveConfigFile(path, "third", exists, bytes));
    CHECK(std::filesystem::is_directory(path));
}

static void testNativeBindingAdapter() {
    KeyBindings keys;
    keys.set('w', "+forward");
    keys.set(q3key::kUp, "+forward");
    keys.set('x', "say hello");
    keys.set('c', "+movedown; echo crouch");
    keys.set(q3key::kShift, "+speed");
    keys.set(185, "+attack");
    keys.set(',', "+moveleft");
    NativeKeyBindingAdapter adapter(keys);
    const auto before = adapter.readBindings();
    const std::string forward = "binding.gameplay.forward";
    const std::string speed = "binding.gameplay.speed";
    // The launcher's names, in key-number order.
    CHECK(before.at(forward) == std::vector<std::string>({"key:W", "key:UpArrow"}));
    CHECK(before.at("binding.gameplay.moveleft") == std::vector<std::string>({"key:Comma"}));
    CHECK(before.at(speed) == std::vector<std::string>({"key:LeftShift", "key:RightShift"}));
    // A compound binding leaves its action out; JOY1 stays the game's, unlisted.
    CHECK(!before.count("binding.gameplay.movedown"));
    CHECK(before.at("binding.gameplay.attack").empty());
    // The same keys come back in the launcher's order.
    adapter.preferOrder({{forward, {"key:UpArrow", "key:W"}}});
    const auto ordered = adapter.readBindings();
    CHECK(ordered.at(forward) == std::vector<std::string>({"key:UpArrow", "key:W"}));
    CHECK(!adapter.applyBindings(before, {{forward, {"key:S"}}}));  // a stale snapshot
    CHECK(!adapter.applyBindings(ordered, {{forward, {"key:X"}}})); // taken by another command
    CHECK(!adapter.applyBindings(ordered, {{forward, {"pad:GamepadFaceDown"}}}));
    CHECK(!adapter.applyBindings(ordered, {{forward, {"key:w"}}}));       // not a launcher name
    CHECK(!adapter.applyBindings(ordered, {{speed, {"key:LeftShift"}}})); // half the game's Shift
    CHECK(!adapter.applyBindings(ordered, {{forward, {"key:S"}}, {speed, {"key:S"}}}));
    CHECK(keys.get('w') == "+forward" && keys.get('x') == "say hello");
    CHECK(adapter.applyBindings(ordered, {{forward, {"key:S", "key:DownArrow"}}}));
    CHECK(keys.get('w').empty() && keys.get(q3key::kUp).empty() && keys.get('s') == "+forward" &&
          keys.get(q3key::kDown) == "+forward");
    // Keys move between actions in one change.
    auto now = adapter.readBindings();
    CHECK(adapter.applyBindings(now, {{forward, {"key:LeftShift", "key:RightShift"}}, {speed, {"key:S"}}}));
    CHECK(keys.get(q3key::kShift) == "+forward" && keys.get('s') == "+speed" && keys.get(q3key::kDown).empty());
    now = adapter.readBindings();
    CHECK(adapter.applyBindings(now, {{forward, {}}}));
    CHECK(keys.get(q3key::kShift).empty() && adapter.readBindings().at(forward).empty());
    CHECK(keys.get('c') == "+movedown; echo crouch" && keys.get(185) == "+attack");
    input::BindingSettings settings = {{forward, ""}, {"binding.gameplay.attack", "pad:GamepadFaceDown"}};
    useAcknowledgedNativeBindings(settings, {{forward, {}}}, adapter.readBindings());
    CHECK(!settings.count(forward) && settings.count("binding.gameplay.attack"));
    // A command with its argument: only that one's keys, and moved whole.
    KeyBindings weapons;
    weapons.set('1', "weapon 1");
    weapons.set('2', "Weapon  2");
    weapons.set(q3key::kWheelUp, "weapprev");
    NativeKeyBindingAdapter native(weapons);
    const auto read = native.readBindings();
    CHECK(read.at("binding.gameplay.weapon1") == std::vector<std::string>({"key:1"}));
    CHECK(read.at("binding.gameplay.weapon2") == std::vector<std::string>({"key:2"}));
    CHECK(read.at("binding.gameplay.weapprev") == std::vector<std::string>({"wheel:up"}));
    CHECK(native.applyBindings(read, {{"binding.gameplay.weapon1", {"key:F"}}}));
    CHECK(weapons.get('1').empty() && weapons.get('f') == "weapon 1" && weapons.get('2') == "Weapon  2");
}

// The checks every native adapter passes, over a key table in memory as
// the session's (saved with the game's config, which it checks itself).
static void testNativeBindingContract(const std::filesystem::path &tmp) {
    class Adapter : public NativeKeyBindingAdapter {
    public:
        explicit Adapter(std::shared_ptr<KeyBindings> keys) : NativeKeyBindingAdapter(*keys), _keys(std::move(keys)) {}

    private:
        std::shared_ptr<KeyBindings> _keys;
    };
    auto keys = std::make_shared<KeyBindings>();
    keys->set('w', "+forward");
    keys->set(q3key::kUp, "+forward");
    keys->set(q3key::kCtrl, "+attack");
    keys->set(q3key::kSpace, "+moveup");
    keys->set('x', "say hello");
    test::NativeBindingFixture f;
    f.name = "idtech3";
    f.actions = PlayerInput::inputActions();
    f.open = [keys] { return std::make_unique<Adapter>(keys); };
    f.stored = [keys] { return keys->write(); };
    f.action = "binding.gameplay.forward";
    f.setBehind = [keys, action = f.action](const std::vector<std::string> &tokens) {
        Adapter menu(keys);
        CHECK(menu.applyBindings(menu.readBindings(), {{action, tokens}}));
    };
    f.freeKeys = {"key:K"};
    f.otherFreeKeys = {"key:J", "key:LeftAlt", "key:RightAlt"};
    f.takenKeys = {"key:X"};
    test::checkNativeAdapter(f);
    test::checkNativeSynchronization(tmp, f);
}

static void testJoystick() {
    // As the original engines read the joystick (docs/engines/idtech3/games/stvef/systems/input.md).
    CvarStore cvars;
    JoystickInput::registerCvars(cvars);
    JoystickInput joy;
    auto event = [&](EventType type, int a = 0, int value = 0) {
        Event ev;
        ev.type = type;
        ev.joyButton = ev.joyAxis = a;
        ev.joyValue = value;
        ev.joyHat = uint8_t(a);
        joy.event(ev);
    };
    event(EventType::kJoyButtonDown, 0);
    CHECK(joy.frame(cvars).keys.empty()); // in_joystick 0: nothing
    cvars.set("in_joystick", "1");
    JoystickInput::Frame f = joy.frame(cvars);
    CHECK(f.keys.size() == 1 && f.keys[0] == std::make_pair(185, true)); // JOY1
    // x past the threshold to the left: the left arrow (joy_xbutton 1, the
    // default); y pushed forward all the way: analog, 127 (joy_ybutton 0).
    event(EventType::kJoyAxis, 0, -20000);
    event(EventType::kJoyAxis, 1, -32768);
    f = joy.frame(cvars);
    CHECK(f.keys.size() == 1 && f.keys[0] == std::make_pair(134, true) && f.x == 0 && f.y == 127);
    // Inside the threshold: let go; analog x when joy_xbutton is 0, right
    // negative; the hat's up is JOY24.
    event(EventType::kJoyAxis, 0, 3000);
    f = joy.frame(cvars);
    CHECK(f.keys.size() == 1 && f.keys[0] == std::make_pair(134, false));
    cvars.set("joy_xbutton", "0");
    event(EventType::kJoyAxis, 0, 32767);
    event(EventType::kJoyHat, joyhat::kUp);
    f = joy.frame(cvars);
    CHECK(f.x == -127 && f.keys.size() == 1 && f.keys[0] == std::make_pair(208, true));
    // Both analogue axes reach the same magnitude at either endpoint.
    event(EventType::kJoyAxis, 0, -32768);
    event(EventType::kJoyAxis, 1, 32767);
    f = joy.frame(cvars);
    CHECK(f.x == 127 && f.y == -127 && f.keys.empty());
    event(EventType::kJoyAxis, 0, 0);
    event(EventType::kJoyAxis, 1, 0);
    f = joy.frame(cvars);
    CHECK(f.x == 0 && f.y == 0 && f.keys.empty());
    event(EventType::kJoyHat, joyhat::kUp | joyhat::kRight); // no diagonals
    f = joy.frame(cvars);
    CHECK(f.keys.size() == 1 && f.keys[0] == std::make_pair(208, false));
    // Off again: everything held let go.
    cvars.set("in_joystick", "0");
    f = joy.frame(cvars);
    CHECK(f.keys.size() == 1 && f.keys[0] == std::make_pair(185, false) && f.x == 0 && f.y == 0);
    CHECK(KeyBindings::keyName(185) == "JOY1" && KeyBindings::keyName(216) == "JOY32" &&
          KeyBindings::keyName(232) == "AUX16");

    // Secondary events cannot change or remove the native primary joystick.
    cvars.set("in_joystick", "1");
    event(EventType::kJoyRemoved);
    joy.frame(cvars);
    event(EventType::kJoyButtonDown, 0);
    event(EventType::kJoyAxis, 1, -32768);
    f = joy.frame(cvars);
    CHECK(f.keys.size() == 1 && f.y == 127);
    Event secondary{};
    secondary.joyPlayer = 1;
    secondary.type = EventType::kJoyRemoved;
    joy.event(secondary);
    secondary.type = EventType::kJoyButtonDown;
    secondary.joyButton = 1;
    joy.event(secondary);
    secondary.type = EventType::kJoyAxis;
    secondary.joyAxis = 1;
    secondary.joyValue = 32767;
    joy.event(secondary);
    f = joy.frame(cvars);
    CHECK(f.keys.empty() && f.y == 127);
    event(EventType::kFocusLost);
    f = joy.frame(cvars);
    CHECK(f.keys.size() == 1 && f.keys[0] == std::make_pair(185, false) && f.y == 0);
    CHECK(joy.frame(cvars).keys.empty());

    // The player: y forward moves forward, added to the keys' and held to
    // 127; x turns at a hundredth of cl_yawspeed per step (right: negative).
    PlayerInput input;
    input.setJoystick(-127, 127);
    input.turn(cvars, 1000);
    const GameInfo game = eliteforce::gameInfo();
    const PlayerInput::Command c = input.command(cvars, game);
    CHECK(c.forward == 127 && c.right == 0 && std::fabs(input.yaw + 140 * 1.27f) < 0.01f);
}

void testJoystickReservations() {
    CvarStore cvars;
    JoystickInput::registerCvars(cvars);
    cvars.set("in_joystick", "1");
    cvars.set("joy_xbutton", "0");
    JoystickInput joy;
    Event ev{};
    ev.type = EventType::kJoyButtonDown;
    ev.joyButton = 0;
    joy.event(ev);
    ev.type = EventType::kJoyAxis;
    ev.joyAxis = 0;
    ev.joyValue = -32768;
    joy.event(ev);
    ev.type = EventType::kJoyHat;
    ev.joyHat = joyhat::kUp;
    joy.event(ev);
    auto f = joy.frame(cvars);
    CHECK(f.keys.size() == 2 && f.x == 127);
    input::BindingAliases aliases;
    input::addNormalizedEventAliases(aliases, 0);
    aliases.emplace_back("axis:0-", "physicalaxis:3+");
    f = joy.frame(cvars, {"pad:GamepadFaceDown", "physicalaxis:3+", "pad:GamepadDpadUp"}, aliases);
    CHECK(f.keys.size() == 2 && f.x == 0);
    for (const auto &[key, down] : f.keys)
        CHECK(!down);
    f = joy.frame(cvars, {"axis:0+", "pad2:GamepadFaceDown"}, aliases);
    CHECK(f.keys.size() == 2 && f.x == 127);
    f = joy.frame(cvars, {"joybutton:0", "joyaxis:0-", "hat:up"});
    CHECK(f.keys.size() == 2 && f.x == 0);
    f = joy.frame(cvars); // menus and removed overrides retain native controls
    CHECK(f.keys.size() == 2 && f.x == 127);
    PlayerInput player;
    player.configureActions({{"binding.gameplay.attack", "joybutton:0"}});
    CHECK(player.reservedJoystickBindings().size() == 1);
    player.configureActions({{"binding.gameplay.attack", ""}});
    CHECK(player.reservedJoystickBindings().empty());
}

static void testJoystickRearm() {
    CvarStore cvars;
    JoystickInput::registerCvars(cvars);
    cvars.set("in_joystick", "1");
    JoystickInput joy;
    Event ev{};
    ev.type = EventType::kJoyButtonDown;
    ev.joyButton = 0;
    joy.event(ev);
    ev.type = EventType::kJoyAxis;
    ev.joyAxis = 1;
    ev.joyValue = -32768;
    joy.event(ev);
    auto f = joy.frame(cvars);
    CHECK(f.keys.size() == 1 && f.y == 127);
    joy.rearm();
    f = joy.frame(cvars);
    CHECK(f.keys.size() == 1 && f.keys[0] == std::make_pair(185, false) && f.y == 0);
    ev.type = EventType::kJoyButtonUp;
    joy.event(ev);
    CHECK(joy.frame(cvars).y == 0);
    ev.type = EventType::kJoyAxis;
    ev.joyValue = 0;
    joy.event(ev);
    CHECK(joy.frame(cvars).keys.empty());
    ev.joyValue = -32768;
    joy.event(ev);
    CHECK(joy.frame(cvars).y == 127);
}

static void testPlayerInputCommandPulses() {
    PlayerInput input;
    CvarStore cvars;
    const GameInfo game = eliteforce::gameInfo();
    input.configureActions({{"binding.gameplay.attack", "key:A"},
                            {"binding.gameplay.moveup", "key:B"},
                            {"binding.gameplay.movedown", "key:C"}});
    input.reconcileActions();
    auto key = [&](uint32_t code, bool down) {
        Event ev{};
        ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        ev.key = code;
        input.actionEvent(ev, true);
    };
    key('a', true);
    key('a', false);
    // A pulse must reach the command even before a polled update.
    CHECK(input.command(cvars, game).buttons & game.buttonAttack);
    input.consumeActionPulses();
    CHECK(!(input.command(cvars, game).buttons & game.buttonAttack));
    key('b', true);
    key('b', false);
    input.reconcileActions();
    CHECK(input.command(cvars, game).up == 127);
    input.consumeActionPulses();
    CHECK(input.command(cvars, game).up == 0);
    key('c', true);
    key('c', false);
    CHECK(input.command(cvars, game).up == -127);
    input.suspend();
    CHECK(input.command(cvars, game).up == 0);
    input.reconcileActions();
    key('a', true);
    input.reconcileActions();
    input.consumeActionPulses();
    key('a', false);
    CHECK(!(input.command(cvars, game).buttons & game.buttonAttack));
    input.reconcileActions();
    CHECK(!(input.command(cvars, game).buttons & game.buttonAttack));
    key('a', true);
    key('a', false);
    Event removed{};
    removed.type = EventType::kJoyRemoved;
    input.actionEvent(removed, true);
    CHECK(!(input.command(cvars, game).buttons & game.buttonAttack));
    input.reconcileActions();
    CHECK(!(input.command(cvars, game).buttons & game.buttonAttack));
}

// Jedi Outcast's own held commands taken over from Reluva's bindings:
// each mode presses its button, and one the mode hasn't does nothing.
static void testJediOutcastActions() {
    const GameInfo game = jk2::gameInfo();
    const auto actions = PlayerInput::inputActions(true);
    // Its eight held commands and sixteen run once.
    CHECK(actions.size() == PlayerInput::inputActions().size() + 24);
    for (const std::string id : {"use", "useforce", "force_grip", "force_lightning", "forcenext", "quicksave"})
        CHECK(std::any_of(actions.begin(), actions.end(), [&](const auto &a) { return a.id == id; }));
    CvarStore cvars;
    auto press = [](PlayerInput &input, uint32_t code) {
        Event ev{};
        ev.type = EventType::kKeyDown;
        ev.key = code;
        input.actionEvent(ev, true);
    };
    const std::map<std::string, std::string> settings{{"binding.gameplay.use", "key:U"},
                                                      {"binding.gameplay.block", "key:K"},
                                                      {"binding.gameplay.force_throw", "key:P"},
                                                      {"binding.gameplay.quicksave", "key:Q"},
                                                      {"binding.gameplay.weapon3", "key:3"}};
    PlayerInput multi;
    multi.setNamedButtons(game.namedButtons);
    multi.configureActions(settings);
    multi.reconcileActions();
    press(multi, 'u');
    CHECK(multi.command(cvars, game).buttons == 1 << game.namedButtons.at("use"));
    press(multi, 'k');
    CHECK(multi.command(cvars, game).buttons == 1 << game.namedButtons.at("use"));
    // Those run once: each press its command, once, and none of the other mode's.
    press(multi, 'p');
    press(multi, 'q');
    press(multi, '3');
    CHECK((multi.takeCommands() == std::vector<std::string>{"force_throw", "weapon 3"}));
    CHECK(multi.takeCommands().empty());
    CHECK(multi.command(cvars, game).buttons == 1 << game.namedButtons.at("use"));
    PlayerInput single;
    single.setNamedButtons(game.spNamedButtons);
    single.setSinglePlayer(true);
    single.configureActions(settings);
    single.reconcileActions();
    press(single, 'k');
    CHECK(single.command(cvars, game).buttons == 1 << game.spNamedButtons.at("block"));
    press(single, 'p');
    press(single, 'q');
    CHECK((single.takeCommands() == std::vector<std::string>{"save quik*"}));
    // Elite Force has the weapons, not Jedi Outcast's own.
    const auto eliteForce = PlayerInput::inputActions();
    CHECK(std::any_of(eliteForce.begin(), eliteForce.end(), [](const auto &a) { return a.id == "weapnext"; }));
    CHECK(std::none_of(eliteForce.begin(), eliteForce.end(), [](const auto &a) { return a.id == "forcenext"; }));
    CHECK(PlayerInput::nativeCommand("weapon3") == "weapon 3" && PlayerInput::nativeCommand("attack") == "+attack");
}

static void testPlayerInputReservations() {
    PlayerInput input;
    input.configureActions({{"binding.gameplay.attack", "key:A;mouse:left"},
                            {"binding.gameplay.moveup", "wheel:up"},
                            {"binding.gameplay.left", "motion:x+"}});
    CHECK(input.reservesKey('a') && !input.reservesKey('w'));
    CHECK(input.reservesToken("mouse:left") && !input.reservesToken("mouse:right"));
    CHECK(input.reservesToken("wheel:up") && !input.reservesToken("wheel:down"));
    CvarStore cvars;
    input.addGameplayMouse(12, 0);
    input.turn(cvars, 16);
    CHECK(input.yaw == 0);
    input.addGameplayMouse(-12, 0);
    input.turn(cvars, 16);
    CHECK(input.yaw > 0);
}

static void testPlayerInputMouseFilterRecovery() {
    PlayerInput input;
    CvarStore cvars;
    cvars.create("m_filter", "1", CvarStore::kArchive);
    input.addMouse(20, 0);
    input.turn(cvars, 16);
    cvars.set("m_filter", "0");
    input.turn(cvars, 16);
    const float before = input.yaw;
    cvars.set("m_filter", "1");
    input.turn(cvars, 16);
    CHECK(input.yaw == before);
    input.addMouse(20, 0);
    input.turn(cvars, 16);
    input.suspend();
    const float suspended = input.yaw;
    input.turn(cvars, 16);
    CHECK(input.yaw == suspended);
}

static void testInputReleaseBoundaries() {
    CvarStore cvars;
    const GameInfo game = eliteforce::gameInfo();
    PlayerInput player;
    player.setJoystick(0, -127);
    Event ev{};
    ev.type = EventType::kJoyRemoved;
    ev.joyPlayer = 1;
    player.actionEvent(ev, true);
    CHECK(player.command(cvars, game).forward != 0);
    ev.joyPlayer = 0;
    player.actionEvent(ev, true);
    CHECK(player.command(cvars, game).forward == 0);
    player.runBinding("+forward", 'w', true, [](const std::string &) {});
    ev.type = EventType::kFocusGained;
    player.actionEvent(ev, true);
    CHECK(!player.held("forward"));

    JoystickInput::registerCvars(cvars);
    cvars.set("in_joystick", "1");
    JoystickInput joy;
    ev.type = EventType::kJoyButtonDown;
    ev.joyButton = 0;
    joy.event(ev);
    CHECK(joy.frame(cvars).keys.size() == 1);
    ev.type = EventType::kFocusGained;
    joy.event(ev);
    const auto released = joy.frame(cvars);
    CHECK(released.keys.size() == 1);
    CHECK(!released.keys.front().second);
}

static void testPlayerInputSuspension() {
    PlayerInput input;
    input.configureActions({{"binding.gameplay.attack", "key:A"}});
    Event ev{};
    ev.type = EventType::kKeyDown;
    ev.key = 'a';
    input.actionEvent(ev, true);
    input.runBinding("+forward", 'w', true, [](const std::string &) {});
    CHECK(input.held("forward"));
    input.suspend();
    CHECK(!input.held("forward") && !input.held("attack"));
    ev.type = EventType::kKeyUp;
    input.actionEvent(ev, false);
    CHECK(!input.held("attack"));
}

static void testJoystickContextBatch() {
    CvarStore cvars;
    JoystickInput::registerCvars(cvars);
    cvars.set("in_joystick", "1");
    JoystickInput joy;
    Event ev{};
    ev.type = EventType::kJoyButtonDown;
    joy.event(ev);
    ev.joyButton = 1;
    joy.event(ev);
    const auto frame = joy.frame(cvars);
    CHECK(frame.keys.size() == 2);
    int count = 0;
    joy.dispatchFrame(frame, [&](int32_t, bool) {
        ++count;
        joy.rearm();
        return true;
    });
    CHECK(count == 1);
    const auto released = joy.frame(cvars);
    CHECK(released.keys.size() == 1);
    for (const auto &key : released.keys)
        CHECK(!key.second && key.first == frame.keys.front().first);
}

static void testJoystickSharedKeyOwnership() {
    CvarStore cvars;
    JoystickInput::registerCvars(cvars);
    cvars.set("in_joystick", "1");
    JoystickInput joy;
    Event button{};
    button.type = EventType::kJoyButtonDown;
    button.joyButton = 15; // JOY16 also represents the third axis's negative direction.
    Event axis{};
    axis.type = EventType::kJoyAxis;
    axis.joyAxis = 2;
    axis.joyValue = -32768;
    joy.event(button);
    joy.event(axis);
    const auto pressed = joy.frame(cvars);
    CHECK(pressed.keys.size() == 1);
    CHECK(pressed.keys.front().first == 200 && pressed.keys.front().second);
    button.type = EventType::kJoyButtonUp;
    joy.event(button);
    CHECK(joy.frame(cvars).keys.empty());
    axis.joyValue = 0;
    joy.event(axis);
    const auto released = joy.frame(cvars);
    CHECK(released.keys.size() == 1);
    CHECK(released.keys.front().first == 200 && !released.keys.front().second);
    // The same ownership model handles interruption for directional keys.
    button.type = EventType::kJoyButtonDown;
    button.joyButton = 0;
    axis.joyValue = -32768;
    joy.event(button);
    joy.event(axis);
    const auto batch = joy.frame(cvars);
    CHECK(batch.keys.size() == 2);
    joy.dispatchFrame(batch, [&](int32_t, bool) {
        joy.rearm();
        return true;
    });
    const auto interrupted = joy.frame(cvars);
    CHECK(interrupted.keys.size() == 1);
    CHECK(interrupted.keys.front().first == 185 && !interrupted.keys.front().second);
}

static void testJoystickThreshold() {
    CvarStore cvars;
    JoystickInput::registerCvars(cvars);
    cvars.set("in_joystick", "1");
    JoystickInput joy;
    Event ev{};
    ev.type = EventType::kJoyAxis;
    ev.joyAxis = 1;
    cvars.set("joy_threshold", "-1");
    joy.rearm();
    CHECK(joy.frame(cvars).keys.empty());
    ev.joyValue = -32768;
    joy.event(ev);
    CHECK(joy.frame(cvars).y == 127);
    cvars.set("joy_threshold", "2");
    CHECK(joy.frame(cvars).y == 0);
    cvars.set("joy_threshold", "0.15");
    CHECK(joy.frame(cvars).y == 127);
    ev.joyValue = 0;
    joy.event(ev);
    CHECK(joy.frame(cvars).y == 0);
}

void testKeyBindings() {
    using reluva::idtech3::KeyBindings;
    namespace q3key = reluva::idtech3::q3key;
    CHECK(KeyBindings::keyNumber("MOUSE2") == q3key::kMouse2 && KeyBindings::keyNumber("space") == q3key::kSpace);
    CHECK(KeyBindings::keyNumber("W") == 'w' && KeyBindings::keyNumber("F12") == q3key::kF1 + 11);
    CHECK(KeyBindings::keyNumber("nonsense") == -1 && KeyBindings::keyNumber("0x22") == '"');
    CHECK(KeyBindings::keyName(q3key::kWheelUp) == "MWHEELUP" && KeyBindings::keyName('w') == "w");
    CHECK(KeyBindings::keyName(';') == "SEMICOLON" && KeyBindings::keyName(q3key::kF1 + 2) == "F3");
    // Keys Quake III hasn't, by Reluva's own numbers: named as Jedi
    // Outcast's patches name them, a character by its byte.
    CHECK(KeyBindings::keyName(q3key::kCharacters + 0x80) == "EURO" &&
          KeyBindings::keyName(q3key::kScrollLock) == "SCROLLLOCK");
    CHECK(KeyBindings::keyName(q3key::kCharacters + 0xfc) == "\xfc" &&
          KeyBindings::keyNumber("\xfc") == q3key::kCharacters + 0xfc);
    CHECK(KeyBindings::keyNumber("circumflex") == q3key::kCharacters + 0x88);
    CHECK(toQ3Key(reluva::key::kScrollLock) == q3key::kScrollLock &&
          toQ3Key(reluva::key::kCapsLock) == q3key::kCapsLock);
    CHECK(toQ3Key(reluva::key::kCharacter + 0x20ac) == q3key::kCharacters + 0x80 &&
          toQ3Key(reluva::key::kCharacter + 0x3b1) == 0);
    CHECK(toQ3Key(reluva::key::kKp0 + 7) == 160 && toQ3Key(reluva::key::kKp0) == 170 &&
          toQ3Key(reluva::key::kKpPeriod) == 171);
    reluva::Event under;
    under.key = '^';
    under.consoleKey = true;
    CHECK(toQ3Key(under) == '`');

    reluva::idtech3::CvarStore cvars;
    KeyBindings b;
    int ignored = 0;
    auto readFile = [](const std::string &name, std::string &out) {
        if (name != "more.cfg")
            return false;
        out = "bind x \"say hi\"\n";
        return true;
    };
    b.execute("unbindall\nbind w +forward // a comment\nbind MOUSE2 \"+altattack\"\n"
              "bind 3 \"weapon 3; echo three\"\nseta sensitivity 7\nset cl_run 0; exec more\n"
              "unbind w\nbind TAB +scores\nconnect somewhere\n",
              cvars, &ignored, readFile);
    CHECK(b.get('w').empty() && b.get(q3key::kMouse2) == "+altattack" && b.get('3') == "weapon 3; echo three");
    CHECK(b.get('x') == "say hi" && b.get(q3key::kTab) == "+scores" && b.changed);
    CHECK(cvars.integer("sensitivity") == 7 && (cvars.find("sensitivity")->flags & cvars.kArchive));
    CHECK(cvars.integer("cl_run") == 0 && ignored == 1);
    // Written and read back, the same.
    KeyBindings again;
    again.execute(b.write(), cvars);
    for (int32_t k = 0; k < q3key::kCount; ++k)
        CHECK(again.get(k) == b.get(k));
    const auto parts = reluva::idtech3::splitCommands("a \"b;c\"; d\ne // f; g");
    CHECK(parts.size() == 3 && parts[0] == "a \"b;c\"" && reluva::idtech3::splitCommand(parts[0]).size() == 2);

    // Jedi Outcast 1.03's and 1.04's numbers, and back: every key Quake III
    // has a name for that they have too.
    using reluva::idtech3::jk2::fromPatchedKey;
    using reluva::idtech3::jk2::toPatchedKey;
    CHECK(toPatchedKey(q3key::kMouse1) == 141 && toPatchedKey(q3key::kEnter) == 10 && toPatchedKey(q3key::kUp) == 170);
    CHECK(toPatchedKey('5') == '5' && toPatchedKey(q3key::kCharFlag | 'W') == (q3key::kCharFlag | 'W'));
    CHECK(toPatchedKey(185) == 256 && toPatchedKey(217) == 288 && toPatchedKey(q3key::kF1 + 12) == 0);
    // Letters as capitals; a character past ASCII as its byte, even where
    // that's another key's number ("\x84" is F5's).
    CHECK(toPatchedKey('a') == 'A' && fromPatchedKey('A') == 'a' && toPatchedKey(';') == 59);
    CHECK(toPatchedKey(q3key::kCharacters + 0x80) == 128 && toPatchedKey(q3key::kCharacters + 0x88) == 136);
    CHECK(toPatchedKey(q3key::kCharacters + 0x84) == 132 && fromPatchedKey(132) == q3key::kF1 + 4);
    CHECK(toPatchedKey('`') == 26 && fromPatchedKey(26) == '`' && toPatchedKey(q3key::kScrollLock) == 6);
    for (int32_t k = 1; k < q3key::kCount; ++k)
        if (const int32_t p = toPatchedKey(k); p != 0)
            CHECK(fromPatchedKey(p) == k || p == k - q3key::kCharacters || (k >= 'A' && k <= 'Z'));
}

void testConsoleCompletion() {
    // Jedi Outcast's console: generic commands by number, and a line's
    // first word completed on Enter.
    using namespace reluva::idtech3::jk2;
    CHECK(genericCommand("use_sentry") == 19 && genericCommand("USE_SENTRY") == 19);
    CHECK(genericCommand("sv_saberswitch") == 1 && genericCommand("saberAttackCycle") == 20);
    CHECK(genericCommand("use_sentr") == 0 && genericCommand("say") == 0);
    const std::vector<std::string> names = {"devmap",     "devmapall",  "use_sentry",
                                            "use_seeker", "g_gametype", "USE_SENTRY"};
    // One match: \ and the name, a space after it alone, the rest kept.
    Completion c = completeCommand("use_sent", names);
    CHECK(c.line == "\\use_sentry " && c.matches.empty());
    c = completeCommand("/G_GAME 3", names);
    CHECK(c.line == "\\g_gametype 3" && c.matches.empty());
    // Several: as far as they agree, each listed.
    c = completeCommand("use", names);
    CHECK(c.line == "\\use_se" && c.matches.size() == 2);
    c = completeCommand("devmap ffa_bespin", names);
    CHECK(c.line == "\\devmap ffa_bespin" && c.matches.size() == 2);
    // None: as typed, to be said.
    c = completeCommand("hello there", names);
    CHECK(c.line == "hello there" && c.matches.empty());
    CHECK(completeCommand("", names).line.empty());
}

namespace {

// A controller that records the effects it's given.
class ForceSystem : public HeadlessSystem {
public:
    GamepadState pad;
    std::vector<GamepadEffect> added; // by number
    std::map<int, int> plays;
    std::set<int> playing;
    std::set<int> removed;
    std::vector<GamepadForce> forces;

    bool readGamepad(GamepadState &out) override {
        out = pad;
        return !pad.name.empty();
    }
    void setGamepadForce(const GamepadForce &f) override { forces.push_back(f); }
    int addGamepadEffect(const GamepadEffect &e) override {
        added.push_back(e);
        return int(added.size() - 1);
    }
    void playGamepadEffect(int e, uint32_t) override {
        ++plays[e];
        playing.insert(e);
    }
    void stopGamepadEffect(int e) override { playing.erase(e); }
    bool gamepadEffectPlaying(int e) override { return playing.count(e) != 0; }
    void removeGamepadEffect(int e) override {
        removed.insert(e);
        playing.erase(e);
    }
};

class MemoryArchive : public Archive {
public:
    void add(const std::string &name, const std::string &text) { _files[name].assign(text.begin(), text.end()); }
    void add(const std::string &name, std::vector<uint8_t> data) { _files[name] = std::move(data); }
    std::vector<std::string> list() const override {
        std::vector<std::string> names;
        for (const auto &[name, data] : _files)
            names.push_back(name);
        return names;
    }
    bool has(std::string_view name) const override { return _files.count(normalizeArchiveName(name)) != 0; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto it = _files.find(normalizeArchiveName(name));
        if (it == _files.end())
            return Error::fail("not found");
        out = it->second;
        return Error::success();
    }
    std::string describe() const override { return "memory"; }

private:
    std::map<std::string, std::vector<uint8_t>> _files;
};

// An Immersion Studio project of these records (name, type, values).
std::vector<uint8_t>
ifrProject(const std::vector<std::tuple<std::string, std::string, std::vector<std::pair<std::string, std::string>>>>
               &records) {
    std::vector<uint8_t> d = {'i', 'f', 'p', 'r', uint8_t(records.size()), 0, 0, 0};
    for (const auto &[name, type, values] : records) {
        std::vector<uint8_t> body;
        auto text = [&](const std::string &t) {
            body.insert(body.end(), t.begin(), t.end());
            body.push_back(0);
        };
        text(name);
        text(type);
        body.insert(body.end(), {0, 0, 0, 0, 0});
        for (const auto &[k, v] : values) {
            text(k);
            text(v);
        }
        const auto size = uint32_t(body.size() + 4);
        for (int i = 0; i < 4; ++i)
            d.push_back(uint8_t(size >> (8 * i)));
        d.insert(d.end(), body.begin(), body.end());
    }
    return d;
}

} // namespace

static void testFeelForces() {
    // Elite Force's and Jedi Outcast 1.02a's
    // (docs/engines/idtech3/games/stvef/systems/force-feedback.md).
    ForceSystem sys;
    CvarStore cvars;
    std::string printed;
    raven::FeelForces ff(sys, cvars, [&](const std::string &t) { printed += t; });
    ff.start();
    CHECK(!ff.hasDevice() && printed.find("...inhibited, not initializing\n") != std::string::npos);
    CHECK(cvars.string("js_ffmult") == "3.0");
    // On, with no controller; then a stick with forces, whose spring
    // starts at ff_defaultTension 1's stiffness.
    cvars.set("use_ff", "1");
    printed.clear();
    CHECK(ff.command({"ff_usejoy"}) && !ff.hasDevice());
    CHECK(printed.find("...no feedback devices found\n") != std::string::npos);
    sys.pad.name = "Stick";
    sys.pad.forceFeedback = true;
    ff.command({"ff_usejoy"});
    CHECK(ff.hasDevice() && sys.forces.size() == 1 && std::abs(sys.forces[0].spring - 0.1f) < 1e-6f);
    // Magnitudes times js_ffmult, at most the device's most.
    ff.play(8);
    CHECK(ff.slotEffect(0) == 8);
    const raven::FeelForces::Part &part = raven::FeelForces::effects()[8].parts[0];
    const float magnitude = std::min(float(int32_t(float(part.magnitude) * 3.0f)) / 10000.0f, 1.0f);
    CHECK(std::abs(sys.added[0].magnitude - magnitude) < 1e-6f && sys.plays[0] == 1);
    // The slot holding it starts it again; ensure doesn't while it plays.
    ff.play(8);
    CHECK(sys.plays[0] == 2 && ff.slotEffect(1) == -1);
    ff.ensurePlaying(8);
    CHECK(sys.plays[0] == 2);
    // Four slots: with all four playing, slot 1's taken.
    ff.play(1);
    ff.play(2);
    ff.play(3);
    CHECK(ff.slotEffect(1) == 1 && ff.slotEffect(2) == 2 && ff.slotEffect(3) == 3);
    ff.play(4);
    CHECK(ff.slotEffect(1) == 4 && ff.slotEffect(0) == 8);
    // An ended one's slot before that.
    ff.stop(2);
    ff.play(5);
    CHECK(ff.slotEffect(2) == 5);
    ff.stopAll();
    CHECK(sys.playing.empty());
    // The commands' replies.
    printed.clear();
    ff.command({"ff_play"});
    CHECK(printed == "ff_play <n> (where n = 0..31)\t||\tff_play name \"fxname\"\n");
    printed.clear();
    ff.command({"ff_tension", "2"});
    CHECK(printed == "Setting tension 2\n" && cvars.string("ff_defaultTension") == "2");
    CHECK(std::abs(sys.forces.back().spring - 0.5f) < 1e-6f);
    // A pad that only rumbles has no spring.
    sys.pad.rumbleOnly = true;
    ff.command({"ff_usejoy"});
    printed.clear();
    ff.command({"ff_tension", "1"});
    CHECK(printed == "No spring device\n");
    ff.shutDown();
    CHECK(!ff.command({"ff_tension", "1"}));
}

static void testImmersionForces() {
    // Jedi Outcast 1.03's (docs/engines/idtech3/games/jk2/systems/force-feedback.md).
    ForceSystem sys;
    sys.pad.name = "Stick";
    sys.pad.forceFeedback = true;
    sys.pad.joystick = true;
    auto files = std::make_unique<MemoryArchive>();
    files->add("fffx/fffx.cfg", "ffdefaults\n{\n\t2.fff\n\t{\n\t\t2.joystick \"fffx/joystick\"\n"
                                "\t\t4.gamepad \"fffx/zmouse\"\n\t}\n}\n"
                                "ffsets\n{\n\tfffx/zmouse { includes { fffx/ifeel } }\n"
                                "\tfffx/ifeel { devices { \"Pad\" } }\n}\n");
    files->add(
        "fffx/joystick/player.ifr",
        ifrProject({{"shake",
                     "Periodic",
                     {{"ID", "{1}"}, {"Magnitude", "8000"}, {"Duration", "200000"}, {"AttackTime", "100000"}}}}));
    files->add("fffx/joystick/weapons.ifr",
               ifrProject({{"blaster", "Compound", {{"ID", "{1}"}, {"ContainedObjects", "{2};{3}"}}},
                           {"a", "Periodic", {{"ID", "{2}"}, {"StartDelay", "0"}}},
                           {"b", "Periodic", {{"ID", "{3}"}, {"StartDelay", "20000"}}}}));
    files->add("fffx/ifeel/weapons/saber.ifr", ifrProject({{"saberon", "Periodic", {{"ID", "{1}"}}}}));
    SearchSet set;
    set.add(std::move(files), 0);
    CvarStore cvars;
    std::string printed;
    uint64_t now = 0;
    jk2::ImmersionForces ff(sys, cvars, set, [&](const std::string &t) { printed += t; }, [&] { return now; });
    ff.start();
    CHECK(ff.running() && printed == "Feedback devices:\n0) Stick\n");
    CHECK((ff.searchOrder() == std::vector<std::string>{"fffx/joystick"}));
    // The shake first, then each name its handle; the same effect on
    // the same channel the same one; one not found, or on the foot
    // channel no device takes, a handle with nothing.
    CHECK(ff.handleEffects(1) == 1 && sys.added.size() == 1);
    const int32_t blaster = ff.registerEffect("fffx/weapons/blaster", 0);
    CHECK(blaster == 2 && ff.handleEffects(blaster) == 1 && ff.registerEffect("FFFX/weapons/blaster", 0) == blaster);
    const int32_t missing = ff.registerEffect("fffx/weapons/nothing", 0);
    CHECK(missing == 3 && ff.handleEffects(missing) == 0 && ff.registerEffect("fffx/weapons/nothing", 2) == missing);
    CHECK(ff.handleEffects(ff.registerEffect("fffx/weapons/blaster", 6)) == 0);
    CHECK(ff.registerEffect("", 0) == 0);
    // Its first part waits ff_delay's 40 µs, the next 20 ms more.
    CHECK(sys.added.size() == 3 && sys.added[1].delayMs == 0 && sys.added[2].delayMs == 20);
    CHECK(std::abs(sys.added[1].magnitude - 0.5f) < 1e-6f && sys.added[1].lengthMs == -1);
    // Plays wait for the frame's end, the player's alone, once each.
    ff.play(blaster, 1);
    ff.update();
    CHECK(sys.plays.empty());
    ff.play(blaster, 0);
    ff.play(blaster, -2);
    CHECK(sys.plays.empty());
    ff.update();
    CHECK(sys.plays[1] == 1 && sys.plays[2] == 1);
    // Not again until 40 ms have passed.
    now = 40;
    ff.play(blaster, 0);
    ff.update();
    CHECK(sys.plays[1] == 1);
    now = 41;
    ff.play(blaster, 0);
    ff.update();
    CHECK(sys.plays[1] == 2);
    // A loop starts once, and stops the frame it isn't asked for.
    now = 200;
    ff.stop(blaster, 0);
    ff.loop(blaster, 0);
    ff.update();
    ff.loop(blaster, 0);
    ff.update();
    CHECK(sys.plays[1] == 3 && sys.playing.count(1));
    ff.update();
    CHECK(!sys.playing.count(1));
    // The shake: its gain set, and its duration, the client game's ms
    // taken as µs; the envelope's times in step.
    ff.shake(5000, 500);
    const GamepadEffect &shake = sys.added.back();
    CHECK(sys.removed.count(0) && sys.added.size() == 4 && shake.lengthMs == 0 && shake.attackMs == 0);
    CHECK(std::abs(shake.magnitude - 0.4f) < 1e-6f && sys.playing.count(3));
    // ff_info.
    printed.clear();
    CHECK(ff.command({"ff_info", "channels", "bogus"}));
    CHECK(printed.rfind("[available channels]\n0) FF_CHANNEL_WEAPON  devices: 0\n", 0) == 0);
    CHECK(printed.find("6) FF_CHANNEL_FOOT  devices:\n") != std::string::npos);
    CHECK(printed.find("invalid parameters: bogus\nUsage: ff_info [devices] [channels]\n") != std::string::npos);
    // With ff_developer, each call's outcome.
    cvars.set("ff_developer", "1");
    printed.clear();
    ff.play(missing, 0);
    ff.update();
    CHECK(printed == "FF_Play: \"fffx/weapons/nothing\" [FAILED]\n");
    // use_ff 0 mutes it.
    cvars.set("use_ff", "0");
    now = 1000;
    ff.play(blaster, 0);
    ff.update();
    CHECK(sys.plays[1] == 3 && ff.registerEffect("fffx/weapons/blaster", 0) == 0);
    cvars.set("use_ff", "1");
    // Started again, the handles keep their numbers.
    CHECK(ff.command({"ff_restart"}) && ff.running() && ff.registerEffect("fffx/weapons/blaster", 0) == blaster);
    // A pad: its set by name, with what that includes, the shared
    // folders left off the name.
    sys.pad = {};
    sys.pad.name = "Pad";
    sys.pad.forceFeedback = true;
    ff.start();
    CHECK((ff.searchOrder() == std::vector<std::string>{"fffx/ifeel"}));
    CHECK(ff.handleEffects(ff.registerEffect("fffx/weapons/saber/saberon", 0)) == 1);
    // No controller: not running, its commands gone but ff_restart.
    sys.pad = {};
    ff.shutDown();
    ff.start();
    CHECK(!ff.running() && !ff.command({"ff_stopall"}) && ff.command({"ff_restart"}));
}

void testVideoSettings() {
    using namespace reluva::idtech3;
    CvarStore cvars;
    VideoSettings v = videoSettings(cvars);
    CHECK(v.width == 960 && v.height == 720 && !v.fullscreen && v.mipmaps && v.subdivisions == 4);
    cvars.set("r_mode", "3");
    cvars.set("r_fullscreen", "1");
    cvars.set("r_picmip", "9");
    cvars.set("r_texturemode", "GL_LINEAR_MIPMAP_LINEAR");
    cvars.set("r_subdivisions", "999");
    cvars.set("r_lodBias", "1");
    cvars.set("r_fastsky", "1");
    cvars.set("r_ext_texture_filter_anisotropic", "1");
    v = videoSettings(cvars);
    CHECK(v.anisotropic);
    CHECK(v.width == 640 && v.height == 480 && v.fullscreen);
    CHECK(v.picmip == 4 && !v.nearest && v.mipmaps && !v.mipNearest);
    CHECK(v.subdivisions == 80 && v.lodBias == 1 && v.fastSky);
    cvars.set("r_mode", "-1");
    cvars.set("r_customwidth", "1920");
    cvars.set("r_customheight", "1080");
    cvars.set("r_texturemode", "GL_NEAREST");
    v = videoSettings(cvars);
    CHECK(v.width == 1920 && v.height == 1080 && v.nearest && !v.mipmaps);
}

static void testConsole() {
    // Wrapping: a word that would reach the edge moves down, one as long
    // as a line is cut, and the colour carries over. The original counts
    // the word from each character, so the rest of a cut word that no
    // longer fits moves down too.
    CHECK((wrapConsoleLine("abc ^2defg hi", 8) == std::vector<std::string>{"abc ^2", "^2defg hi"}));
    CHECK((wrapConsoleLine("abcdefghij", 4) == std::vector<std::string>{"abcd", "efg", "hij"}));
    CHECK((wrapConsoleLine("", 10) == std::vector<std::string>{""}));

    // Half open on a 640 x 480 screen: the background down to 238, the
    // line under it, the version at the foot's right, the newest line
    // 48 pixels up from the foot and the input line 32 up.
    std::deque<std::string> lines{"one", "^1two"};
    ConsoleFrame f;
    f.frac = 0.5f;
    f.version = "V1";
    f.lines = &lines;
    f.typing = true;
    f.input = "ab";
    f.cursor = 2;
    const ConsoleShaders shaders{1, 2, 3};
    std::vector<Picture> p = consolePictures(f, shaders);
    CHECK(p.size() >= 2 && p[0].shader == 2 && p[0].h == 238 && p[1].shader == 3 && p[1].y == 238 && p[1].h == 2);
    auto find = [&](float x, float y) -> const Picture * {
        for (const Picture &q : p)
            if (q.shader == 1 && q.x == x && q.y == y)
                return &q;
        return nullptr;
    };
    const Picture *v = find(640 - 16, 240 - 24);
    CHECK(v && v->w == 8 && v->h == 16 && v->color[0] < 0.6f);
    // 'V' (86): column 6, row 5 of the grid, the cell's left half.
    CHECK(v && v->s1 == 6 * 0.0625f && v->t1 == 5 * 0.0625f && v->s2 == v->s1 + 0.03125f);
    // Each x has the original's 640 / width scale added before rounding:
    // 1 here.
    const Picture *two = find(9, 240 - 48);
    CHECK(two && two->color[0] == 1 && two->color[1] == 0);
    CHECK(find(9, 240 - 64) != nullptr);                                          // "one", above it
    CHECK(find(9, 240 - 32) != nullptr && find(17 + 2 * 8, 240 - 32) != nullptr); // ']', the cursor
    // Shut: the notify lines from the top, then the chat line in big
    // characters with their shadows.
    f.frac = 0;
    f.notify = {"hi"};
    f.chat = ConsoleFrame::Chat::kSay;
    f.chatInput = "x";
    f.chatCursor = 1;
    p = consolePictures(f, shaders);
    CHECK(find(9, 0) != nullptr);
    CHECK(find(8, 16) != nullptr && find(10, 18) != nullptr && find(8, 16)->w == 16);

    // Elite Force's: no x adjustment, the version and line yellow, the
    // background faded by conAlpha while it moves, and the chat in small
    // characters, the field after "say: ".
    f.style = kEliteForceConsole;
    f.conAlpha = 1.6f;
    f.frac = 0.25f;
    f.notify.clear();
    f.chat = ConsoleFrame::Chat::kNone;
    p = consolePictures(f, shaders);
    CHECK(p.size() >= 2 && p[0].shader == 2 && std::abs(p[0].color[3] - 0.4f) < 1e-6f);
    CHECK(p[1].color[0] == 1 && p[1].color[1] == 1 && p[1].color[2] == 0);
    v = find(640 - 16, 120 - 24);
    CHECK(v && v->color[2] == 0);
    CHECK(find(8, 120 - 48) != nullptr);
    f.frac = 0;
    f.chat = ConsoleFrame::Chat::kSay;
    p = consolePictures(f, shaders);
    CHECK(find(8, 0) != nullptr && find(8, 0)->w == 8);
    CHECK(find(5 * 8, 0) != nullptr && find(6 * 8, 0) != nullptr); // 'x', the cursor
    CHECK(consoleLineWidth(kEliteForceConsole, 1280) == 78 && consoleLineWidth(kJediOutcastConsole, 1280) == 158);
}

static void testConsoleState() {
    // Printing: whole lines, each stream keeping its unfinished one; the
    // notify lines the last four, shown a while.
    ConsoleState c;
    c.print("one\ntw", true, 1000);
    c.print("three\n", false, 1000, 1);
    c.print("o\n", true, 2000);
    CHECK((c.lines() == std::deque<std::string>{"one", "three", "two"}));
    CHECK((c.notify(2500, 3000) == std::vector<std::string>{"one", "two"}));
    CHECK((c.notify(4500, 3000) == std::vector<std::string>{"two"}));
    for (int i = 0; i < 5; ++i)
        c.print("n\n", true, 3000);
    CHECK(c.notifyLines().size() == 4);
    c.expireNotify(7000, 3000);
    CHECK(c.notifyLines().empty());

    // Typing: the opening key's character left out, the console key too;
    // editing; Enter keeps the line (quotes made apostrophes) in the
    // history and the console.
    auto text = [](const char *t) {
        Event e;
        e.type = EventType::kTextInput;
        std::snprintf(e.text, sizeof e.text, "%s", t);
        return e;
    };
    auto keyDown = [](uint32_t k) {
        Event e;
        e.type = EventType::kKeyDown;
        e.key = k;
        return e;
    };
    c.beginTyping('`');
    CHECK(c.handle(text("`go~d\"x"), true) == ConsoleState::Action::kNone);
    CHECK(c.field() == "god\"x");
    c.handle(keyDown(key::kBackspace), true);
    c.handle(keyDown(key::kLeft), true);
    c.handle(keyDown(key::kDelete), true);
    CHECK(c.field() == "god" && c.cursor() == 3);
    c.handle(text(" 1"), true);
    CHECK(c.handle(keyDown(key::kReturn), true) == ConsoleState::Action::kSubmit);
    CHECK(c.submit(true) == "god 1" && c.field().empty());
    CHECK(c.lines().back() == "]god 1");
    c.handle(text("say \"hi\""), true);
    CHECK(c.submit(true) == "say 'hi'");
    // The history, back and forth; PageUp scrolls back; Esc and the
    // console key close.
    c.handle(keyDown(key::kUp), true);
    CHECK(c.field() == "say 'hi'");
    c.handle(keyDown(key::kUp), true);
    CHECK(c.field() == "god 1");
    c.handle(keyDown(key::kDown), true);
    c.handle(keyDown(key::kDown), true);
    CHECK(c.field().empty());
    // Two rows a page key; scrolled back, the view stays on its lines as
    // more come; Ctrl+End to the newest, Ctrl+Home to the oldest.
    c.handle(keyDown(key::kPageUp), true);
    CHECK(c.scroll() == 2);
    c.print("more\n", false, 0);
    CHECK(c.scroll() == 3);
    Event ctrlEnd = keyDown(key::kEnd);
    ctrlEnd.mods = keymod::kCtrl;
    c.handle(ctrlEnd, true);
    CHECK(c.scroll() == 0);
    Event ctrlHome = keyDown(key::kHome);
    ctrlHome.mods = keymod::kCtrl;
    c.handle(ctrlHome, true);
    CHECK(c.scroll() == int(c.lines().size()) - 1);
    // At a width, a line counts as the rows it wraps to.
    c.handle(ctrlEnd, true);
    c.setWrapWidth(10);
    c.handle(keyDown(key::kPageUp), true);
    c.print("a line of twenty-one\n", false, 0);
    CHECK(c.scroll() == 2 + int(wrapConsoleLine("a line of twenty-one", 10).size()));
    CHECK(c.handle(keyDown(key::kEscape), true) == ConsoleState::Action::kClose);
    CHECK(c.handle(keyDown('`'), true) == ConsoleState::Action::kClose);
    CHECK(c.handle(keyDown('`'), false) == ConsoleState::Action::kNone);

    // Each print starts white, and its colour goes on to its next line; a
    // line carried on from an earlier print goes back to white.
    ConsoleState colours;
    colours.print("^1red\nstill red\n", false, 0);
    colours.print("^2green, then", false, 0);
    colours.print(" white\n", false, 0);
    CHECK((colours.lines() == std::deque<std::string>{"^1red", "^1still red", "^2green, then^7 white"}));

    // The field's scroll, as the original keeps it (a field 5 wide): on
    // a character as the cursor passes its width, back one as Left passes
    // its start; Home moves the cursor only; Ctrl+A goes back to the start.
    ConsoleState f;
    f.beginTyping(0, 5);
    f.handle(text("abcdefg"), false);
    CHECK(f.cursor() == 7 && f.fieldScroll() == 3);
    f.handle(keyDown(key::kHome), false);
    CHECK(f.cursor() == 0 && f.fieldScroll() == 3);
    for (int i = 0; i < 3; ++i)
        f.handle(keyDown(key::kRight), false);
    f.handle(keyDown(key::kLeft), false);
    f.handle(keyDown(key::kLeft), false);
    CHECK(f.cursor() == 1 && f.fieldScroll() == 1);
    Event ctrlA = keyDown('a');
    ctrlA.mods = keymod::kCtrl;
    f.handle(ctrlA, false);
    CHECK(f.cursor() == 0 && f.fieldScroll() == 0);
    // Drawn, a scroll past where the line ends is pulled back and kept.
    f.handle(keyDown(key::kEnd), false);
    for (int i = 0; i < 6; ++i)
        f.handle(keyDown(key::kBackspace), false);
    CHECK(f.field() == "a" && f.fieldScroll() == 0);
    // Insert: typing over.
    f.handle(keyDown(key::kInsert), false);
    f.handle(keyDown(key::kHome), false);
    f.handle(text("xy"), false);
    CHECK(f.overstrike() && f.field() == "xy");
    // Pasting (Ctrl+V, Shift+Insert): the clipboard's text to its first
    // \n, \r or \b, in the Windows code page; what's past ASCII dropped,
    // control letters as their keys (^A to the start).
    f.handle(keyDown(key::kInsert), false);
    f.handle(keyDown(key::kEnd), false);
    std::string clip = "\r\nk\xc3\xa9y \x01!\x08gone\nsecond line";
    f.clipboard = [&] { return clip; };
    Event ctrlV = keyDown('v');
    ctrlV.mods = keymod::kCtrl;
    f.handle(ctrlV, false);
    CHECK(f.field() == "!xyky " && f.cursor() == 1);
    Event shiftIns = keyDown(key::kInsert);
    shiftIns.mods = keymod::kShift;
    clip = "Z";
    f.handle(shiftIns, false);
    CHECK(f.field() == "!Zxyky " && !f.overstrike());

    // Dropping down at 3 screens a second: half open in a sixth of one.
    CHECK(c.slide(1000, true, 3) == 0);
    CHECK(c.slide(1100, true, 3) > 0.29f && c.slide(1200, true, 3) == 0.5f);
    CHECK(c.slide(1400, false, 3) == 0);
}

static void testRandom() {
    // The C library's rand() from its default seed, as both programs'
    // (seeded 1 its first draws are 41, 18467, 6334, 26500); jk2mp.exe's
    // Q_flrand and Q_irand from theirs, 0x89abcdef.
    reluva::idtech3::raven::CrtRandom crt;
    CHECK(crt.next() == 41 && crt.next() == 18467 && crt.next() == 6334 && crt.next() == 26500);
    reluva::idtech3::raven::QRandom q;
    CHECK(std::fabs(q.flrand(0, 1) - 0.436065674f) < 1e-6f && q.irand(200, 450) == 261);
    for (int i = 0; i < 1000; ++i) {
        const int32_t r = q.irand(3, 5);
        CHECK(r >= 3 && r <= 5);
    }
}

static void testWorldEffects() {
    using Batches = std::vector<WorldEffects::Batch>;
    auto vertices = [](const Batches &batches, WorldEffects::Look look) {
        std::vector<gfx::Vertex> out;
        for (const WorldEffects::Batch &b : batches)
            if (b.look == look)
                out.insert(out.end(), b.vertices.begin(), b.vertices.end());
        return out;
    };
    // The rain: started by its command, set by others, faded in only in
    // the open and out of water, its drops falling and starting again.
    WorldEffects w;
    int32_t here = 0;
    w.contents = [&](const std::array<float, 3> &) { return here; };
    auto frame = [&](WorldEffects &e, float seconds, const std::array<float, 3> &eye, Batches &out) {
        WorldEffects::ViewParms view;
        view.eye = eye;
        out.clear();
        e.update(seconds, view);
        e.draw(view, out);
    };
    CHECK(!w.command("rain alpha 0.3").understood); // no rain yet
    CHECK(w.command("rain init 50").understood && w.raining() && !w.snowing());
    CHECK(w.command("rain alpha 0.3").understood && w.command("rain fall ( -100 -90 )").understood &&
          !w.command("rain sideways").understood);
    Batches batches;
    frame(w, 0.1f, {0, 0, 0}, batches);
    CHECK(vertices(batches, WorldEffects::Look::kRain).empty() && w.rainFade() == 0); // indoors: none
    here = WorldEffects::kContentsOutside | WorldEffects::kContentsWater;
    frame(w, 1, {0, 0, 0}, batches);
    CHECK(w.rainFade() == 0 && !w.fallingHere());
    here = WorldEffects::kContentsOutside;
    frame(w, 1, {100, 200, 300}, batches);
    CHECK(w.rainFade() == 0.5f && w.fallingHere());
    std::vector<gfx::Vertex> tris = vertices(batches, WorldEffects::Look::kRain);
    CHECK(tris.size() == 150);
    // Each a drop, across by a fifth of the left axis, then 5 down; round
    // the eye (within 20 across, 20 under to 40 over); no more opaque than
    // the alpha times the fade.
    bool near = true;
    bool faint = true;
    for (size_t i = 0; i + 2 < tris.size(); i += 3) {
        const gfx::Vertex &a = tris[i];
        const gfx::Vertex &b = tris[i + 1];
        const gfx::Vertex &c = tris[i + 2];
        near = near && std::abs(b.pos[1] - a.pos[1] - 0.2f) < 1e-3f && std::abs(c.pos[2] - b.pos[2] + 5) < 1e-3f &&
               a.pos[2] >= 300 - 20.1f && a.pos[2] <= 340.1f;
        faint = faint && a.color[3] <= uint8_t(0.3f * 0.5f * 255 + 1);
    }
    CHECK(near && faint);
    // Falling for a while, they stay round the eye; "rain remove" stops it.
    for (int i = 0; i < 100; ++i)
        frame(w, 0.05f, {0, 0, 0}, batches);
    tris = vertices(batches, WorldEffects::Look::kRain);
    CHECK(tris.size() == 150 && w.rainFade() == 1);
    CHECK(std::all_of(tris.begin(), tris.end(), [](const gfx::Vertex &v) { return v.pos[2] > -26 && v.pos[2] < 41; }));
    float speed = 0;
    CHECK(w.windSpeed(speed) && speed == 75);
    CHECK(w.command("rain remove").understood && !w.raining());

    // Snow: flakes in a box round the eye, drawn only in its open cells
    // (here, below 100: the cells from -168.75 up, 56.25 high, open up to
    // 112.5); "exec" is multiplayer's alone.
    WorldEffects s(WorldEffects::Engine::kMultiplayer);
    s.contents = [](const std::array<float, 3> &p) { return p[2] < 100 ? WorldEffects::kContentsOutside : 0; };
    CHECK(s.command("snow init 200").understood && s.snowing());
    for (int i = 0; i < 5; ++i)
        frame(s, 0.05f, {0, 0, 0}, batches);
    std::vector<gfx::Vertex> flakes = vertices(batches, WorldEffects::Look::kPlain);
    CHECK(!flakes.empty() && flakes.size() % 6 == 0 && s.fallingHere());
    CHECK(std::all_of(flakes.begin(), flakes.end(), [](const gfx::Vertex &v) {
        return v.pos[2] > -201 && v.pos[2] < 113 && std::abs(v.pos[0]) < 601 && v.color[0] == 204;
    }));
    std::array<float, 3> wind{};
    CHECK(s.windVector(wind) && std::abs(wind[0] * wind[0] + wind[1] * wind[1] - 1) < 1e-4f && !s.windSpeed(speed));
    // A wind's box, and the gust's round the eye, shown by "debug wind".
    CHECK(s.command("snow wind ( 0 0 0 ) ( 10 0 0 ) ( 100 100 100 )").understood);
    CHECK(s.command("debug wind").understood);
    frame(s, 0.05f, {0, 0, 0}, batches);
    flakes = vertices(batches, WorldEffects::Look::kPlain);
    CHECK(std::count_if(flakes.begin(), flakes.end(), [](const gfx::Vertex &v) { return v.color[3] == 128; }) == 36);
    // The misty fog: its picture missing (as in every release), the
    // command ends the level; with one, a grid over the view.
    WorldEffects::Outcome o = s.command("snow fog");
    CHECK(o.error == "Could not load gfx/world/fog2");
    s.loadPicture = [](const std::string &name, WeatherPicture &out) {
        out.width = out.height = 4;
        out.rgba.assign(64, 255);
        return name == "gfx/world/fog2";
    };
    o = s.command("snow fog");
    CHECK(o.understood && o.error.empty() && s.command("snow fog density 0.5").understood);
    frame(s, 1, {0, 0, 0}, batches);
    const std::vector<gfx::Vertex> fog = vertices(batches, WorldEffects::Look::kFog);
    CHECK(fog.size() == 29 * 29 * 6 &&
          std::any_of(fog.begin(), fog.end(), [](const gfx::Vertex &v) { return v.color[3] > 0 && v.pos[2] == -10; }));
    CHECK(s.command("exec say hi").execute == " say hi" && w.command("exec say hi").execute.empty());
    CHECK(s.command("snow remove").understood && !s.snowing());
}

static const reluva::test::Suite kSuite(
    "idtech3.unit.input",
    {
        {"console", [](const std::filesystem::path &) { testConsole(); }},
        {"console state", [](const std::filesystem::path &) { testConsoleState(); }},
        {"world effects", [](const std::filesystem::path &) { testWorldEffects(); }},
        {"random", [](const std::filesystem::path &) { testRandom(); }},
        {"native configuration file", testNativeConfigFile},
        {"native binding adapter", [](const std::filesystem::path &) { testNativeBindingAdapter(); }},
        {"native binding contract", testNativeBindingContract},
        {"joystick", [](const std::filesystem::path &) { testJoystick(); }},
        {"joystick threshold bounds", [](const std::filesystem::path &) { testJoystickThreshold(); }},
        {"player input command pulses", [](const std::filesystem::path &) { testPlayerInputCommandPulses(); }},
        {"player input reservations", [](const std::filesystem::path &) { testPlayerInputReservations(); }},
        {"jedi outcast actions", [](const std::filesystem::path &) { testJediOutcastActions(); }},
        {"player input mouse filter recovery",
         [](const std::filesystem::path &) { testPlayerInputMouseFilterRecovery(); }},
        {"input release boundaries", [](const std::filesystem::path &) { testInputReleaseBoundaries(); }},
        {"player input suspension", [](const std::filesystem::path &) { testPlayerInputSuspension(); }},
        {"joystick shared key ownership", [](const std::filesystem::path &) { testJoystickSharedKeyOwnership(); }},
        {"joystick context batch", [](const std::filesystem::path &) { testJoystickContextBatch(); }},
        {"joystick context rearming", [](const std::filesystem::path &) { testJoystickRearm(); }},
        {"joystick reservations", [](const std::filesystem::path &) { testJoystickReservations(); }},
        {"key bindings", [](const std::filesystem::path &) { testKeyBindings(); }},
        {"console completion", [](const std::filesystem::path &) { testConsoleCompletion(); }},
        {"video settings", [](const std::filesystem::path &) { testVideoSettings(); }},
        {"feel forces", [](const std::filesystem::path &) { testFeelForces(); }},
        {"immersion forces", [](const std::filesystem::path &) { testImmersionForces(); }},
    });
