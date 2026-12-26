// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// id Tech 3 unit tests: input and settings: the joystick, key bindings,
// video settings.

#include "common/fs.h"
#include "engines/idtech3/client/bindings.h"
#include "engines/idtech3/client/joystick_input.h"
#include "engines/idtech3/client/player_input.h"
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
              "unbind w\nbind TAB +scores\nconnect somewhere\nset nextmap vstr d2\n",
              cvars, &ignored, readFile);
    CHECK(b.get('w').empty() && b.get(q3key::kMouse2) == "+altattack" && b.get('3') == "weapon 3; echo three");
    CHECK(b.get('x') == "say hi" && b.get(q3key::kTab) == "+scores" && b.changed);
    CHECK(cvars.integer("sensitivity") == 7 && (cvars.find("sensitivity")->flags & cvars.kArchive));
    CHECK(cvars.integer("cl_run") == 0 && ignored == 1);
    CHECK(cvars.string("nextmap") == "vstr d2");
    // Written and read back, the same.
    KeyBindings again;
    again.execute(b.write(), cvars);
    for (int32_t k = 0; k < q3key::kCount; ++k)
        CHECK(again.get(k) == b.get(k));
    const auto parts = reluva::idtech3::splitCommands("a \"b;c\"; d\ne // f; g");
    CHECK(parts.size() == 3 && parts[0] == "a \"b;c\"" && reluva::idtech3::splitCommand(parts[0]).size() == 2);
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

    // A 3x3 patch: flat cuts once, a bend cuts finer for a smaller error.
    BspVertex control[9];
    for (int i = 0; i < 9; ++i)
        control[i].pos = {float(i % 3) * 64, float(i / 3) * 64, 0};
    CHECK(patchLevel(control, 3, 3, 4) == 1);
    control[4].pos[2] = 64;
    const int coarse = patchLevel(control, 3, 3, 4);
    const int fine = patchLevel(control, 3, 3, 0.5f);
    CHECK(coarse >= 2 && fine > coarse && fine <= 16);
}

static const reluva::test::Suite kSuite(
    "idtech3.unit.input",
    {
        {"native configuration file", testNativeConfigFile},
        {"native binding adapter", [](const std::filesystem::path &) { testNativeBindingAdapter(); }},
        {"native binding contract", testNativeBindingContract},
        {"joystick", [](const std::filesystem::path &) { testJoystick(); }},
        {"joystick threshold bounds", [](const std::filesystem::path &) { testJoystickThreshold(); }},
        {"player input command pulses", [](const std::filesystem::path &) { testPlayerInputCommandPulses(); }},
        {"player input reservations", [](const std::filesystem::path &) { testPlayerInputReservations(); }},
        {"player input mouse filter recovery",
         [](const std::filesystem::path &) { testPlayerInputMouseFilterRecovery(); }},
        {"input release boundaries", [](const std::filesystem::path &) { testInputReleaseBoundaries(); }},
        {"player input suspension", [](const std::filesystem::path &) { testPlayerInputSuspension(); }},
        {"joystick shared key ownership", [](const std::filesystem::path &) { testJoystickSharedKeyOwnership(); }},
        {"joystick context batch", [](const std::filesystem::path &) { testJoystickContextBatch(); }},
        {"joystick context rearming", [](const std::filesystem::path &) { testJoystickRearm(); }},
        {"joystick reservations", [](const std::filesystem::path &) { testJoystickReservations(); }},
        {"key bindings", [](const std::filesystem::path &) { testKeyBindings(); }},
        {"video settings", [](const std::filesystem::path &) { testVideoSettings(); }},
    });
