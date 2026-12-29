// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ultimate Yahtzee's content adapter (P7.8a): a mod profile's folders read
// over the game's drives, C: the game and D: the disc, as the game itself
// reaches its files, and the adapter obligations held there.
//
//   reluva-tests yahtzee.unit.content

#include "engines/content_start.h"
#include "engines/registry.h"
#include "engines/yahtzee/cd_audio.h"
#include "engines/yahtzee/content.h"
#include "engines/yahtzee/host.h"

#include "tests/support/content_fixture.h"
#include "tests/support/program_writer.h"

#include "common/content_names.h"
#include "common/sha256.h"

#include <algorithm>
#include <memory>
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
    return ContentFixture(tmp, "yahtzee", "yahtzee", "Ultimate Yahtzee");
}

// The fixture's game as an import holds it: the disc's files at the top,
// the game in YAHTZEE; the mods laid out the same way.
void makeRelease(const ContentFixture &fixture) {
    writeFile(fixture.game / "YAHTZEE.ID", "disc");
    writeFile(fixture.game / "YAHTZEE.SMK", "movie");
    writeFile(fixture.game / "YAHTZEE" / "YAHTZEE.EXE", tinyProgram());
    writeFile(fixture.game / "YAHTZEE" / "MSS32.DLL", "miles");
    writeFile(fixture.game / "YAHTZEE" / "SCRIPTS" / "PAINTED2.RWX", "base");
    writeFile(fixture.game / "YAHTZEE" / "SCRIPTS" / "TABLE.RWX", "base table");
    writeFile(fixture.mods / "alpha" / "yahtzee" / "scripts" / "painted2.rwx", "alpha");
    writeFile(fixture.mods / "alpha" / "yahtzee" / "MSS32.DLL", "a mod's code");
    writeFile(fixture.mods / "alpha" / "yahtzee" / "MUSIC" / "track02.wav", "alpha music");
    writeFile(fixture.mods / "beta" / "Yahtzee.smk", "beta movie");
    writeFile(fixture.mods / "unused" / "YAHTZEE" / "SCRIPTS" / "TABLE.RWX", "MARKER");
}

std::vector<ContentFolderLayer> sessionLayers(const ContentSession &session, const stdfs::path &release) {
    std::vector<ContentFolderLayer> layers;
    CHECK(succeeded(yahtzee::contentLayers(session, release, layers)));
    return layers;
}

// The game's drives as its host gives them, `layers` over the release.
struct Guest {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu, "YAHTZEE.EXE", true};
    yahtzee::HostOptions options;

    Guest(const stdfs::path &release, const std::vector<ContentFolderLayer> &layers, const stdfs::path &saves,
          std::vector<ContentApprovedPatch> patches = {}) {
        options.game = yahtzee::gameFolder(release);
        options.disc = yahtzee::discFolder(options.game);
        options.saves = saves;
        options.gameLayers = yahtzee::driveLayers(layers, release, options.game);
        options.discLayers = yahtzee::driveLayers(layers, release, options.disc);
        options.patches = std::move(patches);
        yahtzee::addRetailDrives(process, options);
    }
    // A file's bytes as the game reads it, or "(missing)".
    std::string read(const std::string &name) const {
        const auto path = process.mapPath(name, false);
        std::error_code ec;
        return path && stdfs::is_regular_file(*path, ec) ? fileText(*path) : "(missing)";
    }
};

