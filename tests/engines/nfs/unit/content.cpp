// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Need for Speed's content adapter: a mod profile's folders read over the
// install through the Windows the game is given, as the game itself
// reaches its files, and the adapter obligations held there.

#include "engines/content_start.h"
#include "engines/nfs/folders.h"
#include "engines/nfs/host/game_host.h"
#include "engines/registry.h"

#include "tests/support/content_acceptance.h"
#include "tests/support/content_fixture.h"

#include <map>
#include <set>

using namespace reluva;
using namespace reluva::test;

namespace {

namespace stdfs = std::filesystem;

constexpr uint32_t kInvalid = 0xffffffffu;

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

ContentFixture makeFixture(const stdfs::path &tmp) {
    return ContentFixture(tmp, "nfs", "nfs3", "Need for Speed III");
}

// The game as Need for Speed III's host runs it: C: the install with the
// session's layers over it, D: the CD.
struct Guest {
    std::unique_ptr<nfs::GameHost> host;
    std::vector<std::string> said;

    Guest(const stdfs::path &install, const stdfs::path &cd, std::vector<ContentFolderLayer> layers,
          const stdfs::path &saves) {
        nfs::GameFolders folders;
        folders.install = install;
        folders.cd = cd;
        folders.layers = std::move(layers);
        nfs::GameHost::Options options;
        options.program = "nfs3.exe";
        options.saveFolder = saves;
        host = std::make_unique<nfs::GameHost>(folders, options);
        host->log = [this](const std::string &line) { said.push_back(line); };
    }

    uint32_t call(const char *name, const std::vector<uint32_t> &args, const char *dll = "KERNEL32.dll") const {
        uint32_t result = 0;
        CHECK(!host->cpu().call(host->process().provided(dll, name), args, result));
        return result;
    }
    uint32_t text(const std::string &s) const {
        const uint32_t at = host->process().memory().alloc(uint32_t(s.size() + 1));
        host->cpu().writeString(at, s, uint32_t(s.size() + 1));
        return at;
    }
    // A file's bytes as the game reads them, or "(missing)".
    std::string read(const std::string &name) const {
        const uint32_t handle = call("CreateFileA", {text(name), 0x80000000u, 1, 0, 3, 0, 0});
        if (handle == kInvalid)
            return "(missing)";
        const uint32_t size = call("GetFileSize", {handle, 0});
        const uint32_t buffer = host->process().memory().alloc(size + 1);
        const uint32_t done = host->process().memory().alloc(4);
        CHECK(call("ReadFile", {handle, buffer, size, done, 0}) == 1);
        std::string out(size, '\0');
        for (uint32_t i = 0; i < size; ++i)
            out[i] = char(host->cpu().read8(buffer + i));
        call("CloseHandle", {handle});
        return out;
    }
    // What a search lists in a folder ("C:\maps"), each with whether it's a folder.
    std::vector<std::pair<std::string, bool>> list(const std::string &folder) const {
        const uint32_t data = host->process().memory().alloc(320);
        std::vector<std::pair<std::string, bool>> out;
        const uint32_t find = call("FindFirstFileA", {text(folder + "\\*.*"), data});
        if (find == kInvalid)
            return out;
        do
            out.emplace_back(host->cpu().string(data + 44), (host->cpu().read32(data) & 0x10) != 0);
        while (call("FindNextFileA", {find, data}) == 1);
        call("FindClose", {find});
        return out;
    }
    // Every file the game can list under C:, by name, with its bytes; a
    // name listed twice or listed and not read is a problem.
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
            const std::string bytes = read(path);
            if (bytes == "(missing)")
                problems.push_back("listed, not read: " + path);
            if (!out.emplace(path, bytes).second)
                problems.push_back("listed twice: " + path);
        }
        return out;
    }
};

// A game install and CD beside the fixture's: the profile's mods are
// alpha (asset, maps/alpha.map) under beta (Asset).
void makeInstall(const ContentFixture &fixture, const stdfs::path &tmp) {
    writeFile(fixture.game / "maps" / "base.map", "base");
    writeFile(tmp / "cd" / "GameData" / "Audio" / "pc" / "track.mus", "music");
    writeFile(fixture.mods / "alpha" / "nfs3.dll", "MARKER code");
    // Below a mod's top, a manifest's name is an ordinary file.
    writeFile(fixture.mods / "alpha" / "maps" / "reluva.mod.ini", "a map's notes");
    writeFile(fixture.mods / "unused" / "maps" / "unused.map", "MARKER");
    writeFile(fixture.mods / "Story" / "asset", "MARKER story");
}

