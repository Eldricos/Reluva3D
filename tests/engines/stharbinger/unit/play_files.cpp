// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The files fair play checks, on two CDs in miniature.
//
//   reluva-tests stharbinger.unit.play_files

#include "engines/registry.h"
#include "engines/stharbinger/play_files.h"
#include "tests/engines/stharbinger/fixtures.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stharbinger;
using namespace reluva::stharbinger::testing;

namespace {

void makeGame(const std::filesystem::path &one, const std::filesystem::path &two) {
    putFile(one / "DS9" / "TORPEDOS" / "CD", bytes("0"));
    putFile(one / "SSE" / "SSE.ALL", {'a', 'b', 0, 0, 0, 0, 2, 0, 0, 0});
    putFile(one / "SSE" / "SSE.LST", {0, 0, 0, 0, 2, 0, 0, 0, 10, 0, 0, 0});
    putFile(one / "SSE" / "SSE.CAT", bytes("2\r\nCC.ALL\r\nCC.LST\r\n"));
    putFile(one / "DS9" / "ANIMS" / "BOTH" / "BOTH.RLE", bytes("disc 1's"));
    putFile(one / "DS9" / "PALETTES" / "X.PAL", std::vector<uint8_t>(768, 0));
    putFile(two / "DS9" / "TORPEDOS" / "CD", bytes("1"));
    putFile(two / "DS9" / "ANIMS" / "BOTH" / "BOTH.RLE", bytes("disc 2's"));
    putFile(two / "DS9" / "SPRITES" / "HOLO" / "A.RLE", bytes("a target"));
    putFile(two / "DS9" / "MOVIES" / "HOLO.SMK", std::vector<uint8_t>(6000, 1));
    putFile(two / "DS9" / "DIALOGUE" / "DAX" / "DAX.ALL", bytes("speech"));
}

std::string sentence(const std::string &what) {
    return "The files of its " + what + " aren't a known release's.";
}

void testAltered(const std::filesystem::path &tmp) {
    makeGame(tmp / "known" / "disc1", tmp / "known" / "disc2");
    std::vector<PlayRelease> releases = {{"other", {"", "", "", ""}}, {"known", {}}};
    const auto known = playFiles(findGameParts(tmp / "known"));
    for (const PlayFiles &files : known)
        releases[1].digests.push_back(files.digest);
    CHECK(known.size() == 4 && known[0].count == 2 && known[1].count == 2 && known[2].count == 1 &&
          known[3].count == 1);
    CHECK(playRelease(known, releases) == &releases[1] && alteredPlayFiles(known, releases).empty());
    CHECK(!playRelease(known, {}) && alteredPlayFiles(known, {}).size() == 4);

    int game = 0;
    // What a change to a copy of the game is found to be.
    auto altered = [&](auto change) {
        const auto copy = tmp / std::to_string(++game);
        makeGame(copy / "disc1", copy / "disc2");
        change(copy);
        return alteredPlayFiles(playFiles(findGameParts(copy)), releases);
    };
    using Reasons = std::vector<std::string>;
    // As found under any names: disc 1's of a file on both is the one read.
    CHECK(altered([](const auto &copy) {
              std::filesystem::rename(copy / "disc1", copy / "second");
              std::filesystem::rename(copy / "disc2", copy / "first");
          }).empty());
    // A picture decides nothing.
    CHECK(altered([](const auto &copy) { putFile(copy / "disc1/DS9/PALETTES/X.PAL", bytes("green")); }).empty());
    // A target made weaker, one more, the sequence's video gone or longer.
    const Reasons sequences = {sentence("action sequences")};
    CHECK(altered([](const auto &copy) { putFile(copy / "disc2/DS9/SPRITES/HOLO/A.RLE", bytes("A target")); }) ==
          sequences);
    CHECK(altered([](const auto &copy) { putFile(copy / "disc1/DS9/SPRITES/HOLO/B.RLE", bytes("b")); }) == sequences);
    CHECK(altered([](const auto &copy) { std::filesystem::remove(copy / "disc2/DS9/MOVIES/HOLO.SMK"); }) == sequences);
    CHECK(altered([](const auto &copy) {
              putFile(copy / "disc2/DS9/MOVIES/HOLO.SMK", std::vector<uint8_t>(6001, 1));
          }) == sequences);
    // Scripts put where they are read before the CD's.
    CHECK(altered([](const auto &copy) { putFile(copy / "disc1/CC.ALL", bytes("cd")); }) ==
          Reasons{sentence("scripts")});
    CHECK((altered([](const auto &copy) {
               std::filesystem::remove_all(copy / "disc2/DS9/DIALOGUE");
               std::filesystem::remove(copy / "disc1/DS9/ANIMS/BOTH/BOTH.RLE");
           }) == Reasons{sentence("animations"), sentence("conversations")}));
}

void testEngine(const std::filesystem::path &tmp) {
    makeGame(tmp / "disc1", tmp / "disc2");
    GameTarget target;
    target.engineId = "stharbinger";
    target.gameId = "ds9harbinger";
    target.path = tmp;
    const MetaEngine &engine = *findEngine("stharbinger");
    CHECK(engine.fairPlayProblems(target).size() == 4); // no release's
    target.settings["start_scene"] = "BRIDGE";
    const auto problems = engine.fairPlayProblems(target);
    CHECK(problems.size() == 5 && problems[0].find("start_scene") != std::string::npos);
    target.path = tmp / "disc1";
    const auto alone = engine.fairPlayProblems(target);
    CHECK(alone.size() == 2 && alone[1].find("second CD") != std::string::npos);
    CHECK(playReleases().size() == 1 && playReleases()[0].digests.size() == 4);
}

const test::Suite kSuite("stharbinger.unit.play_files", {{"altered", testAltered}, {"engine", testEngine}});

} // namespace