void testDriveLayers(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "release";
    stdfs::create_directories(tmp / "a" / "Yahtzee");
    stdfs::create_directories(tmp / "b");
    stdfs::create_directories(tmp / "c" / "YAHTZEE");
    const std::vector<ContentFolderLayer> layers{
        {tmp / "a", {"yahtzee/scripts/table.rwx", "yahtzee.smk"}},
        {tmp / "b", {}},
        {tmp / "c", {"yahtzee/"}},
    };
    // C:, the release's YAHTZEE: a layer's own, spelled as it has it, with
    // the names hidden there; none where a layer hasn't it or hides it.
    const auto game = yahtzee::driveLayers(layers, release, release / "YAHTZEE");
    CHECK(game.size() == 1);
    if (game.size() == 1)
        CHECK(game[0].folder == tmp / "a" / "Yahtzee" && game[0].hidden == std::set<std::string>{"scripts/table.rwx"});
    // D:, the release's top: as they are.
    CHECK(yahtzee::driveLayers(layers, release, release) == layers);
    CHECK(yahtzee::driveLayers(layers, release, tmp / "elsewhere").empty());
    CHECK(yahtzee::driveLayers(layers, release, {}).empty());
}

// What the game reads through its drives with a profile's mods.
void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Guest guest(fixture.game, sessionLayers(*session, fixture.game), tmp / "saves");
    CHECK(guest.read("C:\\SCRIPTS\\PAINTED2.RWX") == "alpha");
    CHECK(guest.read("C:\\SCRIPTS\\TABLE.RWX") == "base table");
    CHECK(guest.read("D:\\YAHTZEE.SMK") == "beta movie");
    CHECK(guest.read("D:\\YAHTZEE\\SCRIPTS\\PAINTED2.RWX") == "alpha");
    // Code only from the release: a mod's DLL is never loaded.
    CHECK(guest.read("C:\\MSS32.DLL") == "miles");
    CHECK(fileText(yahtzee::retailFile(guest.process, "MUSIC/track02.wav")) == "alpha music");
    CHECK(yahtzee::retailFile(guest.process, "YAHTZEE.SMK", "C").empty());
    CHECK(fileText(yahtzee::retailFile(guest.process, "YAHTZEE.SMK")) == "beta movie");
    for (const std::string &name : yahtzee::cdTrackNames(2))
        CHECK(name.find("track") != std::string::npos);
    CHECK(yahtzee::cdTrackNames(2).front() == "track02.wav" && yahtzee::cdTrackNames(12).size() == 4);
}

// Writes go to the profile's folder, C:'s only; nor is a DLL the game wrote run.
void testWrites(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    Guest guest(fixture.game, {}, tmp / "saves");
    const auto ini = guest.process.mapPath("C:\\WINDOWS\\YAHTZEE.INI", true);
    CHECK(ini && ini->parent_path().parent_path() == tmp / "saves");
    CHECK(!guest.process.mapPath("D:\\YAHTZEE.SMK", true));
    writeFile(tmp / "saves" / "WRITTEN.DLL", "the game's own");
    writeFile(tmp / "saves" / "SCRIPTS" / "TABLE.RWX", "written");
    CHECK(guest.read("C:\\WRITTEN.DLL") == "(missing)");
    CHECK(guest.read("C:\\SCRIPTS\\TABLE.RWX") == "written");
}

// An empty profile reads what none does; a disabled mod's files are never read.
void testObligations(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const std::vector<std::string> names{"C:\\SCRIPTS\\PAINTED2.RWX", "C:\\SCRIPTS\\TABLE.RWX", "D:\\YAHTZEE.SMK",
                                         "C:\\MSS32.DLL", "C:\\MUSIC\\track02.wav"};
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
    target.engineId = "yahtzee";
    target.gameId = "yahtzee";
    target.description = "Ultimate Yahtzee";
    target.target = fixture.target;
    target.path = fixture.game;
    return target;
}

