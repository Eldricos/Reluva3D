// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's unit tests: finding projects, and what the launcher is told of them.

#include "common/zip.h"
#include "engines/registry.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/pack.h"
#include "engines/strata/project.h"
#include "engines/strata/starter/demo.h"

#include "tests/support/test.h"

#include <algorithm>
#include <fstream>

using namespace reluva;

namespace {

const MetaEngine *strataEngine() {
    return findEngine("strata");
}

void testRegistered() {
    CHECK(strataEngine() != nullptr);
    CHECK(strataEngine() && strataEngine()->runsSeveralGames());
}

// A folder with no strata.ini isn't a game.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = strataEngine();
    CHECK(engine && engine->detect(tmp).empty());
}

// The demo project is found, by its own title.
void testStarterProject(const std::filesystem::path &tmp) {
    const MetaEngine *engine = strataEngine();
    if (!engine)
        return test::fail("no strata");
    CHECK(!strata::writeStarterProject(tmp / "demo", false));
    const auto found = engine->detect(tmp / "demo");
    CHECK(found.size() == 1);
    if (found.size() != 1)
        return;
    CHECK(found[0].engineId == "strata");
    CHECK(found[0].gameId == "project");
    CHECK(found[0].description == "Outpost Strata");
    CHECK(engine->titleInfo("project", tmp / "demo").name == "Outpost Strata");
    CHECK(!engine->verifyGameFiles("project", tmp / "demo"));
    strata::Project p;
    CHECK(!strata::Project::load(tmp / "demo", p));
    CHECK(p.maps().size() == 3);
    CHECK(p.episodes.size() == 1 && p.episodes[0].start == "map01");

    CHECK(!strata::writeStarterProject(tmp / "empty", true));
    CHECK(engine->detect(tmp / "empty").size() == 1);
    CHECK(!engine->verifyGameFiles("project", tmp / "empty"));
}

// A broken map, or an episode starting at a map that isn't there, fails Verify Game Files.
void testVerify(const std::filesystem::path &tmp) {
    const MetaEngine *engine = strataEngine();
    if (!engine)
        return test::fail("no strata");
    CHECK(engine->verifyGameFiles("project", tmp));
    CHECK(!strata::writeStarterProject(tmp / "game", true));
    {
        std::ofstream bad(tmp / "game" / "maps" / "broken.smap");
        bad << "strata-map 1\nwall 0 1\n";
    }
    const Error e = engine->verifyGameFiles("project", tmp / "game");
    CHECK(e && e.message.find("line 2") != std::string::npos);
    std::filesystem::remove(tmp / "game" / "maps" / "broken.smap");
    std::filesystem::remove(tmp / "game" / "maps" / "map01.smap");
    CHECK(engine->verifyGameFiles("project", tmp / "game"));
}

// The starter project, packed: its files bar prefabs, the editor's backups and tracing pictures, hidden ones and packs, by name, the same
// each time.
std::vector<strata::PackFile> packedDemo(const std::filesystem::path &tmp) {
    const auto dir = tmp / "project";
    CHECK(!strata::writeStarterProject(dir, false));
    std::filesystem::create_directories(dir / "prefabs");
    std::ofstream(dir / "prefabs" / "crate.smap") << "strata-map 1\n";
    std::filesystem::create_directories(dir / "backups");
    std::ofstream(dir / "backups" / "map01-1.smap") << "strata-map 1\n";
    std::filesystem::create_directories(dir / "tracing");
    std::ofstream(dir / "tracing" / "tracing.ini") << "[map01]\nimage=plan.png\n";
    std::filesystem::create_directories(dir / ".git");
    std::ofstream(dir / ".git" / "HEAD") << "ref\n";
    std::ofstream(dir / ".notes") << "mine\n";
    std::ofstream(dir / "old.SPAK") << "a pack\n";
    std::vector<strata::PackFile> files;
    CHECK(!strata::packFiles(dir, files));
    return files;
}

