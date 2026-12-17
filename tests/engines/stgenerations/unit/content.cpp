// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Generations' content adapter (P7.6a): a mod profile's folders
// over the game's files and its archives' members, as the resource manager
// finds them; the layout; the settings a profile starts with.
//
//   reluva-tests stgenerations.unit.content

#include "common/fs.h"
#include "engines/content_start.h"
#include "engines/registry.h"
#include "engines/stgenerations/formats/resources.h"
#include "engines/stgenerations/stgenerations.h"

#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>

using namespace reluva;
using namespace reluva::stgenerations;
using namespace reluva::test;

namespace {

namespace stdfs = std::filesystem;

ContentFixture makeFixture(const stdfs::path &tmp) {
    return ContentFixture(tmp, "stgenerations", "stgenerations", "Generations");
}

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The fixture's game as an install: STELLAR.DAT and COMMON.DAT in DATA,
// a loose file there; alpha replacing a member of each, beta one of
// STELLAR.DAT's by other cases and slashes, and a loose file.
void makeInstall(const ContentFixture &fixture) {
    test::writeFile(fixture.game / "DATA" / "STELLAR.DAT", buildZip({{"DESIGN/STATES.INI", toBytes("stellar"), {}},
                                                                     {"DESIGN/OTHER.INI", toBytes("other"), {}}}));
    test::writeFile(fixture.game / "DATA" / "COMMON.DAT", buildZip({{"font.fnt", toBytes("common"), {}}}));
    writeFile(fixture.game / "DATA" / "loose.txt", "loose");
    writeFile(fixture.mods / "alpha" / "STELLAR.DAT" / "DESIGN" / "STATES.INI", "alpha");
    writeFile(fixture.mods / "alpha" / "COMMON.DAT" / "font.fnt", "alpha font");
    writeFile(fixture.mods / "beta" / "stellar.dat" / "design" / "other.ini", "beta");
    writeFile(fixture.mods / "beta" / "loose.txt", "beta loose");
}

std::string read(const ResourceManager &resources, const std::string &archive, const std::string &name) {
    const ResourceRef ref{archive, name};
    if (!resources.hasResource(ref))
        return "(missing)";
    auto stream = resources.open(ref);
    if (!stream)
        return "(unreadable)";
    std::string text(stream->size(), '\0');
    stream->read(text.data(), text.size());
    return text;
}

// The game's resources with the session's layers over them, if any.
struct Resources {
    ResourceManager resources;
    std::vector<std::string> unmet;
    Error mounted;

    Resources(const ContentFixture &fixture, const ContentSession *session, const ContentScriptFolders &scripts = {}) {
        resources.addSearchPaths(fixture.game, {}, {});
        resources.openArchives();
        if (session)
            mounted = resources.mountContent(*session, &unmet, scripts);
    }
};

void testMemberNames(const stdfs::path &) {
    CHECK(ResourceManager::memberName({"STELLAR.DAT", "DESIGN/STATES.INI"}) == "STELLAR.DAT/DESIGN/STATES.INI");
    CHECK(ResourceManager::memberName({"", "MOVIE/MOV_01.AVI"}) == "MOVIE/MOV_01.AVI");
}

// Without a profile the game's own; with one, the mods' over its members
// (by an archive's folder, whatever their cases and slashes) and its
// loose files, the later mod's winning.
void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    {
        Resources plain(fixture, nullptr);
        CHECK(read(plain.resources, "STELLAR.DAT", "DESIGN/STATES.INI") == "stellar");
        CHECK(read(plain.resources, "", "font.fnt") == "common");
        CHECK(read(plain.resources, "", "loose.txt") == "loose");
        CHECK(read(plain.resources, "", "STELLAR.DAT/DESIGN/OTHER.INI") == "other");
        CHECK(read(plain.resources, "STELLAR.DAT", "none") == "(missing)");
        CHECK(read(plain.resources, "", "stellar.dat\\DESIGN\\OTHER.INI") == "other");
        CHECK(read(plain.resources, "", "STELLAR.DAX/DESIGN/OTHER.INI") == "(missing)");
        CHECK(read(plain.resources, "", "STELLAR.DATxDESIGN/OTHER.INI") == "(missing)");
        CHECK(read(plain.resources, "", "STELLAR.DAT/") == "(missing)");
        const auto names = plain.resources.files().list();
        CHECK(std::count(names.begin(), names.end(), "STELLAR.DAT/DESIGN/OTHER.INI") == 1);
    }
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Resources modded(fixture, session.get());
    CHECK(succeeded(modded.mounted) && modded.unmet.empty());
    CHECK(read(modded.resources, "STELLAR.DAT", "DESIGN/STATES.INI") == "alpha");
    CHECK(read(modded.resources, "stellar.dat", "design\\other.ini") == "beta");
    CHECK(read(modded.resources, "COMMON.DAT", "font.fnt") == "alpha font");
    // COMMON.DAT's members are found by their own names too, still the release's.
    CHECK(read(modded.resources, "", "font.fnt") == "common");
    CHECK(read(modded.resources, "", "loose.txt") == "beta loose");
    CHECK(read(modded.resources, "", "secret") == "(missing)");
    const auto names = modded.resources.files().list();
    CHECK(std::count(names.begin(), names.end(), "loose.txt") >= 1);
}

