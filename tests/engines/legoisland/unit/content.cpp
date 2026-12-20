// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Island's content adapter (P7.8b): a mod profile's folders read
// over the game folder, which the program finds as its install folder and
// as the CD's drive, and the adapter obligations held there.
//
//   reluva-tests legoisland.unit.content

#include "engines/content_start.h"
#include "engines/legoisland/content.h"
#include "engines/legoisland/host/game_process.h"
#include "engines/registry.h"

#include "tests/support/content_fixture.h"
#include "tests/support/program_writer.h"

#include "common/sha256.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <set>

using namespace reluva;
using namespace reluva::test;

namespace {

namespace stdfs = std::filesystem;

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string sha256(const std::string &text) {
    Sha256 hash;
    hash.update(text.data(), text.size());
    return hash.hexDigest();
}

ContentFixture makeFixture(const stdfs::path &tmp) {
    return ContentFixture(tmp, "legoisland", "legoisland", "LEGO Island");
}

constexpr const char *kInstall = "C:\\Program Files\\LEGO Island\\";

// The fixture's game as an import holds it: the install, and the CD's
// scripts in lego/Scripts; the mods laid out the same way.
void makeRelease(const ContentFixture &fixture) {
    writeFile(fixture.game / "ISLE.EXE", tinyProgram());
    writeFile(fixture.game / "LEGO1.DLL", tinyProgram());
    writeFile(fixture.game / "lego" / "data" / "WORLD.WDB", "base world");
    writeFile(fixture.game / "lego" / "Scripts" / "ISLE.SI", "base isle");
    writeFile(fixture.game / "lego" / "Scripts" / "INFOMAIN.SI", "base info");
    writeFile(fixture.mods / "alpha" / "LEGO" / "DATA" / "world.wdb", "alpha world");
    writeFile(fixture.mods / "alpha" / "LEGO1.DLL", "a mod's code");
    writeFile(fixture.mods / "beta" / "lego" / "scripts" / "isle.si", "beta isle");
    writeFile(fixture.mods / "unused" / "lego" / "Scripts" / "INFOMAIN.SI", "MARKER");
}

std::vector<ContentFolderLayer> sessionLayers(const ContentSession &session, const stdfs::path &release) {
    std::vector<ContentFolderLayer> layers;
    CHECK(succeeded(legoisland::contentLayers(session, release, layers)));
    return layers;
}

// The game's process as the engine gives it, `layers` over the release.
struct Guest {
    legoisland::GameProcess game;

    Guest(const stdfs::path &release, const std::vector<ContentFolderLayer> &layers, const stdfs::path &saves,
          std::vector<ContentApprovedPatch> patches = {})
        : game(release, 16) {
        game.setSaveFolder(saves);
        game.setLayers(layers);
        game.setPatches(std::move(patches));
    }
    // A file's bytes as the game reads it, or "(missing)".
    std::string read(const std::string &name) {
        const auto path = game.process().mapPath(name, false);
        std::error_code ec;
        return path && stdfs::is_regular_file(*path, ec) ? fileText(*path) : "(missing)";
    }
};

// What the game reads with a profile's mods, by each name it has for its files.
void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Guest guest(fixture.game, sessionLayers(*session, fixture.game), tmp / "saves");
    CHECK(guest.read(std::string(kInstall) + "LEGO\\DATA\\WORLD.WDB") == "alpha world");
    CHECK(guest.read("C:\\PROGRA~1\\LEGOIS~1\\lego\\data\\world.wdb") == "alpha world");
    CHECK(guest.read("D:\\LEGO\\SCRIPTS\\ISLE.SI") == "beta isle");
    CHECK(guest.read(std::string(kInstall) + "lego\\Scripts\\INFOMAIN.SI") == "base info");
    // Code only from the release: a mod's DLL is never loaded.
    CHECK(guest.read(std::string(kInstall) + "LEGO1.DLL") == tinyProgram());
    CHECK(guest.read("C:\\Elsewhere\\WORLD.WDB") == "(missing)");
}

