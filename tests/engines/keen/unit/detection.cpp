// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Commander Keen's unit tests: recognising the games in a folder, and
// checking their files.

#include "common/detection.h"
#include "engines/keen/detection.h"
#include "engines/registry.h"

#include "tests/engines/keen/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("keen");
}

std::vector<std::string> idsIn(const std::filesystem::path &dir) {
    std::vector<std::string> ids;
    for (const DetectedGame &game : engine().detect(dir))
        ids.push_back(game.gameId);
    return ids;
}

// A folder with none of a release's files isn't recognised, nor one with only a part of them.
void testOtherFolders(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "empty");
    CHECK(idsIn(tmp / "empty").empty());
    CHECK(idsIn(tmp / "missing").empty());
    test::writeFile(tmp / "part" / "KEEN1.EXE", {'M', 'Z'});
    test::writeFile(tmp / "part" / "EGAHEAD.CK1", {});
    CHECK(idsIn(tmp / "part").empty());
}

// Several games in one folder are each found; one of its own alone.
void testSeveralGames(const std::filesystem::path &tmp) {
    keen::test::makeCd(tmp / "cd");
    CHECK(idsIn(tmp / "cd" / "k1inst") == std::vector<std::string>({"keen1", "keen2", "keen3"}));
    CHECK(idsIn(tmp / "cd" / "k4inst") == std::vector<std::string>({"keen4", "keen5"}));
    for (const keen::Game &game : keen::games()) {
        keen::test::makeInstall(game, tmp / game.id);
        CHECK(idsIn(tmp / game.id) == std::vector<std::string>({game.id}));
    }
}

// Files that aren't the known release's are the game still, and said to be unknown.
void testUnknownRelease(const std::filesystem::path &tmp) {
    const keen::Game &game = keen::games().front();
    keen::test::makeInstall(game, tmp);
    const std::vector<DetectedGame> found = engine().detect(tmp);
    CHECK(found.size() == 1 && found[0].description == "Commander Keen 1: Marooned on Mars (unknown release)" &&
          found[0].platform == "dos");
    CHECK(!keen::isKnownRelease(game, tmp));
    const GameTitleInfo title = engine().titleInfo("keen1", tmp);
    CHECK(title.name == game.title && title.version.empty() && title.language.empty());
    CHECK(engine().titleInfo("other", tmp).name.empty());
}

void testTable() {
    std::set<std::string> ids;
    const auto isMd5 = [](const std::string &md5) {
        return md5.size() == 32 && std::ranges::all_of(md5, [](unsigned char c) { return std::isxdigit(c) != 0; });
    };
    for (const keen::Game &game : keen::games()) {
        CHECK(ids.insert(game.id).second && keen::findGame(game.id) == &game);
        CHECK(isMd5(game.programMd5));
        CHECK(game.files.size() >= keen::kMainFiles);
        std::set<std::string> names;
        for (const keen::ReleaseFile &file : game.files) {
            const std::string name = file.name;
            CHECK(names.insert(name).second && file.size > 0 && isMd5(file.md5));
            CHECK(name == game.program() || name.ends_with(std::string(".CK") + game.id[4]));
        }
    }
    CHECK(ids.size() == 5);
    CHECK(!keen::findGame("keen6"));
}

// A release that isn't known: its main files there, and its program whole.
void testVerifyUnknown(const std::filesystem::path &tmp) {
    for (const keen::Game &game : keen::games()) {
        const std::filesystem::path dir = tmp / game.id;
        keen::test::makeInstall(game, dir);
        test::checkVerifyGameFiles("keen", game.id, dir, game.files[1].name, game.program(), game.files[2].name);
    }
    const std::filesystem::path cut = tmp / "cut";
    keen::test::makeInstall(keen::games().front(), cut);
    test::writeFile(cut / "KEEN1.EXE",
                    {'M', 'Z', 0, 0, 9, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    CHECK(engine().verifyGameFiles("keen1", cut).message.find("KEEN1.EXE: is cut short") != std::string::npos);
    CHECK(engine().verifyGameFiles("other", cut));
}

// The known release, by its program's size: every file is held to it, and each one at fault named.
void testVerifyKnown(const std::filesystem::path &tmp) {
    const keen::Game &game = keen::games().front();
    keen::test::makeInstall(game, tmp);
    test::writeFile(tmp / "KEEN1.EXE", std::vector<uint8_t>(size_t(game.files.front().size)));
    std::filesystem::remove(tmp / "LEVEL05.CK1");
    const std::string message = engine().verifyGameFiles("keen1", tmp).message;
    CHECK(message.find("KEEN1.EXE: has been changed or damaged") != std::string::npos);
    CHECK(message.find("LEVEL05.CK1 is missing") != std::string::npos);
    for (const keen::ReleaseFile &file : game.files)
        CHECK(message.find(file.name) != std::string::npos);

    const keen::ReleaseFile abc = {"abc", 3, "900150983cd24fb0d6963f7d28e17f72"};
    test::writeFile(tmp / "abc", {'a', 'b', 'c'});
    test::writeFile(tmp / "abd", {'a', 'b', 'd'});
    test::writeFile(tmp / "ab", {'a', 'b'});
    CHECK(keen::wholeFileTest(abc)(tmp / "abc").empty());
    CHECK(keen::wholeFileTest(abc)(tmp / "abd") == "has been changed or damaged");
    CHECK(keen::wholeFileTest(abc)(tmp / "ab") == "is 2 bytes long, not 3");
    CHECK(keen::wholeFileTest(abc)(tmp / "none") == "can't be read");
}

} // namespace

static const reluva::test::Suite
    kSuite("keen.unit.detection",
           {
               {"other folders", [](const std::filesystem::path &tmp) { testOtherFolders(tmp); }},
               {"several games", [](const std::filesystem::path &tmp) { testSeveralGames(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"table", [](const std::filesystem::path &) { testTable(); }},
               {"verify an unknown release", [](const std::filesystem::path &tmp) { testVerifyUnknown(tmp); }},
               {"verify the known release", [](const std::filesystem::path &tmp) { testVerifyKnown(tmp); }},
           });
