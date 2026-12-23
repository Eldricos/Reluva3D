// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The AWE games' content adapter (P7.8c): a mod profile's folders read
// over the game's files, And Then There Were None's renamed and scrambled
// ones as its install's, and the adapter obligations held there.
//
//   reluva-tests awe.unit.content

#include "engines/awe/attwn/files.h"
#include "engines/awe/content.h"
#include "engines/awe/games.h"
#include "engines/content_start.h"
#include "engines/registry.h"

#include "common/content_official.h"
#include "common/installshield.h"
#include "common/md5.h"

#include "tests/support/content_fixture.h"
#include "tests/support/installshield_writer.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <tuple>

using namespace reluva;
using namespace reluva::test;

namespace {

namespace stdfs = std::filesystem;

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A file as the game would read it, or "(missing)".
std::string text(const Archive &files, const std::string &name) {
    std::vector<uint8_t> out;
    if (files.read(name, out))
        return "(missing)";
    return {out.begin(), out.end()};
}

// Lines as an .act file holds them: a count, then each line's length and
// its bytes XORed with 0x30.
std::string scrambled(const std::vector<std::string> &lines) {
    std::string out = {char(lines.size()), char(lines.size() >> 8)};
    for (const std::string &line : lines) {
        out += {char(line.size()), char(line.size() >> 8)};
        for (char c : line)
            out += char(c ^ 0x30);
    }
    return out;
}

ContentFixture makeFixture(const stdfs::path &tmp, const std::string &gameId = "motoe") {
    return ContentFixture(tmp, "awe", gameId, gameId == "attwn" ? "And Then There Were None" : "Orient Express");
}

GameTarget makeTarget(const ContentFixture &fixture) {
    GameTarget target;
    target.engineId = "awe";
    target.gameId = fixture.gameId;
    target.description = fixture.target;
    target.target = fixture.target;
    target.path = fixture.game;
    target.savePath = fixture.game.parent_path() / "saves";
    return target;
}

// The files a target with `session` plays with, the lines it told in `log`.
std::unique_ptr<Archive> open(const ContentFixture &fixture, std::shared_ptr<const ContentSession> session,
                              std::vector<std::string> *log = nullptr) {
    GameTarget target = makeTarget(fixture);
    target.content = std::move(session);
    std::unique_ptr<Archive> files;
    CHECK(succeeded(awe::openTargetFiles(awe::findGame(fixture.gameId), target, files, log)) && files);
    return files;
}

// The profile's mods over the release, the later above; none without one.
void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    const auto files = open(fixture, session);
    if (!files)
        return;
    CHECK(text(*files, "ASSET") == "beta" && text(*files, "only-base") == "base");
    CHECK(text(*files, "maps/alpha.map") == "alpha" && text(*files, "secret") == "(missing)");
    CHECK(files->has("Maps/Alpha.map") && !files->has("secret"));
    const auto plain = open(fixture, nullptr);
    CHECK(plain && text(*plain, "asset") == "base" && !plain->has("maps/alpha.map"));
}

// A choice of the release's file is kept; one it can't meet is told.
void testChoices(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "asset", "")));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "maps/alpha.map", "")));
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    std::vector<std::string> log;
    const auto files = open(fixture, session, &log);
    CHECK(files && text(*files, "asset") == "base");
    CHECK(log.size() == 1 && log[0].starts_with("Mod profile: ") && log[0].find("maps/alpha.map") != std::string::npos);
}

// And Then There Were None reads a mod's folder as its install: a mod's
// .act is its .txt, and a mod's plain .txt is above the release's .act.
void testRenamedFiles(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp, "attwn");
    writeFile(fixture.game / "Text" / "itemlist.act", scrambled({"base items\r\n"}));
    writeFile(fixture.game / "Text" / "people.act", scrambled({"base people\r\n"}));
    writeFile(fixture.game / "Text" / "places.act", scrambled({"base places\r\n"}));
    writeFile(fixture.mods / "alpha" / "text" / "ITEMLIST.act", scrambled({"alpha items\r\n"}));
    writeFile(fixture.mods / "beta" / "Text" / "people.txt", "beta people\r\n");
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    const auto files = open(fixture, session);
    if (!files)
        return;
    CHECK(text(*files, "Text/itemlist.txt") == "alpha items\r\n");
    CHECK(text(*files, "Text/people.txt") == "beta people\r\n");
    CHECK(text(*files, "Text/places.txt") == "base places\r\n");
    std::vector<std::string> names = files->list();
    std::sort(names.begin(), names.end());
    // Each once, as the mod above spells it.
    CHECK((names == std::vector<std::string>{"Asset", "Text/people.txt", "Text/places.txt", "maps/alpha.map",
                                             "only-base", "text/ITEMLIST.txt"}));
    // A folder with nothing in it reads nothing.
    awe::attwn::GameFiles none;
    std::vector<uint8_t> out;
    CHECK(none.list().empty() && !none.has("a.txt") && none.read("a.txt", out));
}

