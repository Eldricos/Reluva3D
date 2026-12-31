// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The machine Rogue Squadron 3D's program is run on: its drives, its
// registry and what stands in for its libraries. The program itself isn't
// here to be run.
//
//   reluva-tests factor5.unit.host

#include "engines/factor5/detection.h"
#include "engines/factor5/host/game_process.h"

#include "tests/engines/factor5/fixtures.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::factor5;
using namespace reluva::factor5::testing;

namespace {

namespace stdfs = std::filesystem;

// Calls a function the program would have imported.
uint32_t call(GameProcess &game, const char *dll, const char *name, const std::vector<uint32_t> &args) {
    uint32_t result = 0;
    CHECK(game.process().provides(dll, name));
    CHECK(!game.cpu().call(game.process().provided(dll, name), args, result));
    return result;
}

uint32_t text(GameProcess &game, const std::string &s) {
    const uint32_t at = game.process().memory().alloc(uint32_t(s.size() + 1));
    game.cpu().writeString(at, s, uint32_t(s.size() + 1));
    return at;
}

// What the program's check of its CD looks at (0x4ec466), and where it saves.
void testDrives(const stdfs::path &tmp) {
    std::vector<test::IsoEntry> files = installFiles();
    files.push_back(bundle("ROGUE/DATA/BUNDLE.000"));
    files.push_back(bundle("ROGUE/DATA/BUNDLE.001"));
    writeFiles(tmp / "install", files);
    GameProcess game(tmp / "install", findCdData(tmp / "install", {}), tmp / "save");
    const auto &p = game.process();
    const auto same = [&](const char *path, const char *file) {
        const stdfs::path found = p.hostPath(path, false);
        return stdfs::exists(found) && stdfs::equivalent(found, tmp / "install" / file);
    };
    CHECK(same("C:\\bundle.000", "BUNDLE.000"));
    CHECK(same("D:\\Rogue\\Data\\bundle.000", "ROGUE/DATA/BUNDLE.000"));
    CHECK(call(game, "KERNEL32.dll", "GetDriveTypeA", {text(game, "D:\\")}) == 5); // DRIVE_CDROM
    const uint32_t label = game.process().memory().alloc(32);
    CHECK(call(game, "KERNEL32.dll", "GetVolumeInformationA", {text(game, "D:\\"), label, 32, 0, 0, 0, 0, 0}) != 0);
    CHECK(game.cpu().string(label).rfind("ROGUE_1_00", 0) == 0);

    CHECK(stdfs::is_directory(tmp / "save" / "PlayerProfiles" / "Backup"));
    CHECK(p.hostPath("C:\\PlayerProfiles\\Player_00.sav", true).lexically_relative(tmp / "save") ==
          stdfs::path("PlayerProfiles") / "Player_00.sav");
    CHECK(!stdfs::exists(tmp / "install" / "PlayerProfiles"));
}

// Without a card, the game's search for Glide ends with nothing, and it
// draws through Direct3D; and there are no force feedback effects to be had.
void testLibraries(const stdfs::path &tmp) {
    GameProcess game(tmp / "install", {}, tmp / "save");
    const uint32_t found = game.process().memory().alloc(512);
    CHECK(call(game, "KERNEL32.dll", "SearchPathA", {0, text(game, "glide2x.dll"), 0, 512, found, 0}) == 0);
    CHECK(call(game, "KERNEL32.dll", "SearchPathA", {0, text(game, "ddraw.dll"), 0, 512, found, 0}) != 0);
    CHECK(call(game, "IFORCE2.dll", "_IFLoadProjectFile@8", {text(game, "bundle.003"), 0}) == 0);
    CHECK(call(game, "IFORCE2.dll", "_IFCreateEffects@12", {0, 0, 0}) == 0);
}

// Why it can't be started is said.
void testProblems(const stdfs::path &tmp) {
    const auto problem = [&](const stdfs::path &install, const stdfs::path &cd) {
        GameProcess game(install, cd, tmp / "save");
        CHECK(!game.followLog([](const std::string &) {}));
        uint32_t exitCode = 0;
        CHECK(bool(game.run(exitCode)));
        const Error err = game.load();
        return err ? err.message : std::string();
    };
    writeFiles(tmp / "install", installFiles());
    writeFiles(tmp / "cd", cdFiles());
    const stdfs::path cd = tmp / "cd" / "ROGUE" / "DATA";
    CHECK(problem(tmp / "install", {}).find("ROGUE/DATA wasn't found") != std::string::npos);
    CHECK(problem(tmp, cd).find("isn't in") != std::string::npos);
    // The fixture's program is only a name.
    CHECK(problem(tmp / "install", cd).rfind("Rogue Squadron.EXE: ", 0) == 0);
}

// The CD's folder copied under another name is still \ROGUE on the drive.
void testRenamedCopy(const stdfs::path &tmp) {
    writeFiles(tmp / "install", installFiles());
    writeFiles(tmp / "cd", cdFiles());
    stdfs::rename(tmp / "cd" / "ROGUE", tmp / "copy");
    GameProcess game(tmp / "install", tmp / "copy" / "DATA", tmp / "save");
    const stdfs::path found = game.process().hostPath("D:\\ROGUE\\data\\BUNDLE.001", false);
    CHECK(stdfs::exists(found) && stdfs::equivalent(found, tmp / "copy" / "DATA" / "BUNDLE.001"));
}

// What the game writes to its registry key is there the next time; what
// Reluva sets of its own isn't changed by it.
void testRegistry(const stdfs::path &tmp) {
    const char *key = "HKEY_LOCAL_MACHINE\\Software\\LucasArts Entertainment Company LLC\\Rogue Squadron\\v1.0";
    {
        GameProcess game(tmp / "install", {}, tmp / "save");
        const uint32_t handle = game.process().memory().alloc(8);
        const uint32_t value = game.process().memory().alloc(4);
        game.cpu().write32(value, 2);
        const std::string path = std::string(key).substr(19);
        CHECK(call(game, "ADVAPI32.dll", "RegOpenKeyExA", {0x80000002u, text(game, path), 0, 0xf003f, handle}) == 0);
        for (const char *name : {"CurrentPlayer", "CD Path"})
            CHECK(call(game, "ADVAPI32.dll", "RegSetValueExA",
                       {game.cpu().read32(handle), text(game, name), 0, 4, value, 4}) == 0);
    }
    GameProcess again(tmp / "install", {}, tmp / "save");
    uint32_t type = 0;
    CHECK((again.process().registryValue(key, "CurrentPlayer", &type) == std::vector<uint8_t>{2, 0, 0, 0}));
    CHECK(type == 4);
    CHECK((again.process().registryValue(key, "CD Path", &type) == std::vector<uint8_t>{'D', ':', '\\', 0}));
}

} // namespace

static const reluva::test::Suite kSuite("factor5.unit.host", {
                                                                 {"drives", testDrives},
                                                                 {"libraries", testLibraries},
                                                                 {"problems", testProblems},
                                                                 {"renamed copy", testRenamedCopy},
                                                                 {"registry", testRegistry},
                                                             });
