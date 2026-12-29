// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Alpha Team's content adapter (P7.8b): a mod profile's folders read
// over the game folder, which the program finds as its install folder,
// its archives rebuilt from the members a mod gives, and the adapter
// obligations held there.
//
//   reluva-tests netimmerse.unit.content

#include "engines/content_start.h"
#include "engines/netimmerse/alphateam/content.h"
#include "engines/netimmerse/alphateam/game_process.h"
#include "engines/netimmerse/formats/pac_archive.h"
#include "engines/registry.h"

#include "tests/support/content_fixture.h"
#include "tests/support/program_writer.h"

#include "common/fs.h"
#include "common/sha256.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <map>

using namespace reluva;
using namespace reluva::test;
using namespace reluva::netimmerse;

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

std::vector<uint8_t> bytes(const std::string &text) {
    return {text.begin(), text.end()};
}

void writePacFile(const stdfs::path &path, const std::vector<PacMember> &files) {
    std::vector<uint8_t> pac;
    CHECK(succeeded(writePac(files, pac)));
    writeFile(path, std::string(pac.begin(), pac.end()));
}

// A member of an archive, or "(missing)".
std::string member(const stdfs::path &archive, const std::string &name) {
    PacArchive pac;
    std::vector<uint8_t> out;
    if (pac.open(archive) || pac.read(name, out))
        return "(missing)";
    return {out.begin(), out.end()};
}

ContentFixture makeFixture(const stdfs::path &tmp) {
    return ContentFixture(tmp, "netimmerse", "legoalphateam", "LEGO Alpha Team");
}

constexpr const char *kInstall = "C:\\Program Files\\LEGO Media\\Games\\LEGO Alpha Team\\";
constexpr uint64_t kDate = 0x01c0'0c4b'1234'5678;

// The fixture's game as installed: the program, a DLL and three archives,
// one of them code; the mods with members of them, a whole one and loose files.
void makeRelease(const ContentFixture &fixture) {
    writeFile(fixture.game / "LEGOATeam.exe", tinyProgram());
    writeFile(fixture.game / "NiMain.dll", tinyProgram());
    writePacFile(fixture.game / "Etc.pac", {{"A.TGA", bytes("base a"), kDate}, {"B.PUZ", bytes("base b"), kDate}});
    writePacFile(fixture.game / "Map.pac", {{"M.TGA", bytes("base m"), kDate}});
    writePacFile(fixture.game / "Bhvr.pac", {{"T0001.DLL", bytes("base behaviour"), kDate}});
    writeFile(fixture.mods / "alpha" / "etc.pac" / "a.tga", "alpha a");
    writeFile(fixture.mods / "alpha" / "etc.pac" / "NEW.TXT", "alpha new");
    writeFile(fixture.mods / "alpha" / "Bhvr.pac" / "T0001.DLL", "a mod's behaviour");
    writeFile(fixture.mods / "alpha" / "NiMain.dll", "a mod's code");
    writeFile(fixture.mods / "alpha" / "Notes.txt", "alpha notes");
    writePacFile(fixture.mods / "beta" / "Map.pac", {{"M.TGA", bytes("beta m"), 0}});
    writePacFile(fixture.mods / "beta" / "Bhvr.pac", {{"T0001.DLL", bytes("a mod's behaviour"), 0}});
    writeFile(fixture.mods / "unused" / "Etc.pac" / "B.PUZ", "MARKER");
}

// The game's process as the engine gives it, `layers` over the release.
struct Guest {
    alphateam::GameProcess game;

    Guest(const stdfs::path &release, const std::vector<ContentFolderLayer> &layers, const stdfs::path &saves,
          std::vector<ContentApprovedPatch> patches = {})
        : game(release, 16) {
        game.setSaveFolder(saves);
        game.setLayers(layers);
        game.setPatches(std::move(patches));
    }
    // The host file the game opens for a name in its install folder, or empty.
    stdfs::path path(const std::string &name) {
        const auto found = game.process().mapPath(kInstall + name, false);
        std::error_code ec;
        return found && stdfs::is_regular_file(*found, ec) ? *found : stdfs::path();
    }
    std::string read(const std::string &name) {
        const stdfs::path file = path(name);
        return file.empty() ? "(missing)" : fileText(file);
    }
};