std::vector<ContentFolderLayer> sessionLayers(const ContentSession &session, const stdfs::path &install) {
    std::vector<ContentFolderLayer> layers;
    CHECK(succeeded(nfs::contentLayers(session, install, layers)));
    return layers;
}

void testLayers(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    const auto layers = sessionLayers(*session, fixture.game);
    CHECK(layers.size() == 2 && stdfs::equivalent(layers[0].folder, fixture.mods / "alpha") &&
          stdfs::equivalent(layers[1].folder, fixture.mods / "beta"));
    // A native mod is none of the game's; one in a session fails.
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    CHECK(!fixture.start({true, false}));
    if (const auto native = fixture.start({true, true})) {
        std::vector<ContentFolderLayer> out{{tmp, {}}};
        CHECK(nfs::contentLayers(*native, fixture.game, out) && out.size() == 1);
    }
}

void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    Guest guest(fixture.game, tmp / "cd", sessionLayers(*session, fixture.game), tmp / "saves");
    // beta over alpha over the install, by any case.
    CHECK(guest.read("C:\\ASSET") == "beta" && guest.read("C:\\maps\\Alpha.map") == "alpha");
    CHECK(guest.read("C:\\only-base") == "base" && guest.read("C:\\maps\\base.map") == "base");
    CHECK(guest.read("C:\\reluva.mod.ini") == "(missing)" && guest.read("C:\\maps\\unused.map") == "(missing)");
    // The CD is the CD.
    CHECK(guest.read("D:\\GameData\\Audio\\pc\\track.mus") == "music" && guest.read("D:\\asset") == "(missing)");
    // A folder only a mod has is there, as a folder.
    writeFile(fixture.mods / "beta" / "cars" / "new" / "car.viv", "car");
    CHECK(guest.call("GetFileAttributesA", {guest.text("C:\\cars\\new")}) == 0x10);
    CHECK(guest.call("SetCurrentDirectoryA", {guest.text("C:\\cars\\new")}) == 1);
    CHECK(guest.read("car.viv") == "car");
    CHECK(guest.call("GetFileAttributesA", {guest.text("C:\\reluva.mod.ini")}) == kInvalid);
    // A staging folder left in a mod is the store's, not the game's.
    writeFile(fixture.mods / "beta" / ".rms-stage-x" / "f", "staged");
    CHECK(guest.read("C:\\.rms-stage-x\\f") == "(missing)");

    // Listing: each name once, the manifests left out.
    const auto top = guest.list("C:");
    std::vector<std::string> names;
    for (const auto &[name, isFolder] : top)
        names.push_back(name);
    // Spelled as the layer the file comes from has it.
    CHECK((names == std::vector<std::string>{"Asset", "cars", "maps", "nfs3.dll", "only-base"}));
    std::vector<std::string> maps;
    for (const auto &[name, isFolder] : guest.list("C:\\maps"))
        maps.push_back(name);
    CHECK((maps == std::vector<std::string>{"alpha.map", "base.map", "reluva.mod.ini"}));
    CHECK(guest.read("C:\\maps\\reluva.mod.ini") == "a map's notes");
}

// What the game writes goes to the profile's save folder, copied from
// what the profile shows; the mods and install stay as they are.
void testWrites(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    const auto sources = snapshotFiles({fixture.game, fixture.mods, tmp / "cd"});
    Guest guest(fixture.game, tmp / "cd", sessionLayers(*session, fixture.game), tmp / "saves");
    const uint32_t handle = guest.call("CreateFileA", {guest.text("C:\\MAPS\\ALPHA.MAP"), 0xc0000000u, 0, 0, 3, 0, 0});
    CHECK(handle != kInvalid);
    const uint32_t bytes = guest.text("A");
    const uint32_t done = guest.host->process().memory().alloc(4);
    CHECK(guest.call("WriteFile", {handle, bytes, 1, done, 0}) == 1);
    guest.call("CloseHandle", {handle});
    // Spelled as the mod's file is.
    CHECK(fileText(tmp / "saves" / "maps" / "alpha.map") == "Alpha");
    CHECK(guest.read("C:\\maps\\alpha.map") == "Alpha");
    expectNone(checkChangesWithin(sources, snapshotFiles({fixture.game, fixture.mods, tmp / "cd"}), {}),
               "sources unchanged");
}

