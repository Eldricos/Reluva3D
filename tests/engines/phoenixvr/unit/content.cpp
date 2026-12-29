// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: a mod profile's folders over the game's, as
// Folder finds its files and the game plays them, and where mods put
// their files.

#include "engines/phoenixvr/content.h"
#include "engines/phoenixvr/game/folder.h"
#include "engines/phoenixvr/game/game.h"

#include "tests/support/test.h"

#include <cstring>
#include <fstream>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

namespace stdfs = std::filesystem;

void write(const stdfs::path &file, const std::string &text) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

std::string read(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void testFind(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "release";
    const stdfs::path mod = tmp / "mod";
    const stdfs::path top = tmp / "top";
    write(release / "data" / "EN" / "items.txt", "release");
    write(release / "Level1" / "inter.tga", "release");
    write(release / "Level1" / "b.tst", "release");
    write(mod / "data" / "en" / "ITEMS.TXT", "mod");
    write(mod / "level1" / "inter.tga", "mod");
    write(top / "level1" / "inter.tga", "top");

    // Without layers, the release's own, any case.
    const Folder plain(release);
    CHECK(plain.find("DATA/en/items.txt") && read(*plain.find("DATA/en/items.txt")) == "release");
    CHECK(!plain.find("nothing.txt"));

    // The highest layer's of a name, then the release's; a folder in it finds the same.
    const Folder layered(release, {{mod, {}}, {top, {}}});
    CHECK(read(*layered.find("data/EN/items.txt")) == "mod");
    const Folder level = layered.in("level1");
    CHECK(level.relative() == "level1" && level.releasePath() == release / "level1");
    CHECK(read(*level.find("inter.tga")) == "top");
    CHECK(read(*level.find("b.tst")) == "release");
    CHECK(layered.in("level1/").relative() == "level1" && layered.in("").relative().empty());

    // A choice against a file hides that layer's: the one below is found.
    const Folder chosen(release, {{mod, {}}, {top, {"level1/inter.tga"}}});
    CHECK(read(*chosen.in("Level1").find("inter.tga")) == "mod");

    // What's found is told to the watcher, through the folders made from it.
    std::vector<stdfs::path> seen;
    layered.watch([&](const stdfs::path &found) { seen.push_back(found); });
    (void)level.find("inter.tga");
    (void)level.find("none.tga");
    CHECK(seen.size() == 1 && read(seen[0]) == "top");
    CHECK(!Folder().find("anything"));
}

const char *const kScript = "[var]:N = 0\r\n"
                            "[warp]:start.vr\r\n"
                            "[test]:-1\r\n"
                            "\tN = 1\r\n";
const char *const kModScript = "[var]:N = 0\r\n"
                               "[warp]:start.vr\r\n"
                               "[test]:-1\r\n"
                               "\tN = 2\r\n";

void testPlayed(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "game";
    const stdfs::path mod = tmp / "mod";
    write(release / "Level1" / "Script.lst", kScript);
    write(release / "Level1" / "data" / "EN" / "msgs.txt", "From the game\r\n");
    write(mod / "level1" / "script.lst", kModScript);
    write(mod / "level1" / "data" / "en" / "msgs.txt", "From the mod\r\n");

    Game g;
    CHECK(!g.start(release, "level1") && g.interpreter().variable("N") == 1.0f);
    // The mod's script is played, and its level's messages read.
    CHECK(!g.start(Folder(release, {{mod, {}}}), "level1") && g.interpreter().variable("N") == 2.0f);
    std::vector<stdfs::path> seen;
    const Folder files(release, {{mod, {}}});
    files.watch([&](const stdfs::path &found) { seen.push_back(found); });
    CHECK(!g.start(files, "level1"));
    bool msgs = false;
    for (const stdfs::path &file : seen)
        msgs = msgs || (file.filename() == "msgs.txt" && read(file) == "From the mod\r\n");
    CHECK(msgs);
}

void testLayout(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "release";
    write(release / "level2" / "a.vr", "");
    write(release / "data" / "b.tga", "");
    write(release / "Level1" / "c.vr", "");
    write(release / "game.exe", "");
    const ContentLayout layout = contentLayout(release);
    CHECK(layout.game == "The Mystery of the Mummy");
    CHECK((layout.folders == std::vector<std::string>{"Level1", "data", "level2"}));
    // The release's files are named; others aren't.
    CHECK(!officialFiles("shmummy").empty() && officialFiles("other").empty());
    CHECK(secretFiles("shmummy").front() == "sh.ini" && secretFiles("other").empty());
    // A mod's script can't write a script of its own.
    const ContentScriptLimits limits = scriptLimits();
    CHECK(limits.writable("data/items.txt") && !limits.writable("data/run.lua"));
}

void testStart(const stdfs::path &tmp) {
    GameTarget target;
    target.path = tmp / "release";
    std::vector<ContentFolderLayer> layers{{tmp, {}}};
    // Without a profile or official layers, none.
    CHECK(!startContent(target, layers) && layers.empty());
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.content", {
                                                                      {"find", testFind},
                                                                      {"played", testPlayed},
                                                                      {"layout", testLayout},
                                                                      {"start", testStart},
                                                                  });