GameTarget makeTarget(const ContentFixture &fixture) {
    GameTarget target;
    target.engineId = "netimmerse";
    target.gameId = "legoalphateam";
    target.description = "LEGO Alpha Team";
    target.target = fixture.target;
    target.path = fixture.game;
    target.savePath = fixture.game.parent_path() / "saves";
    return target;
}

// The layers a start gives, the rebuilt archives among them, for the fixture's profile.
std::vector<ContentFolderLayer> startLayers(const ContentFixture &fixture,
                                            const std::shared_ptr<const ContentSession> &session) {
    GameTarget target = makeTarget(fixture);
    target.content = session;
    ContentFolderStart content;
    CHECK(succeeded(alphateam::startContent(target, content)));
    return content.layers;
}

// The writer: the game's layout, read back by the reader.
void testPacWriter(const stdfs::path &tmp) {
    writePacFile(tmp / "x.pac", {{"First.tga", bytes("one"), kDate}, {"EMPTY", {}, 0}, {"LAST.DDF", bytes("33"), 7}});
    PacArchive pac;
    CHECK(succeeded(pac.open(tmp / "x.pac")));
    const auto &entries = pac.entries();
    CHECK(entries.size() == 3);
    if (entries.size() == 3) {
        CHECK(entries[0].name == "FIRST.TGA" && entries[0].size == 3 && entries[0].modified == kDate);
        CHECK(entries[1].name == "EMPTY" && entries[1].size == 0 && entries[2].modified == 7);
        CHECK(entries[0].offset == pac.dataStart() && entries[2].offset == pac.dataStart() + 3);
    }
    CHECK(member(tmp / "x.pac", "last.ddf") == "33");
    std::vector<uint8_t> out;
    for (const std::string &name :
         std::vector<std::string>{"", "a/b", "a\\b", std::string(64, 'x'), std::string("a\0b", 3)})
        CHECK(static_cast<bool>(writePac({{name, {}, 0}}, out)));
    CHECK(succeeded(writePac({{std::string(63, 'x'), {}, 0}}, out)));
    CHECK(succeeded(writePac({}, out)) && out.size() == 24);
}

// What the game reads with a profile's mods: an archive rebuilt from a
// mod's members, a whole one, loose files; code from the release alone.
void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Guest guest(fixture.game, startLayers(fixture, session), tmp / "saves");
    const stdfs::path etc = guest.path("ETC.PAC");
    CHECK(member(etc, "A.TGA") == "alpha a" && member(etc, "B.PUZ") == "base b" &&
          member(etc, "new.txt") == "alpha new");
    PacArchive rebuilt;
    CHECK(succeeded(rebuilt.open(etc)) && rebuilt.list() == (std::vector<std::string>{"A.TGA", "B.PUZ", "NEW.TXT"}));
    // A member keeps the release's date.
    CHECK(rebuilt.entry("A.TGA") && rebuilt.entry("A.TGA")->modified == kDate &&
          rebuilt.entry("NEW.TXT")->modified == 0);
    CHECK(member(guest.path("Map.pac"), "M.TGA") == "beta m");
    CHECK(guest.read("notes.txt") == "alpha notes");
    // Code only from the release: a mod's DLL and behaviours are never run.
    CHECK(guest.read("NiMain.dll") == tinyProgram());
    CHECK(member(guest.path("Bhvr.pac"), "T0001.DLL") == "base behaviour");
    CHECK(guest.read("..\\Elsewhere.txt") == "(missing)");
}

// A choice of the release's member: the rebuilt archive keeps it.
void testChoices(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "etc.pac/a.tga", "")));
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    std::vector<std::string> unmet;
    std::vector<ContentFolderLayer> layers;
    CHECK(succeeded(alphateam::contentLayers(*session, fixture.game, layers, &unmet)) && unmet.empty());
    Guest guest(fixture.game, startLayers(fixture, session), tmp / "saves");
    const stdfs::path etc = guest.path("Etc.pac");
    CHECK(member(etc, "A.TGA") == "base a" && member(etc, "NEW.TXT") == "alpha new");
}

