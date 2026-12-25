// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue's content adapter (P7.8d): a mod profile's folders searched before
// the game's, as an install or the CD lays them out, and the adapter
// obligations held there.
//
//   reluva-tests clue.unit.content

#include "common/content_capture.h"
#include "common/content_official.h"
#include "engines/clue/content.h"
#include "engines/clue/game_data.h"
#include "engines/content_network.h"
#include "engines/content_start.h"
#include "engines/registry.h"

#include "tests/support/content_fixture.h"

#include <algorithm>
#include <fstream>
#include <memory>
#include <set>
#include <utility>

using namespace reluva;
using namespace reluva::test;

namespace {

namespace stdfs = std::filesystem;

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A file as the game finds it, or "(missing)".
std::string text(const clue::GameData &data, const std::string &name) {
    const stdfs::path *path = data.find(name);
    return path ? fileText(*path) : "(missing)";
}

// An install's files, and mods laid out as an install's and as the CD's.
ContentFixture makeFixture(const stdfs::path &tmp) {
    ContentFixture fixture(tmp, "clue", "clue", "Clue");
    writeFile(fixture.game / "Data" / "Classic" / "Text" / "intro.txt", "base intro");
    writeFile(fixture.game / "Data" / "Classic" / "Text" / "rules.txt", "base rules");
    writeFile(fixture.game / "Data" / "Classic" / "UI" / "menu.res", "base menu");
    writeFile(fixture.mods / "alpha" / "Data" / "Classic" / "text" / "INTRO.txt", "alpha intro");
    writeFile(fixture.mods / "alpha" / "Data" / "Classic" / "UI" / "menu.res", "alpha menu");
    writeFile(fixture.mods / "beta" / "Data" / "US" / "UI" / "menu.res", "beta menu");
    writeFile(fixture.mods / "beta" / "Data" / "LangIndepend" / "Sounds" / "new.wav", "beta sound");
    writeFile(fixture.mods / "beta" / "Elsewhere" / "rules.txt", "beta rules");
    return fixture;
}

GameTarget makeTarget(const ContentFixture &fixture) {
    GameTarget target;
    target.engineId = "clue";
    target.gameId = "clue";
    target.description = "Clue";
    target.target = fixture.target;
    target.path = fixture.game;
    target.savePath = fixture.game.parent_path() / "saves";
    return target;
}

// The game's files under `session`, the lines its start told in `log`.
bool openData(const ContentFixture &fixture, std::shared_ptr<const ContentSession> session, clue::GameData &data,
              std::vector<std::string> *log = nullptr) {
    GameTarget target = makeTarget(fixture);
    target.content = std::move(session);
    std::vector<ContentFolderLayer> layers;
    return succeeded(clue::startContent(target, layers, log, log)) &&
           succeeded(data.open(fixture.game, clue::Language::kUS, layers));
}

// The profile's mods first, the later above, an install's or the CD's
// folders in each; elsewhere in a mod, its manifest and none without a
// profile aren't the game's.
void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    clue::GameData data;
    if (!session || !openData(fixture, session, data))
        return;
    CHECK(text(data, "intro.txt") == "alpha intro" && text(data, "MENU.RES") == "beta menu");
    CHECK(text(data, "new.wav") == "beta sound" && text(data, "rules.txt") == "base rules");
    // A mod's top, as the game folder's is.
    CHECK(text(data, "asset") == "beta" && text(data, "reluva.mod.ini") == "(missing)");
    CHECK(text(data, "secret") == "(missing)");
    clue::GameData plain;
    CHECK(openData(fixture, nullptr, plain) && text(plain, "intro.txt") == "base intro" &&
          text(plain, "asset") == "base" && !plain.find("new.wav"));
    CHECK(plain.folders().size() + 9 == data.folders().size());
}

// The 2.2 patch kept apart (P9.2): its layer's files over the game's,
// without a profile and under one, the profile's mods over it.
void testOfficialLayer(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    writeFile(tmp / "patch" / "asset", "patched");
    writeFile(tmp / "patch" / "Clue.exe", "2.2");
    auto files = std::make_shared<ImportPlan>();
    files->files.push_back({tmp / "patch" / "asset", "asset", 7});
    files->files.push_back({tmp / "patch" / "Clue.exe", "Clue.exe", 3});
    OfficialLayerPlan patch;
    patch.id = "patch-2.2";
    patch.sourceRelease = std::string(kBaseContentRelease);
    patch.resultRelease = "2.2";
    for (const ImportPlan::File &file : files->files)
        patch.files.push_back(importLayerSource(files, file, file.to));
    const auto game = baseContentGame("clue", "clue", "install", {true, false});
    CHECK(succeeded(fixture.manager.storeAddOnLayers(game, {patch})));

    GameTarget plain = makeTarget(fixture);
    std::vector<OfficialContent> official;
    CHECK(succeeded(fixture.manager.vanillaLaunch(game, official)) && official.size() == 1);
    plain.official = official;
    std::vector<ContentFolderLayer> layers;
    clue::GameData data;
    CHECK(succeeded(clue::startContent(plain, layers)) && layers.size() == 1);
    CHECK(succeeded(data.open(fixture.game, clue::Language::kUS, layers)));
    CHECK(text(data, "asset") == "patched" && text(data, "clue.exe") == "2.2");
    CHECK(text(data, "intro.txt") == "base intro");

    // The profile that played what the game did follows it; its mods over the patch.
    const auto session = fixture.startGame(game);
    CHECK(session && session->plan().officialContent().size() == 1);
    clue::GameData modded;
    if (!session || !openData(fixture, session, modded))
        return;
    CHECK(text(modded, "clue.exe") == "2.2" && text(modded, "asset") == "beta");
}

