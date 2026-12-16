// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Need for Speed's content adapter: a mod profile's folders read over the
// install through the Windows the game is given, as the game itself
// reaches its files, and the adapter obligations held there.

#include "engines/content_start.h"
#include "engines/nfs/folders.h"
#include "engines/nfs/games.h"
#include "engines/nfs/formats/viv.h"
#include "engines/nfs/host/game_host.h"
#include "engines/registry.h"

#include "tests/support/content_acceptance.h"
#include "tests/support/content_fixture.h"

#include "common/fs.h"
#include "common/sha256.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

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
    CHECK(succeeded(nfs::contentLayers(session, install, {}, layers)));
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
        CHECK(nfs::contentLayers(*native, fixture.game, {}, out) && out.size() == 1);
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
    // The mods are over the CD too, where NFS II SE reads its tracks.
    CHECK(guest.read("D:\\GameData\\Audio\\pc\\track.mus") == "music" && guest.read("D:\\asset") == "beta");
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
    writeFile(fixture.mods / "alpha" / "gamedata" / "audio" / "PC" / "Track.mus", "alpha music");
    CHECK(guest.read("D:\\GameData\\Audio\\pc\\TRACK.MUS") == "alpha music");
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
    CHECK(succeeded(nfs::contentLayers(*session, fixture.game, {}, layers, &unmet)));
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

// A .viv of `files`, in that order, as text.
std::string vivText(const std::vector<std::pair<std::string, std::string>> &files) {
    std::vector<nfs::VivFile> list;
    for (const auto &[name, bytes] : files)
        list.push_back({name, {reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size()}});
    std::vector<uint8_t> out;
    CHECK(!nfs::writeViv(list, out));
    return {out.begin(), out.end()};
}

// An archive's members, by name, as the game reads it.
std::vector<std::pair<std::string, std::string>> members(const std::string &bytes) {
    nfs::VivArchive viv;
    std::vector<std::pair<std::string, std::string>> out;
    if (viv.open(std::vector<uint8_t>(bytes.begin(), bytes.end()), "read.viv"))
        return {{"(not a .viv)", bytes}};
    for (const std::string &name : viv.list()) {
        std::vector<uint8_t> data;
        CHECK(!viv.read(name, data));
        out.emplace_back(name, std::string(data.begin(), data.end()));
    }
    return out;
}

using Members = std::vector<std::pair<std::string, std::string>>;

