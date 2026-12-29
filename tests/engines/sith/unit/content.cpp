// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Sith's content adapter (P7.5a): a mod profile's folders read over the
// install as drive C, through the Windows the game is given, as the game
// itself reaches its files, and the adapter obligations held there.
//
//   reluva-tests sith.unit.content

#include "engines/content_start.h"
#include "engines/registry.h"
#include "engines/sith/content.h"
#include "engines/sith/games.h"
#include "engines/sith/host/game_process.h"

#include "tests/engines/sith/fixtures.h"
#include "tests/support/content_acceptance.h"
#include "tests/support/content_fixture.h"
#include "tests/support/program_writer.h"

#include "common/fs.h"
#include "common/text.h"
#include "common/sha256.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>

using namespace reluva;
using namespace reluva::test;

namespace {

namespace stdfs = std::filesystem;

constexpr uint32_t kInvalid = 0xffffffffu;

std::vector<uint8_t> bytes(std::string_view text) {
    return {text.begin(), text.end()};
}

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string sha256(const std::string &text) {
    Sha256 hash;
    hash.update(text.data(), text.size());
    return hash.hexDigest();
}

const sith::GameInfo &jk() {
    return *sith::findGame("jk");
}

ContentFixture makeFixture(const stdfs::path &tmp) {
    return ContentFixture(tmp, "sith", "jk", "Jedi Knight");
}

// The fixture's game as Jedi Knight's install: its archives, a material
// in Res2.gob and a level in JK1.GOB; the mods' materials loose, as the
// game finds them before the archives'.
void makeInstall(const ContentFixture &fixture) {
    sith::testing::writeBytes(fixture.game / "Resource" / "Res2.gob",
                              sith::testing::makeGob({{"mat\\base.mat", bytes("base")}}));
    sith::testing::writeBytes(fixture.game / "Episode" / "JK1.GOB",
                              sith::testing::makeGob({{"jkl\\01narshadda.jkl", bytes("level")}}));
    writeFile(fixture.mods / "alpha" / "mat" / "base.mat", "alpha");
    writeFile(fixture.mods / "beta" / "Resource" / "MAT" / "Base.mat", "beta");
    writeFile(fixture.mods / "beta" / "Episode" / "Levels.gob", "a mod's episode");
    writeFile(fixture.mods / "unused" / "mat" / "unused.mat", "MARKER");
    writeFile(fixture.mods / "Story" / "asset", "MARKER story");
}

std::vector<ContentFolderLayer> sessionLayers(const ContentSession &session, const stdfs::path &install) {
    std::vector<ContentFolderLayer> layers;
    CHECK(succeeded(sith::contentLayers(session, jk(), install, layers)));
    return layers;
}

// The game as its host runs it: C: the install with the layers over it,
// what it writes going to `saves`.
struct Guest {
    std::unique_ptr<sith::GameProcess> game;

    Guest(const stdfs::path &install, std::vector<ContentFolderLayer> layers, const stdfs::path &saves,
          std::vector<ContentApprovedPatch> patches = {}) {
        sith::GameFolders folders;
        folders.game = &jk();
        folders.install = install;
        folders.layers = std::move(layers);
        folders.patches = std::move(patches);
        game = std::make_unique<sith::GameProcess>(folders, saves);
    }

