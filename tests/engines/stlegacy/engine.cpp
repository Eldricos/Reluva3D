// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what the launcher does with it (Add Game, Import Game, starting
// it), and writes what happens into a record (counts, checksums:
// tests/support/record.h), compared with
// tests/engines/stlegacy/data/engine-record.txt.
//
//   reluva-tests stlegacy.engine [--update]
//
// The game isn't played yet, so starting it ends at once with the reason.

#include "common/headless_system.h"
#include "engines/registry.h"

#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <fstream>

using namespace reluva;

namespace {

void write(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

// The files detection knows, some of the others, and the DirectX setup.
void makeInstall(const std::filesystem::path &dir) {
    write(dir / "Legacy.exe", "a program");
    write(dir / "NetworkManager.dll", "a library");
    write(dir / "db.pak", "a database");
    write(dir / "I AM AN ENGLISH FILE.txt", "a marker");
    write(dir / "Readme.txt", "the readme");
    write(dir / "Input.map", "keys");
    write(dir / "odf/ships/a.odf", "an object");
    write(dir / "Textures/DDS/weapon empty.dds", "a texture");
    write(dir / "odf/chunkgen/e.odf", "");
    write(dir / "DirectX/DXSETUP.exe", "Microsoft's");
    write(dir / "DirectX/dxnt.cab", "Microsoft's");
}

std::string described(const std::vector<DetectedGame> &found) {
    std::string out;
    for (const DetectedGame &g : found)
        out += (out.empty() ? "" : "; ") + g.gameId + " " + g.description + " (" + g.language + ", " + g.platform + ")";
    return out;
}

void engineTest(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("stlegacy");
    if (!engine)
        return test::fail("stlegacy isn't registered");
    test::Record rec;
    std::filesystem::create_directories(tmp / "empty");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(tmp / "empty").size()));
    rec.add("import.empty", static_cast<int64_t>(engine->planImport(tmp / "empty").size()));

    const std::filesystem::path install = tmp / "install";
    makeInstall(install);
    const std::vector<DetectedGame> found = engine->detect(install);
    rec.add("detect.install", static_cast<int64_t>(found.size()));
    rec.add("detect.install.game", described(found));
    const GameTitleInfo title = engine->titleInfo("stlegacy", install);
    rec.add("title", title.name + "; version '" + title.version + "'; language '" + title.language + "'");

    const std::vector<ImportPlan> plans = engine->planImport(install);
    rec.add("import.plans", static_cast<int64_t>(plans.size()));
    if (plans.size() == 1) {
        const ImportPlan &plan = plans[0];
        rec.add("import.game", plan.game.description);
        test::Hash files;
        int64_t inDirectX = 0;
        for (const ImportPlan::File &f : plan.files) {
            files.text(f.to).i32(static_cast<int32_t>(f.size));
            inDirectX += f.to.rfind("DirectX/", 0) == 0 ? 1 : 0;
        }
        rec.add("import.files",
                std::to_string(plan.files.size()) + " " + std::to_string(plan.totalBytes()) + " " + files.hex());
        rec.add("import.directx", inDirectX);
        for (const std::string &note : plan.notes)
            rec.add("import.note", note);
        rec.add("import.labels", plan.addPatchLabel + "|" + plan.addFolderLabel + "|" + plan.incomplete);
        const Error copied = runImport(plan, tmp / "game", nullptr);
        rec.add("imported", copied ? copied.message : "ok");
        rec.add("imported.detect", described(engine->detect(tmp / "game")));
        rec.add("imported.verify", engine->verifyGameFiles("stlegacy", tmp / "game") ? "fails" : "passes");
    }

    // Started, it says why it can't be played, and the launcher shows that.
    HeadlessSystem system;
    GameTarget target;
    target.engineId = "stlegacy";
    target.gameId = "stlegacy";
    target.description = found.empty() ? "" : found[0].description;
    target.path = install;
    const Error ran = engine->create(system, target)->run();
    rec.add("run", ran ? ran.message : "ran");

    rec.check(RELUVA_SOURCE_DIR "/tests/engines/stlegacy/data/engine-record.txt", "stlegacy.engine",
              "tests/engines/stlegacy/engine.cpp");
}

// A whole install passes Verify Game Files, and one without db.pak fails.
void verifyTest(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install");
    test::checkVerifyGameFiles("stlegacy", "stlegacy", tmp / "install", "db.pak");
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                            {"verify game files", verifyTest},
                                        });