// A mod's folder named as a .viv changes the archive's members (P6.6).
void testGeneratedArchives(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    const stdfs::path car = stdfs::path("GameData") / "CarModel" / "Diab";
    writeFile(fixture.game / car / "car.viv", vivText({{"carp.txt", "base carp"}, {"car.fce", "base fce"}}));
    writeFile(fixture.mods / "alpha" / car / "car.viv" / "car.fce", "alpha fce");
    writeFile(fixture.mods / "alpha" / car / "car.viv" / "dash.qfs", "alpha dash");
    writeFile(fixture.mods / "beta" / "gamedata" / "carmodel" / "diab" / "CAR.VIV" / "Car.fce", "beta fce");
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    const auto layers = sessionLayers(*session, fixture.game);
    std::vector<ContentFolderLayer> generated{{tmp / "stale", {}}};
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, layers, tmp / "cache", generated)));
    CHECK(generated.size() == 1 && generated[0].folder.parent_path() == tmp / "cache");
    auto all = layers;
    all.insert(all.end(), generated.begin(), generated.end());
    Guest guest(fixture.game, tmp / "cd", all, tmp / "saves");
    // Spelled as the install has them, the newcomer after.
    CHECK((members(guest.read("C:\\GameData\\CarModel\\Diab\\CAR.VIV")) ==
           Members{{"carp.txt", "base carp"}, {"car.fce", "beta fce"}, {"dash.qfs", "alpha dash"}}));
    // The game finds a file, once, where the folders are.
    CHECK(
        (guest.list("C:\\GameData\\CarModel\\Diab") == std::vector<std::pair<std::string, bool>>{{"car.viv", false}}));
    CHECK(guest.call("GetFileAttributesA", {guest.text("C:\\GameData\\CarModel\\Diab\\car.viv")}) != 0x10);

    // Spelled as the install has it, whatever the mod's folder is called.
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, {layers[1]}, tmp / "cache", generated)));
    Guest spelled(fixture.game, tmp / "cd", generated, tmp / "saves1");
    CHECK((spelled.list("C:\\GameData\\CarModel\\Diab") ==
           std::vector<std::pair<std::string, bool>>{{"car.viv", false}}));

    // Without the member folders, nothing is built.
    std::vector<ContentFolderLayer> none{{tmp / "stale", {}}};
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, {}, tmp / "cache", none)) && none.empty());

    // A choice for a member: the layer that has it leaves it out.
    auto chosen = layers;
    chosen[1].hidden.insert("gamedata/carmodel/diab/car.viv/car.fce");
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, chosen, tmp / "cache", generated)));
    Guest choosing(fixture.game, tmp / "cd", generated, tmp / "saves2");
    CHECK((members(choosing.read("C:\\GameData\\CarModel\\Diab\\car.viv")) ==
           Members{{"carp.txt", "base carp"}, {"car.fce", "alpha fce"}, {"dash.qfs", "alpha dash"}}));

    // A whole archive in a layer: the members above it go into that one;
    // with none above, it is read as it is.
    stdfs::remove_all(fixture.mods / "alpha" / car / "car.viv");
    writeFile(fixture.mods / "alpha" / car / "car.viv", vivText({{"carp.txt", "alpha carp"}}));
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, layers, tmp / "cache", generated)) && generated.size() == 1);
    Guest whole(fixture.game, tmp / "cd", generated, tmp / "saves3");
    CHECK((members(whole.read("C:\\GameData\\CarModel\\Diab\\car.viv")) ==
           Members{{"carp.txt", "alpha carp"}, {"Car.fce", "beta fce"}}));
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, {layers[0]}, tmp / "cache", generated)) &&
          generated.empty());
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, {layers[1], layers[0]}, tmp / "cache", generated)) &&
          generated.empty());
    // Unless a choice leaves the whole one out: then the install's.
    auto wholeHidden = layers;
    wholeHidden[0].hidden.insert("gamedata/carmodel/diab/car.viv");
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, wholeHidden, tmp / "cache", generated)));
    Guest install(fixture.game, tmp / "cd", generated, tmp / "saves5");
    CHECK((members(install.read("C:\\GameData\\CarModel\\Diab\\car.viv")) ==
           Members{{"carp.txt", "base carp"}, {"car.fce", "beta fce"}}));
    // Staging folders and links are no archive's members.
    writeFile(fixture.mods / "alpha" / ".rms-stage-x" / "car.viv" / "car.fce", "staged");
#if !defined(_WIN32)
    stdfs::create_directory_symlink(fixture.mods / "beta" / "gamedata" / "carmodel" / "diab" / "CAR.VIV",
                                    fixture.mods / "alpha" / "linked.viv");
#endif
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, {layers[0]}, tmp / "cache", generated)) &&
          generated.empty());
    stdfs::remove_all(fixture.mods / "alpha" / ".rms-stage-x");
    stdfs::remove(fixture.mods / "alpha" / "linked.viv");
    // An archive the install hasn't got is made of the members alone,
    // spelled as the lowest layer's folder.
    writeFile(fixture.mods / "alpha" / "GameData" / "CarModel" / "New" / "car.viv" / "carp.txt", "new carp");
    writeFile(fixture.mods / "beta" / "gamedata" / "carmodel" / "new" / "CAR.VIV" / "car.fce", "new fce");
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, {layers[0], layers[1]}, tmp / "cache", generated)) &&
          generated.size() == 2);
    Guest added(fixture.game, tmp / "cd", generated, tmp / "saves4");
    CHECK((members(added.read("C:\\GameData\\CarModel\\New\\car.viv")) ==
           Members{{"car.fce", "new fce"}, {"carp.txt", "new carp"}}));
    CHECK((added.list("C:\\GameData\\CarModel\\New") == std::vector<std::pair<std::string, bool>>{{"car.viv", false}}));
    stdfs::remove_all(fixture.mods / "beta" / "gamedata" / "carmodel" / "new");

    // What can't be built fails the start, and leaves out as it was.
    const auto before = generated;
    writeFile(fixture.mods / "beta" / "gamedata" / "carmodel" / "diab" / "CAR.VIV" / "sub" / "x", "x");
    CHECK(nfs::generatedLayers(fixture.game, {}, layers, tmp / "cache", generated) && generated == before);
    stdfs::remove_all(fixture.mods / "beta" / "gamedata" / "carmodel" / "diab" / "CAR.VIV" / "sub");
    writeFile(fixture.mods / "alpha" / car / "car.viv", "damaged");
    CHECK(nfs::generatedLayers(fixture.game, {}, layers, tmp / "cache", generated) && generated == before);
}

