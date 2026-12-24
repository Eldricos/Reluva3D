// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Unreal engine's content adapter (P7.7): a mod profile's folders over
// the game's, as its packages, settings, text, music and movies are found;
// the layout; a start, its scripts and the settings a profile starts with;
// what a mod's package can't make the engine write.
//
//   reluva-tests unreal.unit.content

#include "common/fs.h"
#include "engines/content_start.h"
#include "engines/registry.h"
#include "engines/unreal/content.h"
#include "engines/unreal/formats/dialog_table.h"
#include "engines/unreal/formats/game_files.h"
#include "engines/unreal/formats/package_set.h"
#include "engines/unreal/vm/vm.h"
#include "engines/unreal/vm/vm_level.h"

#include "tests/support/content_fixture.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>

using namespace reluva;
using namespace reluva::unreal;
using namespace reluva::test;

namespace {

namespace stdfs = std::filesystem;

ContentFixture makeFixture(const stdfs::path &tmp) {
    return ContentFixture(tmp, "unreal", "ds9fallen", "The Fallen");
}

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// What a file found is, by its text; "(missing)" if none is.
std::string found(const GameFiles &files, std::string_view name) {
    const auto file = files.find(name);
    return file ? fileText(*file) : "(missing)";
}

// The fixture's game as an install of The Fallen's shape; alpha replacing
// a texture package and adding a map, beta replacing the same package by
// other cases, the game's text, music, a movie and a setting.
void makeInstall(const ContentFixture &fixture) {
    writeFile(fixture.game / "System" / "DS9.ini",
              "[URL]\nLocalMap=Title.dsm\n[Core.System]\nPaths=*.u\nPaths=..\\maps\\*.dsm\nPaths=..\\Textures\\*.utx\n"
              "Paths=../Music/*.umx\nPaths=..\\*.top\n");
    writeFile(fixture.game / "System" / "Core.u", "core");
    writeFile(fixture.game / "System" / "Engine.u", "engine");
    writeFile(fixture.game / "System" / "User.ini", "[Sec]\nKey=game\n");
    writeFile(fixture.game / "Maps" / "Title.dsm", "title");
    writeFile(fixture.game / "Textures" / "Walls.utx", "walls");
    writeFile(fixture.game / "Textures" / "Floors.utx", "floors");
    writeFile(fixture.game / "int" / "Title.int", "[Sec]\nKey=\"game\"\n");
    writeFile(fixture.game / "int" / "M01_Dialogue.txt", "");
    writeFile(fixture.game / "System" / "Readme.txt", "not a table");
    writeFile(fixture.game / "mp3" / "Song.mp3", "song");
    writeFile(fixture.game / "Movies" / "intro.avi", "intro");
    writeFile(fixture.mods / "alpha" / "Textures" / "Walls.utx", "alpha walls");
    writeFile(fixture.mods / "alpha" / "maps" / "Alpha.dsm", "alpha map");
    writeFile(fixture.mods / "beta" / "textures" / "walls.UTX", "beta walls");
    writeFile(fixture.mods / "beta" / "INT" / "title.int", "[Sec]\nKey=\"beta\"\n");
    writeFile(fixture.mods / "beta" / "mp3" / "song.mp3", "beta song");
    writeFile(fixture.mods / "beta" / "movies" / "INTRO.AVI", "beta intro");
    writeFile(fixture.mods / "beta" / "System" / "user.ini", "[Sec]\nKey=beta\n");
}

// The game's packages with the session's layers over them, if any.
struct Game {
    std::vector<ContentFolderLayer> layers;
    std::vector<std::string> unmet;
    PackageSet packages;
    Error opened;

