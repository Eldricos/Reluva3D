// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: detection, Verify Game Files and the import from
// the CDs, on a made-up install and made-up CDs.

#include "engines/odyssey/kotor/detection.h"
#include "engines/odyssey/kotor/import.h"
#include "engines/registry.h"

#include "tests/engines/odyssey/fixtures.h"
#include "tests/support/installshield_writer.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::odyssey::testing;

namespace {

constexpr uint16_t kTwoDA = 2017;
constexpr uint16_t kTPC = 3007;

// A talk table of no strings: its header alone, the strings' data at 20.
Bytes emptyTalkTable() {
    Bytes b = text("TLK V3.0");
    b.resize(20, 0);
    b[16] = 20;
    return b;
}

// The game's files as setup installs them, made up: its program, a key
// with one BIF, the string table, and an archive of each kind the game
// reads from its folders.
void makeInstall(const std::filesystem::path &root) {
    const std::vector<std::pair<std::string, std::vector<Res>>> bifs = {
        {"data\\2da.bif", {{"appearance", kTwoDA, text("2DA V2.b")}, {"feat", kTwoDA, text("2DA V2.b")}}}};
    writeFile(root / "chitin.key", makeKey(bifs));
    writeFile(root / "data" / "2da.bif", makeBIF(bifs[0].second, 0));
    writeFile(root / "swkotor.exe", text("MZ made up"));
    writeFile(root / "dialog.tlk", emptyTalkTable());
    writeFile(root / "modules" / "m01aa.rim", makeRIM({{"module", 2014, text("IFO")}}));
    writeFile(root / "modules" / "m01aa_s.rim", makeRIM({{"inmodule", 2010, text("NCS")}}));
    writeFile(root / "modules" / "m02aa.mod", makeERF("MOD ", {{"module", 2014, text("IFO")}}));
    writeFile(root / "rims" / "global.rim", makeRIM({{"global", 2014, text("global")}}));
    writeFile(root / "lips" / "localization.mod", makeERF("MOD ", {{"line", 3004, text("lip")}}));
    writeFile(root / "TexturePacks" / "swpc_tex_gui.erf", makeERF("ERF ", {{"button", kTPC, text("gui")}}));
    for (const char *pack : {"tpa", "tpb", "tpc"})
        writeFile(root / "TexturePacks" / ("swpc_tex_" + std::string(pack) + ".erf"),
                  makeERF("ERF ", {{"wall", kTPC, text(pack)}}));
}

void testRegistered() {
    const MetaEngine *engine = findEngine("odyssey");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("odyssey");
    CHECK(engine && engine->detect(tmp).empty());
}

// A release that isn't the US 1.0 is the game all the same, of no version
// or language; without one of its three files it isn't.
void testOtherRelease(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("odyssey");
    if (!engine)
        return test::fail("odyssey isn't registered");
    makeInstall(tmp);
    const std::vector<DetectedGame> found = engine->detect(tmp);
    CHECK(found.size() == 1 && found[0].gameId == "kotor" && found[0].language.empty() &&
          found[0].description == "Star Wars: Knights of the Old Republic (unknown release)");
    CHECK(!odyssey::kotor::knownRelease(tmp));
    const GameTitleInfo title = engine->titleInfo("kotor", tmp);
    CHECK(title.name == "Star Wars: Knights of the Old Republic" && title.version.empty());
    CHECK(engine->titleInfo("kotor", tmp / "gone").name == title.name);
    std::filesystem::remove(tmp / "dialog.tlk");
    CHECK(engine->detect(tmp).empty());
}

// A BIF the key names, deleted, and a module damaged, are each named; the
// texture pack left whole isn't.
void testVerify(const std::filesystem::path &tmp) {
    makeInstall(tmp);
    test::checkVerifyGameFiles("odyssey", "kotor", tmp, "data/2da.bif", "modules/m01aa.rim",
                               "TexturePacks/swpc_tex_gui.erf");
    // A damaged string table, and a BIF without a resource the key names
    // in it, which is the BIF's fault, not the key's.
    makeInstall(tmp / "again");
    const MetaEngine *engine = findEngine("odyssey");
    writeFile(tmp / "again" / "dialog.tlk", text("TLK V3.0 cut short"));
    writeFile(tmp / "again" / "data" / "2da.bif", makeBIF({{"appearance", kTwoDA, text("2DA V2.b")}}, 0));
    const Error err = engine ? engine->verifyGameFiles("kotor", tmp / "again") : Error::fail("no engine");
    CHECK(err && err.message.find("\ndialog.tlk: ") != std::string::npos &&
          err.message.find("\ndata/2da.bif: feat.2da can't be read") != std::string::npos &&
          err.message.find("chitin.key") == std::string::npos);
    // What start-up opens, and a module's other RIM, are named when gone,
    // though the checks of what's there can't see them.
    makeInstall(tmp / "third");
    std::filesystem::remove(tmp / "third" / "rims" / "global.rim");
    std::filesystem::remove(tmp / "third" / "TexturePacks" / "swpc_tex_tpc.erf");
    std::filesystem::remove(tmp / "third" / "modules" / "m01aa_s.rim");
    const Error gone = engine ? engine->verifyGameFiles("kotor", tmp / "third") : Error::fail("no engine");
    for (const char *name : {"rims/global.rim", "TexturePacks/swpc_tex_tpc.erf", "modules/m01aa_s.rim"})
        CHECK(gone && gone.message.find(std::string("\n") + name + " is missing") != std::string::npos);
}

// The made-up install as its CDs' cabinet: setup's own files in a group
// of their own, the game's in another, run on from the first CD's volumes
// onto the second's, with InstallShield 6's version word.
void makeCDs(const std::filesystem::path &tmp, const std::filesystem::path &install) {
    std::vector<test::CabinetFile> files;
    files.push_back({"", "setup.inx", text("setup's script")});
    std::vector<std::filesystem::path> game;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(install))
        if (entry.is_regular_file())
            game.push_back(std::filesystem::relative(entry.path(), install));
    std::stable_sort(game.begin(), game.end());
    for (size_t i = 0; i < game.size(); ++i) {
        std::ifstream in(install / game[i], std::ios::binary);
        Bytes data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string folder = game[i].parent_path().generic_string();
        std::replace(folder.begin(), folder.end(), '/', '\\');
        test::CabinetFile f{folder, game[i].filename().string(), data};
        f.volume = i < game.size() / 2 ? 1 : 2;
        f.split = i + 1 == game.size() / 2;
        files.push_back(f);
    }
    test::writeCabinet({tmp / "cd1", tmp / "cd2"}, files,
                       {{"<Support>Script", 0, 0}, {"SWCABS US", 1, uint32_t(files.size() - 1)}}, 0x0100600c);
}