// A choice of the release's member is met by its archive; one the release
// hasn't got is told.
void testChoices(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "STELLAR.DAT/DESIGN/STATES.INI", "")));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "STELLAR.DAT/DESIGN/NONE.INI", "")));
    writeFile(fixture.mods / "alpha" / "STELLAR.DAT" / "DESIGN" / "NONE.INI", "alpha none");
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Resources modded(fixture, session.get());
    CHECK(succeeded(modded.mounted));
    CHECK(modded.unmet.size() == 1 && modded.unmet.front().find("stellar.dat/design/none.ini") == 0);
    CHECK(read(modded.resources, "STELLAR.DAT", "DESIGN/STATES.INI") == "stellar");
    CHECK(read(modded.resources, "STELLAR.DAT", "DESIGN/NONE.INI") == "alpha none");
    CHECK(read(modded.resources, "STELLAR.DAT", "DESIGN/OTHER.INI") == "beta");
}

// The game has no mods of its own to switch between: a profile with a
// native mod doesn't start as the engine says what it supports.
void testNativeRefused(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    const MetaEngine *meta = findEngine("stgenerations");
    CHECK(meta != nullptr);
    if (!meta)
        return;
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
    Resources plain(fixture, nullptr);
    Resources empty(fixture, session.get());
    CHECK(succeeded(empty.mounted));
    for (const auto &[archive, name] : std::vector<std::pair<std::string, std::string>>{
             {"STELLAR.DAT", "DESIGN/STATES.INI"}, {"", "font.fnt"}, {"", "loose.txt"}, {"", "asset"}})
        CHECK(read(empty.resources, archive, name) == read(plain.resources, archive, name));
}

void testLayout(const stdfs::path &) {
    const MetaEngine *meta = findEngine("stgenerations");
    CHECK(meta != nullptr && meta->contentSupport().overlays && !meta->contentSupport().nativeMods);
    const ContentLayout layout = contentLayoutFor();
    CHECK(layout.game == "Star Trek: Generations");
    for (const char *folder : {"STELLAR.DAT", "COMMON.DAT", "OPTIONS.DAT", "MUSIC.1", "MUSIC.2", "MOVIE"})
        CHECK(std::count(layout.folders.begin(), layout.folders.end(), folder) == 1);
    CHECK(std::none_of(layout.folders.begin(), layout.folders.end(),
                       [](const std::string &f) { return f.find('/') != std::string::npos; }));
    if (meta) {
        const auto viaEngine = meta->contentLayout(GameTarget{});
        CHECK(viaEngine && viaEngine->folders == layout.folders);
    }
}

// A profile's first start takes the game's settings; later starts keep
// the profile's own, and the game played without one takes nothing.
void testSettings(const stdfs::path &tmp) {
    GameTarget target;
    target.gameSavePath = tmp / "game";
    target.savePath = tmp / "profile";
    writeFile(target.gameSavePath / "settings.ini", "game");
    takeGameSettings(target);
    CHECK(!stdfs::exists(target.savePath / "settings.ini"));
    target.content = std::make_shared<ContentSession>();
    takeGameSettings(target);
    CHECK(fileText(target.savePath / "settings.ini") == "game");
    writeFile(target.savePath / "settings.ini", "profile");
    takeGameSettings(target);
    CHECK(fileText(target.savePath / "settings.ini") == "profile");
    GameTarget same = target;
    same.savePath = same.gameSavePath;
    takeGameSettings(same);
    CHECK(fileText(same.gameSavePath / "settings.ini") == "game");
}

const std::string kScript = R"(-- reluva-script 1
-- level settings
function build()
    if reluva.read("loose.txt") == "fail" then error("asked to fail") end
    reluva.write("STELLAR.DAT/DESIGN/STATES.INI", reluva.read("STELLAR.DAT/DESIGN/STATES.INI") .. " scripted")
    reluva.write("seen.txt", reluva.read("loose.txt") .. (reluva.exists("shadowed.txt") and " sees above" or ""))
    reluva.write("shadowed.txt", "script")
    reluva.write("own.txt", "script")
    reluva.store("runs", tostring(tonumber(reluva.stored("runs") or "0") + 1))
    print("built")
end
)";