    Game(const ContentFixture &fixture, std::shared_ptr<const ContentSession> session) {
        GameTarget target;
        target.path = fixture.game;
        target.content = std::move(session);
        opened = startContent(target, games().front(), layers, &unmet);
        if (!opened)
            opened = packages.open(GameFiles(fixture.game, layers), "DS9.ini");
    }
};

// GameFiles: the highest layer's file of a name, by any case and slash,
// unless it hides it; a folder's files once each; RMS's own names never.
void testGameFiles(const stdfs::path &tmp) {
    writeFile(tmp / "game" / "Textures" / "Walls.utx", "game walls");
    writeFile(tmp / "game" / "Textures" / "Floors.utx", "game floors");
    writeFile(tmp / "game" / "Textures" / "note.txt", "note");
    writeFile(tmp / "low" / "textures" / "WALLS.UTX", "low walls");
    writeFile(tmp / "low" / "textures" / "Low.utx", "low");
    writeFile(tmp / "low" / "LowOnly" / "x", "x");
    writeFile(tmp / "high" / "Textures" / "walls.utx", "high walls");
    writeFile(tmp / "high" / "Textures" / "Floors.utx", "high floors");
    writeFile(tmp / "high" / "reluva.mod.ini", "[mod]\n");
    writeFile(tmp / "high" / ".rms-stage-1" / "x", "stage");
    const GameFiles plain(tmp / "game");
    CHECK(found(plain, "textures\\WALLS.utx") == "game walls");
    CHECK(found(plain, "Textures/Low.utx") == "(missing)");
    const GameFiles files(tmp / "game", {{tmp / "low", {}}, {tmp / "high", {"textures/floors.utx"}}});
    CHECK(found(files, "Textures/Walls.utx") == "high walls");
    CHECK(found(files, "TEXTURES\\walls.utx") == "high walls");
    CHECK(found(files, "Textures/Floors.utx") == "game floors");
    CHECK(found(files, "Textures/Low.utx") == "low");
    CHECK(found(files, "reluva.mod.ini") == "(missing)");
    CHECK(found(files, ".rms-stage-1/x") == "(missing)");
    CHECK(found(files, "Textures/none.utx") == "(missing)");
    std::vector<std::string> texts;
    for (const stdfs::path &file : files.list("textures", ".utx"))
        texts.push_back(fileText(file));
    CHECK((texts == std::vector<std::string>{"game floors", "low", "high walls"}));
    CHECK(files.list("Textures").size() == 4);
    CHECK(files.list("", ".ini").empty());
    CHECK(files.list("none").empty());
    CHECK(files.hasFolder("TEXTURES") && files.hasFolder("lowonly") && !files.hasFolder("Maps"));
    CHECK(!plain.hasFolder("LowOnly"));
    CHECK(GameFiles(tmp / "game", {{tmp / "high", {}}, {tmp / "low", {}}}).find("Textures/Walls.utx")->parent_path() ==
          tmp / "low" / "textures");
    CHECK(!GameFiles().find("Textures/Walls.utx") && GameFiles().list("Textures").empty());

    CHECK(searchFolderFromTop("..\\Textures") == "Textures");
    CHECK(searchFolderFromTop("") == "System");
    CHECK(searchFolderFromTop("./sub/") == "System/sub");
    CHECK(searchFolderFromTop("..") == "");
    CHECK(!searchFolderFromTop("../../Elsewhere"));
}

// Without a profile the game's own; with one, the mods' over its
// packages, settings, text, dialogue tables, music and movies, the later
// mod's winning; the search path read from the game's .ini.
void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    {
        Game plain(fixture, nullptr);
        CHECK(succeeded(plain.opened) && plain.layers.empty());
        const auto names = plain.packages.names();
        CHECK((names == std::vector<std::string>{"Core", "Engine", "Floors", "Title", "Walls"}));
        CHECK(found(plain.packages.files(), "Textures/Walls.utx") == "walls");
    }
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Game modded(fixture, session);
    CHECK(succeeded(modded.opened) && modded.unmet.empty() && modded.layers.size() == 2);
    const PackageSet &packages = modded.packages;
    const auto names = packages.names();
    CHECK((names == std::vector<std::string>{"Alpha", "Core", "Engine", "Floors", "Title", "walls"}));
    CHECK(packages.isMap("Alpha") && packages.extension("Walls") == ".utx");
    const GameFiles &files = packages.files();
    CHECK(found(files, "Textures/Walls.utx") == "beta walls");
    CHECK(found(files, "Maps/Alpha.dsm") == "alpha map");
    CHECK(found(files, "mp3/Song.mp3") == "beta song");
    CHECK(files.list("Movies", ".avi").size() == 1 && fileText(files.list("Movies", ".avi").front()) == "beta intro");
    // As the VM reads them: the game's .int and the settings.
    Vm vm(packages);
    CHECK(vm.localized("Title", "Sec", "Key", false) == "beta");
    const std::string *setting = vm.configSetting("Sec", "Key");
    CHECK(setting && *setting == "beta");
    std::vector<DialogLine> lines;
    CHECK(succeeded(readDialogTables(files, "int", lines)));
    CHECK(readDialogTables(files, "System", lines));
}