// The rebuilt archives by themselves: a whole one above member folders, a
// whole one or a member a choice leaves out.
void testRebuilds(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "release";
    writePacFile(release / "Etc.pac", {{"A.TGA", bytes("base a"), kDate}});
    writePacFile(release / "Map.pac", {{"M.TGA", bytes("base m"), kDate}});
    writeFile(tmp / "low" / "Etc.pac" / "A.TGA", "low a");
    writePacFile(tmp / "low" / "Map.pac", {{"M.TGA", bytes("low m"), 0}});
    writePacFile(tmp / "high" / "Etc.pac", {{"A.TGA", bytes("whole a"), 0}});
    writeFile(tmp / "high" / "Map.pac" / "X.TGA", "high x");
    const auto rebuilt = [&](const std::vector<ContentFolderLayer> &layers) {
        std::vector<ContentFolderLayer> out{{tmp / "stale", {}}};
        CHECK(succeeded(alphateam::generatedLayers(release, layers, tmp / "cache", out)));
        std::map<std::string, std::string> found;
        for (const ContentFolderLayer &layer : out)
            for (const char *name : {"Etc.pac", "Map.pac"})
                if (const auto file = fs::findFile(layer.folder, name))
                    found[name] = member(*file, name[0] == 'E' ? "A.TGA" : "M.TGA") + "," + member(*file, "X.TGA");
        return found;
    };
    // The high layer's whole Etc.pac needs no rebuilding; its members over the low one's whole Map.pac do.
    CHECK((rebuilt({{tmp / "low", {}}, {tmp / "high", {}}}) ==
           std::map<std::string, std::string>{{"Map.pac", "low m,high x"}}));
    // A choice of the release's Map.pac, and of its member of Etc.pac.
    CHECK((rebuilt({{tmp / "low", {"map.pac", "etc.pac/a.tga"}}, {tmp / "high", {"etc.pac"}}}) ==
           std::map<std::string, std::string>{{"Etc.pac", "base a,(missing)"}, {"Map.pac", "base m,high x"}}));
    CHECK(rebuilt({}).empty());
}

// A member loose at a layer's top, which the game opens before any
// archive's: put in the rebuilt archive at its layer's place, never read
// loose from a layer; another loose file is.
void testLooseMembers(const stdfs::path &tmp) {
    const stdfs::path release = tmp / "release";
    writeFile(release / "LEGOATeam.exe", tinyProgram());
    // With an empty entry named as the archive, as Ambient.pac and LMap.pac
    // have: the name is still the archive's.
    writePacFile(release / "Etc.pac",
                 {{"ETC.PAC", {}, 0}, {"A.TGA", bytes("base a"), kDate}, {"B.PUZ", bytes("base b"), kDate}});
    writeFile(release / "B.PUZ", "release loose b");
    writeFile(tmp / "loose" / "a.tga", "loose a");
    writeFile(tmp / "loose" / "Notes.txt", "loose notes");
    writeFile(tmp / "member" / "Etc.pac" / "A.TGA", "member a");
    const auto etcA = [&](const std::vector<ContentFolderLayer> &layers) {
        std::vector<ContentFolderLayer> out;
        CHECK(succeeded(alphateam::generatedLayers(release, layers, tmp / "cache", out)));
        return out.size() == 1 ? member(out[0].folder / "Etc.pac", "A.TGA") : std::to_string(out.size());
    };
    CHECK(etcA({{tmp / "loose", {}}, {tmp / "member", {}}}) == "member a");
    CHECK(etcA({{tmp / "member", {}}, {tmp / "loose", {}}}) == "loose a");
    CHECK(etcA({{tmp / "member", {}}, {tmp / "loose", {"a.tga"}}}) == "member a");
    CHECK(etcA({{tmp / "loose", {"a.tga"}}}) == "0");
    // A whole archive is no member of its own, whatever it lists.
    writePacFile(tmp / "whole" / "Etc.pac", {{"A.TGA", bytes("whole a"), 0}});
    CHECK(etcA({{tmp / "whole", {}}}) == "0");
    // In one layer the loose one, as the game would read it first.
    writeFile(tmp / "loose" / "Etc.pac" / "A.TGA", "member a");
    CHECK(etcA({{tmp / "loose", {}}}) == "loose a");

    std::vector<ContentFolderLayer> layers{{tmp / "loose", {}}};
    std::vector<ContentFolderLayer> generated;
    CHECK(succeeded(alphateam::generatedLayers(release, layers, tmp / "cache", generated)));
    layers.insert(layers.end(), generated.begin(), generated.end());
    Guest guest(release, layers, tmp / "saves");
    CHECK(guest.read("A.TGA") == "(missing)" && guest.read("b.puz") == "release loose b");
    CHECK(guest.read("notes.txt") == "loose notes" && member(guest.path("Etc.pac"), "A.TGA") == "loose a");
    CHECK(member(guest.path("Etc.pac"), "NOTES.TXT") == "(missing)");
    // Without layers the game folder's own files alone, as ever.
    Guest plain(release, {}, tmp / "saves");
    CHECK(plain.read("A.TGA") == "(missing)" && plain.read("B.PUZ") == "release loose b");
}