// A mod's patch to the program, agreed to at the start and applied as the
// host loads it.
void testPatches(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const std::string program = tinyProgram();
    const std::string patch = "reluva-patch 1\nprogram " + sha256(program) + "\n401001 01 02\n";
    writeFile(fixture.mods / "patching" / "reluva.mod.ini", "[mod]\nschema=1\nname=Patching\nversion=1\n");
    writeFile(fixture.mods / "patching" / "yahtzee.exe.rpatch", patch);
    // Not one of the game's programs; nor is a disabled mod's.
    writeFile(fixture.game / "YAHTZEE" / "SETUP.EXE", program);
    writeFile(fixture.mods / "patching" / "setup.exe.rpatch", patch);
    writeFile(fixture.mods / "unused" / "yahtzee.exe.rpatch", patch);
    std::string patching;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "patching", patching)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, patching, true)));
    for (const char *name : {"yahtzee.exe", "fyahtzee.exe", "dyahtzee.exe", "mss32.dll", "smackw32.dll"})
        CHECK(yahtzee::isProgram(name));
    CHECK(!yahtzee::isProgram("setup.exe") && !yahtzee::isProgram("rwx30.dll"));
    const MetaEngine *meta = findEngine("yahtzee");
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
        CHECK(items[0].mod == "Patching" && items[0].name == "yahtzee.exe.rpatch" && items[0].target == "yahtzee.exe" &&
              items[0].targetDigest == sha256(program));
    CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && launched->content->approvedPatches().size() == 1);
    if (!launched || !launched->content)
        return;
    const auto ran = [&](const std::vector<ContentApprovedPatch> &patches, uint32_t &result) {
        Guest guest(fixture.game, {}, tmp / "saves", patches);
        std::string said;
        guest.process.output = [&said](const std::string &text) { said += text; };
        const x86::Win32Process::Module *exe = nullptr;
        if (yahtzee::loadRetailImage(guest.cpu, guest.process, guest.options, "YAHTZEE.EXE", exe))
            return std::string("(not loaded)");
        const Error error = guest.cpu.call(exe->base + 0x1000, {}, result);
        if (error)
            fail(error.message);
        return said;
    };
    // The patches as the start gives them to the host.
    ContentFolderStart content;
    CHECK(succeeded(yahtzee::startContent(*launched, content)) && content.patches.size() == 1);
    uint32_t result = 0;
    CHECK(ran({}, result).empty() && result == 1);
    CHECK(ran(content.patches, result) == "patched by Patching: yahtzee.exe.rpatch\n" && result == 2);
    // Agreed to with another program: the load fails.
    auto other = content.patches;
    other[0].patch.edits[0].before = {5};
    CHECK(ran(other, result) == "(not loaded)");
}

// A patch to RenderWare's driver, below the game's top, which RWX20.DLL
// loads itself: reviewed by its own name, and applied as LoadLibrary maps it.
void testDriverPatch(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const std::string driver = tinyProgram();
    writeFile(fixture.game / "YAHTZEE" / "DLLS" / "RWWIN" / "RWDX8D20.DLL", driver);
    writeFile(fixture.mods / "patching" / "reluva.mod.ini", "[mod]\nschema=1\nname=Patching\nversion=1\n");
    writeFile(fixture.mods / "patching" / "rwdx8d20.dll.rpatch",
              "reluva-patch 1\nprogram " + sha256(driver) + "\n401001 01 02\n");
    std::string patching;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "patching", patching)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, patching, true)));
    for (const char *name : {"rwx20.dll", "rwdx8d20.dll", "rwdx6d20.dll", "mfc40.dll", "msvcrt40.dll"})
        CHECK(yahtzee::isProgram(name));
    const MetaEngine *meta = findEngine("yahtzee");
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
        CHECK(items[0].target == "rwdx8d20.dll" && items[0].targetDigest == sha256(driver));
    CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    ContentFolderStart content;
    CHECK(launched && succeeded(yahtzee::startContent(*launched, content)) && content.patches.size() == 1);
    // RWX20.DLL's LoadLibraryA, by the name as the game spells it: the driver's handle,
    // its byte as patched.
    const auto load = [&](const std::vector<ContentApprovedPatch> &patches, std::string &said) {
        Guest guest(fixture.game, {}, tmp / "saves", patches);
        guest.process.output = [&said](const std::string &text) { said += text; };
        const std::string name = "C:\\DLLS\\RWWIN\\RWDX8D20.DLL";
        const uint32_t text = guest.process.memory().alloc(uint32_t(name.size() + 1));
        for (size_t i = 0; i <= name.size(); ++i)
            guest.cpu.write8(text + uint32_t(i), i < name.size() ? uint8_t(name[i]) : 0);
        uint32_t handle = 0;
        CHECK(!guest.cpu.call(guest.process.provided("KERNEL32.dll", "LoadLibraryA"), {text}, handle));
        return handle ? int(guest.cpu.read8(handle + 0x1001)) : -1;
    };
    std::string said;
    CHECK(load({}, said) == 1 && said.empty());
    CHECK(load(content.patches, said) == 2 && said == "patched by Patching: rwdx8d20.dll.rpatch\n");
    // Agreed to with other bytes: LoadLibrary fails, saying why.
    auto other = content.patches;
    other[0].patch.edits[0].before = {5};
    said.clear();
    CHECK(load(other, said) == -1 && said.starts_with("LoadLibraryA: "));
}