// The start builds them in the profile's folder, and a member's choice
// of the release is the install's archive's.
void testGeneratedStart(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    const stdfs::path car = stdfs::path("GameData") / "CarModel" / "Diab";
    writeFile(fixture.game / car / "car.viv", vivText({{"carp.txt", "base carp"}, {"car.fce", "base fce"}}));
    writeFile(fixture.mods / "beta" / car / "car.viv" / "car.fce", "beta fce");
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "GameData/CarModel/Diab/car.viv/car.fce", "")));
    GameTarget target;
    target.path = fixture.game;
    target.savePath = tmp / "profile";
    target.content = fixture.start({true, false});
    if (!target.content)
        return;
    std::vector<ContentFolderLayer> layers;
    std::vector<std::string> unmet;
    CHECK(succeeded(nfs::startContent(target, layers, &unmet)));
    CHECK(unmet.empty() && layers.size() == 3 && layers[2].folder.parent_path() == tmp / "profile" / "cache");
    Guest guest(fixture.game, tmp / "cd", layers, tmp / "saves");
    CHECK((members(guest.read("C:\\GameData\\CarModel\\Diab\\car.viv")) ==
           Members{{"carp.txt", "base carp"}, {"car.fce", "base fce"}}));
}

// A program the host can load: one section at 0x401000, holding
// mov eax, 1; ret.
std::string tinyProgram() {
    constexpr uint32_t kRaw = 0x400;
    std::string exe(kRaw + 0x200, '\0');
    auto put32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i)
            exe[at + size_t(i)] = char(uint8_t(v >> (8 * i)));
    };
    exe[0] = 'M';
    exe[1] = 'Z';
    put32(0x3c, 0x40);
    std::memcpy(&exe[0x40], "PE\0\0", 4);
    exe[0x44] = char(0x4c); // i386
    exe[0x45] = 0x01;
    exe[0x46] = 1;          // one section
    exe[0x54] = char(0xe0); // the optional header's size
    const size_t opt = 0x58;
    exe[opt] = 0x0b; // PE32
    exe[opt + 1] = 0x01;
    put32(opt + 16, 0x1000);   // the entry point
    put32(opt + 28, 0x400000); // the image base
    put32(opt + 32, 0x1000);
    put32(opt + 36, 0x200);
    put32(opt + 56, 0x2000); // the image's size
    put32(opt + 60, kRaw);   // the headers' size
    const size_t section = opt + 0xe0;
    std::memcpy(&exe[section], ".text", 5);
    put32(section + 8, 0x200);
    put32(section + 12, 0x1000);
    put32(section + 16, 0x200);
    put32(section + 20, kRaw);
    put32(section + 36, 0x60000020); // code, run and read
    const char code[] = {char(0xb8), 1, 0, 0, 0, char(0xc3)};
    std::memcpy(&exe[kRaw], code, sizeof code);
    return exe;
}

std::string sha256(const std::string &bytes) {
    Sha256 hash;
    hash.update(bytes.data(), bytes.size());
    return hash.hexDigest();
}