// Writes go to the profile's folder, read first; nor is a DLL the game wrote run.
void testWrites(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    Guest guest(fixture.game, {}, tmp / "saves");
    const auto saved = guest.game.process().mapPath(std::string(kInstall) + "Game.txt", true);
    CHECK(saved && saved->parent_path() == tmp / "saves");
    CHECK(!guest.game.process().mapPath(std::string(kInstall) + ".reluva-cache\\x", true));
    CHECK(!guest.game.process().mapPath("C:\\Windows\\x.txt", true));
    writeFile(tmp / "saves" / "NiMain.dll", "the game's own");
    writeFile(tmp / "saves" / "Bhvr.pac", "the game's own");
    writeFile(tmp / "saves" / "Game.txt", "written");
    writeFile(tmp / "saves" / ".reluva-cache" / "x", "Reluva's");
    CHECK(guest.read("NiMain.dll") == tinyProgram());
    CHECK(member(guest.path("Bhvr.pac"), "T0001.DLL") == "base behaviour");
    CHECK(guest.read("game.txt") == "written");
    CHECK(guest.read(".reluva-cache\\x") == "(missing)");
}

// An empty profile reads what none does; a disabled mod's files are never read.
void testObligations(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const std::vector<std::string> names{"Etc.pac", "Map.pac", "Bhvr.pac", "NiMain.dll", "LEGOATeam.exe"};
    Guest vanilla(fixture.game, {}, tmp / "vanilla");
    std::string empty;
    CHECK(succeeded(fixture.manager.createProfile("Empty", empty)));
    CHECK(succeeded(fixture.manager.select(empty)));
    if (const auto session = fixture.start({true, false})) {
        const auto layers = startLayers(fixture, session);
        CHECK(layers.empty());
        Guest none(fixture.game, layers, tmp / "empty");
        for (const std::string &name : names)
            CHECK(none.read(name) == vanilla.read(name));
    } else {
        fail("no session for an empty profile");
    }
    CHECK(succeeded(fixture.manager.select(fixture.profile)));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    Guest guest(fixture.game, startLayers(fixture, session), tmp / "saves");
    CHECK(member(guest.path("Etc.pac"), "B.PUZ") == "base b");
}

// A mod's patch to the program, agreed to at the start and applied as the
// game loads it.
void testPatches(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const std::string program = tinyProgram();
    const std::string patch = "reluva-patch 1\nprogram " + sha256(program) + "\n401001 01 02\n";
    writeFile(fixture.mods / "patching" / "reluva.mod.ini", "[mod]\nschema=1\nname=Patching\nversion=1\n");
    writeFile(fixture.mods / "patching" / "legoateam.exe.rpatch", patch);
    // Not one of the game's programs; nor is a disabled mod's.
    writeFile(fixture.game / "Readme.txt", program);
    writeFile(fixture.mods / "patching" / "readme.txt.rpatch", patch);
    writeFile(fixture.mods / "unused" / "legoateam.exe.rpatch", patch);
    std::string patching;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "patching", patching)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, patching, true)));
    const MetaEngine *meta = findEngine("netimmerse");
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
        CHECK(items[0].mod == "Patching" && items[0].name == "legoateam.exe.rpatch" &&
              items[0].target == "legoateam.exe" && items[0].targetDigest == sha256(program));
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
        const x86::Win32Process::Module *exe = guest.game.process().module("LEGOATeam.exe");
        CHECK(exe != nullptr);
        if (!exe)
            return std::string("(no module)");
        if (const Error error = guest.game.cpu().call(exe->base + 0x1000, {}, result))
            fail(error.message);
        return said;
    };
    // The patches as the start gives them to the host.
    ContentFolderStart content;
    CHECK(succeeded(alphateam::startContent(*launched, content)) && content.patches.size() == 1);
    uint32_t result = 0;
    CHECK(ran({}, result).empty() && result == 1);
    CHECK(ran(content.patches, result) == "patched by Patching: legoateam.exe.rpatch\n" && result == 2);
    // Agreed to with another program: the load fails.
    auto other = content.patches;
    other[0].patch.edits[0].before = {5};
    CHECK(ran(other, result) == "(not loaded)");
}