    uint32_t call(const char *name, const std::vector<uint32_t> &args, const char *dll = "KERNEL32.dll") const {
        uint32_t result = 0;
        CHECK(!game->cpu().call(game->process().provided(dll, name), args, result));
        return result;
    }
    uint32_t text(const std::string &s) const {
        const uint32_t at = game->process().memory().alloc(uint32_t(s.size() + 1));
        game->cpu().writeString(at, s, uint32_t(s.size() + 1));
        return at;
    }
    // A file's bytes as the game reads them, or "(missing)".
    std::string read(const std::string &name) const {
        const uint32_t handle = call("CreateFileA", {text(name), 0x80000000u, 1, 0, 3, 0, 0});
        if (handle == kInvalid)
            return "(missing)";
        const uint32_t size = call("GetFileSize", {handle, 0});
        const uint32_t buffer = game->process().memory().alloc(size + 1);
        const uint32_t done = game->process().memory().alloc(4);
        CHECK(call("ReadFile", {handle, buffer, size, done, 0}) == 1);
        std::string out(size, '\0');
        for (uint32_t i = 0; i < size; ++i)
            out[i] = char(game->cpu().read8(buffer + i));
        call("CloseHandle", {handle});
        return out;
    }
    // What a search lists in a folder ("C:\Episode"), as the game opens
    // the archives of one by its listing.
    std::vector<std::pair<std::string, bool>> list(const std::string &folder) const {
        const uint32_t data = game->process().memory().alloc(320);
        std::vector<std::pair<std::string, bool>> out;
        const uint32_t find = call("FindFirstFileA", {text(folder + "\\*.*"), data});
        if (find == kInvalid)
            return out;
        do
            out.emplace_back(game->cpu().string(data + 44), (game->cpu().read32(data) & 0x10) != 0);
        while (call("FindNextFileA", {find, data}) == 1);
        call("FindClose", {find});
        return out;
    }
    // Every file the game can list under C:, with its bytes; a name listed
    // twice or listed and not read is a problem.
    std::map<std::string, std::string> files(std::vector<std::string> &problems, const std::string &folder = "C:") {
        std::map<std::string, std::string> out;
        for (const auto &[name, isFolder] : list(folder)) {
            if (name == "." || name == "..")
                continue;
            const std::string path = folder + "\\" + name;
            if (isFolder) {
                for (auto &entry : files(problems, path))
                    out.insert(std::move(entry));
                continue;
            }
            const std::string text = read(path);
            if (text == "(missing)")
                problems.push_back("listed, not read: " + path);
            if (!out.emplace(path, text).second)
                problems.push_back("listed twice: " + path);
        }
        return out;
    }
};

// A name in the archives is the release's, with `resource/` before it or not.
void testArchives(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    CHECK(sith::archivesHave(fixture.game, "mat/base.mat"));
    CHECK(sith::archivesHave(fixture.game, "Resource/MAT/Base.mat"));
    CHECK(sith::archivesHave(fixture.game, "jkl/01narshadda.jkl"));
    CHECK(!sith::archivesHave(fixture.game, "mat/none.mat") && !sith::archivesHave(fixture.game, "resource/"));
    // Mysteries of the Sith's archives are .goo; anything else in the folders isn't one.
    sith::testing::writeBytes(tmp / "mots" / "Resource" / "JKMRES.GOO",
                              sith::testing::makeGob({{"mat\\mots.mat", bytes("mots")}}));
    sith::testing::writeBytes(tmp / "mots" / "Resource" / "other.zip",
                              sith::testing::makeGob({{"mat\\zip.mat", bytes("zip")}}));
    CHECK(sith::archivesHave(tmp / "mots", "mat/mots.mat") && !sith::archivesHave(tmp / "mots", "mat/zip.mat"));
}

// The mods' files as the game reads and lists them on C:, and a choice
// of the release's material met by its archive.
void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    {
        Guest guest(fixture.game, sessionLayers(*session, fixture.game), tmp / "saves");
        // The game tries its root, then its resource folder, before the archives.
        CHECK(guest.read("C:\\mat\\base.mat") == "alpha");
        CHECK(guest.read("C:\\resource\\mat\\base.mat") == "beta");
        const auto episodes = guest.list("C:\\Episode");
        CHECK(std::count_if(episodes.begin(), episodes.end(),
                            [](const auto &e) { return e.first == "Levels.gob" || e.first == "JK1.GOB"; }) == 2);
    }

    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "resource/mat/base.mat", "")));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "mat/base.mat", "")));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "mat/none.mat", "")));
    writeFile(fixture.mods / "beta" / "mat" / "none.mat", "beta");
    const auto chosen = fixture.start({true, false});
    if (!chosen)
        return;
    std::vector<ContentFolderLayer> layers;
    std::vector<std::string> unmet;
    CHECK(succeeded(sith::contentLayers(*chosen, jk(), fixture.game, layers, &unmet)));
    CHECK((unmet == std::vector<std::string>{
                        "mat/none.mat: the game's own release hasn't got it, so the mods' order decides it"}));
    Guest guest(fixture.game, layers, tmp / "saves");
    // The game then finds the archive's: neither loose file is there.
    CHECK(guest.read("C:\\mat\\base.mat") == "(missing)" && guest.read("C:\\resource\\mat\\base.mat") == "(missing)");
    CHECK(guest.read("C:\\mat\\none.mat") == "beta");
}

