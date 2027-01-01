// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the player does: the mouse's event, which key does what, and both
// turned off by a script.
//
//   reluva-tests gamepp.unit.input

#include "engines/gamepp/controls.h"
#include "engines/gamepp/formats/keyboard.h"
#include "engines/gamepp/native_game.h"

#include "tests/engines/gamepp/install.h"
#include "tests/engines/gamepp/scripts.h"
#include "tests/support/test.h"

#include <string_view>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

using Values = std::vector<int32_t>;

std::vector<uint8_t> bytes(std::string_view text) {
    return {text.begin(), text.end()};
}

void testKeyboard(const std::filesystem::path &) {
    const std::string_view list =
        "0\t<A>\r\n2\t<Page Up>\r\n10\t<F12>\r\n3\t<Num7>\r\n4\t<Dot>\r\n5\t<9>\r\n6\t<Escape>";
    CHECK(readKeyboard(bytes(list)) ==
          (Values{'A', kNoKey, 0x21, 0x67, 0xbc, '9', 0x1b, kNoKey, kNoKey, kNoKey, 0x7b}));
    // Names there aren't, lines without one, and numbers that are no action's.
    CHECK(readKeyboard(bytes("0\t<F13>\n1\t<Numx>\n2\tA\n3\n-1\t<A>\n99999999\t<A>\n\n")) == Values(3, kNoKey));
    CHECK(readKeyboard({}).empty());
}

/** A game of one object, which keeps what its events are given. */
class Played {
public:
    explicit Played(const std::filesystem::path &dir) {
        makeForceCommander(dir);
        writeMadeUp(dir, {{"Resource/forcecommand/Focom Translation/keyboard.txt", "0\t<A>\r\n1\t<W>\r\n"}});
        MadeUpScript s;
        const auto keeps = [&s](const std::string &name, const Words &value) {
            constexpr uint32_t kPut = 0x5;
            const auto n = uint32_t(s.names.size());
            s.names.push_back({name, kVariable, kInt});
            s.variables.push_back({name, kInt, 0});
            return setInt(variable(n), kPut, value);
        };
        const auto of = [](uint32_t value, uint32_t member = 0) { return part(kEventFunction, value, member); };
        s.events = {
            {kEventMouse,
             {"Mouse",
              {keeps("X", of(20, 1)), keeps("Y", of(20, 2)), keeps("Past X", of(25, 1)), keeps("Past Y", of(25, 2)),
               keeps("Right By", of(30, 1)), keeps("Down By", of(30, 2)), keeps("Wheel", of(35)), keeps("Left", of(40)),
               keeps("Middle", of(45)), keeps("Right", of(50))}}}};
        const auto action = uint32_t(s.names.size());
        s.names.push_back({"Action", kVariable, kInt});
        s.variables.push_back({"Action", kInt, 7});
        constexpr uint32_t kKeyboard = 0x398;
        constexpr uint32_t kMouse = 0x39d;
        s.events.push_back({kEventKey, {"Key", {{kKeyboard, join({{0xa}, of(10), variable(action)})}}}});
        const auto turn = [](uint32_t library, uint32_t which, uint32_t on) {
            return MadeUpLine{library, {which, kBool << 16 | kValue, on, 0xffffffff}};
        };
        s.messages = {{{}, {"Off", {turn(kMouse, 0xa, 0), turn(kKeyboard, 0x32, 0)}}},
                      {{}, {"On", {turn(kMouse, 0xa, 1), turn(kKeyboard, 0x32, 1)}}}};
        const Bytes code = makeScript(s);
        const std::string first = "Force Commander/Game/GameLoader/";
        const std::vector<uint8_t> main = makeRpk({{first + "info.pro", property("id", "1 2 3")},
                                                   {first + "code.bin", std::string(code.begin(), code.end())}});
        writeMadeUp(dir, {{kMainArchive, std::string(main.begin(), main.end())}});
        CHECK(!files.open(dir) && !game.start(dir / "saves"));
    }
    void send(const std::string &message) { CHECK(game.machine().call(object(), message)); }
    Values kept(std::initializer_list<const char *> names) {
        Values out;
        for (const char *name : names)
            out.push_back(int32_t(object().data[object().is->slot(kVariable, kInt, name)->offset]));
        return out;
    }
    ScriptObject &object() { return *game.machine().objects().at(0); }

    GameFiles files;
    NativeGame game{files};
};