// A mod's patch to the program (P6.7): asked about at the start, and
// applied as the host loads the program, only to the program it was
// agreed to with.
void testPatches(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    const std::string program = tinyProgram();
    writeFile(fixture.game / "nfs3.exe", program);
    const std::string patch = "reluva-patch 1\nprogram " + sha256(program) + "\n401001 01 02\n";
    writeFile(fixture.mods / "patching" / "reluva.mod.ini", "[mod]\nschema=1\nname=Patching\nversion=1\n");
    writeFile(fixture.mods / "patching" / "nfs3.exe.rpatch", patch);
    // Beside a folder of an archive's members, and a disabled mod's patch.
    writeFile(fixture.game / "GameData" / "CarModel" / "Diab" / "car.viv", vivText({{"car.fce", "base"}}));
    writeFile(fixture.mods / "patching" / "GameData" / "CarModel" / "Diab" / "car.viv" / "car.fce", "mod");
    writeFile(fixture.mods / "unused" / "nfs3.exe.rpatch", patch);
    std::string patching;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "patching", patching)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, patching, true)));
    const MetaEngine *meta = findEngine("nfs");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "nfs";
    target.gameId = "nfs3";
    target.description = "Need for Speed III";
    target.target = fixture.target;
    target.path = fixture.game;
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
    if (start.step() != ContentStart::Step::kCode)
        return;
    const auto &items = start.code()->items();
    CHECK(items.size() == 1 && start.code()->refused().empty());
    if (items.size() == 1)
        CHECK(items[0].mod == "Patching" && items[0].name == "nfs3.exe.rpatch" && items[0].target == "nfs3.exe" &&
              items[0].targetDigest == sha256(program) && items[0].digest == sha256(patch));
    CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    CHECK(launched && launched->content && launched->content->approvedPatches().size() == 1);
    if (!launched || !launched->content || launched->content->approvedPatches().size() != 1)
        return;

    std::string failure;
    const auto loaded = [&](const std::vector<ContentApprovedPatch> &patches, uint32_t &result,
                            const std::string &program = "nfs3.exe") {
        nfs::GameFolders folders;
        folders.install = fixture.game;
        folders.patches = patches;
        nfs::GameHost::Options options;
        options.saveFolder = tmp / "saves";
        options.program = program;
        options.programFile = fixture.game / "nfs3.exe";
        nfs::GameHost host(folders, options);
        host.log = [](const std::string &) {};
        Error e = host.load();
        failure = e.message;
        return !e && !host.cpu().call(0x401000, {}, result);
    };
    const auto &approved = launched->content->approvedPatches();
    uint32_t result = 0;
    CHECK(loaded({}, result) && result == 1);
    CHECK(loaded(approved, result) && result == 2);
    // The program's name as the game has it, whatever its case.
    CHECK(loaded(approved, result, "NFS3.EXE") && result == 2);
    // Another of the game's programs: left alone.
    auto other = approved;
    other[0].program = "nfs3dfx.exe";
    CHECK(loaded(other, result) && result == 1);
    // The bytes aren't the ones the patch was made for: the load fails.
    auto unmatched = approved;
    unmatched[0].patch.edits[0].before = {5};
    CHECK(!loaded(unmatched, result) &&
          failure == "Patching, nfs3.exe.rpatch: The program at 0x00401001 isn't what the patch was made for");
    unmatched[0].patch.edits[0].address = 0x10;
    CHECK(!loaded(unmatched, result) &&
          failure == "Patching, nfs3.exe.rpatch: The patch changes 0x00000010, outside the program's memory");
    // The program changed since it was agreed to: the same.
    std::string changed = program;
    changed[0x401] = 7;
    writeFile(fixture.game / "nfs3.exe", changed);
    CHECK(!loaded(approved, result));
    CHECK(loaded({}, result) && result == 7);
}

const std::string kScript = R"(-- reluva-script 1
-- level settings
local grip = reluva.option{id = "grip", kind = "number", default = 1, min = 1, max = 3}
function check()
    if reluva.stored("stop") then return "stopped by its data" end