// What the game writes goes to the profile's save folder; the mods and
// install stay as they are.
void testWrites(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    const auto sources = snapshotFiles({fixture.game, fixture.mods});
    Guest guest(fixture.game, sessionLayers(*session, fixture.game), tmp / "saves");
    const uint32_t handle =
        guest.call("CreateFileA", {guest.text("C:\\RESOURCE\\MAT\\BASE.MAT"), 0xc0000000u, 0, 0, 3, 0, 0});
    CHECK(handle != kInvalid);
    const uint32_t text = guest.text("B");
    const uint32_t done = guest.game->process().memory().alloc(4);
    CHECK(guest.call("WriteFile", {handle, text, 1, done, 0}) == 1);
    guest.call("CloseHandle", {handle});
    CHECK(fileText(tmp / "saves" / "Resource" / "MAT" / "Base.mat") == "Beta");
    CHECK(guest.read("C:\\resource\\mat\\base.mat") == "Beta");
    expectNone(checkChangesWithin(sources, snapshotFiles({fixture.game, fixture.mods}), {}), "sources unchanged");
}

void testObligations(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    std::vector<std::string> problems;

    // An empty profile reads what no profile does.
    Guest vanilla(fixture.game, {}, tmp / "vanilla");
    const auto plain = vanilla.files(problems);
    std::string empty;
    CHECK(succeeded(fixture.manager.createProfile("Empty", empty)));
    CHECK(succeeded(fixture.manager.select(empty)));
    if (const auto session = fixture.start({true, false})) {
        Guest none(fixture.game, sessionLayers(*session, fixture.game), tmp / "empty");
        CHECK(none.files(problems) == plain);
    } else {
        fail("no session for an empty profile");
    }

    CHECK(succeeded(fixture.manager.select(fixture.profile)));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    Guest guest(fixture.game, sessionLayers(*session, fixture.game), tmp / "saves");
    const auto seen = guest.files(problems);
    expectNone(problems, "coherent enumeration");
    CHECK(seen.count("C:\\Episode\\Levels.gob") == 1 && seen.count("C:\\mat\\base.mat") == 1);
    for (const auto &[name, text] : seen)
        if (text.find("MARKER") != std::string::npos)
            fail("disabled content reached: " + name);
}