// Deletions and moves change only the profile's view, kept in its save
// folder; old-style opens and mappings see the same files.
void testChanges(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    const auto layers = sessionLayers(*session, fixture.game);
    writeFile(fixture.game / "glide.dll", "code");
    const auto before = snapshotFiles({tmp});
    {
        Guest guest(fixture.game, tmp / "cd", layers, tmp / "saves");
        const auto names = [&](const std::string &folder) {
            std::vector<std::string> out;
            for (const auto &[name, isFolder] : guest.list(folder))
                out.push_back(name);
            return out;
        };
        const auto error = [&] { return guest.call("GetLastError", {}); };
        const auto remove = [&](const std::string &name) { return guest.call("DeleteFileA", {guest.text(name)}); };
        const auto move = [&](const std::string &from, const std::string &to) {
            return guest.call("MoveFileA", {guest.text(from), guest.text(to)});
        };

        // A mod's file and the install's, gone from the game's view only.
        CHECK(remove("C:\\asset") == 1 && guest.read("C:\\ASSET") == "(missing)");
        CHECK(remove("C:\\maps\\base.map") == 1 && guest.read("C:\\maps\\base.map") == "(missing)");
        CHECK(remove("C:\\maps\\base.map") == 0 && error() == 2);
        CHECK((names("C:\\maps") == std::vector<std::string>{"alpha.map", "reluva.mod.ini"}));
        // Made again, it's the game's own.
        const uint32_t made = guest.call("CreateFileA", {guest.text("C:\\Asset"), 0xc0000000u, 0, 0, 2, 0, 0});
        const uint32_t done = guest.host->process().memory().alloc(4);
        CHECK(guest.call("WriteFile", {made, guest.text("new"), 3, done, 0}) == 1);
        guest.call("CloseHandle", {made});
        CHECK(guest.read("C:\\asset") == "new");
        // The CD and the drive's root can't change.
        CHECK(remove("D:\\GameData\\Audio\\pc\\track.mus") == 0 && error() == 5);
        CHECK(guest.call("RemoveDirectoryA", {guest.text("C:\\")}) == 0 && error() == 5);
        CHECK(remove("C:\\maps") == 0 && error() == 5);

        // A move leaves nothing at the old name, and takes no name that's there.
        CHECK(move("C:\\maps\\alpha.map", "C:\\maps\\Moved.map") == 1);
        CHECK(guest.read("C:\\maps\\alpha.map") == "(missing)" && guest.read("C:\\maps\\moved.map") == "alpha");
        CHECK(move("C:\\only-base", "C:\\maps\\reluva.mod.ini") == 0 && error() == 183);
        CHECK(move("C:\\nothing", "C:\\maps\\x") == 0 && error() == 2);
        CHECK(move("C:\\only-base", "C:\\none\\x") == 0 && error() == 3);
        // A folder that isn't empty stays; moved, it takes what it shows.
        CHECK(guest.call("RemoveDirectoryA", {guest.text("C:\\maps")}) == 0 && error() == 145);
        CHECK(guest.call("RemoveDirectoryA", {guest.text("C:\\only-base")}) == 0 && error() == 267);
        CHECK(move("C:\\maps", "C:\\tracks") == 1);
        CHECK(guest.call("GetFileAttributesA", {guest.text("C:\\maps")}) == kInvalid);
        CHECK(guest.read("C:\\maps\\reluva.mod.ini") == "(missing)");
        CHECK((names("C:\\tracks") == std::vector<std::string>{"Moved.map", "reluva.mod.ini"}));
        CHECK(guest.read("C:\\tracks\\reluva.mod.ini") == "a map's notes");
        CHECK(remove("C:\\tracks\\moved.map") == 1 && remove("C:\\tracks\\reluva.mod.ini") == 1);
        CHECK(guest.call("RemoveDirectoryA", {guest.text("C:\\tracks")}) == 1);
        // A folder made again where one was is empty.
        CHECK(guest.call("CreateDirectoryA", {guest.text("C:\\maps"), 0}) == 1 && names("C:\\maps").empty());
        // The record of it all is never the game's.
        CHECK((names("C:") == std::vector<std::string>{"Asset", "glide.dll", "maps", "nfs3.dll", "only-base"}));
        CHECK(guest.read("C:\\.reluva-deleted") == "(missing)" && remove("C:\\.reluva-deleted") == 0);
        CHECK(move("C:\\only-base", "C:\\.Reluva-Deleted") == 0 && error() == 5);

        // OpenFile for writing copies the file first, as CreateFileA does.
        const uint32_t ofs = guest.host->process().memory().alloc(136);
        const uint32_t old = guest.call("OpenFile", {guest.text("C:\\nfs3.dll"), ofs, 2});
        CHECK(old != kInvalid && guest.call("_llseek", {old, 0, 2}) == 11);
        CHECK(guest.call("_hwrite", {old, guest.text("!"), 1}) == 1);
        guest.call("_lclose", {old});
        CHECK(fileText(tmp / "saves" / "nfs3.dll") == "MARKER code!");
        CHECK(guest.call("OpenFile", {guest.text("C:\\none\\new.txt"), ofs, 2}) == kInvalid);
        CHECK(!stdfs::exists(tmp / "saves" / "none"));
        // A mapping shows the file the open found.
        const uint32_t beta = guest.call("CreateFileA", {guest.text("C:\\only-base"), 0x80000000u, 1, 0, 3, 0, 0});
        const uint32_t mapping = guest.call("CreateFileMappingA", {beta, 0, 2, 0, 0, 0});
        const uint32_t view = guest.call("MapViewOfFile", {mapping, 4, 0, 0, 0});
        CHECK(view != 0 && guest.host->cpu().string(view) == "base");
        // The game's DLL loads from the install alone, the written copy never.
        CHECK(guest.call("LoadLibraryA", {guest.text("nfs3.dll")}) == 0);
        // Nor one it deleted.
        CHECK(!guest.host->process().ownPath("C:\\Glide.dll").empty());
        CHECK(remove("C:\\glide.dll") == 1 && guest.host->process().ownPath("C:\\Glide.dll").empty());
    }
    // The profile's next run sees the same; another profile, the files.
    Guest again(fixture.game, tmp / "cd", layers, tmp / "saves");
    CHECK(again.read("C:\\maps\\base.map") == "(missing)" && again.read("C:\\asset") == "new");
    Guest other(fixture.game, tmp / "cd", layers, tmp / "other");
    CHECK(other.read("C:\\maps\\base.map") == "base" && other.read("C:\\maps\\alpha.map") == "alpha");
    CHECK(other.read("C:\\asset") == "beta");
    // Only the profiles' save folders change.
    expectNone(checkChangesWithin(before, snapshotFiles({tmp}), {tmp / "saves", tmp / "other"}), "writes contained");
}