// A patch to a behaviour, which the game's own loader maps from Bhvr.pac:
// reviewed by its name there, against the member's bytes.
void testBehaviourPatch(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    writeFile(fixture.mods / "patching" / "reluva.mod.ini", "[mod]\nschema=1\nname=Patching\nversion=1\n");
    writeFile(fixture.mods / "patching" / "t0001.dll.rpatch",
              "reluva-patch 1\nprogram " + sha256("base behaviour") + "\n0 62 63\n");
    // Made for other bytes than the member's: refused.
    writeFile(fixture.mods / "patching" / "t0002.dll.rpatch",
              "reluva-patch 1\nprogram " + sha256("other") + "\n0 62 63\n");
    writePacFile(fixture.game / "Bhvr.pac",
                 {{"T0001.DLL", bytes("base behaviour"), kDate}, {"T0002.DLL", bytes("base two"), kDate}});
    std::string patching;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "patching", patching)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, patching, true)));
    const auto session = fixture.start({true, false}, {"guest-code-modify"});
    CHECK(session != nullptr);
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(alphateam::reviewPatches(*session, fixture.game, review)));
    CHECK(review.items().size() == 1);
    if (review.items().size() == 1)
        CHECK(review.items()[0].target == "t0001.dll" && review.items()[0].targetDigest == sha256("base behaviour"));
    CHECK(review.refused().size() == 1 && review.refused()[0].find("t0002.dll.rpatch") != std::string::npos);
}

const std::string kScript = R"(-- reluva-script 1
-- level content
function build()
    reluva.write("etc.pac/made.tga", reluva.read("notes.txt"))
    print("made")
end
)";