// A mod's patch to the program, agreed to at the start and applied as the
// host loads it, before Reluva's own changes.
void testPatches(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    const std::string program = tinyProgram();
    writeFile(fixture.game / "JK.EXE", program);
    const std::string patch = "reluva-patch 1\nprogram " + sha256(program) + "\n401001 01 02\n";
    writeFile(fixture.mods / "patching" / "reluva.mod.ini", "[mod]\nschema=1\nname=Patching\nversion=1\n");
    writeFile(fixture.mods / "patching" / "jk.exe.rpatch", patch);
    // Not one of the game's programs; nor is a disabled mod's.
    writeFile(fixture.game / "setup.exe", program);
    writeFile(fixture.mods / "patching" / "setup.exe.rpatch", patch);
    writeFile(fixture.mods / "unused" / "jk.exe.rpatch", patch);
    std::string patching;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "patching", patching)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, patching, true)));
    CHECK(sith::isProgram(jk(), "jk.exe") && sith::isProgram(jk(), "smackw32.dll"));
    CHECK(!sith::isProgram(jk(), "jkm.exe") && sith::isProgram(*sith::findGame("mots"), "jkm.exe"));
    const MetaEngine *meta = findEngine("sith");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "sith";
    target.gameId = "jk";
    target.description = "Jedi Knight";
    target.target = fixture.target;
    target.path = fixture.game;
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
    if (start.step() != ContentStart::Step::kCode)
        return;
    const auto &items = start.code()->items();
    CHECK(items.size() == 1 && start.code()->refused().empty());
    if (items.size() == 1)
        CHECK(items[0].mod == "Patching" && items[0].name == "jk.exe.rpatch" && items[0].target == "jk.exe" &&
              items[0].targetDigest == sha256(program));
    CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && launched->content->approvedPatches().size() == 1);
    if (!launched || !launched->content)
        return;
    const auto ran = [&](const std::vector<ContentApprovedPatch> &patches, uint32_t &result) {
        Guest guest(fixture.game, {}, tmp / "saves", patches);
        std::string said;
        guest.game->process().output = [&said](const std::string &text) { said += text; };
        if (guest.game->load())
            return std::string("(not loaded)");
        CHECK(!guest.game->cpu().call(0x401000, {}, result));
        return said;
    };
    // The patches as the start gives them to the host.
    ContentFolderStart content;
    CHECK(succeeded(sith::startContent(*launched, content)) && content.patches.size() == 1);
    uint32_t result = 0;
    CHECK(ran({}, result).empty() && result == 1);
    CHECK(ran(content.patches, result) == "patched by Patching: jk.exe.rpatch\n" && result == 2);
    // Agreed to with another program: the load fails.
    auto other = content.patches;
    other[0].patch.edits[0].before = {5};
    CHECK(ran(other, result) == "(not loaded)");
}

// Jedi Knight's program as far as its name check's test of a character
// past 0x7E goes (0x405980): at 0x4059b0 a function of a character that
// gives 1 where the check's cmp ax, 0xa1 (0x4059b6) goes on to the
// folder's rules (0x405aac), else 0.
std::string nameCheckProgram() {
    std::string exe = test::tinyProgram();
    constexpr size_t kRaw = 0x400;
    constexpr uint32_t kSize = 0x5000;
    const auto put32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i)
            exe[at + size_t(i)] = char(uint8_t(v >> (8 * i)));
    };
    put32(0x58 + 56, 0x1000 + kSize); // the image's size
    const size_t section = 0x58 + 0xe0;
    put32(section + 8, kSize);
    put32(section + 16, kSize);
    exe.resize(kRaw + kSize, '\0');
    const auto code = [&](uint32_t at, std::initializer_list<uint8_t> bytes) {
        std::copy(bytes.begin(), bytes.end(), exe.begin() + std::ptrdiff_t(kRaw + at - 0x401000));
    };
    code(0x4059b0, {0x66, 0x8b, 0x44, 0x24, 0x04, 0x90});                         // mov ax, [esp + 4]; nop
    code(0x4059b6, {0x66, 0x3d, 0xa1, 0x00, 0x0f, 0x84, 0xec, 0x00, 0x00, 0x00}); // cmp ax, 0xa1; je 0x405aac
    code(0x4059c0, {0x33, 0xc0, 0xc3});                                           // xor eax, eax; ret
    code(0x405aac, {0xb8, 0x01, 0x00, 0x00, 0x00, 0xc3});                         // mov eax, 1; ret
    return exe;
}