// Writes go to the profile's folder, read first; nor is a DLL the game wrote run.
void testWrites(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    Guest guest(fixture.game, {}, tmp / "saves");
    const auto saved = guest.game.process().mapPath(std::string(kInstall) + "Players.gsi", true);
    CHECK(saved && saved->parent_path() == tmp / "saves");
    CHECK(!guest.game.process().mapPath("D:\\LEGO\\SCRIPTS\\ISLE.SI", true));
    CHECK(!guest.game.process().mapPath(std::string(kInstall) + ".reluva-cache\\x", true));
    writeFile(tmp / "saves" / "LEGO1.DLL", "the game's own");
    writeFile(tmp / "saves" / "lego" / "Scripts" / "ISLE.SI", "written");
    writeFile(tmp / "saves" / ".reluva-cache" / "x", "Reluva's");
    CHECK(guest.read(std::string(kInstall) + "LEGO1.DLL") == tinyProgram());
    CHECK(guest.read("D:\\LEGO\\SCRIPTS\\ISLE.SI") == "written");
    CHECK(guest.read(std::string(kInstall) + ".reluva-cache\\x") == "(missing)");
}

// An empty profile reads what none does; a disabled mod's files are never read.
void testObligations(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const std::vector<std::string> names{std::string(kInstall) + "lego\\data\\WORLD.WDB", "D:\\LEGO\\SCRIPTS\\ISLE.SI",
                                         "D:\\LEGO\\SCRIPTS\\INFOMAIN.SI", std::string(kInstall) + "LEGO1.DLL"};
    Guest vanilla(fixture.game, {}, tmp / "vanilla");
    std::string empty;
    CHECK(succeeded(fixture.manager.createProfile("Empty", empty)));
    CHECK(succeeded(fixture.manager.select(empty)));
    if (const auto session = fixture.start({true, false})) {
        CHECK(sessionLayers(*session, fixture.game).empty());
        Guest none(fixture.game, sessionLayers(*session, fixture.game), tmp / "empty");
        for (const std::string &name : names)
            CHECK(none.read(name) == vanilla.read(name));
    } else {
        fail("no session for an empty profile");
    }
    CHECK(succeeded(fixture.manager.select(fixture.profile)));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    Guest guest(fixture.game, sessionLayers(*session, fixture.game), tmp / "saves");
    for (const std::string &name : names)
        CHECK(guest.read(name).find("MARKER") == std::string::npos);
}

GameTarget makeTarget(const ContentFixture &fixture) {
    GameTarget target;
    target.engineId = "legoisland";
    target.gameId = "legoisland";
    target.description = "LEGO Island";
    target.target = fixture.target;
    target.path = fixture.game;
    return target;
}