end
function build()
    if reluva.read("only-base") == "fail" then error("asked to fail") end
    reluva.write("GameData/CarModel/Diab/car.viv/carp.txt", "grip " .. grip)
    reluva.write("scripted.txt", reluva.read("asset") .. (reluva.exists("shadowed.txt") and " sees above" or ""))
    reluva.write("shadowed.txt", "script")
    reluva.write("seen.txt", reluva.read("chosen.txt"))
    reluva.write("chosen.txt", "script")
    if reluva.level == "settings" then
        reluva.store("runs", tostring(tonumber(reluva.stored("runs") or "0") + 1))
    end
    print("built at " .. reluva.level)
end
)";

void testScripts(const stdfs::path &tmp) {
    // What a script may never give the game: code, and names Windows can't keep.
    const auto writable = nfs::scriptLimits().writable;
    CHECK(writable("gamedata/carmodel/diab/car.viv/carp.txt") && writable(std::string(200, 'a')));
    for (const std::string &name : std::vector<std::string>{
             "nfs3.exe", "fedata/a.dll", "nfs3.exe.rpatch", "x.lua", std::string(201, 'a'), std::string("a<b"),
             std::string("a?"), std::string("dir./x"), std::string("dir /x"), std::string("x."),
             std::string("a\x01"
                         "b")})
        CHECK(!writable(name));
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    writeFile(fixture.game / "GameData" / "CarModel" / "Diab" / "car.viv",
              vivText({{"carp.txt", "base carp"}, {"car.fce", "base fce"}}));
    writeFile(fixture.mods / "scripted" / "reluva.mod.ini", "[mod]\nschema=1\nname=Scripted\nversion=1\n");
    writeFile(fixture.mods / "scripted" / "reluva.mod.lua", kScript);
    writeFile(fixture.mods / "above" / "reluva.mod.ini", "[mod]\nschema=1\nname=Above\n");
    writeFile(fixture.mods / "above" / "shadowed.txt", "above");
    // The player takes chosen.txt from Beta, under the script's mod: the script's own goes too.
    writeFile(fixture.mods / "beta" / "chosen.txt", "beta");
    writeFile(fixture.mods / "scripted" / "chosen.txt", "scripted");
    std::string scripted;
    std::string above;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "scripted", scripted)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, scripted, true)));
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "above", above)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, above, true)));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "chosen.txt", fixture.beta)));
    const MetaEngine *meta = findEngine("nfs");
    CHECK(meta && meta->contentScriptLimits());
    if (!meta)
        return;
    GameTarget target;
    target.engineId = "nfs";
    target.gameId = "nfs3";
    target.description = "Need for Speed III";
    target.target = fixture.target;
    target.path = fixture.game;

    // A start, its script allowed `level`; the layers it gives, or why it fails.
    const auto started = [&](ContentScriptLevel level, std::vector<ContentFolderLayer> &layers, std::string &failure,
                             stdfs::path *saves = nullptr) {
        ContentStart start;
        CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
        if (start.step() != ContentStart::Step::kCode)
            return false;
        const auto &items = start.code()->items();
        CHECK(items.size() == 1 && start.code()->refused().empty());
        if (items.size() == 1)
            CHECK(items[0].mod == "Scripted" && items[0].name == "reluva.mod.lua" &&
                  items[0].wants == ContentScriptLevel::kSettings && items[0].digest == sha256(kScript));
        start.allowScript(0, level);
        CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
        const auto launched = start.take();
        if (!launched || !launched->content)
            return false;
        if (saves)
            *saves = launched->savePath;
        const Error e = nfs::startContent(*launched, layers);
        failure = e.message;
        // So a failure that wasn't expected says why.
        if (e)
            std::printf("  the start failed: %s\n", failure.c_str());
        return !e;
    };
    std::vector<ContentFolderLayer> layers;
    std::string failure;
    stdfs::path saves;
    CHECK(started(ContentScriptLevel::kSettings, layers, failure, &saves));
    // Without a profile's folder, the script's data would be written beside the tests.
    if (saves.empty())
        return;
    const auto data = contentScriptDataPath(saves, scripted);
    ContentScriptData kept;
    CHECK(succeeded(loadContentScriptData(data, 4096, kept)));
    CHECK((kept.stored == std::map<std::string, std::string>{{"runs", "1"}}));
    // alpha, beta, the script's mod, its files, the mod above, the archive rebuilt.
    CHECK(layers.size() == 6 && layers[3].folder.parent_path() == saves / "cache");
    {
        Guest guest(fixture.game, tmp / "cd", layers, tmp / "saves");
        CHECK(guest.read("C:\\scripted.txt") == "beta");
        CHECK(guest.read("C:\\shadowed.txt") == "above");
        CHECK(guest.read("C:\\chosen.txt") == "beta");
        CHECK(guest.read("C:\\seen.txt") == "beta");
        CHECK((members(guest.read("C:\\GameData\\CarModel\\Diab\\car.viv")) ==
               Members{{"carp.txt", "grip 1"}, {"car.fce", "base fce"}}));
    }

    // The player's settings, and the script's data, are the profile's.
    CHECK(succeeded(saveContentScriptData(data, {{{"grip", "2.5"}}, kept.stored})));
    CHECK(started(ContentScriptLevel::kSettings, layers, failure));
    CHECK(succeeded(loadContentScriptData(data, 4096, kept)) && kept.stored.at("runs") == "2");
    {
        Guest guest(fixture.game, tmp / "cd", layers, tmp / "saves");
        CHECK((members(guest.read("C:\\GameData\\CarModel\\Diab\\car.viv")) ==
               Members{{"carp.txt", "grip 2.5"}, {"car.fce", "base fce"}}));
    }
    // Files only: its defaults, and its data untouched.
    CHECK(started(ContentScriptLevel::kContent, layers, failure));
    CHECK(succeeded(loadContentScriptData(data, 4096, kept)) && kept.stored.at("runs") == "2");
    {
        Guest guest(fixture.game, tmp / "cd", layers, tmp / "saves");
        CHECK((members(guest.read("C:\\GameData\\CarModel\\Diab\\car.viv")) ==
               Members{{"carp.txt", "grip 1"}, {"car.fce", "base fce"}}));
    }
    // Not allowed: as if it had none.
    CHECK(started(ContentScriptLevel::kNone, layers, failure));
    CHECK(layers.size() == 4);
    {
        Guest guest(fixture.game, tmp / "cd", layers, tmp / "saves");
        CHECK(guest.read("C:\\scripted.txt") == "(missing)");
    }

    // Its check() stops the start, and so does its error.
    CHECK(succeeded(saveContentScriptData(data, {{}, {{"stop", "1"}}})));
    CHECK(!started(ContentScriptLevel::kSettings, layers, failure) && failure == "Scripted: stopped by its data");
    CHECK(started(ContentScriptLevel::kContent, layers, failure));
    writeFile(fixture.game / "only-base", "fail");
    CHECK(!started(ContentScriptLevel::kContent, layers, failure) &&
          failure == "Scripted's script: reluva.mod.lua:8: asked to fail");
}