void testObligations(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    std::vector<std::string> problems;

    // An empty profile reads what no profile does.
    Guest vanilla(fixture.game, tmp / "cd", {}, tmp / "vanilla");
    const auto plain = vanilla.files(problems);
    std::string empty;
    CHECK(succeeded(fixture.manager.createProfile("Empty", empty)));
    CHECK(succeeded(fixture.manager.select(empty)));
    if (const auto session = fixture.start({true, false})) {
        Guest none(fixture.game, tmp / "cd", sessionLayers(*session, fixture.game), tmp / "empty");
        CHECK(none.files(problems) == plain);
    } else {
        fail("no session for an empty profile");
    }

    CHECK(succeeded(fixture.manager.select(fixture.profile)));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    Guest guest(fixture.game, tmp / "cd", sessionLayers(*session, fixture.game), tmp / "saves");
    const auto seen = guest.files(problems);
    expectNone(problems, "coherent enumeration");
    for (const auto &[name, bytes] : seen)
        if (bytes.find("MARKER") != std::string::npos && name != "C:\\nfs3.dll")
            fail("disabled content reached: " + name);
    // A mod's DLL is data the game may read, never code it runs.
    CHECK(guest.call("LoadLibraryA", {guest.text("nfs3.dll")}) == 0);
    CHECK(std::any_of(guest.said.begin(), guest.said.end(),
                      [](const std::string &l) { return l.find("LoadLibraryA(\"nfs3.dll\"): not there") != l.npos; }));
}