// A mod's patch to the program, agreed to at the start and applied as the
// game loads it.
void testPatches(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const std::string program = tinyProgram();
    const std::string patch = "reluva-patch 1\nprogram " + sha256(program) + "\n401001 01 02\n";
    writeFile(fixture.mods / "patching" / "reluva.mod.ini", "[mod]\nschema=1\nname=Patching\nversion=1\n");
    writeFile(fixture.mods / "patching" / "isle.exe.rpatch", patch);
    // Not one of the game's programs; nor is a disabled mod's.
    writeFile(fixture.game / "CONFIG.EXE", program);
    writeFile(fixture.mods / "patching" / "config.exe.rpatch", patch);
    writeFile(fixture.mods / "unused" / "isle.exe.rpatch", patch);
    std::string patching;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "patching", patching)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, patching, true)));
    CHECK(legoisland::isProgram("isle.exe") && legoisland::isProgram("lego1.dll"));
    CHECK(!legoisland::isProgram("config.exe") && !legoisland::isProgram("ISLE.EXE"));
    const MetaEngine *meta = findEngine("legoisland");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kCode);
    if (start.step() != ContentStart::Step::kCode)
        return;
    const auto &items = start.code()->items();
    CHECK(items.size() == 1 && start.code()->refused().empty());
    if (items.size() == 1)
        CHECK(items[0].mod == "Patching" && items[0].name == "isle.exe.rpatch" && items[0].target == "isle.exe" &&
              items[0].targetDigest == sha256(program));
    CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && launched->content->approvedPatches().size() == 1);
    if (!launched || !launched->content)
        return;
    const auto ran = [&](const std::vector<ContentApprovedPatch> &patches, uint32_t &result) {
        Guest guest(fixture.game, {}, tmp / "saves", patches);
        std::string said;
        guest.game.process().output = [&said](const std::string &text) { said += text; };
        if (guest.game.load())
            return std::string("(not loaded)");
        // The DLL is the same program: the patch is to ISLE.EXE alone.
        for (const char *name : {"LEGO1.DLL", "ISLE.EXE"}) {
            const x86::Win32Process::Module *module = guest.game.process().module(name);
            CHECK(module != nullptr);
            if (!module)
                return std::string("(no module)");
            uint32_t got = 0;
            if (const Error error = guest.game.cpu().call(module->base + 0x1000, {}, got))
                fail(error.message);
            result = result * 10 + got;
        }
        return said;
    };
    // The patches as the start gives them to the host.
    ContentFolderStart content;
    CHECK(succeeded(legoisland::startContent(*launched, content)) && content.patches.size() == 1);
    uint32_t result = 0;
    CHECK(ran({}, result).empty() && result == 11);
    result = 0;
    CHECK(ran(content.patches, result) == "patched by Patching: isle.exe.rpatch\n" && result == 12);
    // Agreed to with another program: the load fails.
    auto other = content.patches;
    other[0].patch.edits[0].before = {5};
    CHECK(ran(other, result) == "(not loaded)");
}

const std::string kScript = R"(-- reluva-script 1
-- level content
function build()
    reluva.write("lego/scripts/made.si", reluva.read("lego/scripts/isle.si"))
    print("made")
end
)";

// A mod's script: what it may never write, and its files placed above its
// mod as the start runs it.
void testScripts(const stdfs::path &tmp) {
    const auto writable = legoisland::scriptLimits().writable;
    CHECK(writable("lego/scripts/isle.si") && writable("lego/data/world.wdb"));
    for (const std::string name : {"isle.exe", "lego1.dll", "isle.exe.rpatch", "x.lua", "a?"})
        CHECK(!writable(name));
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    writeFile(fixture.mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\nversion=1\n");
    writeFile(fixture.mods / "alpha" / "reluva.mod.lua", kScript);
    const MetaEngine *meta = findEngine("legoisland");
    CHECK(meta && meta->contentScriptLimits());
    if (!meta)
        return;
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kCode);
    if (start.step() != ContentStart::Step::kCode)
        return;
    CHECK(start.code()->items().size() == 1);
    start.allowScript(0, ContentScriptLevel::kContent);
    CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    if (!launched || !launched->content)
        return;
    ContentFolderStart content;
    std::vector<std::string> log;
    CHECK(succeeded(legoisland::startContent(*launched, content, nullptr, &log)));
    const std::vector<ContentFolderLayer> &layers = content.layers;
    CHECK(log == std::vector<std::string>{"Alpha: made"});
    // alpha, its script's files, beta.
    CHECK(layers.size() == 3 && layers[1].folder.parent_path() == launched->savePath / ".reluva-cache");
    // The cache is in the save folder, which the game reads first, but isn't the game's.
    Guest guest(fixture.game, layers, launched->savePath);
    CHECK(guest.read("D:\\LEGO\\SCRIPTS\\MADE.SI") == "base isle");
    CHECK(guest.read(std::string(kInstall) + ".reluva-cache") == "(missing)");
}