// The CD's files are the release's as the install's are: NFS II SE reads
// its tracks from the CD alone, and its 3dfx program is there.
void testCd(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    const stdfs::path cd = tmp / "cd";
    GameTarget target;
    target.engineId = "nfs";
    target.gameId = "nfs2se";
    target.description = "Need for Speed II SE";
    target.target = fixture.target;
    target.path = fixture.game;
    // As the host is given it, but not the install itself, read already.
    CHECK(nfs::cdFolder(target).empty());
    writeFile(cd / "NFS2SEN.EXE", "program");
    CHECK(nfs::cdFolder(target) == cd);
    target.settings["cdpath"] = fixture.game.string();
    writeFile(fixture.game / "GameData" / "Audio" / "pc" / "own.mus", "music");
    CHECK(nfs::cdFolder(target).empty());
    target.settings["cdpath"] = cd.string();
    CHECK(nfs::cdFolder(target) == cd);

    // A choice of the release's file only the CD has.
    writeFile(cd / "GameData" / "Tracks" / "se" / "TR00.TRK", "cd track");
    writeFile(fixture.mods / "beta" / "gamedata" / "tracks" / "se" / "tr00.trk", "beta track");
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "GameData/Tracks/se/tr00.trk", "")));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    std::vector<ContentFolderLayer> layers;
    std::vector<std::string> unmet;
    CHECK(succeeded(nfs::contentLayers(*session, fixture.game, {}, layers, &unmet)) && unmet.size() == 1);
    unmet.clear();
    CHECK(succeeded(nfs::contentLayers(*session, fixture.game, cd, layers, &unmet)) && unmet.empty());
    {
        Guest guest(fixture.game, cd, layers, tmp / "saves");
        CHECK(guest.read("D:\\GameData\\Tracks\\se\\tr00.trk") == "cd track");
    }

    // An archive only the CD has is rebuilt from the CD's, spelled as it is.
    const stdfs::path speech = stdfs::path("FeData") / "pc" / "audio" / "english";
    writeFile(cd / speech / "Speech.viv", vivText({{"a.asf", "cd a"}, {"b.asf", "cd b"}}));
    writeFile(fixture.mods / "alpha" / "fedata" / "PC" / "audio" / "english" / "speech.viv" / "b.asf", "alpha b");
    std::vector<ContentFolderLayer> generated;
    CHECK(succeeded(nfs::generatedLayers(fixture.game, cd, layers, tmp / "cache", generated)) && generated.size() == 1);
    auto all = layers;
    all.insert(all.end(), generated.begin(), generated.end());
    {
        Guest guest(fixture.game, cd, all, tmp / "saves2");
        CHECK((members(guest.read("D:\\FeData\\pc\\audio\\english\\speech.viv")) ==
               Members{{"a.asf", "cd a"}, {"b.asf", "alpha b"}}));
        CHECK((guest.list("D:\\FeData\\pc\\audio\\english") ==
               std::vector<std::pair<std::string, bool>>{{"Speech.viv", false}}));
    }
    // Without the CD, the members alone.
    CHECK(succeeded(nfs::generatedLayers(fixture.game, {}, layers, tmp / "cache", generated)));
    {
        Guest guest(fixture.game, cd, generated, tmp / "saves3");
        CHECK((members(guest.read("D:\\FeData\\pc\\audio\\english\\speech.viv")) == Members{{"b.asf", "alpha b"}}));
    }

    // A patch to the CD's program, and a script reading the CD, reviewed
    // and run as the start does.
    const std::string program = tinyProgram();
    writeFile(cd / "NFS2SEA.EXE", program);
    writeFile(fixture.game / "nfs2sen.exe", "installed");
    const std::string patch = "reluva-patch 1\nprogram " + sha256(program) + "\n401001 01 02\n";
    writeFile(fixture.mods / "coded" / "reluva.mod.ini", "[mod]\nschema=1\nname=Coded\nversion=1\n");
    writeFile(fixture.mods / "coded" / "nfs2sea.exe.rpatch", patch);
    writeFile(fixture.mods / "coded" / "nfs2sen.exe.rpatch", patch);
    writeFile(fixture.mods / "coded" / "reluva.mod.lua", "-- reluva-script 1\n-- level content\nfunction build()\n"
                                                         "    reluva.write(\"heard.txt\", reluva.read(\"GameData/"
                                                         "Audio/pc/track.mus\"))\nend\n");
    std::string coded;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "coded", coded)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, coded, true)));
    const MetaEngine *meta = findEngine("nfs");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    // The fixture's mods are for its game; cdpath gives the CD all the same.
    target.gameId = "nfs3";
    target.description = "Need for Speed III";
    ContentStart start;
    CHECK(start.begin(fixture.manager, *meta, target, tmp / "games") == ContentStart::Step::kCode);
    if (start.step() != ContentStart::Step::kCode) {
        std::printf("  the start: %s\n", start.error().c_str());
        return;
    }
    const auto &items = start.code()->items();
    std::vector<std::string> named;
    for (const ContentCodeItem &item : items)
        named.push_back(item.name + " " + item.target);
    // The install's program over the CD's of the same name: that patch
    // isn't for it.
    CHECK((named == std::vector<std::string>{"nfs2sea.exe.rpatch nfs2sea.exe", "reluva.mod.lua "}));
    CHECK(start.code()->refused().size() == 1 &&
          start.code()->refused()[0] == "Coded, nfs2sen.exe.rpatch: made for another version of nfs2sen.exe");
    start.allowScript(0, ContentScriptLevel::kContent);
    CHECK(start.runCode(true) == ContentStart::Step::kLaunch);
    const auto launched = start.take();
    if (!launched || !launched->content)
        return;
    CHECK(launched->content->approvedPatches().size() == 1);
    std::vector<ContentFolderLayer> started;
    CHECK(succeeded(nfs::startContent(*launched, started)));
    Guest guest(fixture.game, cd, started, tmp / "saves4");
    CHECK(guest.read("C:\\heard.txt") == "music");
    // The start's choices and rebuilt archives know the CD too.
    CHECK(guest.read("D:\\GameData\\Tracks\\se\\tr00.trk") == "cd track");
    CHECK((members(guest.read("D:\\FeData\\pc\\audio\\english\\speech.viv")) ==
           Members{{"a.asf", "cd a"}, {"b.asf", "alpha b"}}));
}

