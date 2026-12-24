// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's commands and key files (game/controls.h), on key files made
// here as the game writes them.

#include "common/stream.h"
#include "engines/stacademy/game/controls.h"
#include "tests/support/native_binding_contract.h"
#include "tests/support/test.h"

#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stacademy;

namespace {

constexpr int kMacro = 136;      // a chat macro's command, which the launcher doesn't list
constexpr int kFirePrimary = 20; // held, and on a joystick's button
constexpr int kTractor = 21;     // typed
constexpr int kTurnLeft = 13;    // held
constexpr int kSlideLeft = 9;    // held with Shift

std::vector<uint8_t> bytesOf(const std::string &text) {
    return {text.begin(), text.end()};
}

// A few keys, the rest left out: the game's files have a line for each.
KeyFile someKeys() {
    KeyFile keys;
    CHECK(keys.parse(bytesOf("# Keys\r\n1 116 21\r\n1 319 136\r\n1 389 136\r\n3 75 13\r\n2 75 9\r\n3 56 20\r\n"
                             "3 256 20\r\n1 40 108\r\n1 27 33\r\n")));
    return keys;
}

std::vector<std::string> keysOf(const KeyFile &keys, int command) {
    std::vector<std::string> tokens;
    CHECK(keys.keysOf(command, tokens));
    return tokens;
}

using Tokens = std::vector<std::string>;

void testKeyFile(const std::filesystem::path &) {
    KeyFile keys;
    CHECK(!keys.parse({}) && !keys.parse(bytesOf("# nothing\r\n")));
    CHECK(!keys.parse(bytesOf("4 0 1\r\n")) && !keys.parse(bytesOf("1 533 1\r\n")));
    CHECK(!keys.parse(bytesOf("3 260 1\r\n")) && !keys.parse(bytesOf("1 5 156\r\n")) &&
          !keys.parse(bytesOf("1 5\r\n")));
    CHECK(keys.write() != bytesOf("") && !keys.setKeys(kTractor, {"key:Q"}));

    keys = someKeys();
    CHECK(keysOf(keys, kTractor) == Tokens{"key:T"});
    CHECK(keysOf(keys, kTurnLeft) == Tokens{"key:Keypad4"});
    CHECK(keysOf(keys, kSlideLeft) == Tokens{"key:Shift+Keypad4"});
    CHECK((keysOf(keys, kFirePrimary) == Tokens{"key:LeftAlt", "key:RightAlt"}));
    CHECK(keysOf(keys, 112).empty());

    // Whole when written, and read back the same.
    KeyFile again;
    CHECK(again.parse(keys.write()) && again.write() == keys.write());
    const auto written = keys.write();
    const std::string text(written.begin(), written.end());
    CHECK(text.rfind("# Starfleet Academy Key Bindings (do not modify)\r\n1 0 -1\r\n", 0) == 0);
    CHECK(text.find("\r\n3 75 13\r\n") != std::string::npos && text.find("\r\n2 75 9\r\n") != std::string::npos);
}

void testSetKeys(const std::filesystem::path &) {
    KeyFile keys = someKeys();
    CHECK(keys.setKeys(kTractor, {"key:Shift+Q"}));
    CHECK(keys.command(KeyFile::kTyped, 'Q') == kTractor && keys.command(KeyFile::kTyped, 't') == -1);
    CHECK(keys.setKeys(kTurnLeft, {"key:A"}) && keys.command(KeyFile::kHeld, 0x1e) == kTurnLeft);
    CHECK(keys.setKeys(kTurnLeft, {"key:Shift+A"}) && keys.command(KeyFile::kShiftHeld, 0x1e) == kTurnLeft);
    CHECK(keys.command(KeyFile::kHeld, 0x1e) == -1);
    // Its joystick button stays.
    CHECK(keys.setKeys(kFirePrimary, {}) && keysOf(keys, kFirePrimary).empty());
    CHECK(keys.command(KeyFile::kHeld, 0x100) == kFirePrimary);

    CHECK(keys.setKeys(kFirePrimary, {"key:RightCtrl", "key:LeftCtrl"}));
    CHECK(keys.command(KeyFile::kHeld, 0x1d) == kFirePrimary && keys.setKeys(kFirePrimary, {}));

    const auto before = keys.write();
    for (const Tokens &refused :
         {Tokens{"key:F2"}, Tokens{"key:Shift+2"}, Tokens{"key:Escape"}, Tokens{"mouse:left"}, Tokens{"key:Ctrl+Q"},
          Tokens{"key:LeftAlt"}, Tokens{"key:F11"}, Tokens{"key:R", "key:Y"}, Tokens{"key:Shift+A"}})
        CHECK(!keys.setKeys(kTractor, refused));
    CHECK(!keys.setKeys(kTurnLeft, {"key:Home"}) && !keys.setKeys(kTurnLeft, {"key:LeftCtrl"}));
    CHECK(!keys.setKeys(kMacro, {"key:Q"}));
    CHECK(keys.write() == before);
    // A shifted digit its page doesn't take can still go back where it was.
    CHECK(keys.setKeys(107, {}) && keys.setKeys(107, {"key:Shift+8"}));
}

void testActions(const std::filesystem::path &) {
    std::set<int> numbers;
    std::set<std::string> ids;
    std::set<std::string> taken;
    for (const Command &command : commands()) {
        CHECK(numbers.insert(command.number).second && ids.insert(command.id).second);
        CHECK(commandNamed(command.id) == &command);
        for (const std::string &key : command.keys) {
            CHECK(input::validBinding(key) && taken.insert(key).second);
            CHECK(command.held || typedCode(key) >= 0);
        }
    }
    CHECK(!commandNamed("none"));
    CHECK(bridgeActions().size() == commands().size());
    CHECK(typedCode("key:Shift+W") == 'W' && typedCode("key:w") == 'w' && typedCode("key:Shift+8") == '*');
    CHECK(typedCode("key:Escape") == 27 && typedCode("key:Alt+W") == -1 && typedCode("pad:GamepadL1") == -1);
}

void testAdapter(const std::filesystem::path &tmp) {
    const auto file = tmp / "save" / "custom.kbf";
    std::filesystem::create_directories(file.parent_path());
    CHECK(writeFile(file, someKeys().write()));
    test::NativeBindingFixture f;
    f.name = "stacademy";
    f.actions = bridgeActions();
    f.open = [tmp] { return std::make_unique<KeyFileAdapter>(tmp / "game", tmp / "save"); };
    f.stored = [file] {
        std::vector<uint8_t> bytes;
        readFile(file, bytes);
        return std::string(bytes.begin(), bytes.end());
    };
    f.action = "binding.bridge.tractor";
    f.setBehind = [tmp, action = f.action](const Tokens &keys) {
        KeyFileAdapter page(tmp / "game", tmp / "save");
        CHECK(page.applyBindings(page.readBindings(), {{action, keys}}));
    };
    f.freeKeys = {"key:K"};
    f.otherFreeKeys = {"key:J"};
    f.takenKeys = {"key:F11"};
    test::checkNativeAdapter(f);
    test::checkNativeSynchronization(tmp, f);

    // Two commands swap keys in one go.
    CHECK(writeFile(file, someKeys().write()));
    KeyFileAdapter keys(tmp / "game", tmp / "save");
    CHECK(keys.applyBindings(keys.readBindings(), {{"binding.bridge.turn_left", {"key:Shift+Keypad4"}},
                                                   {"binding.bridge.slide_left", {"key:Keypad4"}}}));
    CHECK(keys.readBindings().at("binding.bridge.slide_left") == Tokens{"key:Keypad4"});

    // With no file of the player's, and no data.dat to read the game's own from.
    KeyFileAdapter none(tmp / "game", tmp / "empty");
    CHECK(none.readBindings().empty() && !none.storageUnchanged());
}

} // namespace

static const reluva::test::Suite kSuite("stacademy.unit.controls", {{"key file", testKeyFile},
                                                                    {"set keys", testSetKeys},
                                                                    {"actions", testActions},
                                                                    {"native binding contract", testAdapter}});