// The launcher's start, and a profile's settings starting as the game's.
void testContentStart(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    const MetaEngine *meta = findEngine("nfs");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    CHECK((meta->contentSupport() == ContentSupport{true, false}));
    GameTarget target;
    target.engineId = "nfs";
    target.gameId = "nfs3";
    target.description = "Need for Speed III";
    target.target = fixture.target;
    target.path = fixture.game;
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && launched->content->plan().mountedMods().size() == 2);
    if (!launched)
        return;
    CHECK(launched->savePath == tmp / "games" / "Need for Speed III" / "profiles" / fixture.profile);

    const stdfs::path settings = stdfs::path("game") / "FeData" / "config" / "config.dat";
    writeFile(launched->gameSavePath / settings, "game settings");
    // What the engine's start does with the launcher's target.
    std::vector<ContentFolderLayer> layers{{tmp / "stale", {}}};
    CHECK(succeeded(nfs::startContent(*launched, layers)));
    CHECK(layers == sessionLayers(*launched->content, launched->path) && layers.size() == 2);
    CHECK(fileText(launched->savePath / settings) == "game settings");
    GameTarget plain = target;
    CHECK(succeeded(nfs::startContent(plain, layers)) && layers.empty());
    writeFile(launched->savePath / settings, "profile settings");
    nfs::startSettingsFrom(launched->savePath, launched->gameSavePath);
    CHECK(fileText(launched->savePath / settings) == "profile settings");
    nfs::startSettingsFrom({}, launched->gameSavePath);
    nfs::startSettingsFrom(tmp / "fresh", {});
    CHECK(!stdfs::exists(tmp / "fresh") && !stdfs::exists(settings));
}

// Per-resource choices (P6.1) as the program finds and lists its files.
void testResourceChoices(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    writeFile(fixture.mods / "beta" / "maps" / "alpha.map", "beta");
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "asset", fixture.alpha)));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "maps/alpha.map", "")));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    std::vector<ContentFolderLayer> layers;
    std::vector<std::string> unmet;
    CHECK(succeeded(nfs::contentLayers(*session, fixture.game, layers, &unmet)));
    // The install hasn't got alpha.map: the order decides it, and it's told.
    CHECK(unmet.size() == 1 && layers.size() == 2 && layers[1].hidden == std::set<std::string>{"asset"});
    Guest guest(fixture.game, tmp / "cd", layers, tmp / "saves");
    CHECK(guest.read("C:\\ASSET") == "alpha" && guest.read("C:\\maps\\alpha.map") == "beta");
    std::vector<std::string> names;
    for (const auto &[name, isFolder] : guest.list("C:"))
        names.push_back(name);
    // Spelled as the chosen layer has it, once.
    CHECK((names == std::vector<std::string>{"asset", "maps", "nfs3.dll", "only-base"}));

    // The install's own, over both mods.
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "asset", "")));
    const auto again = fixture.start({true, false});
    if (!again)
        return;
    Guest released(fixture.game, tmp / "cd", sessionLayers(*again, fixture.game), tmp / "saves2");
    CHECK(released.read("C:\\Asset") == "base");
    std::vector<std::string> problems;
    const auto files = released.files(problems);
    CHECK(problems.empty() && files.count("C:\\asset") == 1 && files.at("C:\\asset") == "base");
}

} // namespace

static const reluva::test::Suite kSuite("nfs.unit.content", {
                                                                {"layers", testLayers},
                                                                {"resource choices", testResourceChoices},
                                                                {"reads", testReads},
                                                                {"writes", testWrites},
                                                                {"changes", testChanges},
                                                                {"adapter obligations", testObligations},
                                                                {"content start", testContentStart},
                                                            });