void testOfficialFiles(const stdfs::path &) {
    const MetaEngine *nfs = findEngine("nfs");
    CHECK(nfs != nullptr);
    if (!nfs)
        return;
    for (const auto &[game, count] : {std::pair{std::string("nfs3"), size_t(971)}, {"nfs2se", 1016}}) {
        const auto files = nfs->officialFiles(game);
        CHECK(files.size() == count);
        std::set<std::string> names;
        for (const FileSignature &file : files) {
            CHECK(file.md5.size() == 32 && file.size > 0);
            names.insert(fs::toLower(file.name));
        }
        CHECK(names.size() == files.size());
        // Detection's signatures among them, whatever their case.
        for (const GameVariant &variant : nfs::detectionTable())
            if (variant.gameId == game)
                for (const FileSignature &known : variant.files)
                    CHECK(std::any_of(files.begin(), files.end(), [&](const FileSignature &f) {
                        return fs::toLower(f.name) == fs::toLower(known.name) && f.md5 == known.md5 &&
                               f.size == known.size;
                    }));
        // The CD's own extras aren't the game's: no installer, no DirectX.
        CHECK(!names.contains("setup/english/setup.exe") && !names.contains("automenu.exe") &&
              !names.contains("autorun.exe") && !names.contains("utility/patchw32.dll"));
        CHECK(std::none_of(names.begin(), names.end(), [](const std::string &n) { return n.starts_with("redist/"); }));
        CHECK(nfs->secretFiles(game).empty());
    }
    // NFS II SE's: both programs, and the CD's alone among them.
    const auto second = nfs->officialFiles("nfs2se");
    for (const char *name : {"nfs2sen.exe", "nfs2sea.exe", "patchw32.dll", "gamedata/tracks/se/tr00.trk",
                             "fedata/pc/audio/english/english.viv"})
        CHECK(std::any_of(second.begin(), second.end(), [&](const FileSignature &f) { return f.name == name; }));
    CHECK(nfs->officialFiles("other").empty());
}

} // namespace

static const reluva::test::Suite kSuite("nfs.unit.content", {
                                                                {"layers", testLayers},
                                                                {"resource choices", testResourceChoices},
                                                                {"generated archives", testGeneratedArchives},
                                                                {"generated at the start", testGeneratedStart},
                                                                {"patches", testPatches},
                                                                {"scripts", testScripts},
                                                                {"reads", testReads},
                                                                {"writes", testWrites},
                                                                {"changes", testChanges},
                                                                {"adapter obligations", testObligations},
                                                                {"content start", testContentStart},
                                                                {"the CD", testCd},
                                                                {"official files", testOfficialFiles},
                                                            });
