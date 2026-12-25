// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: recognising its releases, what the
// launcher says of the game, and Verify Game Files.

#include "engines/registry.h"
#include "engines/stlegacy/detection.h"

#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace reluva;

namespace {

const char *const kKeyFiles[] = {"Legacy.exe", "NetworkManager.dll", "db.pak"};

const MetaEngine &engine() {
    return *findEngine("stlegacy");
}

void touch(const std::filesystem::path &file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << "not the game's";
}

// A lookup answering for `files` as they are signed: the game's own
// signatures without its files.
FileLookup signedAs(const std::vector<FileSignature> &files) {
    std::map<std::string, FileSignature> byName;
    for (const FileSignature &f : files)
        byName[f.name] = f;
    return [byName](const std::string &name) -> std::optional<FoundFile> {
        const auto found = byName.find(name);
        if (found == byName.end())
            return std::nullopt;
        const std::string md5 = found->second.md5;
        return FoundFile{uint64_t(found->second.size), [md5]() -> std::optional<std::string> { return md5; }};
    };
}

void testRegistered() {
    CHECK(findEngine("stlegacy") != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    CHECK(engine().detect(tmp).empty() && engine().planImport(tmp).empty());
}

// Another release's files are the game still, and said to be unknown.
void testUnknownRelease(const std::filesystem::path &tmp) {
    for (const char *name : kKeyFiles)
        touch(tmp / name);
    const std::vector<DetectedGame> found = engine().detect(tmp);
    CHECK(found.size() == 1);
    CHECK(!found.empty() && found[0].engineId == "stlegacy" && found[0].gameId == "stlegacy" &&
          found[0].platform == "windows" && found[0].description == "Star Trek: Legacy (unknown release)");
}

// Its files are found in any case, as a copy from another system may have them.
void testAnyCase(const std::filesystem::path &tmp) {
    for (const char *name : {"LEGACY.EXE", "networkmanager.dll", "DB.PAK"})
        touch(tmp / name);
    CHECK(engine().detect(tmp).size() == 1);
}

// Legacy.exe is a name other programs have: the game needs all three.
void testNotTheGame(const std::filesystem::path &tmp) {
    for (const char *left : kKeyFiles) {
        const std::filesystem::path dir = tmp / left;
        for (const char *name : kKeyFiles)
            if (std::string(name) != left)
                touch(dir / name);
        touch(dir / "I AM AN ENGLISH FILE.txt");
        CHECK(engine().detect(dir).empty() && engine().planImport(dir).empty());
    }
}

// Each release is told by its program, its network library, the object
// database and the English edition's marker, as the patches left them.
void testTable() {
    const std::vector<GameVariant> &table = stlegacy::variants();
    CHECK(table.size() == 3);
    std::set<std::string> descriptions;
    std::map<std::string, std::set<std::string>> signatures;
    for (const GameVariant &v : table) {
        descriptions.insert(v.description);
        CHECK(v.gameId == "stlegacy" && v.language == "en" && v.platform == "windows");
        CHECK(v.files.size() == 4);
        for (const FileSignature &f : v.files) {
            CHECK(f.md5.size() == 32 && f.size > 0);
            signatures[f.name].insert(f.md5 + " " + std::to_string(f.size));
        }
    }
    CHECK(descriptions.size() == 3);
    CHECK(signatures["Legacy.exe"].size() == 3 && signatures["NetworkManager.dll"].size() == 2);
    CHECK(signatures["db.pak"].size() == 1 && signatures["I AM AN ENGLISH FILE.txt"].size() == 1);
}

// Each release's own signatures find it alone, with its version; a folder
// half patched, or without the English marker, is an unknown release.
void testReleases() {
    const std::vector<GameVariant> &table = stlegacy::variants();
    for (const GameVariant &v : table) {
        const std::vector<DetectedGame> found = stlegacy::detectGame("stlegacy", signedAs(v.files));
        CHECK(found.size() == 1 && !found.empty() && found[0].description == v.description);
        const std::string version = stlegacy::knownVersion(signedAs(v.files));
        CHECK(!version.empty() && v.description == "Star Trek: Legacy (English " + version + ")");
    }
    CHECK(stlegacy::knownVersion(signedAs(table[0].files)) == "1.0");
    CHECK(stlegacy::knownVersion(signedAs(table[2].files)) == "1.2");
    std::vector<FileSignature> mixed = table[0].files;
    mixed[0] = table[2].files[0];
    std::vector<DetectedGame> found = stlegacy::detectGame("stlegacy", signedAs(mixed));
    CHECK(found.size() == 1 && !found.empty() && found[0].description == "Star Trek: Legacy (unknown release)");
    CHECK(stlegacy::knownVersion(signedAs(mixed)).empty());
    std::vector<FileSignature> german = table[1].files;
    german.pop_back();
    found = stlegacy::detectGame("stlegacy", signedAs(german));
    CHECK(found.size() == 1 && !found.empty() && found[0].description == "Star Trek: Legacy (unknown release)");
}

// The name, whatever the folder holds; the version and language only for a
// release that's known.
void testTitle(const std::filesystem::path &tmp) {
    const std::vector<GameVariant> &table = stlegacy::variants();
    const char *const versions[] = {"1.0", "1.1", "1.2"};
    for (size_t i = 0; i < table.size() && i < std::size(versions); ++i) {
        const GameTitleInfo known = stlegacy::gameTitle(signedAs(table[i].files));
        CHECK(known.name == "Star Trek: Legacy" && known.expansion.empty() && known.version == versions[i] &&
              known.language == "English");
    }
    GameTitleInfo title = engine().titleInfo("stlegacy", tmp);
    CHECK(title.name == "Star Trek: Legacy" && title.expansion.empty() && title.version.empty() &&
          title.language.empty());
    for (const char *name : kKeyFiles)
        touch(tmp / name);
    title = engine().titleInfo("stlegacy", tmp);
    CHECK(title.name == "Star Trek: Legacy" && title.version.empty() && title.language.empty());
    CHECK(engine().titleInfo("other", tmp).name.empty());
}

// What the launcher offers for a game it can't play yet: each feature with
// its reason, and nothing to remap.
void testLauncher() {
    const GameplayCapabilities caps = engine().gameplayCapabilities("stlegacy");
    CHECK(!caps.resume && !caps.manualPause && caps.maximumSafeFps == 0 && !caps.actionBindings);
    CHECK(!caps.resumeRestriction.empty() && !caps.pauseRestriction.empty() && !caps.fpsRestriction.empty());
    CHECK(caps.nativeControls == NativeControls::kUnreviewed && caps.nativeControlsNotice.empty());
    CHECK(engine().inputActions("stlegacy").empty() && !engine().runsSeveralGames());
    CHECK(engine().iconCandidates("stlegacy") == std::vector<std::string>{"Legacy.exe"});
    const std::vector<GameDocument> documents = engine().documents("stlegacy");
    CHECK(documents.size() == 3 && !documents.empty() && documents[0].file == "Readme.txt");
}

// Verify Game Files names the file missing; an unknown release's files are
// checked by name only, so a changed one isn't called damaged.
void testVerify(const std::filesystem::path &tmp) {
    for (const char *name : kKeyFiles)
        touch(tmp / "install" / name);
    test::checkVerifyGameFiles("stlegacy", "stlegacy", tmp / "install", "db.pak");
    const Error err = engine().verifyGameFiles("stlegacy", tmp / "install");
    CHECK(err && err.message.find("db.pak is missing") != std::string::npos);
    CHECK(engine().verifyGameFiles("stlegacy", tmp / "empty"));
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.detection",
                                        {
                                            {"registered", [](const std::filesystem::path &) { testRegistered(); }},
                                            {"empty folder", testEmptyFolder},
                                            {"unknown release", testUnknownRelease},
                                            {"any case", testAnyCase},
                                            {"not the game", testNotTheGame},
                                            {"table", [](const std::filesystem::path &) { testTable(); }},
                                            {"releases", [](const std::filesystem::path &) { testReleases(); }},
                                            {"title", testTitle},
                                            {"launcher", [](const std::filesystem::path &) { testLauncher(); }},
                                            {"verify game files", testVerify},
                                        });
