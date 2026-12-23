// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// NFS III's 13 keys: config.dat's records read and written, kept in step
// with the launcher, and launcher keys moved onto the game's in play. NFS
// II SE's 10: read from its config.dat, or its defaults without one.
//
//   reluva-tests nfs.unit.controls

#include "engines/nfs/nfs2se/controls.h"
#include "engines/nfs/nfs3/controls.h"
#include "common/events.h"
#include "common/native_key_translation.h"
#include "tests/support/native_binding_contract.h"

#include <fstream>
#include <iterator>

using namespace reluva;
using namespace reluva::nfs::nfs3;

namespace {

// A config.dat as the game writes it, its keys the defaults.
std::string defaultConfig() {
    std::string bytes(kConfigSize, '\0');
    bytes[0] = char(kConfigSize & 0xff);
    bytes[1] = char(kConfigSize >> 8);
    // The records of the maintainer's own config.dat.
    const uint8_t records[13][4] = {{4, 0x4d, 0, 0},   {4, 0x4b, 0, 0},   {4, 0x48, 0, 0},   {4, 0x50, 0, 0},
                                    {4, 0x39, 0, ' '}, {4, 0x1e, 0, 'A'}, {4, 0x2c, 0, 'Z'}, {4, 0x2e, 0, 'C'},
                                    {4, 0x23, 0, 'H'}, {4, 0x30, 0, 'B'}, {4, 0x13, 0, 'R'}, {4, 0x1f, 0, 'S'},
                                    {4, 0x26, 0, 'L'}};
    for (size_t i = 0; i < 13; ++i)
        for (size_t b = 0; b < 4; ++b)
            bytes[kKeysAt + 4 * i + b] = char(records[i][b]);
    return bytes;
}

std::string readAll(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

void writeAll(const std::filesystem::path &file, const std::string &bytes) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << bytes;
}

void testRecords(const std::filesystem::path &tmp) {
    std::map<std::string, int> keys;
    CHECK(readKeys(defaultConfig(), keys));
    for (const auto &control : keyControls())
        CHECK(keys.at(control.id) == control.scan);
    CHECK(!readKeys(defaultConfig().substr(1), keys));
    // A record that isn't a key the launcher can name stays the game's.
    auto joystick = defaultConfig();
    joystick[kKeysAt + 4 * 2] = 2;
    CHECK(readKeys(joystick, keys) && keys.at("gas") == -1 && keys.at("brake") == 0x50);

    const auto actions = keyboardActions();
    CHECK(actions.size() == 13);
    // The arrows and the keypad's digits are one key to the game.
    CHECK((actions[0].defaultBindings == std::vector<std::string>{"key:RightArrow", "key:Keypad6"}));
    CHECK(tokensScan({"key:Keypad8", "key:UpArrow"}) == 0x48 && tokensScan({"key:UpArrow"}) == 0x48);
    CHECK(tokensScan({"key:Keypad5"}) == 0x4c && tokensScan({"key:Delete"}) == 0x53);
    CHECK((actions[4].defaultBindings == std::vector<std::string>{"key:Space"}));
    CHECK(tokensScan({"key:LeftCtrl", "key:RightCtrl"}) == 0x1d);
    CHECK(tokensScan({"key:LeftCtrl"}) == 0x1d && tokensScan({"key:Comma"}) == 0x33);
    // Keys the Controls menu refuses.
    CHECK(tokensScan({"key:LeftShift", "key:RightShift"}) == -1 && tokensScan({"key:1"}) == -1 &&
          tokensScan({"key:F1"}) == -1);
    CHECK(tokensScan({}) == -1 && tokensScan({"key:UpArrow", "key:UpArrow"}) == -1);
    CHECK(tokensScan({"key:K", "key:J"}) == -1);
    CHECK(tokensScan({"key:Escape"}) == -1);
    CHECK(scanKeyName(0x48) == "kp8" && scanKeyName(0x10) == "q");

    // The install's file, named in its own case; the game's writes kept apart.
    const auto install = tmp / "nfs3-install";
    const auto overlay = tmp / "nfs3-save";
    std::filesystem::remove_all(install);
    std::filesystem::remove_all(overlay);
    writeAll(install / "fedata" / "CONFIG" / "Config.dat", defaultConfig());
    CHECK(configFile(install, overlay, false) == install / "fedata" / "CONFIG" / "Config.dat");
    KeyBindingAdapter adapter(install, overlay);
    const auto before = adapter.readBindings();
    CHECK(before.size() == 13);
    CHECK((before.at("binding.keyboard.shift_up") == std::vector<std::string>{"key:A"}));
    // Shift up to Q, as the maintainer's own change in the game's menu wrote it.
    CHECK(adapter.applyBindings(before, {{"binding.keyboard.shift_up", {"key:Q"}}}));
    CHECK(readAll(install / "fedata" / "CONFIG" / "Config.dat") == defaultConfig());
    const auto written = configFile(install, overlay, false);
    CHECK(written.parent_path().parent_path().parent_path() == overlay);
    auto expected = defaultConfig();
    expected[kKeysAt + 4 * 5 + 1] = 0x10;
    expected[kKeysAt + 4 * 5 + 3] = 'Q';
    CHECK(readAll(written) == expected);
    // Two actions swap keys.
    const auto moved = adapter.readBindings();
    CHECK(adapter.applyBindings(moved, {{"binding.keyboard.gas", {"key:DownArrow", "key:Keypad2"}},
                                        {"binding.keyboard.brake", {"key:UpArrow", "key:Keypad8"}}}));
    CHECK(!adapter.applyBindings(adapter.readBindings(), {{"binding.keyboard.gas", {"key:Q"}}}));
    // The menu's refusals: Shift, a digit, F1.
    CHECK(!adapter.canApplyBindings(adapter.readBindings(),
                                    {{"binding.keyboard.horn", {"key:LeftShift", "key:RightShift"}}}));
    CHECK(!adapter.canApplyBindings(adapter.readBindings(), {{"binding.keyboard.horn", {"key:1"}}}));
    CHECK(!adapter.canApplyBindings(adapter.readBindings(), {{"binding.keyboard.horn", {"key:F1"}}}));
}

// An export as the launcher captures keys: one arrow, not its pair; Comma.
void testExport(const std::filesystem::path &tmp) {
    const auto install = tmp / "nfs3-export-install";
    const auto overlay = tmp / "nfs3-export-save";
    std::filesystem::remove_all(install);
    std::filesystem::remove_all(overlay);
    writeAll(install / "FeData" / "config" / "config.dat", defaultConfig());
    Config config;
    const auto path = tmp / "nfs3-export.ini";
    std::filesystem::remove(path);
    CHECK(!config.load(path));
    config.set("nfs3", "engine", "nfs");
    config.set("nfs3", "binding.keyboard.brake", "key:UpArrow");
    config.set("nfs3", "binding.keyboard.gas", "key:W");
    config.set("nfs3", "binding.keyboard.horn", "key:Comma");
    config.queueBindingAuthority("nfs3", "launcher");
    const auto actions = keyboardActions();
    bool blocked = false;
    auto session = [&](bool entering) {
        KeyBindingAdapter native(install, overlay);
        native.preferBindings(input::ConfigBindingAdapter(config, "nfs3", actions).readBindings());
        return input::synchronizeNativeBindings(config, "nfs3", actions, native, entering, blocked);
    };
    CHECK(session(true) && !blocked);
    const auto written = readAll(configFile(install, overlay, false));
    CHECK(written.substr(kKeysAt + 4 * 2, 12) == std::string("\x04\x11\x00\x57\x04\x48\x00\x00\x04\x39\x00\x20", 12));
    CHECK(written.substr(kKeysAt + 4 * 8, 4) == std::string("\x04\x33\x00\x2c", 4));
    // Back from the game, nothing to change either way.
    CHECK(session(false) && !blocked);
    CHECK(readAll(configFile(install, overlay, false)) == written);
    CHECK(config.get("nfs3", "binding.keyboard.brake") == "key:UpArrow");

    // Two keys for one action, as adding a binding to the default gave:
    // refused, and the outcome names the action.
    config.set("nfs3", "binding.keyboard.horn", "key:Comma;key:M");
    CHECK(!session(true));
    CHECK(config.bindingSyncOutcome("nfs3").find("Horn") != std::string::npos);
    CHECK(readAll(configFile(install, overlay, false)) == written);
    CHECK(keyboardActions()[12].oneBinding);
    // The launcher binds and removes an arrow with its keypad digit.
    CHECK((input::boundWith(keyboardActions()[0], "key:RightArrow") ==
           std::vector<std::string>{"key:RightArrow", "key:Keypad6"}));
    CHECK((input::boundWith(keyboardActions()[0], "key:Keypad5") == std::vector<std::string>{"key:Keypad5"}));
}

void testTranslation() {
    input::NativeKeyTranslation keys;
    std::map<std::string, int> read;
    CHECK(readKeys(defaultConfig(), read));
    std::map<std::string, std::vector<int>> native;
    for (const auto &[id, scan] : read)
        native[id] = {scan};
    keys.setNative(native);
    auto press = [&](uint32_t key) { return keys.press(key, keyScan(key)); };
    CHECK(!press(key::kUp));
    keys.configure({{"gas", {"key:W"}}, {"handbrake", {"key:UpArrow", "key:Keypad8"}}});
    // W sends the game's gas and itself; Up and keypad 8, both the game's
    // gas key, now its handbrake (Space).
    CHECK((press('w') == std::vector<int>{0x48, 0x11}));
    CHECK((press(key::kUp) == std::vector<int>{0x39}));
    CHECK((press(key::kKp0 + 8) == std::vector<int>{0x39}));
    // Space, the handbrake's own, does nothing; R is as it was.
    CHECK((press(key::kSpace) == std::vector<int>{}));
    CHECK(!press('r'));
    CHECK((keys.release('w') == std::vector<int>{0x48, 0x11}));
    CHECK(!keys.release('w'));
    CHECK(!keys.release('r'));
    CHECK(keyScan('q') == 0x10 && keyScan(key::kEscape) == -1 && keyScan(key::kUp) == 0x48);
}

// Keyboard actions bound to a mouse button or a controller press the
// game's key for the action while held; their keys are left to the
// translation.
void testKeyActions() {
    std::map<std::string, int> native;
    CHECK(readKeys(defaultConfig(), native));
    KeyActions actions;
    const auto reserved = actions.configure({{"binding.keyboard.horn", "key:Comma;mouse:right"},
                                             {"binding.keyboard.handbrake", "pad:GamepadFaceDown"},
                                             {"binding.keyboard.look_back", "pad2:GamepadFaceUp"},
                                             {"binding.keyboard.gas", "key:W"}});
    CHECK((reserved == std::vector<std::string>{"pad:GamepadFaceDown", "mouse:right", "pad2:GamepadFaceUp"}));
    CHECK(!actions.empty());
    using Sent = std::vector<std::pair<uint8_t, bool>>;
    CHECK(actions.update(native, true).empty());

    Event click;
    click.type = EventType::kMouseDown;
    click.button = MouseButton::kRight;
    actions.input().event(click);
    CHECK((actions.update(native, true) == Sent{{uint8_t(native.at("horn")), true}}));
    CHECK(actions.update(native, true).empty()); // held: sent once
    click.type = EventType::kMouseUp;
    actions.input().event(click);
    CHECK((actions.update(native, true) == Sent{{uint8_t(native.at("horn")), false}}));

    // Player 1's button, then player 2's.
    GamepadState pad;
    pad.buttons = 1u << 0;
    actions.input().controller(0, &pad);
    CHECK((actions.update(native, true) == Sent{{uint8_t(native.at("handbrake")), true}}));
    GamepadState second;
    second.buttons = 1u << 3;
    actions.input().controller(1, &second);
    CHECK((actions.update(native, true) == Sent{{uint8_t(native.at("look_back")), true}}));
    // Out of focus, or let go of all at once, every key held is released.
    CHECK((actions.update(native, false) ==
           Sent{{uint8_t(native.at("handbrake")), false}, {uint8_t(native.at("look_back")), false}}));
    // Back in focus, both still held are pressed again.
    CHECK(actions.update(native, true).size() == 2);
    actions.input().controller(1, nullptr);
    CHECK((actions.update(native, true) == Sent{{uint8_t(native.at("look_back")), false}}));
    CHECK((actions.releaseAll() == std::vector<uint8_t>{uint8_t(native.at("handbrake"))}));
    CHECK(actions.releaseAll().empty());

    // Keys alone leave nothing to do.
    KeyActions keys;
    CHECK(keys.configure({{"binding.keyboard.gas", "key:W"}}).empty() && keys.empty());
}

void testContract(const std::filesystem::path &tmp) {
    const auto install = tmp / "nfs3-contract-install";
    const auto overlay = tmp / "nfs3-contract-save";
    std::filesystem::remove_all(install);
    std::filesystem::remove_all(overlay);
    writeAll(install / "FeData" / "config" / "config.dat", defaultConfig());
    test::NativeBindingFixture f;
    f.name = "nfs3";
    f.actions = keyboardActions();
    f.open = [install, overlay] { return std::make_unique<KeyBindingAdapter>(install, overlay); };
    f.stored = [install, overlay] { return readAll(configFile(install, overlay, false)); };
    f.action = "binding.keyboard.gas";
    f.setBehind = [install, overlay, action = f.action](const std::vector<std::string> &keys) {
        KeyBindingAdapter menu(install, overlay);
        CHECK(menu.applyBindings(menu.readBindings(), {{action, keys}}));
    };
    f.freeKeys = {"key:K"};
    f.otherFreeKeys = {"key:J"};
    f.takenKeys = {"key:Escape"}; // the game's own
    f.unbinds = false;
    f.spareKeys = {"key:G"};
    test::checkNativeAdapter(f);
    test::checkNativeSynchronization(tmp, f);
}

// NFS II SE's config.dat as the game wrote it, Shift Up changed in its
// menu from A to Q, and its stand-in before the game first exits.
void testNfs2seKeys(const std::filesystem::path &tmp) {
    namespace se = nfs::nfs2se;
    std::string bytes(se::kConfigSize, '\0');
    const uint8_t records[10][4] = {{4, 0x4b, 0, 0},   {4, 0x4d, 0, 0},   {4, 0x48, 0, 0},   {4, 0x50, 0, 0},
                                    {4, 0x30, 0, 'B'}, {4, 0x2e, 0, 'C'}, {4, 0x39, 0, ' '}, {4, 0x23, 0, 'H'},
                                    {4, 0x10, 0, 'Q'}, {4, 0x2c, 0, 'Z'}};
    for (int i = 0; i < 10; ++i)
        for (int b = 0; b < 4; ++b)
            bytes[se::kKeysAt + 4 * i + b] = char(records[i][b]);
    auto keys = se::readKeys(bytes);
    CHECK(keys.size() == 10 && keys.at("shift_up") == 0x10 && keys.at("look_behind") == 0x30 &&
          keys.at("handbrake") == 0x39 && keys.at("steer_left") == 0x4b);
    bytes[se::kKeysAt + 4 * 7] = 2; // not a key's record
    CHECK(se::readKeys(bytes).at("horn") == -1);
    keys = se::readKeys("nfs2\r\n");
    CHECK(keys.at("shift_up") == 0x1e && keys.at("accelerate") == 0x48 && keys.at("horn") == 0x23);

    const auto actions = se::keyboardActions();
    CHECK(actions.size() == 10 && actions[0].id == "steer_left" && actions[0].context == "keyboard");
    CHECK((actions[5].defaultBindings == std::vector<std::string>{"key:A"}));
    CHECK((actions[2].defaultBindings == std::vector<std::string>{"key:UpArrow", "key:Keypad8"}));
    CHECK((input::boundWith(actions[2], "key:Keypad8") == std::vector<std::string>{"key:Keypad8", "key:UpArrow"}));
    // The arrows by their own names, as the game's defaults name them.
    CHECK(se::scanKeyName(0x48) == "up" && se::scanKeyName(0x52) == "insert" && se::scanKeyName(0x10) == "q");

    // The copy the game writes, in the save folder, over the install's.
    writeAll(tmp / "install/FeData/pc/config/CONFIG.DAT", "nfs2\r\n");
    CHECK(se::configFile(tmp / "install", tmp / "save") == tmp / "install/FeData/pc/config/CONFIG.DAT");
    writeAll(tmp / "save/FeData/pc/config/CONFIG.DAT", bytes);
    CHECK(se::configFile(tmp / "install", tmp / "save") == tmp / "save/FeData/pc/config/CONFIG.DAT");
    CHECK(se::configFile(tmp / "nothing", {}).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("nfs.unit.controls", {
                                    {"config.dat key records", testRecords},
                                    {"launcher keys in play", [](const std::filesystem::path &) { testTranslation(); }},
                                    {"keyboard actions on the mouse and controllers",
                                     [](const std::filesystem::path &) { testKeyActions(); }},
                                    {"native binding contract", testContract},
                                    {"export as the launcher captures", testExport},
                                    {"nfs2se's config.dat", testNfs2seKeys},
                                });