// A mod's script (P6.8) at a start: it reads the game's files and
// members as they are under its mod, what it writes is read just above
// its mod, and its data is kept in the profile's folder.
void testScripts(const stdfs::path &tmp) {
    const auto writable = scriptLimits().writable;
    CHECK(writable("STELLAR.DAT/DESIGN/STATES.INI") && writable("SGENS.EXE") && !writable("x.lua"));
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    writeFile(fixture.mods / "scripted" / "reluva.mod.ini", "[mod]\nschema=1\nname=Scripted\nversion=1\n");
    writeFile(fixture.mods / "scripted" / "reluva.mod.lua", kScript);
    writeFile(fixture.mods / "scripted" / "own.txt", "mod");
    writeFile(fixture.mods / "above" / "reluva.mod.ini", "[mod]\nschema=1\nname=Above\n");
    writeFile(fixture.mods / "above" / "shadowed.txt", "above");
    std::string scripted;
    std::string above;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "scripted", scripted)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, scripted, true)));
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "above", above)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, above, true)));
    const MetaEngine *meta = findEngine("stgenerations");
    CHECK(meta && meta->contentScriptLimits());
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "stgenerations";
    target.gameId = "stgenerations";
    target.target = fixture.target;
    target.path = fixture.game;

    // A start with the script allowed; the game's files then, or why it fails.
    std::optional<GameTarget> launched;
    const auto started = [&](std::unique_ptr<Resources> &out, std::string &failure) {
        ContentStart start;
        CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
        if (start.step() != ContentStart::Step::kCode)
            return false;
        CHECK(start.code()->items().size() == 1);
        start.allowScript(0, ContentScriptLevel::kSettings);
        CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
        launched = start.take();
        if (!launched || !launched->content || launched->savePath.empty())
            return false;
        ContentScriptFolders scripts;
        std::vector<std::string> printed;
        const Error e = ResourceManager::runContentScripts(
            *launched->content, launched->path, {}, {},
            {scriptLimits(), "stgenerations", launched->savePath, launched->savePath / ".reluva-cache"}, scripts,
            printed);
        failure = e.message;
        // So a failure that wasn't expected says why.
        if (e) {
            std::printf("  the start failed: %s\n", failure.c_str());
            return false;
        }
        CHECK((printed == std::vector<std::string>{"Scripted: built"}));
        out = std::make_unique<Resources>(fixture, launched->content.get(), scripts);
        return succeeded(out->mounted);
    };
    std::unique_ptr<Resources> game;
    std::string failure;
    CHECK(started(game, failure));
    if (!game || !launched)
        return;
    // alpha's member under the script; beta's loose file; above's over the script's.
    CHECK(read(game->resources, "STELLAR.DAT", "DESIGN/STATES.INI") == "alpha scripted");
    CHECK(read(game->resources, "", "seen.txt") == "beta loose");
    CHECK(read(game->resources, "", "shadowed.txt") == "above");
    CHECK(read(game->resources, "", "own.txt") == "script");
    ContentScriptData kept;
    CHECK(succeeded(loadContentScriptData(contentScriptDataPath(launched->savePath, scripted), 4096, kept)));
    CHECK((kept.stored == std::map<std::string, std::string>{{"runs", "1"}}));
    // A script only of a layer of the profile's.
    ContentLayerOpener open;
    const Error notThere =
        withContentScriptFolders(*launched->content, openLooseContentLayer, {}, 9, std::string("mod:none"), open);
    CHECK(notThere && notThere.message == "mod:none isn't in the profile");

    // Its error stops the start.
    writeFile(fixture.mods / "beta" / "loose.txt", "fail");
    CHECK(!started(game, failure) && failure == "Scripted's script: reluva.mod.lua:4: asked to fail");
}

// The release's files, for a captured copy: each name once, lowercase,
// signed, the files detection knows among them.
void testOfficialFiles(const stdfs::path &) {
    const MetaEngine *meta = findEngine("stgenerations");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    const auto files = meta->officialFiles("stgenerations");
    CHECK(files.size() == 2366);
    std::set<std::string> names;
    for (const FileSignature &file : files) {
        CHECK(file.md5.size() == 32 && file.size > 0 && file.name == fs::toLower(file.name));
        names.insert(file.name);
    }
    CHECK(names.size() == files.size());
    for (const char *name : {"sgens.exe", "data/common.dat", "disc2/gens/stellar.dat", "disc1/gens/music.1",
                             "disc2/gens/music.2", "disc1/gens/movie/mov_01.avi"})
        CHECK(std::any_of(files.begin(), files.end(), [&](const FileSignature &f) { return f.name == name; }));
    // Each machine's set-up makes these, and the player changes the settings.
    for (const char *name : {"sgens.ini", "deisl1.isu", "shi.url"})
        CHECK(std::none_of(files.begin(), files.end(), [&](const FileSignature &f) { return f.name == name; }));
    CHECK(meta->officialFiles("other").empty());
}

} // namespace

static const reluva::test::Suite kSuite("stgenerations.unit.content", {
                                                                          {"member names", testMemberNames},
                                                                          {"reads", testReads},
                                                                          {"choices", testChoices},
                                                                          {"native mods refused", testNativeRefused},
                                                                          {"empty profile", testEmptyProfile},
                                                                          {"layout", testLayout},
                                                                          {"settings", testSettings},
                                                                          {"scripts", testScripts},
                                                                          {"official files", testOfficialFiles},
                                                                      });