const std::string kScript = R"(-- reluva-script 1
-- level content
function build()
    reluva.write("yahtzee/scripts/made.rwx", reluva.read("yahtzee/scripts/painted2.rwx"))
    print("made")
end
)";

// A mod's script: what it may never write, and its files placed above its
// mod as the start runs it.
void testScripts(const stdfs::path &tmp) {
    const auto writable = yahtzee::scriptLimits().writable;
    CHECK(writable("yahtzee/scripts/a.rwx") && writable("yahtzee.smk"));
    for (const std::string name : {"yahtzee/yahtzee.exe", "yahtzee/mss32.dll", "yahtzee.exe.rpatch", "x.lua", "a?"})
        CHECK(!writable(name));
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    writeFile(fixture.mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\nversion=1\n");
    writeFile(fixture.mods / "alpha" / "reluva.mod.lua", kScript);
    const MetaEngine *meta = findEngine("yahtzee");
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
    CHECK(succeeded(yahtzee::startContent(*launched, content, nullptr, &log)));
    const std::vector<ContentFolderLayer> &layers = content.layers;
    CHECK(log == std::vector<std::string>{"Alpha: made"});
    // alpha, its script's files, beta.
    CHECK(layers.size() == 3 && layers[1].folder.parent_path() == launched->savePath / ".reluva-cache");
    // The save folder is C:'s writable copy: the cache in it isn't the game's.
    Guest guest(fixture.game, layers, launched->savePath);
    CHECK(guest.read("C:\\SCRIPTS\\MADE.RWX") == "alpha");
    for (const auto &entry : guest.process.folderEntries("C:\\"))
        CHECK(!entry.name.starts_with(".reluva"));
}

// The launcher's start, and a profile's settings starting as the game's.
void testContentStart(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const MetaEngine *meta = findEngine("yahtzee");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    CHECK((meta->contentSupport() == ContentSupport{true, false, true}));
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, makeTarget(fixture), tmp / "games") == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && launched->content->plan().mountedMods().size() == 2);
    if (!launched)
        return;
    writeFile(launched->gameSavePath / "WINDOWS" / "FYAHTZEE.INI", "game settings");
    ContentFolderStart content;
    content.layers = {{tmp / "stale", {}}};
    content.patches.resize(1);
    CHECK(succeeded(yahtzee::startContent(*launched, content)));
    CHECK(content.patches.empty());
    const std::vector<ContentFolderLayer> &layers = content.layers;
    CHECK(layers == sessionLayers(*launched->content, launched->path) && layers.size() == 2);
    CHECK(fileText(launched->savePath / "WINDOWS" / "FYAHTZEE.INI") == "game settings");
    // Never over the profile's own.
    writeFile(launched->savePath / "WINDOWS" / "FYAHTZEE.INI", "profile settings");
    CHECK(succeeded(yahtzee::startContent(*launched, content)));
    CHECK(fileText(launched->savePath / "WINDOWS" / "FYAHTZEE.INI") == "profile settings");
    GameTarget plain = makeTarget(fixture);
    content.patches.resize(1);
    CHECK(succeeded(yahtzee::startContent(plain, content)) && content.layers.empty() && content.patches.empty());
}

