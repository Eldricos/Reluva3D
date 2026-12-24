// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// StarCraft's unit tests: importing it with its CD, and the player of its
// program, on files made in code.

#include "backends/networking/sockets/socket_net.h"
#include "common/stream.h"
#include "engines/registry.h"
#include "engines/starcraft/folders.h"
#include "engines/starcraft/host/game_process.h"
#include "engines/starcraft/host/player.h"

#include "tests/support/iso_writer.h"
#include "tests/support/mpq_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::starcraft;

namespace {

std::vector<uint8_t> text(const std::string &s) {
    return {s.begin(), s.end()};
}

void makeInstall(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir / "maps");
    for (const char *name : {"StarCraft.exe", "storm.dll", "StarDat.mpq", "Smackw32.dll", "maps/One.scm"})
        CHECK(writeFile(dir / name, text("made up")));
}

std::vector<uint8_t> makeCdFile() {
    return test::makeMpq({{"FILES\\STARDAT.MPQ", text("what it installs")}}, 1024);
}

bool has(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
}

void testImport(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("starcraft");
    if (!engine)
        return test::fail("starcraft isn't registered");
    makeInstall(tmp / "one" / "Install");
    std::vector<ImportPlan> plans = engine->planImport(tmp / "one");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    CHECK(plans[0].game.gameId == "starcraft" && has(plans[0], "maps/One.scm") && !plans[0].incomplete.empty());

    // Another program's setup isn't the CD; the CD's image is.
    std::string message;
    std::filesystem::create_directories(tmp / "other");
    CHECK(writeFile(tmp / "other" / "INSTALL.EXE", std::vector<uint8_t>(5000)));
    CHECK(!engine->addToImport(plans[0], tmp / "other", message) && !message.empty());
    std::filesystem::create_directories(tmp / "disc");
    CHECK(writeFile(tmp / "disc" / "disc.iso", test::makeIsoImage({{"INSTALL.EXE", makeCdFile()}}, "STARCRAFT")));
    CHECK(engine->addToImport(plans[0], tmp / "disc", message));
    CHECK(plans[0].incomplete.empty() && has(plans[0], "cd/INSTALL.EXE"));
    CHECK(!engine->addToImport(plans[0], tmp / "disc", message));

    const std::filesystem::path imported = tmp / "imported";
    CHECK(!engine->missingParts("starcraft", tmp / "one" / "Install", {}).empty());
    CHECK(!runImport(plans[0], imported, [](uint64_t, uint64_t) { return true; }));
    CHECK(engine->missingParts("starcraft", imported, {}).empty() && !engine->detect(imported).empty());
    std::vector<uint8_t> copied;
    CHECK(readFile(imported / "cd" / "INSTALL.EXE", copied) && copied == makeCdFile());

    // The image beside the install's folder is found by itself, and isn't copied whole.
    CHECK(writeFile(tmp / "one" / "disc.iso", test::makeIsoImage({{"INSTALL.EXE", makeCdFile()}}, "STARCRAFT")));
    plans = engine->planImport(tmp / "one");
    CHECK(plans.size() == 1 && plans[0].incomplete.empty() && !has(plans[0], "disc.iso"));
}

// The CD alone waits for the installed game; another game's CD isn't offered.
void testImportFromCd(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("starcraft");
    if (!engine)
        return test::fail("starcraft isn't registered");
    makeInstall(tmp / "install");
    for (const char *name : {"cd", "image", "other", "otherimage"})
        std::filesystem::create_directories(tmp / name);
    const std::vector<uint8_t> other = test::makeMpq({{"SMK\\MADE.SMK", text("a movie")}}, 1024);
    CHECK(writeFile(tmp / "cd" / "INSTALL.EXE", makeCdFile()));
    CHECK(writeFile(tmp / "image" / "disc.iso", test::makeIsoImage({{"INSTALL.EXE", makeCdFile()}}, "STARCRAFT")));
    CHECK(writeFile(tmp / "other" / "INSTALL.EXE", other));
    CHECK(writeFile(tmp / "otherimage" / "disc.iso", test::makeIsoImage({{"INSTALL.EXE", other}}, "ANOTHER")));
    CHECK(engine->planImport(tmp / "other").empty() && engine->planImport(tmp / "otherimage").empty());
    for (const char *source : {"cd", "image"}) {
        std::vector<ImportPlan> plans = engine->planImport(tmp / source);
        CHECK(plans.size() == 1);
        if (plans.empty())
            return;
        CHECK(!plans[0].incomplete.empty() && has(plans[0], "cd/INSTALL.EXE"));
        std::string message;
        CHECK(!engine->addToImport(plans[0], tmp / "other", message) && !message.empty());
        CHECK(engine->addToImport(plans[0], tmp / "install", message));
        CHECK(plans[0].incomplete.empty() && has(plans[0], "StarCraft.exe") && has(plans[0], "maps/One.scm"));
    }
}