// A choice of the release's file is kept; one it can't meet is told.
void testChoices(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "data/classic/text/intro.txt", "")));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "data/us/ui/menu.res", fixture.alpha)));
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    clue::GameData data;
    std::vector<std::string> log;
    if (!session || !openData(fixture, session, data, &log))
        return;
    CHECK(text(data, "intro.txt") == "base intro");
    CHECK(log.size() == 1 && log[0].find("menu.res") != std::string::npos);
}

// A profile with no mods plays as none does.
void testEmptyProfile(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    std::string empty;
    CHECK(succeeded(fixture.manager.createProfile("Empty", empty)));
    CHECK(succeeded(fixture.manager.select(empty)));
    const auto session = fixture.start({true, false});
    clue::GameData data;
    clue::GameData plain;
    CHECK(openData(fixture, session, data) && openData(fixture, nullptr, plain));
    CHECK(data.files() == plain.files() && data.folders() == plain.folders());
}

// A profile's first start takes the game's preferences; later ones keep its own.
void testPreferences(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    GameTarget target = makeTarget(fixture);
    target.content = fixture.start({true, false});
    target.gameSavePath = tmp / "shared";
    target.savePath = tmp / "profile";
    writeFile(target.gameSavePath / clue::kPreferencesFile, "game's");
    std::vector<ContentFolderLayer> layers;
    CHECK(succeeded(clue::startContent(target, layers)) && layers.size() == 2);
    CHECK(fileText(target.savePath / clue::kPreferencesFile) == "game's");
    writeFile(target.savePath / clue::kPreferencesFile, "profile's");
    writeFile(target.gameSavePath / clue::kPreferencesFile, "game's again");
    CHECK(succeeded(clue::startContent(target, layers)));
    CHECK(fileText(target.savePath / clue::kPreferencesFile) == "profile's");
    // Without a profile, no layers, and the game's own folder is the save folder.
    target.content = nullptr;
    target.savePath = tmp / "plain";
    CHECK(succeeded(clue::startContent(target, layers)) && layers.empty() &&
          !stdfs::exists(target.savePath / clue::kPreferencesFile));
}

// Where a package's files go, and the launcher's option.
void testLayout(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    for (const char *folder : {"Support", "zz", "Abc"})
        stdfs::create_directories(fixture.game / folder);
    const auto layout = clue::contentLayout("Clue: Murder at Boddy Mansion", fixture.game);
    CHECK(layout.game == "Clue: Murder at Boddy Mansion" &&
          layout.folders == (std::vector<std::string>{"Abc", "Data", "Support", "zz"}));
    const MetaEngine *meta = findEngine("clue");
    CHECK(meta && meta->contentLayout(makeTarget(fixture)) &&
          meta->contentLayout(makeTarget(fixture))->folders == layout.folders);
    GameTarget uk = makeTarget(fixture);
    uk.gameId = "clue-uk";
    CHECK(meta && meta->contentLayout(uk) && meta->contentLayout(uk)->game == "Cluedo: Murder at Blackwell Grange");
    GameTarget other = makeTarget(fixture);
    other.gameId = "other";
    CHECK(meta && !meta->contentLayout(other));
    const auto options = meta ? meta->options("clue", fixture.game) : std::vector<GameOption>{};
    CHECK(options.size() == 1 && options[0].key == kSameFilesOption && !options[0].defaultOn);
}

// The fingerprint: a profile's differs from the release alone's, and the
// same profile's is the same.
void testFingerprint(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    GameTarget target = makeTarget(fixture);
    const std::string plain = targetFingerprint(target);
    target.content = fixture.start({true, false});
    const std::string modded = targetFingerprint(target);
    CHECK(plain.size() == 64 && modded.size() == 64 && plain != modded);
    CHECK(targetFingerprint(target) == modded);
}

const std::string kScript = R"(-- reluva-script 1
-- level content
function build()
    reluva.write("data/classic/text/made.txt", reluva.read("data/classic/text/intro.txt"))
    print("made")
end
)";