// Where a package's files go: an import's YAHTZEE and movies, or a game
// folder's own folders.
void testLayout(const stdfs::path &tmp) {
    writeFile(tmp / "import" / "YAHTZEE" / "YAHTZEE.EXE", "program");
    const auto imported = yahtzee::contentLayout(tmp / "import");
    CHECK(imported.folders == std::vector<std::string>{"YAHTZEE"} &&
          imported.files == std::vector<std::string>{"*.smk"});
    writeFile(tmp / "game" / "YAHTZEE.EXE", "program");
    writeFile(tmp / "game" / "Scripts" / "A.RWX", "script");
    const auto folder = yahtzee::contentLayout(tmp / "game");
    CHECK(std::find(folder.folders.begin(), folder.folders.end(), "Scripts") != folder.folders.end());
    CHECK(std::find(folder.folders.begin(), folder.folders.end(), "TEXTURES") != folder.folders.end());
    CHECK(std::find(folder.files.begin(), folder.files.end(), "*.hlp") != folder.files.end());
    const MetaEngine *meta = findEngine("yahtzee");
    GameTarget target;
    target.path = tmp / "import";
    CHECK(meta && meta->contentLayout(target) && meta->contentLayout(target)->folders == imported.folders);
}

// The release's files: every edition's import, named once in lower case,
// detection's signatures among them.
void testOfficialFiles(const stdfs::path &) {
    const auto files = yahtzee::officialFiles("yahtzee");
    CHECK(yahtzee::officialFiles("other").empty());
    std::set<std::string> names;
    size_t game = 0;
    for (const FileSignature &file : files) {
        CHECK(names.insert(file.name).second && file.name == normalizeArchiveName(file.name));
        CHECK(file.md5.size() == 32 && file.size > 0);
        game += file.name.starts_with("yahtzee/") ? 1 : 0;
    }
    CHECK(files.size() == 371 + game && game == 368);
    const auto has = [&](const std::string &name, const std::string &md5, int64_t size) {
        return std::any_of(files.begin(), files.end(), [&](const FileSignature &file) {
            return file.name == name && file.md5 == md5 && file.size == size;
        });
    };
    CHECK(has("yahtzee/yahtzee.exe", "c4cab322e8dacd2d8acb72b669fb1fd2", 317952));
    CHECK(has("yahtzee/fyahtzee.exe", "dd0b0aece35b591e9187af5050e4ea44", 319488));
    CHECK(has("yahtzee/dyahtzee.exe", "730d9ea3cf6a27666bddba27cf3538cc", 320512));
    CHECK(has("yahtzee/mss16.dll", "13334de1c4e3cb162405ec2b9d023b38", 94208));
    for (const char *name : {"yahtzee.id", "yahtzee.smk", "credits.smk", "yahtzee/dlls/rwwin/rwx20.dll",
                             "yahtzee/dlls/winnt/msvcrt40.dll", "yahtzee/lisezmoi.txt"})
        CHECK(names.count(name) == 1);
    // Each of the game's files again as an install names it.
    for (const FileSignature &file : files)
        if (file.name.starts_with("yahtzee/"))
            CHECK(has(file.name.substr(8), file.md5, file.size));
    CHECK(names.count("yahtzee.exe") == 1 && names.count("dlls/win31/mfc40.dll") == 1);
    const MetaEngine *meta = findEngine("yahtzee");
    CHECK(meta && meta->officialFiles("yahtzee").size() == files.size());
}

} // namespace

static const reluva::test::Suite kSuite("yahtzee.unit.content", {
                                                                    {"drive layers", testDriveLayers},
                                                                    {"reads", testReads},
                                                                    {"writes", testWrites},
                                                                    {"obligations", testObligations},
                                                                    {"patches", testPatches},
                                                                    {"driver patch", testDriverPatch},
                                                                    {"scripts", testScripts},
                                                                    {"content start", testContentStart},
                                                                    {"layout", testLayout},
                                                                    {"official files", testOfficialFiles},
                                                                });