// A profile with no mods plays as none does.
void testEmptyProfile(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    std::string empty;
    CHECK(succeeded(fixture.manager.createProfile("Empty", empty)));
    CHECK(succeeded(fixture.manager.select(empty)));
    const auto session = fixture.start({true, false});
    const auto files = open(fixture, session);
    const auto plain = open(fixture, nullptr);
    if (!files || !plain)
        return;
    std::vector<std::string> names = files->list();
    std::vector<std::string> plainNames = plain->list();
    std::sort(names.begin(), names.end());
    std::sort(plainNames.begin(), plainNames.end());
    CHECK(names == plainNames && text(*files, "asset") == "base");
}

// A profile's first start takes the game's options; later ones keep its own.
void testOptions(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    GameTarget target = makeTarget(fixture);
    target.content = session;
    target.gameSavePath = tmp / "shared";
    target.savePath = tmp / "profile";
    writeFile(target.gameSavePath / awe::kOptionsFile, "game's");
    std::unique_ptr<Archive> files;
    const awe::GameInfo *game = awe::findGame("motoe");
    CHECK(succeeded(awe::openTargetFiles(game, target, files)));
    CHECK(fileText(target.savePath / awe::kOptionsFile) == "game's");
    writeFile(target.savePath / awe::kOptionsFile, "profile's");
    writeFile(target.gameSavePath / awe::kOptionsFile, "game's again");
    CHECK(succeeded(awe::openTargetFiles(game, target, files)));
    CHECK(fileText(target.savePath / awe::kOptionsFile) == "profile's");
    // Without a profile the game's own folder is the save folder.
    target.content = nullptr;
    target.savePath = tmp / "plain";
    CHECK(succeeded(awe::openTargetFiles(game, target, files)) && !stdfs::exists(target.savePath / awe::kOptionsFile));
}

// Where a package's files go: the release's folders, as it spells them.
void testLayout(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    writeFile(fixture.game / "Text" / "a.txt", "a");
    writeFile(fixture.game / "FMV" / "intro.bik", "b");
    for (const char *folder : {"Sound", "Models", "zz", "Data", "Interface"})
        stdfs::create_directories(fixture.game / folder);
    const auto layout = awe::contentLayout("Orient Express", fixture.game);
    CHECK(layout.game == "Orient Express" &&
          layout.folders == (std::vector<std::string>{"Data", "FMV", "Interface", "Models", "Sound", "Text", "zz"}));
    const MetaEngine *meta = findEngine("awe");
    CHECK(meta && meta->contentLayout(makeTarget(fixture)) &&
          meta->contentLayout(makeTarget(fixture))->folders == layout.folders);
    GameTarget unknown = makeTarget(fixture);
    unknown.gameId = "other";
    CHECK(meta && !meta->contentLayout(unknown));
}

const std::string kScript = R"(-- reluva-script 1
-- level content
function build()
    reluva.write("made.txt", reluva.read("asset"))
    print("made")
end
)";