// The launcher's start.
void testContentStart(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const MetaEngine *meta = findEngine("legoisland");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    CHECK((meta->contentSupport() == ContentSupport{true, false}));
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && launched->content->plan().mountedMods().size() == 2);
    if (!launched)
        return;
    ContentFolderStart content;
    content.layers = {{tmp / "stale", {}}};
    content.patches.resize(1);
    CHECK(succeeded(legoisland::startContent(*launched, content)));
    CHECK(content.patches.empty());
    const std::vector<ContentFolderLayer> &layers = content.layers;
    CHECK(layers == sessionLayers(*launched->content, launched->path) && layers.size() == 2);
    GameTarget plain = makeTarget(fixture);
    content.patches.resize(1);
    CHECK(succeeded(legoisland::startContent(plain, content)) && content.layers.empty() && content.patches.empty());
}

// Where a package's files go: the game's lego folder, as it's spelled.
void testLayout(const stdfs::path &tmp) {
    writeFile(tmp / "game" / "LEGO" / "DATA" / "WORLD.WDB", "world");
    CHECK(legoisland::contentLayout(tmp / "game").folders == std::vector<std::string>{"LEGO"});
    CHECK(legoisland::contentLayout(tmp / "none").folders == std::vector<std::string>{"lego"});
    const MetaEngine *meta = findEngine("legoisland");
    GameTarget target;
    target.path = tmp / "game";
    CHECK(meta && meta->contentLayout(target) && meta->contentLayout(target)->game == "LEGO Island");
}

// The release's files: an import's, the CD's, each once in lower case and
// signed; the installer's beside them; the player's own named apart.
void testOfficialFiles(const stdfs::path &) {
    const auto files = legoisland::officialFiles("legoisland");
    CHECK(legoisland::officialFiles("other").empty() && legoisland::secretFiles("other").empty());
    std::set<std::string> names;
    for (const FileSignature &file : files) {
        CHECK(names.insert(file.name).second && file.name == normalizeArchiveName(file.name));
        CHECK(file.md5.size() == 32 && file.size > 0);
    }
    CHECK(files.size() == 58);
    const auto has = [&](const std::string &name, const std::string &md5, int64_t size) {
        return std::any_of(files.begin(), files.end(), [&](const FileSignature &file) {
            return file.name == name && file.md5 == md5 && file.size == size;
        });
    };
    // As detection signs the game.
    CHECK(has("lego1.dll", "b7ca2f80366a427797cc3f820c48a0f1", 1134080));
    CHECK(has("lego/data/world.wdb", "a2de77ebfa5164ec949f19cd5c7bb58c", 9944860));
    CHECK(has("isle.exe", "3f55861b36a2db58dc77e654a1e30858", 86528));
    for (const char *name :
         {"lego/scripts/isle/isle.si", "lego/scripts/nocd.si", "mfc42.dll", "msrun.exe", "uninst.ini"})
        CHECK(names.count(name) == 1);
    const auto secret = legoisland::secretFiles("legoisland");
    CHECK((secret == std::vector<std::string>{"install.log", "players.gsi", "history.gsi"}));
    for (const std::string &name : secret)
        CHECK(names.count(name) == 0);
    const MetaEngine *meta = findEngine("legoisland");
    CHECK(meta && meta->officialFiles("legoisland").size() == files.size() &&
          meta->secretFiles("legoisland") == secret);
}

} // namespace

static const reluva::test::Suite kSuite("legoisland.unit.content", {
                                                                       {"reads", testReads},
                                                                       {"writes", testWrites},
                                                                       {"obligations", testObligations},
                                                                       {"patches", testPatches},
                                                                       {"scripts", testScripts},
                                                                       {"content start", testContentStart},
                                                                       {"layout", testLayout},
                                                                       {"official files", testOfficialFiles},
                                                                   });