// A mod's own .ini says where its packages are, as the game's would.
void testModIni(const stdfs::path &tmp) {
    writeFile(tmp / "game" / "System" / "DS9.ini", "[Core.System]\nPaths=*.u\n");
    writeFile(tmp / "game" / "System" / "Core.u", "core");
    writeFile(tmp / "mod" / "system" / "ds9.INI", "[Core.System]\nPaths=*.u\nPaths=..\\Extra\\*.utx\n");
    writeFile(tmp / "mod" / "Extra" / "New.utx", "new");
    PackageSet plain;
    CHECK(succeeded(plain.open(GameFiles(tmp / "game"), "DS9.ini")));
    CHECK((plain.names() == std::vector<std::string>{"Core"}));
    PackageSet modded;
    CHECK(succeeded(modded.open(GameFiles(tmp / "game", {{tmp / "mod", {}}}), "DS9.ini")));
    CHECK((modded.names() == std::vector<std::string>{"Core", "New"}));
    CHECK(modded.iniFile() == tmp / "mod" / "system" / "ds9.INI");
}

// A choice of the release's file is met by it; one the release hasn't got
// is told.
void testChoices(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "Textures/Walls.utx", "")));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "Maps/None.dsm", "")));
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Game modded(fixture, session);
    CHECK(succeeded(modded.opened));
    CHECK(modded.unmet.size() == 1 && modded.unmet.front().find("maps/none.dsm") == 0);
    CHECK(found(modded.packages.files(), "Textures/Walls.utx") == "walls");
    CHECK(found(modded.packages.files(), "Maps/Alpha.dsm") == "alpha map");
}

// The game has no mods of its own to switch between (its translations are
// written over its files): a profile with a native mod doesn't start as
// the engine says what it supports.
void testNativeRefused(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    const MetaEngine *meta = findEngine("unreal");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    CHECK((meta->contentSupport() == ContentSupport{true, false, true}));
    CHECK(!fixture.start(meta->contentSupport()));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, false)));
    CHECK(fixture.start(meta->contentSupport()) != nullptr);
}

// An empty profile reads what no profile does.
void testEmptyProfile(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.alpha, false)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.beta, false)));
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Game plain(fixture, nullptr);
    Game empty(fixture, session);
    CHECK(succeeded(empty.opened) && empty.layers.empty());
    CHECK(empty.packages.names() == plain.packages.names());
    for (const char *name : {"Textures/Walls.utx", "int/Title.int", "mp3/Song.mp3", "System/User.ini"})
        CHECK(found(empty.packages.files(), name) == found(plain.packages.files(), name));
}

// The folders its .ini's search paths name, and those of its text, music
// and movies, as the game's folder spells them.
void testLayout(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    const ContentLayout layout = contentLayout(games().front(), fixture.game);
    CHECK(layout.game == "Star Trek: Deep Space Nine - The Fallen");
    CHECK((layout.folders == std::vector<std::string>{"System", "Maps", "Textures", "Music", "int", "mp3", "Movies"}));
    const MetaEngine *meta = findEngine("unreal");
    CHECK(meta != nullptr);
    if (meta) {
        GameTarget target;
        target.gameId = "ds9fallen";
        target.path = fixture.game;
        const auto viaEngine = meta->contentLayout(target);
        CHECK(viaEngine && viaEngine->folders == layout.folders);
    }
    // A game whose .ini can't be read has the defaults' folders.
    const ContentLayout none = contentLayout(games().back(), tmp / "nowhere");
    CHECK(none.game == "Unreal Engine 1 game" &&
          (none.folders ==
           std::vector<std::string>{"System", "Maps", "Textures", "Sounds", "Music", "int", "mp3", "Movies"}));
}