// A game folder holding a pack is found as the project would be, its title and maps read from the pack where it
// is, and it passes Verify; played, it's unpacked into a folder of its own, gone again after; the checks find in it
// what they find in the project.
void testPacked(const std::filesystem::path &tmp) {
    const MetaEngine *engine = strataEngine();
    if (!engine)
        return test::fail("no strata");
    const std::vector<strata::PackFile> files = packedDemo(tmp);
    std::vector<std::string> names;
    for (const strata::PackFile &f : files)
        names.push_back(f.name);
    CHECK(std::is_sorted(names.begin(), names.end()));
    CHECK(std::find(names.begin(), names.end(), "strata.ini") != names.end());
    CHECK(std::find(names.begin(), names.end(), "maps/map01.smap") != names.end());
    for (const std::string &n : names)
        CHECK(n.rfind("prefabs/", 0) != 0 && n.rfind("backups/", 0) != 0 && n.rfind("tracing/", 0) != 0 &&
              n.rfind(".git", 0) != 0 && n != ".notes" && n != "old.SPAK");

    size_t count = 0;
    CHECK(!strata::writePack(tmp / "project", tmp / "game" / "Outpost.SPAK", &count));
    CHECK(count == files.size());
    CHECK(!strata::writePack(tmp / "project", tmp / "again.spak"));
    std::ifstream a(tmp / "game" / "Outpost.SPAK", std::ios::binary);
    std::ifstream b(tmp / "again.spak", std::ios::binary);
    CHECK(std::string(std::istreambuf_iterator<char>(a), {}) == std::string(std::istreambuf_iterator<char>(b), {}));

    const auto found = engine->detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].description == "Outpost Strata");
    CHECK(engine->titleInfo("project", tmp / "game").name == "Outpost Strata");
    CHECK(!engine->verifyGameFiles("project", tmp / "game"));
    strata::Project p;
    CHECK(!strata::Project::load(tmp / "game", p));
    CHECK(p.readFromPack && p.pack.filename() == "Outpost.SPAK");
    CHECK(p.maps() == std::vector<std::string>({"map01", "map02", "map03"}));

    std::filesystem::path unpackedAt;
    {
        strata::UnpackedPack unpacked;
        strata::Project played;
        CHECK(!strata::loadProject(tmp / "game", played, unpacked));
        unpackedAt = unpacked.dir();
        CHECK(!played.readFromPack && played.pack == p.pack && played.dir == unpackedAt);
        CHECK(std::filesystem::is_regular_file(played.mapFile("map02")));
        CHECK(!std::filesystem::exists(unpackedAt / "prefabs") && !std::filesystem::exists(unpackedAt / "backups") &&
              !std::filesystem::exists(unpackedAt / "tracing"));
        CHECK(played.title == "Outpost Strata" && played.maps().size() == 3);
    }
    CHECK(!unpackedAt.empty() && !std::filesystem::exists(unpackedAt.parent_path()));

    strata::CheckReport folder;
    strata::CheckReport packed;
    CHECK(!strata::checkAll((tmp / "project").string(), folder));
    CHECK(!strata::checkAll((tmp / "game").string(), packed));
    CHECK(folder.lines == packed.lines && packed.errors == 0);
}