// A mod's script: what it may never write, and its files placed above its
// mod as the start runs it.
void testScripts(const stdfs::path &tmp) {
    const auto writable = clue::scriptLimits().writable;
    CHECK(writable("Data/Classic/Text/a.txt") && writable("made.txt"));
    CHECK(!writable("x.lua") && !writable("a?") && !writable("../a.txt"));
    ContentFixture fixture = makeFixture(tmp);
    writeFile(fixture.mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\nversion=1\n");
    writeFile(fixture.mods / "alpha" / "reluva.mod.lua", kScript);
    const MetaEngine *meta = findEngine("clue");
    CHECK(meta && meta->contentScriptLimits() && (meta->contentSupport() == ContentSupport{true, false, true, true}));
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
    std::vector<ContentFolderLayer> layers;
    std::vector<std::string> log;
    CHECK(succeeded(clue::startContent(*launched, layers, nullptr, &log)));
    CHECK(log == std::vector<std::string>{"Alpha: made"});
    // alpha, its script's files, beta.
    CHECK(layers.size() == 3 && layers[1].folder.parent_path() == launched->savePath / ".reluva-cache");
    clue::GameData data;
    CHECK(succeeded(data.open(fixture.game, clue::Language::kUS, layers)));
    CHECK(text(data, "made.txt") == "alpha intro");
}

// The releases' files: the CD's, an install's by the names its setup
// gives them, and the 2.2 patch's at the top, each once, signed; two
// clue.exe, the release's and the patch's; the uninstaller's log and the
// saved games apart.
void testOfficialFiles(const std::filesystem::path &) {
    const auto files = clue::officialFiles("clue");
    CHECK(clue::officialFiles("other").empty() && clue::secretFiles("other").empty());
    CHECK(clue::officialFiles("clue-uk").size() == files.size());
    std::set<std::pair<std::string, std::string>> signatures;
    for (const FileSignature &file : files) {
        CHECK(signatures.insert({file.name, file.md5}).second && file.name == normalizeArchiveName(file.name));
        // The CD's ClueCookie.txt is empty.
        CHECK(file.md5.size() == 32 && (file.size > 0 || file.name == "cluecookie.txt"));
    }
    CHECK(files.size() == 806);
    const auto count = [&](const std::string &name) {
        return std::count_if(files.begin(), files.end(), [&](const FileSignature &file) { return file.name == name; });
    };
    CHECK(count("clue.exe") == 2 && count("data/classic/levels/clue.lvl") == 1 &&
          count("data/clueSpecific/levels/clue.lvl") == 0 && count("data/cluespecific/levels/clue.lvl") == 1);
    CHECK(count("clue.lvl") == 1 && count("data/us/ui/ui.res") == 1 && count("data/classic/ui/ui.res") == 1);
    const auto secret = clue::secretFiles("clue");
    CHECK(secret.size() == 3 && count("uninst.isu") == 0 && namedPlayersOwn(secret, "Uninst.isu"));
    const MetaEngine *meta = findEngine("clue");
    CHECK(meta && meta->officialFiles("clue").size() == files.size() && meta->secretFiles("clue-uk") == secret);
}

// A copy with a saved game: it's the player's, in an install's folder or
// the CD's; the folder's placeholder is the game's own.
void testSavedGames(const std::filesystem::path &tmp) {
    const auto put = [](const stdfs::path &path, const std::string &text) {
        stdfs::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << text;
    };
    const std::string placeholder = "This is just to make sure the directory gets created.\n";
    put(tmp / "release" / "Data" / "Classic" / "SaveGames" / "placeholder.txt", placeholder);
    put(tmp / "copy" / "Data" / "Classic" / "SaveGames" / "placeholder.txt", placeholder);
    put(tmp / "copy" / "Data" / "Classic" / "SaveGames" / "Peacock wins", "a game");
    put(tmp / "copy" / "Data" / "LangIndepend" / "SaveGames" / "Mustard", "another");
    put(tmp / "copy" / "Data" / "Classic" / "UI" / "new.res", "a mod's");
    ContentCaptureSurvey survey;
    CHECK(succeeded(surveyContentCapture(tmp / "copy", {tmp / "release"}, {{}, clue::secretFiles("clue")}, survey)));
    CHECK((survey.secret ==
           std::vector<std::string>{"Data/Classic/SaveGames/Peacock wins", "Data/LangIndepend/SaveGames/Mustard"}));
    CHECK(survey.same == 1 && survey.kept.size() == 1 && survey.kept[0].name == "Data/Classic/UI/new.res");
}

} // namespace

static const reluva::test::Suite kSuite("clue.unit.content", {
                                                                 {"reads", testReads},
                                                                 {"official layer", testOfficialLayer},
                                                                 {"choices", testChoices},
                                                                 {"empty profile", testEmptyProfile},
                                                                 {"preferences", testPreferences},
                                                                 {"layout", testLayout},
                                                                 {"fingerprint", testFingerprint},
                                                                 {"scripts", testScripts},
                                                                 {"official files", testOfficialFiles},
                                                                 {"saved games", testSavedGames},
                                                             });