// With Brood War there are two CDs, told apart, either enough to start with.
void testExpansion(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("starcraft");
    if (!engine)
        return test::fail("starcraft isn't registered");
    const std::vector<uint8_t> second = test::makeMpq({{"REZ\\GLUEXPCMPGN.BIN", text("a menu")}}, 1024);
    for (const char *name : {"cd", "second", "image"})
        std::filesystem::create_directories(tmp / name);
    CHECK(writeFile(tmp / "cd" / "INSTALL.EXE", makeCdFile()));
    CHECK(writeFile(tmp / "second" / "INSTALL.EXE", second));
    CHECK(writeFile(tmp / "image" / "disc.iso", test::makeIsoImage({{"INSTALL.EXE", second}}, "BROODWAR")));

    // Of no use without the expansion installed.
    makeInstall(tmp / "without" / "Install");
    std::string message;
    std::vector<ImportPlan> plans = engine->planImport(tmp / "without");
    CHECK(plans.size() == 1 && !engine->addToImport(plans[0], tmp / "second", message));
    plans = engine->planImport(tmp / "image");
    CHECK(plans.size() == 1 && has(plans[0], "cdbroodwar/INSTALL.EXE"));
    CHECK(engine->addToImport(plans[0], tmp / "without", message));
    CHECK(!has(plans[0], "cdbroodwar/INSTALL.EXE") && !plans[0].incomplete.empty());

    makeInstall(tmp / "with" / "Install");
    CHECK(writeFile(tmp / "with" / "Install" / "BrooDat.mpq", text("made up")));
    plans = engine->planImport(tmp / "with");
    CHECK(plans.size() == 1 && !plans[0].incomplete.empty() && plans[0].notes.empty());
    CHECK(engine->addToImport(plans[0], tmp / "image", message));
    CHECK(has(plans[0], "cdbroodwar/INSTALL.EXE") && plans[0].incomplete.empty() && plans[0].notes.size() == 1);
    CHECK(!engine->addToImport(plans[0], tmp / "second", message));

    const auto import = [&](const char *to) {
        CHECK(!runImport(plans[0], tmp / to, [](uint64_t, uint64_t) { return true; }));
        CHECK(engine->missingParts("starcraft", tmp / to, {}).empty());
    };
    import("one");
    CHECK(findCds(tmp / "one", {}).size() == 1 && !engine->missingContent("starcraft", tmp / "one").empty());
    CHECK(engine->addToImport(plans[0], tmp / "cd", message));
    CHECK(has(plans[0], "cd/INSTALL.EXE") && plans[0].notes.empty() && plans[0].addFolderLabel.empty());
    import("both");
    CHECK(engine->missingContent("starcraft", tmp / "both").empty());
    const std::vector<std::filesystem::path> cds = findCds(tmp / "both", {});
    CHECK(cds == (std::vector<std::filesystem::path>{tmp / "both" / "cdbroodwar", tmp / "both" / "cd"}));

    GameProcess game(tmp / "both", cds, tmp / "save", nullptr);
    CHECK(game.process().hostPath("D:\\INSTALL.EXE", false) == cds[0] / "INSTALL.EXE");
    CHECK(game.process().hostPath("E:\\INSTALL.EXE", false) == cds[1] / "INSTALL.EXE");
}

void testCdSetting(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "elsewhere");
    std::filesystem::create_directories(tmp / "install");
    CHECK(writeFile(tmp / "elsewhere" / "Install.exe", makeCdFile()));
    CHECK(findCds(tmp / "install", {}).empty());
    CHECK(!findCds(tmp / "install", {{"cdpath", "../elsewhere"}}).empty());
    CHECK(!findCds(tmp / "install", {{"cdpath", (tmp / "elsewhere").string()}}).empty());
}

void testRegistry(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install");
    const std::string key = "HKEY_LOCAL_MACHINE\\Software\\Blizzard Entertainment\\Starcraft";
    std::filesystem::create_directories(tmp / "save");
    CHECK(writeFile(tmp / "save" / "registry.txt",
                    text(key + "\tspeed\t4\t03000000\nnot a value\n" + key + "\tStarCD\t1\t5a00\n")));
    GameProcess game(tmp / "install", {}, tmp / "save", nullptr);
    CHECK(game.process().registryValue(key, "speed") == (std::vector<uint8_t>{3, 0, 0, 0}));
    // The CD is where the host puts it, whatever was kept.
    CHECK(game.process().registryValue(key, "StarCD") == (std::vector<uint8_t>{'D', ':', '\\', 0}));
}

// The program isn't let onto the Internet, where battle.snp would look for Battle.net.
void testNetwork(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install");
    Network network;
    network.sockets = net::systemSockets();
    GameProcess game(tmp / "install", {}, tmp / "save", nullptr, network);
    x86::Cpu &cpu = game.cpu();
    const auto call = [&](const char *function, std::initializer_list<uint32_t> args) {
        uint32_t result = 0;
        CHECK(!cpu.call(game.process().standIn("WSOCK32.dll", function), args, result));
        return result;
    };
    const uint32_t data = game.process().memory().alloc(512);
    CHECK(call("#115", {0x101, data}) == 0 && !game.onNetwork());
    CHECK(call("#23", {2, 1, 0}) == 0xffffffffu && call("#23", {2, 2, 0}) == 0xffffffffu);
    CHECK(call("#23", {6, 2, 1000}) != 0xffffffffu && game.onNetwork());
}

void testPlayer(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install");
    Player player(tmp / "install", {}, tmp / "save", nullptr);
    CHECK(!player.suspend(std::chrono::milliseconds(1)));
    player.start();
    std::string error;
    for (int i = 0; i < 1000 && !player.finished(error); ++i)
        player.waitForFrame(std::chrono::milliseconds(10));
    CHECK(player.finished(error) && error.find("storm.dll") != std::string::npos);
}

const test::Suite kSuite("starcraft.unit.host", {
                                                    {"import", testImport},
                                                    {"import from the CD", testImportFromCd},
                                                    {"Brood War", testExpansion},
                                                    {"the CD's folder", testCdSetting},
                                                    {"registry", testRegistry},
                                                    {"network", testNetwork},
                                                    {"player", testPlayer},
                                                });

} // namespace
