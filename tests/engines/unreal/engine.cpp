// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Unreal engine as a whole, without any game's files: the basic engine
// test, run by ctest and CI. It makes a small install of its own (a System
// folder with its .ini and packages built here, a Textures folder), finds
// it as The Fallen, opens its packages through the .ini's search path,
// reads the level it would start in and decodes a texture, and writes what
// happens into a record (tests/support/record.h), compared with
// tests/engines/unreal/data/engine-record.txt.
//
//   reluva-tests unreal.engine [--update]

#include "engines/registry.h"
#include "engines/unreal/formats/package_set.h"
#include "engines/unreal/formats/texture.h"
#include "image/image.h"

#include "tests/engines/unreal/support.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <fstream>

using namespace reluva;
using namespace reluva::unreal;

namespace {

void write(const std::filesystem::path &file, const std::vector<uint8_t> &data) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
}

void writeText(const std::filesystem::path &file, const std::string &text) {
    write(file, std::vector<uint8_t>(text.begin(), text.end()));
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    test::Record rec;
    const MetaEngine *engine = findEngine("unreal");
    if (!engine)
        return test::fail("unreal isn't registered");

    // Nothing there yet: not a game.
    std::filesystem::create_directories(dir);
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));

    // The install: Core and Engine (empty packages are enough to be found),
    // the .ini, and a texture package where its Paths say.
    const std::vector<uint8_t> empty = test_data::PackageWriter().build();
    write(dir / "System" / "Core.u", empty);
    write(dir / "System" / "Engine.u", empty);
    writeText(dir / "System" / "DS9.ini", "[URL]\r\nLocalMap=Title.dsm\r\n\r\n[Core.System]\r\nPaths=*.u\r\n"
                                          "Paths=../Maps/*.dsm\r\nPaths=../Textures/*.utx\r\n");
    write(dir / "Textures" / "Walls.utx", test_data::texturePackage());
    const std::vector<DetectedGame> games = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(games.size()));
    rec.add("detect.game", games.empty() ? "" : games[0].gameId);

    PackageSet packages;
    std::vector<std::string> warnings;
    if (Error err = packages.open(dir, "DS9.ini", &warnings))
        rec.fail("packages.open", err.message);
    std::string names;
    for (const std::string &name : packages.names())
        names += (names.empty() ? "" : " ") + name;
    rec.add("packages.names", names);
    // The Maps folder its Paths name isn't there.
    for (const std::string &warning : warnings)
        rec.add("packages.warning", warning);

    std::ifstream ini(packages.iniFile(), std::ios::binary);
    const std::string iniText((std::istreambuf_iterator<char>(ini)), std::istreambuf_iterator<char>());
    rec.add("ini.local_map", iniValue(iniText, "url", "localmap"));

    const Package *walls = packages.get("walls");
    if (!walls) {
        rec.fail("texture", packages.error("walls"));
    } else {
        image::Image picture;
        const int brick = walls->findExport("Brick", "Texture");
        if (Error err = decodeTexture(packages, *walls, brick, picture))
            rec.fail("texture", err.message);
        else
            rec.add("texture.brick", std::to_string(picture.w) + "x" + std::to_string(picture.h) + " " +
                                         test::Hash().bytes(picture.rgba).hex());
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/unreal/data/engine-record.txt", "unreal.engine",
              "tests/engines/unreal/engine.cpp");
}

// Verify Game Files checks the release's files, then that each package
// opens. A game Reluva doesn't know is checked for the engine's own
// packages.
void verifyTest(const std::filesystem::path &tmp) {
    const auto makeInstall = [](const std::filesystem::path &dir, const char *ini) {
        const std::vector<uint8_t> empty = test_data::PackageWriter().build();
        write(dir / "System" / "Core.u", empty);
        write(dir / "System" / "Engine.u", empty);
        writeText(dir / "System" / ini, "[Core.System]\r\nPaths=*.u\r\nPaths=../Textures/*.utx\r\n");
        write(dir / "Textures" / "Walls.utx", test_data::texturePackage());
        write(dir / "Textures" / "Floors.utx", test_data::texturePackage());
    };
    // The Fallen's files besides its packages.
    const auto makeFallen = [&](const std::filesystem::path &dir) {
        makeInstall(dir, "DS9.ini");
        for (const char *name :
             {"System/Default.ini", "System/DefUser.ini", "movies/intro.avi", "int/CIN_Dialogue.txt",
              "int/DS9_Dialogue.txt", "int/GEN_Dialogue.txt", "int/GTG_Dialogue.txt", "int/M00_Dialogue.txt",
              "int/M01_Dialogue.txt", "int/M03_Dialogue.txt", "int/M04_Dialogue.txt", "int/M05_Dialogue.txt",
              "int/M06_Dialogue.txt", "int/M07_Dialogue.txt", "int/M10_Dialogue.txt", "int/M11_Dialogue.txt",
              "int/TRN_Dialogue.txt"})
            writeText(dir / name, "");
        write(dir / "mp3" / "evil.mp3", {0xff, 0xfb, 0x92, 0x00});
    };
    makeFallen(tmp / "fallen");
    test::checkVerifyGameFiles("unreal", "ds9fallen", tmp / "fallen", "System/Core.u", "Textures/Walls.utx",
                               "Floors.utx");
    makeInstall(tmp / "other", "Default.ini");
    test::checkVerifyGameFiles("unreal", "ue1", tmp / "other", "System/Engine.u", "Textures/Walls.utx", "Floors.utx");

    // A dialogue table some copies lack, and a track that isn't an MP3.
    const std::filesystem::path fallen = tmp / "fallen2";
    makeFallen(fallen);
    const MetaEngine *meta = findEngine("unreal");
    CHECK(meta && !meta->verifyGameFiles("ds9fallen", fallen));
    std::filesystem::remove(fallen / "int" / "TRN_Dialogue.txt");
    writeText(fallen / "mp3" / "evil.mp3", "RIFF");
    const Error err = meta ? meta->verifyGameFiles("ds9fallen", fallen) : Error::fail("");
    CHECK(err && err.message.find("int/TRN_Dialogue.txt is missing") != std::string::npos);
    CHECK(err && err.message.find("evil.mp3: isn't an MP3") != std::string::npos);
    // The version is only known for a release detection knows.
    CHECK(meta && meta->titleInfo("ds9fallen", fallen).version.empty());
    CHECK(meta && meta->titleInfo("ds9fallen", tmp / "missing").name == "Star Trek: Deep Space Nine - The Fallen");
}

} // namespace

static const reluva::test::Suite kSuite("unreal.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                            {"verify game files", verifyTest},
                                        });