// A pack whose map is broken fails Verify, naming it; two packs in a folder, a pack holding no strata.ini, one
// damaged, and one named to put a file outside its folder are refused, and unpacking them leaves nothing behind.
void testBadPacks(const std::filesystem::path &tmp) {
    const MetaEngine *engine = strataEngine();
    if (!engine)
        return test::fail("no strata");
    std::vector<strata::PackFile> files = packedDemo(tmp);
    const auto write = [&](const char *folder, const std::vector<strata::PackFile> &with) {
        const auto pack = tmp / folder / "game.spak";
        CHECK(!strata::writeZip(pack, with));
        return pack;
    };

    std::vector<strata::PackFile> broken = files;
    broken.push_back({"maps/broken.smap", {'s', 't',  'r', 'a', 't', 'a', '-', 'm', 'a', 'p', ' ',
                                           '1', '\n', 'w', 'a', 'l', 'l', ' ', '0', ' ', '1', '\n'}});
    write("broken", broken);
    const Error e = engine->verifyGameFiles("project", tmp / "broken");
    CHECK(e && e.message.find("maps/broken.smap") != std::string::npos &&
          e.message.find("line 2") != std::string::npos);

    write("two", files);
    CHECK(!strata::writeZip(tmp / "two" / "other.spak", files));
    CHECK(engine->detect(tmp / "two").empty());
    strata::Project p;
    const Error two = strata::Project::load(tmp / "two", p);
    CHECK(two && two.message.find("game.spak, other.spak") != std::string::npos);

    std::vector<strata::PackFile> none = files;
    std::erase_if(none, [](const strata::PackFile &f) { return f.name == "strata.ini"; });
    const auto bare = write("bare", none);
    CHECK(engine->detect(tmp / "bare").empty());
    CHECK(strata::unpack(bare, tmp / "bare-out"));
    CHECK(!std::filesystem::exists(tmp / "bare-out"));

    // A byte of a map changed where it's stored: its CRC-32 no longer matches.
    const auto damaged = write("damaged", files);
    {
        std::fstream io(damaged, std::ios::binary | std::ios::in | std::ios::out);
        std::string bytes(std::istreambuf_iterator<char>(io), {});
        const size_t at = bytes.find("strata-map");
        CHECK(at != std::string::npos);
        io.seekp(std::streamoff(at + 2));
        io.put('X');
    }
    CHECK(engine->verifyGameFiles("project", tmp / "damaged"));
    CHECK(strata::unpack(damaged, tmp / "damaged-out"));
    CHECK(!std::filesystem::exists(tmp / "damaged-out"));

    for (const char *name :
         {"../outside.txt", "maps/../../outside.txt", "/outside.txt", "C:/outside.txt", "maps\\..\\..\\outside.txt"}) {
        std::vector<strata::PackFile> escaping = files;
        escaping.push_back({name, {'x'}});
        const auto pack = write("escaping", escaping);
        const Error refused = strata::unpack(pack, tmp / "escaping" / "out");
        CHECK(refused && refused.message.find("outside its folder") != std::string::npos);
        CHECK(!std::filesystem::exists(tmp / "escaping" / "out"));
        CHECK(!std::filesystem::exists(tmp / "outside.txt"));
    }

    // Unpacking into a folder that's there already would mix the two.
    std::filesystem::create_directories(tmp / "there");
    const Error there = strata::unpack(write("good", files), tmp / "there");
    CHECK(there && there.message.find("is there already") != std::string::npos);
    CHECK(!strata::unpack(tmp / "good" / "game.spak", tmp / "fresh"));
    CHECK(std::filesystem::is_regular_file(tmp / "fresh" / "maps" / "map03.smap"));
}

// A strata.ini without its [game] isn't a project.
void testNotAProject(const std::filesystem::path &tmp) {
    {
        std::ofstream ini(tmp / "strata.ini");
        ini << "[something]\ntitle=Not one\n";
    }
    CHECK(strataEngine() && strataEngine()->detect(tmp).empty());
    CHECK(strataEngine() && strataEngine()->titleInfo("project", tmp).name == "Strata Game");
}

// What the launcher offers: every control, a reason for each thing it doesn't.
void testLauncherHooks(const std::filesystem::path &) {
    const MetaEngine *engine = strataEngine();
    if (!engine)
        return test::fail("no strata");
    const auto caps = engine->gameplayCapabilities("project");
    CHECK(caps.resume && caps.actionBindings);
    CHECK(caps.nativeControls == NativeControls::kLauncherOnly);
    CHECK(caps.joystickEventMode == JoystickEventMode::kRaw);
    CHECK(!caps.pauseRestriction.empty() && !caps.fpsRestriction.empty());
    const auto actions = engine->inputActions("project");
    CHECK(actions.size() > 20);
    for (const auto &a : actions)
        CHECK(!a.id.empty() && !a.label.empty() && !a.defaultBindings.empty());
    CHECK(!engine->options("project", {}).empty());
    CHECK(engine->iconCandidates("project") == std::vector<std::string>{"icon.png"});
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"starter project", [](const std::filesystem::path &tmp) { testStarterProject(tmp); }},
               {"verify", [](const std::filesystem::path &tmp) { testVerify(tmp); }},
               {"not a project", [](const std::filesystem::path &tmp) { testNotAProject(tmp); }},
               {"launcher hooks", [](const std::filesystem::path &tmp) { testLauncherHooks(tmp); }},
               {"packed", [](const std::filesystem::path &tmp) { testPacked(tmp); }},
               {"bad packs", [](const std::filesystem::path &tmp) { testBadPacks(tmp); }},
           });