// A mod's script: what it may never write, and its files placed above its
// mod as the start runs it, a member among them.
void testScripts(const stdfs::path &tmp) {
    const auto writable = alphateam::scriptLimits().writable;
    CHECK(writable("etc.pac/a.tga") && writable("map.pac") && writable("game.txt"));
    for (const std::string name : {"legoateam.exe", "nimain.dll", "bhvr.pac", "bhvr.pac/t0001.dll",
                                   "bhvr.pac/readme.txt", "x/y.dll", "legoateam.exe.rpatch", "x.lua", "a?"})
        CHECK(!writable(name));
    CHECK(alphateam::isCode("bhvr.pac") && !alphateam::isCode("etc.pac") && alphateam::isCode("x.exe"));
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    writeFile(fixture.mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\nversion=1\n");
    writeFile(fixture.mods / "alpha" / "reluva.mod.lua", kScript);
    const MetaEngine *meta = findEngine("netimmerse");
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
    CHECK(succeeded(alphateam::startContent(*launched, content, nullptr, &log)));
    const std::vector<ContentFolderLayer> &layers = content.layers;
    CHECK(log == std::vector<std::string>{"Alpha: made"});
    // alpha, its script's files, beta, then Etc.pac rebuilt.
    CHECK(layers.size() == 4 && layers[1].folder.parent_path() == launched->savePath / ".reluva-cache");
    Guest guest(fixture.game, layers, launched->savePath);
    const stdfs::path etc = guest.path("Etc.pac");
    CHECK(member(etc, "MADE.TGA") == "alpha notes" && member(etc, "A.TGA") == "alpha a");
    CHECK(guest.read(".reluva-cache") == "(missing)");
}

// The launcher's start.
void testContentStart(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    const MetaEngine *meta = findEngine("netimmerse");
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
    ContentFolderStart content;
    content.layers = {{tmp / "stale", {}}};
    content.patches.resize(1);
    CHECK(succeeded(alphateam::startContent(*launched, content)));
    CHECK(content.patches.empty());
    const std::vector<ContentFolderLayer> &layers = content.layers;
    // alpha, beta, and Etc.pac rebuilt: beta's whole Map.pac needs none.
    CHECK(layers.size() == 3);
    if (layers.size() == 3)
        CHECK(member(layers[2].folder / "Etc.pac", "NEW.TXT") == "alpha new");
    GameTarget plain = makeTarget(fixture);
    content.patches.resize(1);
    CHECK(succeeded(alphateam::startContent(plain, content)) && content.layers.empty() && content.patches.empty());
}

// Where a package's files go: the archives, whole or as members, or the
// members loose; never Bhvr.pac's.
void testLayout(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeRelease(fixture);
    writePacFile(fixture.game / "Map.pac",
                 {{"M.TGA", bytes("base m"), kDate}, {"a.tga", bytes("again"), kDate}, {"MAP.PAC", {}, 0}});
    const auto layout = alphateam::contentLayout(fixture.game);
    CHECK(layout.game == "LEGO Alpha Team");
    CHECK(layout.folders == (std::vector<std::string>{"Etc.pac", "Map.pac"}));
    CHECK(layout.files == (std::vector<std::string>{"Etc.pac", "Map.pac", "A.TGA", "B.PUZ", "M.TGA"}));
    auto check = checkContentLayout(layout, {"a.tga", "B.PUZ", "readme.txt"});
    CHECK(check.verdict == ContentLayoutVerdict::kAsIs && check.readmes == (std::vector<std::string>{"readme.txt"}));
    CHECK(checkContentLayout(layout, {"Etc.pac/A.TGA", "M.TGA"}).verdict == ContentLayoutVerdict::kAsIs);
    CHECK(checkContentLayout(layout, {"T0001.DLL"}).verdict == ContentLayoutVerdict::kManual);
    const MetaEngine *meta = findEngine("netimmerse");
    CHECK(meta && meta->contentLayout(makeTarget(fixture)) &&
          meta->contentLayout(makeTarget(fixture))->folders == layout.folders);
}

// The release's files: the cabinet's for the game's folder and the CD's
// movie, in lower case and signed, LMap.pac twice (setup's high or low
// resolution); the files written for the player's machine named apart.
void testOfficialFiles(const stdfs::path &) {
    const auto files = alphateam::officialFiles("legoalphateam");
    CHECK(alphateam::officialFiles("other").empty() && alphateam::secretFiles("other").empty());
    std::map<std::string, int> names;
    for (const FileSignature &file : files) {
        ++names[file.name];
        CHECK(file.name == normalizeArchiveName(file.name) && file.md5.size() == 32 && file.size > 0);
    }
    CHECK(files.size() == 22 && names.size() == 21 && names["lmap.pac"] == 2);
    const auto has = [&](const std::string &name, const std::string &md5, int64_t size) {
        return std::any_of(files.begin(), files.end(), [&](const FileSignature &file) {
            return file.name == name && file.md5 == md5 && file.size == size;
        });
    };
    CHECK(has("legoateam.exe", "f4e48a14ef43f73ded1536266e16b94b", 61440));
    CHECK(has("lmap.pac", "c78850aa53e5ff5230ff9818b6738df2", 53475662));
    CHECK(has("lmap.pac", "78d6cb2943468cd8b866eeca6c5d7a32", 3421132));
    for (const char *name : {"bhvr.pac", "etc.pac", "nimain.dll", "lmiintro.avi", "launcher.exe"})
        CHECK(names.count(name) == 1);
    const auto secret = alphateam::secretFiles("legoalphateam");
    CHECK((secret == std::vector<std::string>{"config.txt", "game.txt"}));
    for (const std::string &name : secret)
        CHECK(names.count(name) == 0);
    const MetaEngine *meta = findEngine("netimmerse");
    CHECK(meta && meta->officialFiles("legoalphateam").size() == files.size() &&
          meta->secretFiles("legoalphateam") == secret);
}

} // namespace

static const reluva::test::Suite kSuite("netimmerse.unit.content", {
                                                                       {"pac writer", testPacWriter},
                                                                       {"reads", testReads},
                                                                       {"choices", testChoices},
                                                                       {"rebuilds", testRebuilds},
                                                                       {"loose members", testLooseMembers},
                                                                       {"writes", testWrites},
                                                                       {"obligations", testObligations},
                                                                       {"patches", testPatches},
                                                                       {"behaviour patch", testBehaviourPatch},
                                                                       {"scripts", testScripts},
                                                                       {"content start", testContentStart},
                                                                       {"layout", testLayout},
                                                                       {"official files", testOfficialFiles},
                                                                   });