void testMouse(const std::filesystem::path &dir) {
    Played p(dir);
    p.game.moveMouse(0.5f, 0.25f);
    CHECK((p.kept({"X", "Y", "Right By", "Down By"}) == Values{1600, 600, 400, 150}));
    // Four points to each of its counts, with parts of one kept.
    p.game.pushMouse(-2.5f, 10);
    CHECK((p.kept({"X", "Y", "Right By", "Down By", "Past X"}) == Values{1592, 640, -2, 10, 0}));
    p.game.pushMouse(-0.5f, 0);
    CHECK((p.kept({"X", "Right By", "Down By"}) == Values{1588, -1, 0}));
    p.game.pushMouse(500, -200);
    CHECK((p.kept({"X", "Y", "Right By", "Past X", "Past Y"}) == Values{3200, 0, 500, 388, -160}));
    // A button is pressed or let go for one event, and held or up after it.
    p.game.pressMouse(NativeGame::Button::kRight, true);
    CHECK((p.kept({"Left", "Middle", "Right", "Right By"}) == Values{0, 0, 1, 0}));
    p.game.pressMouse(NativeGame::Button::kMiddle, true);
    CHECK((p.kept({"Left", "Middle", "Right"}) == Values{0, 1, 2}));
    p.game.pressMouse(NativeGame::Button::kRight, false);
    p.game.turnWheel(-2);
    CHECK((p.kept({"Middle", "Right", "Wheel"}) == Values{2, 0, -2}));
}

void testKeys(const std::filesystem::path &dir) {
    Played p(dir);
    const auto press = [&p](uint32_t key) {
        p.game.pressKey(key, true, {});
        return p.kept({"Action"})[0];
    };
    CHECK(press('W') == 1 && press('A') == 0 && press('B') == -1);
    p.send("Off");
    p.game.moveMouse(1, 1);
    CHECK(press('W') == -1 && p.kept({"X"})[0] == 0);
    p.send("On");
    p.game.moveMouse(0.5f, 1);
    CHECK(press('W') == 1 && p.kept({"X"})[0] == 1600 && p.game.machine().unsupported().empty());
}

} // namespace

static Event keyEvent(uint32_t key, bool down, uint16_t mods = 0) {
    Event e;
    e.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    e.key = key;
    e.mods = mods;
    return e;
}

void testActions(const std::filesystem::path &) {
    Controls plain({});
    const auto one = [](Controls &c, bool isKey, uint32_t code, bool down) {
        const std::vector<Controls::Change> now = c.changes();
        return now.size() == 1 && now[0].isKey == isKey && now[0].code == code && now[0].down == down;
    };
    CHECK(plain.event(keyEvent('w', true)) && one(plain, true, 'W', true) && plain.changes().empty());
    CHECK(plain.event(keyEvent('w', false)) && one(plain, true, 'W', false));
    // With Ctrl it's the same action; the game itself asks for the rest.
    CHECK(plain.event(keyEvent('3', true, keymod::kCtrl)) && one(plain, true, '3', true));
    CHECK(!plain.event(keyEvent('m', true)) && plain.changes().empty());
    Event click;
    click.type = EventType::kMouseDown;
    click.button = MouseButton::kRight;
    CHECK(plain.event(click) && one(plain, false, uint32_t(NativeGame::Button::kRight), true));

    // By a controller, the wheel and another key; the game's list has another key for it too.
    Controls bound({{"binding.camera.forward", "pad:GamepadFaceUp"},
                    {"binding.camera.zoom_in", "wheel:up"},
                    {"binding.game.select", "key:M"},
                    {"binding.units.group_1", "key:Ctrl+J"}});
    std::vector<int32_t> keys(51, kNoKey);
    keys[2] = 0x26;
    bound.setKeyboard(keys);
    GamepadState pad;
    pad.buttons = 1u << 3;
    bound.controllers({&pad, nullptr});
    CHECK(one(bound, true, 0x26, true));
    bound.controllers({nullptr, nullptr});
    CHECK(one(bound, true, 0x26, false));
    // What it had before does nothing.
    CHECK(!bound.event(keyEvent('w', true)) && bound.changes().empty() && bound.isAnActions(0x26));
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = 1;
    CHECK(bound.event(wheel) && one(bound, true, 'G', true) && one(bound, true, 'G', false));
    CHECK(bound.event(keyEvent('m', true)) && one(bound, false, uint32_t(NativeGame::Button::kLeft), true));
    CHECK(bound.event(keyEvent('m', false)) && one(bound, false, uint32_t(NativeGame::Button::kLeft), false));
    CHECK(bound.event(keyEvent('j', true, keymod::kCtrl)) && one(bound, true, '1', true));
    pad = {};
    pad.axes[0] = -1;
    bound.controllers({&pad, nullptr});
    CHECK(bound.push() == (std::array<float, 2>{-1, 0}));
}

// A saved game goes on with the files it was made with, and not with an update's.
void testOtherFiles(const std::filesystem::path &dir) {
    Played p(dir);
    const std::vector<uint8_t> saved = p.game.save();
    CHECK(!p.game.load(saved));
    const std::vector<uint8_t> update = makeRpk({{"New/a.txt", "new"}});
    writeMadeUp(dir, {{kPatchArchive, std::string(update.begin(), update.end())}});
    Played updated(dir);
    CHECK(updated.game.load(saved).message == "The saved game is from another version of the game");
}

const reluva::test::Suite kSuite("gamepp.unit.input", {{"actions", testActions},
                                                       {"keyboard", testKeyboard},
                                                       {"mouse", testMouse},
                                                       {"keys", testKeys},
                                                       {"other files", testOtherFiles}});