// The launcher's start: the session's folders, and the profile's settings
// starting as the game's, never over its own.
void testContentStart(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    const MetaEngine *meta = findEngine("unreal");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "unreal";
    target.gameId = "ds9fallen";
    target.target = fixture.target;
    target.path = fixture.game;
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && !launched->savePath.empty() && launched->savePath != launched->gameSavePath);
    if (!launched)
        return;
    writeFile(launched->gameSavePath / "Config" / "DS9.ini", "game settings");
    writeFile(launched->gameSavePath / "Config" / "User.ini", "game user");
    writeFile(launched->savePath / "Config" / "User.ini", "profile user");
    std::vector<ContentFolderLayer> layers{{tmp / "stale", {}}};
    CHECK(succeeded(startContent(*launched, games().front(), layers)));
    CHECK(layers.size() == 2 && layers[0].folder.filename() == "alpha" && layers[1].folder.filename() == "beta");
    CHECK(fileText(launched->savePath / "Config" / "DS9.ini") == "game settings");
    CHECK(fileText(launched->savePath / "Config" / "User.ini") == "profile user");
    // Played without a profile, nothing is copied.
    GameTarget plain = *launched;
    plain.content = nullptr;
    plain.savePath = tmp / "plain";
    CHECK(succeeded(startContent(plain, games().front(), layers)) && layers.empty());
    CHECK(!stdfs::exists(tmp / "plain"));
}

const std::string kScript = R"(-- reluva-script 1
-- level content
function build()
    if reluva.read("Maps/Alpha.dsm") == "fail" then error("asked to fail") end
    reluva.write("Textures/Made.utx", reluva.read("Textures/Walls.utx") .. " made")
    reluva.write("Textures/Walls.utx", "script walls")
    print("built")
end
)";