// With a translation, the New Player name's check takes every character
// past 0x7F (T40); without one, only those of the release.
void testNameLetters(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    writeFile(fixture.game / "JK.EXE", nameCheckProgram());
    const auto takes = [&](std::optional<text::CodePage> codePage, uint32_t c, bool &patched) {
        sith::GameFolders folders;
        folders.game = &jk();
        folders.install = fixture.game;
        folders.typedCodePage = codePage;
        sith::GameProcess game(folders, tmp / "saves");
        uint32_t result = 2;
        if (game.load())
            return result;
        patched = game.nameLettersTaken();
        CHECK(!game.cpu().call(0x4059b0, {c}, result));
        return result;
    };
    bool patched = true;
    CHECK(takes(std::nullopt, 0xa1, patched) == 1 && !patched);
    CHECK(takes(std::nullopt, 0x8a, patched) == 0);
    CHECK(takes(text::CodePage::kWindows1250, 0x8a, patched) == 1 && patched);
    CHECK(takes(text::CodePage::kWindows1250, 0x80, patched) == 1);
    CHECK(takes(text::CodePage::kWindows1250, 0x7f, patched) == 0);
    // Another release's bytes there: left as they are.
    std::string other = nameCheckProgram();
    other[0x400 + 0x4059b6 - 0x401000 + 2] = char(0xa2);
    writeFile(fixture.game / "JK.EXE", other);
    CHECK(takes(text::CodePage::kWindows1250, 0x8a, patched) == 0 && !patched);
}

const std::string kScript = R"(-- reluva-script 1
-- level content
function build()
    reluva.write("resource/mat/made.mat", reluva.read("mat/base.mat"))
    print("made")
end
)";

// A mod's script: what it may never write, and its files placed above its
// mod as the start runs it.
void testScripts(const stdfs::path &tmp) {
    const auto writable = sith::scriptLimits().writable;
    CHECK(writable("resource/mat/a.mat") && writable("episode/levels.gob"));
    for (const std::string name : {"jk.exe", "smackw32.dll", "jk.exe.rpatch", "x.lua", "a?"})
        CHECK(!writable(name));
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    writeFile(fixture.mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\nversion=1\n");
    writeFile(fixture.mods / "alpha" / "reluva.mod.lua", kScript);
    const MetaEngine *meta = findEngine("sith");
    CHECK(meta && meta->contentScriptLimits());
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "sith";
    target.gameId = "jk";
    target.description = "Jedi Knight";
    target.target = fixture.target;
    target.path = fixture.game;
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
    if (start.step() != ContentStart::Step::kCode)
        return;
    CHECK(start.code()->items().size() == 1);
    start.allowScript(0, ContentScriptLevel::kContent);
    CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    if (!launched || !launched->content)
        return;
    ContentFolderStart content;
    CHECK(succeeded(sith::startContent(*launched, content)));
    const std::vector<ContentFolderLayer> &layers = content.layers;
    // alpha, its script's files, beta.
    CHECK(layers.size() == 3 && layers[1].folder.parent_path() == launched->savePath / ".reluva-cache");
    // The save folder is C:'s writable copy: the cache in it isn't the game's.
    Guest guest(fixture.game, layers, launched->savePath);
    CHECK(guest.read("C:\\resource\\mat\\made.mat") == "alpha");
    for (const auto &[name, folder] : guest.list("C:"))
        CHECK(!name.starts_with(".reluva"));
    CHECK(stdfs::is_directory(launched->savePath / ".reluva-cache"));
    CHECK(guest.read("C:\\.reluva-cache\\" + layers[1].folder.filename().string() + "\\resource\\mat\\made.mat") ==
          "(missing)");
}

// The launcher's start, and a profile's settings starting as the game's.
void testContentStart(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    const MetaEngine *meta = findEngine("sith");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    CHECK((meta->contentSupport() == ContentSupport{true, false, true}));
    GameTarget target;
    target.engineId = "sith";
    target.gameId = "jk";
    target.description = "Jedi Knight";
    target.target = fixture.target;
    target.path = fixture.game;
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && launched->content->plan().mountedMods().size() == 2);
    if (!launched)
        return;
    writeFile(launched->gameSavePath / "registry.txt", "game settings");
    ContentFolderStart content;
    content.layers = {{tmp / "stale", {}}};
    content.patches.resize(1);
    CHECK(succeeded(sith::startContent(*launched, content)));
    CHECK(content.layers == sessionLayers(*launched->content, launched->path) && content.layers.size() == 2);
    CHECK(content.patches.empty());
    CHECK(fileText(launched->savePath / "registry.txt") == "game settings");
    // Never over the profile's own.
    writeFile(launched->savePath / "registry.txt", "profile settings");
    CHECK(succeeded(sith::startContent(*launched, content)));
    CHECK(fileText(launched->savePath / "registry.txt") == "profile settings");
    GameTarget plain = target;
    content.patches.resize(1);
    CHECK(succeeded(sith::startContent(plain, content)) && content.layers.empty() && content.patches.empty());
}

