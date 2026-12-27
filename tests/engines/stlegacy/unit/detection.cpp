// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: recognising its releases, what the
// launcher says of the game, the patches it offers, and Verify Game Files,
// by its tables of every release's files (made up here, and the ones built in).

#include "engines/registry.h"
#include "engines/stlegacy/detection.h"
#include "engines/stlegacy/release_files.h"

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
    // An unknown release takes no patch.
    const GameAddons addons = engine().addons("stlegacy", tmp / "install");
    CHECK(addons.patch == AddonStatus::kUnsupported && addons.expansion == AddonStatus::kUnsupported);
}

void write(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

// A made-up release's folder: the files detection knows, others in
// folders (one with a space), an empty one, and a DirectX folder; `later`
// changes one and adds one, as a patch does.
void writeRelease(const std::filesystem::path &dir, bool later) {
    for (const char *name : kKeyFiles)
        write(dir / name, std::string("the game's ") + name);
    write(dir / "I AM AN ENGLISH FILE.txt", "English");
    for (int i = 0; i < 100; ++i)
        write(dir / ("odf/ships/s" + std::to_string(i) + ".odf"), "ship " + std::to_string(i));
    write(dir / "sounds/voice over/a.wav", "a voice");
    write(dir / "odf/chunkgen/e.odf", "");
    write(dir / "DirectX/dxnt.cab", "Microsoft's");
    if (later) {
        write(dir / "Legacy.exe", "the game's program, patched");
        write(dir / "Shaders/PostProcess/glow.fx", "a shader");
    }
}

// The table made of two releases and read back; Verify Game Files by it.
void testReleaseTables(const std::filesystem::path &tmp) {
    writeRelease(tmp / "1.0", false);
    writeRelease(tmp / "1.1", true);
    std::string text;
    CHECK(!stlegacy::releaseFilesText({{"1.0", tmp / "1.0"}, {"1.1", tmp / "1.1"}}, text));
    // The later release as what differs: its two files in two folders.
    const size_t later = text.find("release 1.1 from 1.0\n");
    CHECK(later != std::string::npos && text.find("dxnt") == std::string::npos &&
          text.find(".odf") == std::string::npos);
    CHECK(later != std::string::npos && text.substr(later).find("folder .\n") != std::string::npos &&
          text.substr(later).find("folder Shaders/PostProcess\n") != std::string::npos);
    std::vector<stlegacy::ReleaseFiles> releases;
    CHECK(!stlegacy::parseReleaseFiles("# a comment\r\n" + text, releases));
    CHECK(releases.size() == 2 && releases[0].files.size() == 106 && releases.back().files.size() == 107);
    CHECK(stlegacy::pathKey("odf/Ships/S1.ODF") == stlegacy::pathKey("odf/ships/s1.odf"));

    // Each release passes, a file of another release's isn't in it, and
    // files no release has are left alone, as is DirectX.
    write(tmp / "1.0/saved game.sav", "the player's");
    std::filesystem::remove(tmp / "1.1/DirectX/dxnt.cab");
    CHECK(!stlegacy::verifyGame(tmp / "1.0", releases) && !stlegacy::verifyGame(tmp / "1.1", releases));
    // Damaged and missing: a damaged file named, a missing one detection
    // knows named, others counted by folder; the release still told, by
    // the files that are as it has them.
    write(tmp / "1.1/Legacy.exe", "damaged");
    write(tmp / "1.1/odf/ships/s3.odf", "not ship 3");
    std::filesystem::remove(tmp / "1.1/db.pak");
    std::filesystem::remove(tmp / "1.1/odf/ships/s4.odf");
    std::filesystem::remove(tmp / "1.1/odf/ships/s5.odf");
    std::filesystem::remove(tmp / "1.1/sounds/voice over/a.wav");
    const Error err = stlegacy::verifyGame(tmp / "1.1", releases);
    CHECK(err && err.message.find("English 1.1") != std::string::npos);
    for (const char *said : {"odf/ships/s3.odf: its contents", "db.pak is missing", "In odf/ships: 2 files",
                             "In sounds/voice over: 1 file", "Legacy.exe: its contents"})
        CHECK(err.message.find(said) != std::string::npos);
    CHECK(err.message.find("s4") == std::string::npos && err.message.find("s1.odf") == std::string::npos);
    // In any case: the folders' spelling isn't the table's.
    std::filesystem::rename(tmp / "1.0/odf", tmp / "1.0/ODF");
    CHECK(!stlegacy::verifyGame(tmp / "1.0", releases));
    // Too few files as any release has them: by detection's files only.
    for (int i = 0; i < 30; ++i)
        write(tmp / ("1.0/ODF/ships/s" + std::to_string(i) + ".odf"), "changed");
    CHECK(!stlegacy::verifyGame(tmp / "1.0", releases));
    std::filesystem::remove(tmp / "1.0/db.pak");
    const Error byName = stlegacy::verifyGame(tmp / "1.0", releases);
    CHECK(byName && byName.message.find("db.pak is missing") != std::string::npos &&
          byName.message.find("English") == std::string::npos);
}

// Tables damaged are refused; the one built in has the three releases.
void testReleaseTablesRead() {
    std::vector<stlegacy::ReleaseFiles> out;
    for (const char *bad :
         {"folder .\n", "release 1.0\n0000000a 0000000b\n", "release 1.1 from 1.0\n",
          "release 1.0\nfolder .\n0000000a\n", "release 1.0\nfolder .\nzzzzzzzz 0000000b\n", "release 1.0\nwhat\n"})
        CHECK(stlegacy::parseReleaseFiles(bad, out));
    CHECK(
        !stlegacy::parseReleaseFiles("release 1.0\nfolder .\n0000000a 0000000b\nfolder .\n0000000a 0000000c\n", out) &&
        out.size() == 1 && out[0].files.size() == 1 && out[0].files[0].contents == 0xc);
    const std::vector<stlegacy::ReleaseFiles> &built = stlegacy::releaseFiles();
    CHECK(built.size() == 3 && built.size() == 3 && built[0].version == "1.0" && built[2].version == "1.2");
    CHECK(built.size() == 3 && built[0].files.size() == 14489 && built[1].files.size() == 14489 &&
          built[2].files.size() == 14490);
}

} // namespace

static const reluva::test::Suite
    kSuite("stlegacy.unit.detection",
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
               {"release tables", testReleaseTables},
               {"release tables read", [](const std::filesystem::path &) { testReleaseTablesRead(); }},
           });