// A mod's script (P6.8) at a start: it reads the game's files as they are
// under its mod, and what it writes is read just above its mod, so the
// mods above still win.
void testScripts(const stdfs::path &tmp) {
    const auto writable = scriptLimits().writable;
    CHECK(writable("Textures/Walls.utx") && writable("System/DS9.exe") && !writable("x.lua") && !writable("a?"));
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    writeFile(fixture.mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\nversion=1\n");
    writeFile(fixture.mods / "alpha" / "reluva.mod.lua", kScript);
    const MetaEngine *meta = findEngine("unreal");
    CHECK(meta && meta->contentScriptLimits());
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "unreal";
    target.gameId = "ds9fallen";
    target.target = fixture.target;
    target.path = fixture.game;
    const auto started = [&](std::vector<ContentFolderLayer> &layers, std::vector<std::string> &printed) {
        ContentStart start;
        CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
        if (start.step() != ContentStart::Step::kCode)
            return Error::fail("no code to review");
        CHECK(start.code()->items().size() == 1);
        start.allowScript(0, ContentScriptLevel::kContent);
        CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
        const auto launched = start.take();
        if (!launched || !launched->content)
            return Error::fail("not launched");
        CHECK(launched->savePath.empty() == false);
        Error e = startContent(*launched, games().front(), layers, nullptr, &printed);
        CHECK(e || layers.size() < 2 || layers[1].folder.parent_path() == launched->savePath / ".reluva-cache");
        return e;
    };
    std::vector<ContentFolderLayer> layers;
    std::vector<std::string> printed;
    CHECK(succeeded(started(layers, printed)));
    CHECK((printed == std::vector<std::string>{"Alpha: built"}));
    // alpha, its script's files, beta.
    CHECK(layers.size() == 3);
    const GameFiles files(fixture.game, layers);
    CHECK(found(files, "Textures/Made.utx") == "alpha walls made");
    CHECK(found(files, "Textures/Walls.utx") == "beta walls");
    // Its error stops the start.
    writeFile(fixture.mods / "alpha" / "maps" / "Alpha.dsm", "fail");
    printed.clear();
    const Error failed = started(layers, printed);
    CHECK(failed && failed.message == "Alpha's script: reluva.mod.lua:4: asked to fail");
}

// A mod's package names its classes' config files: one that isn't a
// single file's name is never written, as it would lead out of the
// profile's folder.
void testConfigNames(const stdfs::path &tmp) {
    PackageSet packages;
    Vm vm(packages);
    vm.setConfigFolder(tmp / "profile" / "Config");
    vm.saveSetting("User", "Sec", "Key", "kept");
    CHECK(fileText(tmp / "profile" / "Config" / "User.ini").find("Key=kept") != std::string::npos);
    for (const char *name : {"../Escaped", "..\\Escaped", "sub/Escaped", "C:Escaped", ".."})
        vm.saveSetting(name, "Sec", "Key", "escaped");
    CHECK(!stdfs::exists(tmp / "profile" / "Escaped.ini") && !stdfs::exists(tmp / "profile" / "Config" / "sub"));
    std::error_code ec;
    size_t count = 0;
    for (stdfs::recursive_directory_iterator it(tmp, ec), end; !ec && it != end; it.increment(ec))
        count += it->is_regular_file(ec) ? 1 : 0;
    CHECK(count == 1);
}

// A saved game is named after its level's title, which a mod's map can
// make anything: never a name leading out of the save folder.
void testSaveNames(const stdfs::path &) {
    CHECK(savedGameBase("Kira's Mission") == "Kira's_Mission");
    CHECK(savedGameBase("../../Up") == ".._.._Up");
    CHECK(savedGameBase("a\\b:c<d>e\"f|g?h*i\tj") == "a_b_c_d_e_f_g_h_i_j");
    CHECK(savedGameBase(std::string(70, 'x')) == std::string(64, 'x'));
}

// The release's files, for a captured copy: each name once, lowercase,
// signed, detection's signatures among them.
void testOfficialFiles(const stdfs::path &) {
    const MetaEngine *meta = findEngine("unreal");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    const auto files = meta->officialFiles("ds9fallen");
    CHECK(files.size() == 390);
    std::set<std::string> names;
    for (const FileSignature &file : files) {
        CHECK(file.md5.size() == 32 && file.size > 0 && file.name == fs::toLower(file.name));
        names.insert(file.name);
    }
    CHECK(names.size() == files.size());
    const auto has = [&](const FileSignature &want) {
        return std::any_of(files.begin(), files.end(), [&](const FileSignature &f) {
            return f.name == want.name && f.md5 == want.md5 && f.size == want.size;
        });
    };
    CHECK(has({"system/ds9.exe", "0bbf37d2d1b0d023fafb3f727f975507", 604291}));
    CHECK(has({"system/engine.u", "4127f15b637f34af3a23efc7758b9d47", 4356401}));
    for (const char *name : {"system/default.ini", "int/gen_dialogue.txt", "movies/intro.avi"})
        CHECK(std::any_of(files.begin(), files.end(), [&](const FileSignature &f) { return f.name == name; }));
    CHECK(meta->officialFiles("ue1").empty());
}

} // namespace

static const reluva::test::Suite kSuite("unreal.unit.content", {
                                                                   {"game files", testGameFiles},
                                                                   {"reads", testReads},
                                                                   {"mod's ini", testModIni},
                                                                   {"choices", testChoices},
                                                                   {"native mods refused", testNativeRefused},
                                                                   {"empty profile", testEmptyProfile},
                                                                   {"layout", testLayout},
                                                                   {"content start", testContentStart},
                                                                   {"scripts", testScripts},
                                                                   {"config names", testConfigNames},
                                                                   {"save names", testSaveNames},
                                                                   {"official files", testOfficialFiles},
                                                               });
