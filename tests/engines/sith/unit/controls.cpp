// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Jedi Knight's keyboard controls: a player's file read and written, kept
// in step with the launcher, and launcher keys moved onto the game's in
// play.
//
//   reluva-tests sith.unit.controls

#include "engines/sith/controls.h"
#include "common/events.h"
#include "common/native_key_translation.h"
#include "tests/support/native_binding_contract.h"

#include <fstream>
#include <iterator>

using namespace reluva;
using namespace reluva::sith;

namespace {

// The controls of the maintainer's own player file as the game wrote it,
// its keys the defaults, with CRLF as the game ends its lines.
std::string playerText(const std::string &extra = {}) {
    std::string text =
        "version 1\nflags=24\n"
        "bind 0 17 0x2\nbind 0 31 0x6\nbind 0 72 0x2\nbind 0 80 0x6\nbind 0 200 0x2\nbind 0 208 0x6\n"
        "bind 1 203 0x2\nbind 1 205 0x6\nbind 1 75 0x2\nbind 1 77 0x6\nbind 1 12 0xd 0.400000\n"
        "bind 2 30 0x6\nbind 2 32 0x2\nbind 2 79 0x6\nbind 2 81 0x2\nbind 2 264 0x6\nbind 2 266 0x2\n"
        "bind 3 184 0x2\nbind 3 56 0x2\nbind 4 78 0x2\nbind 4 45 0x2\nbind 4 259 0x2\nbind 4 281 0x2\n"
        "bind 5 46 0x2\nbind 6 42 0x2\nbind 6 54 0x2\nbind 7 58 0x2\nbind 8 201 0x6\nbind 8 209 0x2\n"
        "bind 8 265 0x6\nbind 8 267 0x2\nbind 8 13 0x9 0.300000\nbind 8 14 0x1 4.000000\nbind 9 199 0x2\n"
        "bind 9 76 0x2\nbind 10 157 0x2\nbind 10 29 0x2\nbind 10 256 0x2\nbind 10 280 0x2\n"
        "bind 11 44 0x2\nbind 11 82 0x2\nbind 11 257 0x2\nbind 11 282 0x2\nbind 12 57 0x2\n"
        "bind 12 258 0x2\nbind 13 2 0x2\nbind 14 3 0x2\nbind 15 4 0x2\nbind 16 5 0x2\nbind 17 6 0x2\n"
        "bind 18 7 0x2\nbind 19 8 0x2\nbind 20 9 0x2\nbind 21 10 0x2\nbind 22 11 0x2\nbind 23 67 0x2\n"
        "bind 25 19 0x2\nbind 25 27 0x2\nbind 25 260 0x2\nbind 26 26 0x2\nbind 27 28 0x2\n"
        "bind 27 262 0x2\nbind 28 53 0x2\nbind 28 34 0x2\nbind 29 52 0x2\nbind 30 40 0x2\n"
        "bind 30 18 0x2\nbind 31 39 0x2\nbind 31 16 0x2\nbind 32 33 0x2\nbind 33 15 0x2\nbind 34 13 0x2\n"
        "bind 35 12 0x2\nbind 36 47 0x2\nbind 37 59 0x2\nbind 38 20 0x2\nbind 39 87 0x2\nbind 40 88 0x2\n"
        "bind 41 41 0x2\nbind 42 63 0x2\nbind 43 64 0x2\nbind 44 65 0x2\nbind 45 66 0x2\nbind 56 62 0x2\n"
        "bind 57 61 0x2\nbind 58 60 0x2\n" +
        extra + "end.\nnumCutscenes 0\n";
    std::string crlf;
    for (const char c : text)
        crlf += c == '\n' ? std::string("\r\n") : std::string(1, c);
    return crlf;
}

std::string readAll(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

void writeAll(const std::filesystem::path &file, const std::string &bytes) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << bytes;
}

std::string without(std::string text, const std::string &line) {
    const auto at = text.find(line + "\r\n");
    CHECK(at != std::string::npos);
    return text.erase(at, line.size() + 2);
}

void testPlayerFile(const std::filesystem::path &tmp) {
    const auto keys = readPlayerKeys(playerText());
    CHECK((keys.at("forward") == std::vector<int>{0x11, 0x48, 0xc8}));
    CHECK((keys.at("back") == std::vector<int>{0x1f, 0x50, 0xd0}));
    CHECK((keys.at("slide_left") == std::vector<int>{0x1e, 0x4f}));
    // Joystick lines and an axis's own (12, an axis, not Minus) aren't keys.
    CHECK((keys.at("turn_left") == std::vector<int>{0xcb, 0x4b}));
    CHECK((keys.at("fire1") == std::vector<int>{0x9d, 0x1d}));
    CHECK(!keys.count("force_healing"));
    CHECK(readPlayerKeys("bind 0 17 0x2\n").empty());
    for (const auto &function : keyFunctions()) {
        std::vector<int> read;
        if (const auto found = keys.find(function.id); found != keys.end())
            read = found->second;
        CHECK(read == function.defaults);
    }
    CHECK(keyboardActions().size() == keyFunctions().size());
    CHECK(scanToken(0xc8) == "key:UpArrow" && tokenScan("key:Keypad8") == 0x48 && tokenScan("key:Escape") == -1);
    CHECK(keyScan(key::kUp) == 0xc8 && keyScan('w') == 0x11 && keyScan(key::kKp0 + 8) == 0x48);
    CHECK(scanKey(0xc8) == key::kUp && scanKey(0x11) == 'w');

    // The only player, by its folder's name in any case; else the one the
    // registry names.
    const auto save = tmp / "jk-save";
    std::filesystem::remove_all(save);
    CHECK(playerFile(save).empty());
    writeAll(save / "Player" / "Roe" / "roe.PLR", playerText());
    CHECK(playerFile(save) == save / "Player" / "Roe" / "roe.PLR");
    writeAll(save / "Player" / "kyle" / "kyle.plr", playerText());
    CHECK(playerFile(save).empty());
    writeAll(save / "registry.txt", "Version\t1\t302e31\nplayerShortName\t1\t6b796c65\n");
    CHECK(playerFile(save) == save / "Player" / "kyle" / "kyle.plr");
}

void testAdapter(const std::filesystem::path &tmp) {
    const auto save = tmp / "jk-adapter";
    std::filesystem::remove_all(save);
    const auto file = save / "player" / "roe" / "roe.plr";
    writeAll(file, playerText());
    PlayerBindingAdapter adapter(save);
    const auto before = adapter.readBindings();
    CHECK(before.size() == keyFunctions().size());
    CHECK((before.at("binding.keyboard.forward") == std::vector<std::string>{"key:W", "key:Keypad8", "key:UpArrow"}));
    // Up and Down off forward and back, as the maintainer's change on the
    // Controls page wrote it.
    CHECK(adapter.applyBindings(before, {{"binding.keyboard.forward", {"key:W", "key:Keypad8"}},
                                         {"binding.keyboard.back", {"key:S", "key:Keypad2"}}}));
    CHECK(readAll(file) == without(without(playerText(), "bind 0 200 0x2"), "bind 0 208 0x6"));
    // Added back, after the function's last line.
    CHECK(adapter.applyBindings(adapter.readBindings(),
                                {{"binding.keyboard.forward", {"key:W", "key:Keypad8", "key:UpArrow"}},
                                 {"binding.keyboard.back", {"key:S", "key:Keypad2", "key:DownArrow"}}}));
    CHECK(readAll(file) == playerText());
    // Minus moves to jump: function 1's axis line, whose 12 is an axis, isn't
    // in its way.
    CHECK(adapter.applyBindings(adapter.readBindings(), {{"binding.keyboard.view_smaller", {"key:K"}},
                                                         {"binding.keyboard.jump", {"key:Minus"}}}));
    CHECK((adapter.readBindings().at("binding.keyboard.jump") == std::vector<std::string>{"key:Minus"}));
    CHECK(readAll(file).find("bind 1 12 0xd 0.400000") != std::string::npos);
    // Taken by another action the launcher doesn't change.
    CHECK(!adapter.canApplyBindings(adapter.readBindings(), {{"binding.keyboard.jump", {"key:W"}}}));
    // Eight a function, as the Controls page allows, and no more.
    CHECK(adapter.canApplyBindings(
        adapter.readBindings(),
        {{"binding.keyboard.duck", {"key:B", "key:H", "key:J", "key:N", "key:M", "key:O", "key:P", "key:I"}}}));
    CHECK(!adapter.canApplyBindings(
        adapter.readBindings(), {{"binding.keyboard.duck",
                                  {"key:B", "key:H", "key:J", "key:N", "key:M", "key:O", "key:P", "key:I", "key:U"}}}));
    // No player to keep in step: nothing read, nothing written.
    CHECK(PlayerBindingAdapter(tmp / "jk-none").readBindings().empty());
}

void testTranslation() {
    input::NativeKeyTranslation keys;
    keys.setNative(readPlayerKeys(playerText()));
    auto press = [&](uint32_t key) { return keys.press(key, keyScan(key)); };
    keys.configure({{"jump", {"key:J"}}});
    // J sends the game's jump (keypad -, its first) and itself; X, the
    // game's own jump key, does nothing.
    CHECK((press('j') == std::vector<int>{0x4e, 0x24}));
    CHECK((press('x') == std::vector<int>{}));
    CHECK(!press('w'));
    CHECK((keys.release('j') == std::vector<int>{0x4e, 0x24}));
}

void testContract(const std::filesystem::path &tmp) {
    const auto save = tmp / "jk-contract";
    std::filesystem::remove_all(save);
    const auto file = save / "player" / "roe" / "roe.plr";
    // H on function 24, which the Controls page doesn't list.
    writeAll(file, playerText("bind 24 35 0x2\n"));
    test::NativeBindingFixture f;
    f.name = "jk";
    f.actions = keyboardActions();
    f.open = [save] { return std::make_unique<PlayerBindingAdapter>(save); };
    f.stored = [file] { return readAll(file); };
    f.action = "binding.keyboard.forward";
    f.setBehind = [save, action = f.action](const std::vector<std::string> &keys) {
        PlayerBindingAdapter menu(save);
        CHECK(menu.applyBindings(menu.readBindings(), {{action, keys}}));
    };
    f.freeKeys = {"key:K", "key:J"};
    f.otherFreeKeys = {"key:N"};
    f.takenKeys = {"key:H"};
    test::checkNativeAdapter(f);
    test::checkNativeSynchronization(tmp, f);
}

} // namespace

static const reluva::test::Suite
    kSuite("sith.unit.controls",
           {
               {"player file keys", testPlayerFile},
               {"player file adapter", testAdapter},
               {"launcher keys in play", [](const std::filesystem::path &) { testTranslation(); }},
               {"native binding contract", testContract},
           });
