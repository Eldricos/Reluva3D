// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Streets of SimCity's controls: its commands as launcher actions, input.cfg
// read and written as the game does, and the Controls page's keys kept in
// step with the launcher's.
//
//   reluva-tests sparkal.unit.controls

#include "common/events.h"
#include "engines/registry.h"
#include "engines/sparkal/controls.h"
#include "engines/sparkal/detection.h"

#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace reluva;
using namespace reluva::sparkal;

namespace {

std::vector<uint8_t> fileBytes(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void writeBytes(const std::filesystem::path &file, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

// Every command a key gives is an action, with the game's keys; the
// engine offers them.
void testActions() {
    const auto actions = keyboardActions();
    CHECK(actions.size() == gameCommands().size());
    const auto find = [&](const std::string &id) {
        return std::find_if(actions.begin(), actions.end(), [&](const auto &a) { return a.id == id; });
    };
    CHECK(find("accelerate") != actions.end() &&
          find("accelerate")->defaultBindings == std::vector<std::string>{"key:UpArrow"});
    CHECK(find("fire") != actions.end() && find("fire")->defaultBindings == std::vector<std::string>{"key:Space"});
    CHECK(find("zoom_in") != actions.end() &&
          find("zoom_in")->defaultBindings == std::vector<std::string>{"key:Equal"});
    CHECK(find("help") != actions.end() && find("help")->defaultBindings == std::vector<std::string>{"key:F1"});
    // The page's alone are synced.
    const auto page = pageActions();
    CHECK(page.size() == 15);
    CHECK(std::none_of(page.begin(), page.end(), [](const auto &a) { return a.id == "help"; }));
    const MetaEngine *engine = findEngine("sparkal");
    CHECK(engine && engine->inputActions(kStreetsId).size() == actions.size());
    CHECK(engine && engine->gameplayCapabilities(kStreetsId).actionBindings);
}

// Virtual keys and the launcher's names, both ways; Enter's two keys are
// one to the game.
void testKeys() {
    CHECK(virtualKeyTokens(0x26) == std::vector<std::string>{"key:UpArrow"});
    CHECK(virtualKeyTokens('Q') == std::vector<std::string>{"key:Q"});
    const auto enter = virtualKeyTokens(0x0d);
    CHECK(enter.size() == 2 && std::count(enter.begin(), enter.end(), "key:KeypadEnter") == 1);
    CHECK(tokenVirtualKey("key:F") == 'F' && tokenVirtualKey("key:Equal") == 0xbb);
    CHECK(tokenVirtualKey("mouse:left") == -1);
    CHECK(keyVirtualKey(key::kUp) == 0x26 && virtualKeyKey(0x26) == key::kUp);
    CHECK(virtualKeyKey('Q') == 'q');
    CHECK(reservedKey(0x1b) && reservedKey(0x10) && reservedKey(0x90) && !reservedKey('Q'));
}

// The file as the game writes it, and reads it back; what it keeps.
void testFile() {
    const std::vector<uint8_t> bytes = writeInputConfig(defaultRecords());
    CHECK(bytes.size() == 28 + 39 * 32);
    CHECK(std::equal(bytes.begin(), bytes.begin() + 4, "MIFF") &&
          std::equal(bytes.begin() + 8, bytes.begin() + 16, "TUCSTUCS"));
    CHECK(bytes[20] == (28 + 39 * 32) % 256 && bytes[21] == (28 + 39 * 32) / 256);
    const auto read = readInputConfig(bytes);
    CHECK(read && *read == defaultRecords());
    CHECK(!readInputConfig({'M', 'I', 'F', 'F'}));
    std::vector<uint8_t> other = bytes;
    other[8] = 'X';
    CHECK(!readInputConfig(other));
    CHECK(keptRecord({0, 5, 'Q', 0, 0, 0}) && keptRecord({1, 37, 1, 0, 0, 0}));
    CHECK(!keptRecord({0, 5, 0x1b, 0, 0, 0}));  // Esc, reserved
    CHECK(!keptRecord({0, 18, 0xe1, 1, 1, 0})); // a modifier, and a command the page doesn't set
    CHECK(!keptRecord({0, 17, 'Q', 0, 0, 0}));
    CHECK(!keptRecord({2, 2, 14, 0, 0, 0})); // past a joystick's inputs
    CHECK(!keptRecord({5, 2, 1, 0, 0, 0}));
    // The game's keys: the defaults, the records', and the fixed.
    const auto defaults = commandKeys(std::nullopt);
    CHECK(defaults.at("accelerate") == std::vector<int>{0x26} && defaults.at("help") == std::vector<int>{0x70});
    auto records = defaultRecords();
    records.push_back({0, 5, 'Q', 0, 0, 0});
    records.push_back({0, 6, 0x1b, 0, 0, 0}); // dropped, as the game drops it
    const auto keys = commandKeys(records);
    CHECK(keys.at("accelerate") == (std::vector<int>{0x26, 'Q'}) && keys.at("brake") == std::vector<int>{0x28});
}

// The game's file in the save folder before the install's; none, its defaults.
void testFiles(const std::filesystem::path &tmp) {
    const auto save = tmp / "save";
    const auto install = tmp / "game";
    std::filesystem::create_directories(save);
    std::filesystem::create_directories(install);
    CHECK(inputConfigFile(save, install, false).empty());
    CHECK(inputConfigFile(save, install, true) == save / "input.cfg");
    CHECK(!readGameRecords(save, install));
    auto records = defaultRecords();
    records.push_back({0, 2, 'Q', 0, 0, 0});
    writeBytes(install / "INPUT.CFG", writeInputConfig(records));
    CHECK(inputConfigFile(save, install, false) == install / "INPUT.CFG");
    CHECK(readGameRecords(save, install) == records);
    writeBytes(save / "input.cfg", writeInputConfig(defaultRecords()));
    CHECK(readGameRecords(save, install) == defaultRecords());
}

// Sync: the game's defaults read with no file; a change written as the
// page writes it, keys moving between commands; what the page refuses.
void testAdapter(const std::filesystem::path &tmp) {
    const auto save = tmp / "save";
    std::filesystem::create_directories(save);
    InputConfigBindingAdapter adapter(save, tmp / "game");
    const input::BindingSnapshot before = adapter.readBindings();
    CHECK(before.size() == 15);
    CHECK(before.count("binding.keyboard.fire") &&
          before.at("binding.keyboard.fire") == std::vector<std::string>{"key:Space"});
    CHECK(!before.count("binding.keyboard.help"));

    // Refused: a reserved key, another command's, a mouse button, a fixed command.
    CHECK(!adapter.canApplyBindings(before, {{"binding.keyboard.fire", {"key:Escape"}}}));
    CHECK(!adapter.canApplyBindings(before, {{"binding.keyboard.fire", {"key:T"}}}));
    CHECK(!adapter.canApplyBindings(before, {{"binding.keyboard.fire", {"mouse:left"}}}));
    CHECK(!adapter.canApplyBindings(before, {{"binding.keyboard.help", {"key:F2"}}}));
    // Fire and Target swapping keys, at once.
    const input::BindingSnapshot changes = {{"binding.keyboard.fire", {"key:T"}},
                                            {"binding.keyboard.target", {"key:Space", "key:F"}}};
    CHECK(adapter.canApplyBindings(before, changes));
    CHECK(!std::filesystem::exists(save / "input.cfg"));
    CHECK(adapter.applyBindings(before, changes));
    const auto written = readInputConfig(fileBytes(save / "input.cfg"));
    CHECK(written && written->size() == 40);
    if (written) {
        // The joysticks' records stay; the new keys go last.
        CHECK(std::count_if(written->begin(), written->end(), [](const auto &r) { return r.device != 0; }) == 24);
        CHECK(std::find(written->begin(), written->end(), InputRecord{0, 2, 0x20, 0, 0, 3}) == written->end());
        CHECK(written->back() == (InputRecord{0, 16, 'F', 0, 0, 0}));
        const auto keys = commandKeys(written);
        CHECK(keys.at("fire") == std::vector<int>{'T'} && keys.at("target") == (std::vector<int>{0x20, 'F'}));
    }
    const input::BindingSnapshot after = adapter.readBindings();
    CHECK(after.at("binding.keyboard.fire") == std::vector<std::string>{"key:T"});
    // A second adapter reads the file back the same.
    CHECK(InputConfigBindingAdapter(save, tmp / "game").readBindings() == after);
    // Changed meanwhile, as by the game: nothing applied.
    writeBytes(save / "input.cfg", writeInputConfig(defaultRecords()));
    CHECK(!adapter.storageUnchanged());
    CHECK(!adapter.canApplyBindings(after, {{"binding.keyboard.fire", {"key:Q"}}}));
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.unit.controls",
                                        {
                                            {"actions", [](const std::filesystem::path &) { testActions(); }},
                                            {"keys", [](const std::filesystem::path &) { testKeys(); }},
                                            {"file", [](const std::filesystem::path &) { testFile(); }},
                                            {"files", [](const std::filesystem::path &tmp) { testFiles(tmp); }},
                                            {"adapter", [](const std::filesystem::path &tmp) { testAdapter(tmp); }},
                                        });
