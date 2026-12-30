// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// James Bond 007: Nightfire as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/nightfire/data/engine-record.txt.
//
//   reluva-tests nightfire.engine [--update]
//
// So far it only checks the install is found, as a release it doesn't
// know, and Verify Game Files: add steps as the engine learns to read and
// run its games (see tests/engines/idtech3/engine.cpp), then --update and
// review the record.

#include "engines/registry.h"

#include "tests/engines/nightfire/archive_writer.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <fstream>

using namespace reluva;

namespace {

// The files detection keys on, where the game installs them, with
// contents of their own: no release's, so it's found by their names. The
// archive is a whole one, of two made-up files, one compressed.
void makeInstall(const std::filesystem::path &dir) {
    for (const char *name : {"engine.dll", "bond/dlls/game.dll", "bond/cl_dlls/client.dll"}) {
        std::filesystem::create_directories((dir / name).parent_path());
        std::ofstream(dir / name, std::ios::binary) << "not the game's";
    }
    using nightfire::test::bytesOf;
    const nightfire::test::ArchiveFolder root{"ROOT",
                                              {{"made-up.txt", bytesOf("not the game's"), false}},
                                              {{"maps", {{"made-up.bsp", bytesOf("nor this"), true}}, {}}}};
    const std::vector<uint8_t> archive = nightfire::test::buildArchive(root);
    std::ofstream(dir / "bond/assets.007", std::ios::binary)
        .write(reinterpret_cast<const char *>(archive.data()), std::streamsize(archive.size()));
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    makeInstall(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("nightfire");
    if (!engine)
        return test::fail("nightfire isn't registered");
    const std::vector<DetectedGame> found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    if (!found.empty())
        rec.add("detect.description", found[0].description);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/nightfire/data/engine-record.txt", "nightfire.engine",
              "tests/engines/nightfire/engine.cpp");
}

// Verify Game Files checks what detection does, an unknown release's files
// by name alone, and reads the whole archive: it fails without engine.dll,
// naming it, and names the archive overwritten, but not game.dll.
void verifyTest(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install");
    test::checkVerifyGameFiles("nightfire", "nightfire", tmp / "install", "engine.dll", "bond/assets.007",
                               "bond/dlls/game.dll");

    // A byte of the compressed file changed, which only reading it shows.
    makeInstall(tmp / "damaged");
    const std::filesystem::path archive = tmp / "damaged/bond/assets.007";
    std::fstream file(archive, std::ios::binary | std::ios::in | std::ios::out);
    file.seekp(std::streamoff(std::filesystem::file_size(archive) - 20 - 8));
    file.put('X');
    file.close();
    const MetaEngine *engine = findEngine("nightfire");
    const Error err = engine ? engine->verifyGameFiles("nightfire", tmp / "damaged") : Error::fail("");
    CHECK(err && err.message.find("bond/assets.007: its file maps/made-up.bsp can't be read") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("nightfire.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                            {"verify game files", verifyTest},
                                        });