// A mod's script: what it may never write, and its files placed above its
// mod as the start runs it.
void testScripts(const stdfs::path &tmp) {
    const auto writable = awe::scriptLimits().writable;
    CHECK(writable("Text/a.txt") && writable("made.txt"));
    CHECK(!writable("x.lua") && !writable("a?") && !writable("../a.txt"));
    ContentFixture fixture = makeFixture(tmp);
    writeFile(fixture.mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\nversion=1\n");
    writeFile(fixture.mods / "alpha" / "reluva.mod.lua", kScript);
    const MetaEngine *meta = findEngine("awe");
    CHECK(meta && meta->contentScriptLimits() && (meta->contentSupport() == ContentSupport{true, false}));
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
    std::vector<std::string> log;
    std::unique_ptr<Archive> files;
    CHECK(succeeded(awe::openTargetFiles(awe::findGame("motoe"), *launched, files, &log)));
    CHECK(log == std::vector<std::string>{"Mod script, Alpha: made"});
    // It read alpha's asset; beta's is above its files.
    CHECK(files && text(*files, "made.txt") == "alpha" && text(*files, "asset") == "beta");
}

// Orient Express's files: the cabinet's, each once and signed, and Patch
// 1's four beside theirs; And Then There Were None's cabinets', each once;
// none for a game not listed.
void testOfficialFiles(const stdfs::path &) {
    const auto files = awe::officialFiles("motoe");
    CHECK(awe::officialFiles("other").empty());
    // Patch 1's Athens.16_02.Radio.ac2 starts as the CD's does: told apart by size.
    std::set<std::tuple<std::string, std::string, int64_t>> signatures;
    for (const FileSignature &file : files) {
        CHECK(signatures.insert({file.name, file.md5, file.size}).second &&
              file.name == normalizeArchiveName(file.name));
        CHECK(file.md5.size() == 32 && file.size > 0);
    }
    CHECK(files.size() == 7879);
    const auto count = [&](const std::string &name) {
        return std::count_if(files.begin(), files.end(), [&](const FileSignature &file) { return file.name == name; });
    };
    for (const char *name : {"motoe.exe", "text/acts.txt", "locations/baggage/baggage_safe.01.ac2",
                             "locations/athens.16/athens.16_02.radio.ac2"})
        CHECK(count(name) == 2);
    CHECK(count("ac.ico") == 1 && count("readme.txt") == 1 && count("file.txt") == 0);
    const MetaEngine *meta = findEngine("awe");
    CHECK(meta && meta->officialFiles("motoe").size() == files.size() && meta->secretFiles("motoe").empty());

    const auto attwn = awe::officialFiles("attwn");
    std::set<std::string> names;
    for (const FileSignature &file : attwn)
        CHECK(names.insert(file.name).second && file.name == normalizeArchiveName(file.name) && file.md5.size() == 32 &&
              file.size > 0);
    CHECK(attwn.size() == 5865 && names.count("ac.exe") && names.count("readme.txt") && !names.count("motoe.exe"));
    CHECK(meta && meta->officialFiles("attwn").size() == attwn.size() && meta->secretFiles("attwn").empty());
}

// Orient Express as `game` has it, with its patch's program told by the
// test's own bytes in place of the real patch's (which a test can't have).
awe::GameInfo withPatchPrograms(const std::string &before, const std::string &after) {
    awe::GameInfo game = *awe::findGame("motoe");
    const auto signature = [](const std::string &bytes) {
        Md5 md5;
        md5.update(reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size());
        return FileSignature{"motoe.exe", md5.hexDigest(), int64_t(bytes.size())};
    };
    game.patch.before = signature(before);
    game.patch.after = signature(after);
    return game;
}

// Patch 1 (P9.5): its setup program's cabinet read into a plan, alone or
// over the CD's files; kept as an official layer the game plays without
// a profile and under one, the profile's mods over it.
void testPatchLayer(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    writeFile(fixture.game / "Text" / "acts.txt", "the CD's acts");
    writeFile(fixture.game / "readme.txt", "the CD's readme");
    const std::vector<CabinetFile> files = {{"Text", "acts.txt", toBytes("patched acts")},
                                            {"", "motoe.exe", toBytes("patched program")},
                                            {"", "readme.txt", toBytes("the CD's readme")}};
    test::writeCabinet({tmp / "disk1"}, files,
                       {{"<Support>Setup", 0, 0}, {"Program Executable Files", 0, 0}, {"Txt Files", 1, 2}});
    const auto bytes = [&](const char *name) {
        std::ifstream in(tmp / "disk1" / name, std::ios::binary);
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    const stdfs::path program = tmp / "download" / "motoe_patch1.exe";
    test::writeSetupProgram(program, {{"data1.cab", bytes("data1.cab")}, {"data1.hdr", bytes("data1.hdr")}});
    const awe::GameInfo game = withPatchPrograms("the CD's program", "patched program");

    // Not the patch: the real one's program is told by its own signature.
    ImportPlan plan;
    plan.game.gameId = "motoe";
    std::string message;
    const MetaEngine *meta = findEngine("awe");
    CHECK(meta && !meta->addToImport(plan, program.parent_path(), message) &&
          message.find("isn't the patch's") != std::string::npos);
    CHECK(meta && !meta->addToImport(plan, tmp / "disk1" / "data1.hdr", message) && plan.files.empty());
    awe::GameInfo other = game;
    other.patch.after.md5 = withPatchPrograms("", "another program, same size").patch.after.md5;
    CHECK(!awe::addGamePatch(other, plan, program, message) && message.find("isn't the patch's") != std::string::npos);

    // Over the CD's files: its own in their place, the others kept.
    ImportPlan cd;
    cd.game.gameId = "motoe";
    cd.cabinet = std::make_shared<InstallShieldCabinet>();
    CHECK(!awe::addGamePatch(game, cd, program, message) && message.find("other CD") != std::string::npos);
    cd.files.push_back({fixture.game / "Text" / "acts.txt", "Text/acts.txt", 13});
    cd.files.push_back({fixture.game / "only-base", "only-base", 4});
    CHECK(awe::addGamePatch(game, cd, program, message) && cd.files.size() == 4);
    CHECK(cd.files[0].from == program && cd.files[0].fileCabinet && cd.files[1].from == fixture.game / "only-base");
    CHECK(!awe::addGamePatch(game, cd, program, message) && message.find("copied already") != std::string::npos);
    CHECK(succeeded(runImport(cd, tmp / "imported", nullptr)));
    CHECK(fileText(tmp / "imported" / "Text" / "acts.txt") == "patched acts" &&
          fileText(tmp / "imported" / "motoe.exe") == "patched program" &&
          fileText(tmp / "imported" / "only-base") == "base");

    // Which folders are offered it, by their program.
    CHECK(!awe::patchedFolder(game, fixture.game));
    writeFile(fixture.game / "motoe.exe", "the CD's program");
    CHECK(awe::patchedFolder(game, fixture.game) == false && awe::patchedFolder(game, tmp / "imported") == true);
    CHECK(!awe::patchedFolder(*awe::findGame("attwn"), fixture.game));
    CHECK(meta && meta->addons("motoe", fixture.game).patch == AddonStatus::kUnsupported);
    CHECK(meta && meta->addonLayers("motoe").patch == "patch-1" && meta->addonLayers("attwn").patch.empty());

    // Kept as a layer, as Apply Patch keeps it.
    CHECK(awe::addGamePatch(game, plan, program, message) && plan.files.size() == 3);
    std::vector<OfficialLayerPlan> layers;
    const GameTarget target = makeTarget(fixture);
    CHECK(meta && meta->addOnLayers(target, plan, true, layers));
    CHECK(meta && succeeded(meta->addOnLayers(target, plan, false, layers)) && layers.size() == 1);
    if (layers.size() != 1)
        return;
    CHECK(layers[0].id == "patch-1" && layers[0].resultRelease == "patch-1" && layers[0].files.size() == 3);
    const auto content = baseContentGame("awe", "motoe", "install", {true, false});
    CHECK(succeeded(fixture.manager.storeAddOnLayers(content, layers)));

    GameTarget plain = makeTarget(fixture);
    CHECK(succeeded(fixture.manager.vanillaLaunch(content, plain.official)) && plain.official.size() == 1);
    std::unique_ptr<Archive> played;
    CHECK(succeeded(awe::openTargetFiles(awe::findGame("motoe"), plain, played)) && played);
    if (!played)
        return;
    CHECK(text(*played, "text/acts.txt") == "patched acts" && text(*played, "MOTOE.exe") == "patched program");
    CHECK(text(*played, "asset") == "base" && text(*played, "only-base") == "base");
    // Without its layer, the folder as it is.
    plain.official.clear();
    CHECK(succeeded(awe::openTargetFiles(awe::findGame("motoe"), plain, played)) &&
          text(*played, "text/acts.txt") == "the CD's acts");

    // The profile that played what the game did follows it, its mods over the patch.
    const auto session = fixture.startGame(content);
    CHECK(session && session->plan().officialContent().size() == 1);
    if (!session)
        return;
    const auto modded = open(fixture, session);
    CHECK(modded && text(*modded, "text/acts.txt") == "patched acts" && text(*modded, "asset") == "beta");
}

} // namespace

static const reluva::test::Suite kSuite("awe.unit.content", {
                                                                {"reads", testReads},
                                                                {"choices", testChoices},
                                                                {"renamed files", testRenamedFiles},
                                                                {"empty profile", testEmptyProfile},
                                                                {"options", testOptions},
                                                                {"layout", testLayout},
                                                                {"scripts", testScripts},
                                                                {"official files", testOfficialFiles},
                                                                {"patch layer", testPatchLayer},
                                                            });