void testImport(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("odyssey");
    if (!engine)
        return test::fail("odyssey isn't registered");
    makeInstall(tmp / "install");
    makeCDs(tmp, tmp / "install");
    std::vector<ImportPlan> plans = engine->planImport(tmp / "cd1");
    if (plans.size() != 1)
        return test::fail("the first CD isn't taken for the game");
    ImportPlan &plan = plans[0];
    CHECK(plan.game.engineId == "odyssey" && plan.game.gameId == "kotor");
    CHECK(plan.files.size() == 13 && plan.addFolderLabel == "Add Other Disc..." && plan.addPatchLabel.empty());
    CHECK(std::none_of(plan.files.begin(), plan.files.end(),
                       [](const ImportPlan::File &f) { return f.to == "setup.inx"; }));
    // The second CD's volume is wanted, and only another CD gives it.
    CHECK(plan.incomplete.find("data2.cab") != std::string::npos);
    std::string message;
    CHECK(!engine->addToImport(plan, tmp / "install", message) && message.find("data2.cab") != std::string::npos);
    CHECK(!engine->addToImport(plan, tmp / "cd1" / "data1.hdr", message) &&
          message.find("added already") != std::string::npos);
    CHECK(engine->addToImport(plan, tmp / "cd2" / "data2.cab", message) && plan.incomplete.empty());
    CHECK(!engine->addToImport(plan, tmp / "cd2", message) && message.find("added already") != std::string::npos);
    CHECK(!engine->addToImport(plan, tmp / "install", message) && message.find("all added") != std::string::npos);

    // What it copies is the install, which is then found and whole.
    const std::filesystem::path into = tmp / "imported";
    if (Error err = runImport(plan, into, [](uint64_t, uint64_t) { return true; }))
        return test::fail("the import fails: " + err.message);
    for (const auto &entry : std::filesystem::recursive_directory_iterator(tmp / "install"))
        if (entry.is_regular_file()) {
            const auto name = std::filesystem::relative(entry.path(), tmp / "install");
            std::ifstream a(entry.path(), std::ios::binary);
            std::ifstream b(into / name, std::ios::binary);
            const Bytes want((std::istreambuf_iterator<char>(a)), std::istreambuf_iterator<char>());
            const Bytes got((std::istreambuf_iterator<char>(b)), std::istreambuf_iterator<char>());
            if (got != want)
                test::fail("the import's " + name.generic_string() + " isn't the install's");
        }
    CHECK(engine->detect(into).size() == 1 && !engine->verifyGameFiles("kotor", into));

    // Another game's first CD: no group holds the program and the key.
    test::writeCabinet({tmp / "other"}, {{"", "game.exe", text("another game")}}, {{"Game", 0, 0}}, 0x0100600c);
    CHECK(engine->planImport(tmp / "other").empty());
    CHECK(engine->planImport(tmp / "install").empty());
    // The header itself, not its folder, is taken as its CD.
    CHECK(engine->planImport(tmp / "cd1" / "data1.hdr").size() == 1);
}

} // namespace

static const reluva::test::Suite
    kSuite("odyssey.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"other release", [](const std::filesystem::path &tmp) { testOtherRelease(tmp); }},
               {"verify", [](const std::filesystem::path &tmp) { testVerify(tmp); }},
               {"import", [](const std::filesystem::path &tmp) { testImport(tmp); }},
           });