// A package's files as a mod's folder takes them.
void testLayout(const stdfs::path &) {
    const ContentLayout layout = sith::contentLayout(jk());
    CHECK(layout.game == "Jedi Knight: Dark Forces II" &&
          (layout.folders == std::vector<std::string>{"Episode", "Resource"}));
    CHECK(sith::contentLayout(*sith::findGame("mots")).game == "Jedi Knight: Mysteries of the Sith");
    const ContentLayoutCheck check = checkContentLayout(layout, {"MyLevel/Episode/mylevel.gob", "MyLevel/readme.txt"});
    CHECK(check.verdict == ContentLayoutVerdict::kAsIs);
}

} // namespace

// The releases' files, for a captured install: each name once, the
// detection's signatures among them.
void testOfficialFiles(const stdfs::path &) {
    const MetaEngine *meta = findEngine("sith");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    for (const auto &[game, count] : {std::pair<std::string, size_t>{"jk", 53}, {"mots", 55}}) {
        const auto files = meta->officialFiles(game);
        CHECK(files.size() == count);
        std::set<std::string> names;
        for (const FileSignature &file : files) {
            CHECK(file.md5.size() == 32 && file.size > 0 && file.name == fs::toLower(file.name));
            names.insert(file.name);
        }
        CHECK(names.size() == files.size());
        for (const GameVariant &variant : sith::detectionTable())
            if (variant.gameId == game)
                for (const FileSignature &known : variant.files)
                    CHECK(known.md5.empty() || std::any_of(files.begin(), files.end(), [&](const FileSignature &f) {
                              return f.name == fs::toLower(known.name) && f.md5 == known.md5 && f.size == known.size;
                          }));
    }
    const auto jk = meta->officialFiles("jk");
    for (const char *name : {"jk.exe", "smackw32.dll", "resource/res1hi.gob", "resource/video/01-02a.smk",
                             "episode/jk1.gob", "controls/ch flightstick pro.ctl"})
        CHECK(std::any_of(jk.begin(), jk.end(), [&](const FileSignature &f) { return f.name == name; }));
    const auto mots = meta->officialFiles("mots");
    for (const char *name : {"olhook.dll", "sith.exe", "resource/jkmsndlo.goo", "episode/jkm_kfy.goo"})
        CHECK(std::any_of(mots.begin(), mots.end(), [&](const FileSignature &f) { return f.name == name; }));
    CHECK(meta->officialFiles("other").empty());
}

// The launcher's choice of playing only with players who have the same
// files, off unless chosen.
void testSameFilesOption(const stdfs::path &) {
    const MetaEngine *meta = findEngine("sith");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    const auto options = meta->engineOptions();
    CHECK(std::any_of(options.begin(), options.end(), [](const GameOption &o) {
        return o.key == "same_files" && !o.choices.empty() && o.choices.front().first == "off";
    }));
}

static const reluva::test::Suite kSuite("sith.unit.content", {
                                                                 {"archives", testArchives},
                                                                 {"reads", testReads},
                                                                 {"writes", testWrites},
                                                                 {"adapter obligations", testObligations},
                                                                 {"patches", testPatches},
                                                                 {"name letters", testNameLetters},
                                                                 {"scripts", testScripts},
                                                                 {"content start", testContentStart},
                                                                 {"layout", testLayout},
                                                                 {"official files", testOfficialFiles},
                                                                 {"same files option", testSameFilesOption},
                                                             });
