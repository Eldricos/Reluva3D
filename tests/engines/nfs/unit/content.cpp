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

    Guest(const stdfs::path &install, const stdfs::path &cd, std::vector<stdfs::path> layers,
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

std::vector<stdfs::path> sessionLayers(const ContentSession &session) {
    std::vector<stdfs::path> layers;
    CHECK(succeeded(nfs::contentLayers(session, layers)));
    return layers;
}

void testLayers(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    const auto layers = sessionLayers(*session);
    CHECK(layers.size() == 2 && stdfs::equivalent(layers[0], fixture.mods / "alpha") &&
          stdfs::equivalent(layers[1], fixture.mods / "beta"));
    // A native mod is none of the game's; one in a session fails.
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    CHECK(!fixture.start({true, false}));
    if (const auto native = fixture.start({true, true})) {
        std::vector<stdfs::path> out{tmp};
        CHECK(nfs::contentLayers(*native, out) && out.size() == 1);
    }
}

void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture, tmp);
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    Guest guest(fixture.game, tmp / "cd", sessionLayers(*session), tmp / "saves");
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
    Guest guest(fixture.game, tmp / "cd", sessionLayers(*session), tmp / "saves");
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
        Guest none(fixture.game, tmp / "cd", sessionLayers(*session), tmp / "empty");
        CHECK(none.files(problems) == plain);
    } else {
        fail("no session for an empty profile");
    }

    CHECK(succeeded(fixture.manager.select(fixture.profile)));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    Guest guest(fixture.game, tmp / "cd", sessionLayers(*session), tmp / "saves");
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
    nfs::startSettingsFrom(launched->savePath, launched->gameSavePath);
    CHECK(fileText(launched->savePath / settings) == "game settings");
    writeFile(launched->savePath / settings, "profile settings");
    nfs::startSettingsFrom(launched->savePath, launched->gameSavePath);
    CHECK(fileText(launched->savePath / settings) == "profile settings");
    nfs::startSettingsFrom({}, launched->gameSavePath);
    nfs::startSettingsFrom(tmp / "fresh", {});
    CHECK(!stdfs::exists(tmp / "fresh") && !stdfs::exists(settings));
}

} // namespace

static const reluva::test::Suite kSuite("nfs.unit.content", {
                                                                {"layers", testLayers},
                                                                {"reads", testReads},
                                                                {"writes", testWrites},
                                                                {"adapter obligations", testObligations},
                                                                {"content start", testContentStart},
                                                            });
