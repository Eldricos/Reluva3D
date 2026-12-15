// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's nfs content-check: Need for Speed III under mod profiles of
// a content system of its own, as the launcher starts them, checked with
// the real game against the content system's adapter obligations
// (docs/common/content-system.md): its files as the game's own Windows
// functions find them, and a run of its program.

#include "common/fs.h"
#include "common/sha256.h"
#include "devtools/content_check.h"
#include "devtools/tool.h"
#include "engines/nfs/folders.h"
#include "engines/nfs/formats/viv.h"
#include "engines/nfs/host/game_host.h"
#include "engines/nfs/tools/helpers.h"
#include "engines/registry.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::nfs::tools;
using reluva::tool::ContentCheck;
using reluva::tool::FileDigests;

constexpr uint32_t kInvalid = 0xffffffffu;
constexpr uint32_t kChunk = 1u << 20;
constexpr const char *kAddedCar = "gamedata/carmodel/rluv/car.viv";

// The game's Windows, without running the game: what its own functions
// find on C:.
class View {
public:
    View(const nfs::GameFolders &folders, const std::filesystem::path &saves) {
        nfs::GameHost::Options options;
        options.saveFolder = saves;
        _host = std::make_unique<nfs::GameHost>(folders, options);
        _host->log = [](const std::string &) {};
        _buffer = _host->process().memory().alloc(kChunk);
        _data = _host->process().memory().alloc(320);
        _done = _host->process().memory().alloc(4);
        _text = _host->process().memory().alloc(1024);
    }

    // Every file listed under `folder`, by its path below C: ('/', as
    // listed), with its bytes' SHA-256. A name listed twice, or listed and
    // not read, is counted in `problems`.
    void files(const std::string &folder, const std::string &below, FileDigests &out, int &problems) {
        std::vector<std::pair<std::string, bool>> entries;
        const uint32_t find = call("FindFirstFileA", {text(folder + "\\*.*"), _data});
        if (find != kInvalid) {
            do
                entries.emplace_back(_host->cpu().string(_data + 44), (_host->cpu().read32(_data) & 0x10) != 0);
            while (call("FindNextFileA", {find, _data}) == 1);
            call("FindClose", {find});
        }
        for (const auto &[name, isFolder] : entries) {
            if (name == "." || name == "..")
                continue;
            const std::string path = below.empty() ? name : below + "/" + name;
            if (isFolder) {
                files(folder + "\\" + name, path, out, problems);
                continue;
            }
            std::string digest;
            if (!read(folder + "\\" + name, digest)) {
                std::printf("  listed, not read: %s\n", path.c_str());
                ++problems;
            } else if (!out.emplace(lowerAscii(path), digest).second) {
                std::printf("  listed twice: %s\n", path.c_str());
                ++problems;
            }
        }
    }

private:
    std::unique_ptr<nfs::GameHost> _host;
    uint32_t _buffer = 0;
    uint32_t _data = 0;
    uint32_t _done = 0;
    uint32_t _text = 0;

    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        if (_host->cpu().call(_host->process().provided("KERNEL32.dll", name), args, result))
            return kInvalid;
        return result;
    }
    // A name for a call, in the one place every call's is.
    uint32_t text(const std::string &s) {
        _host->cpu().writeString(_text, s, 1024);
        return _text;
    }
    bool read(const std::string &name, std::string &digest) {
        const uint32_t handle = call("CreateFileA", {text(name), 0x80000000u, 1, 0, 3, 0, 0});
        if (handle == kInvalid)
            return false;
        Sha256 hash;
        for (;;) {
            if (call("ReadFile", {handle, _buffer, kChunk, _done, 0}) != 1)
                break;
            const uint32_t got = _host->cpu().read32(_done);
            if (!got)
                break;
            hash.update(_host->cpu().memory().data() + _buffer, got);
        }
        call("CloseHandle", {handle});
        digest = hash.hexDigest();
        return true;
    }
};

// `car`'s archive as another car's: the serial number in each language's
// front-end file (fedata.<language>, a 32-bit number at 0x18), which the
// game compares to tell its cars apart (0x439d20), made 99, which none of
// its own has.
Error addedCar(const nfs::VivArchive &car, std::string &out) {
    std::vector<std::vector<uint8_t>> bytes;
    for (const auto &entry : car.entries()) {
        std::vector<uint8_t> member;
        if (Error err = car.read(entry.name, member))
            return err;
        const std::string name = lowerAscii(entry.name);
        if (name.starts_with("fedata.") && name != "fedata.fsh") {
            if (member.size() < 0x1c)
                return Error::fail(entry.name + " is too short to have a serial number");
            member[0x18] = 99;
            std::fill_n(member.begin() + 0x19, 3, 0);
        }
        bytes.push_back(std::move(member));
    }
    std::vector<nfs::VivFile> files;
    for (size_t i = 0; i < bytes.size(); ++i)
        files.push_back({car.entries()[i].name, bytes[i]});
    std::vector<uint8_t> archive;
    if (Error err = nfs::writeViv(files, archive))
        return err;
    out.assign(archive.begin(), archive.end());
    return Error::success();
}

FileDigests viewFiles(const nfs::GameFolders &folders, const std::filesystem::path &saves, int &problems) {
    View view(folders, saves);
    FileDigests out;
    view.files("C:", "", out, problems);
    return out;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc < 3 || argc > 5) {
        std::fprintf(stderr, "usage: reluva-tool nfs content-check <game folder> [scratch folder] [instructions]\n");
        return 2;
    }
    const std::filesystem::path scratch =
        argc >= 4 ? std::filesystem::path(argv[3]) : std::filesystem::temp_directory_path() / "reluva-nfs-content";
    const uint64_t instructions = argc == 5 ? std::strtoull(argv[4], nullptr, 0) : 3000000000ull;
    nfs::GameFolders folders = nfs::findFolders(argv[2], {}, "nfs3.exe");
    const MetaEngine *meta = findEngine("nfs");
    if (!meta || !std::filesystem::exists(folders.install / "nfs3.exe")) {
        std::fprintf(stderr, "No Need for Speed III in %s\n", argv[2]);
        return 1;
    }
    // Not the CD's path: its folder may have any name, and records compare this.
    std::printf("the CD's files: %s\n", folders.cd.empty() ? "none beside the install" : "beside the install");
    const FileDigests installBefore = tool::digestFiles(folders.install);
    const FileDigests cdBefore = folders.cd.empty() ? FileDigests() : tool::digestFiles(folders.cd);
    int problems = 0;

    const FileDigests vanilla = viewFiles(folders, scratch / "vanilla", problems);
    std::printf("the game's files without a profile: %zu\n", vanilla.size());
    // The test mod changes the readme (which the game doesn't read), adds a
    // file, and has a copy, byte for byte, of each of the game's front-end
    // text files, so a run reads them from the mod; the unused mod's marker
    // must reach nothing.
    std::map<std::string, std::string> testFiles{{"readme.txt", "changed by the test mod\r\n"},
                                                 {"reluva-check.txt", "added by the test mod\r\n"}};
    std::set<std::string> copied;
    for (const auto &[name, digest] : vanilla)
        if (name.rfind("fedata/text/", 0) == 0)
            if (auto path = reluva::fs::findFile(folders.install, name)) {
                std::ifstream in(*path, std::ios::binary);
                testFiles[name] = {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
                copied.insert(name);
            }
    // And a folder named as the first car's archive, with a copy of its
    // first member: the game reads the archive rebuilt, the same as the
    // install's.
    std::string rebuilt;
    if (const auto cars = nfs::carFolders(folders.install); !cars.empty()) {
        nfs::VivArchive viv;
        std::vector<uint8_t> member;
        const std::string archive = "gamedata/carmodel/" + lowerAscii(cars[0]) + "/car.viv";
        if (Error err = viv.open(*reluva::fs::findFile(folders.install, archive));
            err || viv.entries().empty() || (err = viv.read(viv.entries()[0].name, member)))
            return fail(err ? err : Error::fail(archive + " is empty"));
        testFiles[archive + "/" + viv.entries()[0].name] = std::string(member.begin(), member.end());
        rebuilt = archive;
        std::printf("a member of %s in the test mod: %s\n", archive.c_str(), viv.entries()[0].name.c_str());
        // And a car of its own (P6.9d's layout lets a mod add one): a copy of
        // that one under another serial number, as two cars with one stop
        // the game ("Duplicate cars found in carmodel folder!").
        if (Error err = addedCar(viv, testFiles[kAddedCar]))
            return fail(err);
    }
    // And a patch to the program (P6.7): the first of the network dialog's
    // stores GameHost::choosePositionalUpdates changes, where the program
    // has it as Classics' does.
    constexpr uint32_t kPatched = 0x43f43f;
    std::string patch;
    {
        nfs::GameHost probe(folders, {});
        probe.log = [](const std::string &) {};
        if (!probe.load() && probe.cpu().read8(kPatched) == 0x15) {
            std::ifstream in(folders.install / "nfs3.exe", std::ios::binary);
            const std::string program{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
            patch = "reluva-patch 1\nprogram " + tool::digestBytes(program) + "\n43f43f 15 35\n";
            testFiles["nfs3.exe.rpatch"] = patch;
        }
        std::printf("a patch to nfs3.exe in the test mod: %s\n", patch.empty() ? "no, not the expected code" : "yes");
    }
    // And a script (P6.8), with its settings level: it adds a file made
    // from the mod's readme, and writes the first front-end text file
    // again, the same, so the game reads that from the script's files.
    // Code runs only from a mod with a version.
    testFiles["reluva.mod.ini"] = "[mod]\nschema=1\nname=Test\nversion=1\n";
    const std::string rewritten = copied.empty() ? std::string() : *copied.begin();
    testFiles["reluva.mod.lua"] =
        "-- reluva-script 1\n-- level settings\n"
        "local ending = reluva.option{id = 'ending', kind = 'choice', default = 'crlf', choices = {'crlf', 'lf'}}\n"
        "function build()\n"
        "    local readme = reluva.read('readme.txt')\n"
        "    reluva.write('reluva-script.txt', 'written by the test mod\\'s script from ' .. #readme ..\n"
        "        ' bytes of readme.txt' .. (ending == 'crlf' and '\\r\\n' or '\\n'))\n"
        "    local again = '" +
        rewritten +
        "'\n"
        "    if again ~= '' then reluva.write(again, reluva.read(again)) end\n"
        "    reluva.store('runs', tostring(tonumber(reluva.stored('runs') or '0') + 1))\n"
        "end\n";
    const std::string marker = "RELUVA-UNUSED-MOD-MARKER";
    ContentCheck check;
    check.runCode = true;
    const GameTarget base{
        "Need for Speed III (content check)", "nfs", "nfs3", "Need for Speed III", folders.install, {}, {}, {}};
    // A rival mod, enabled after it so above it, changes the readme and the
    // last front-end text file; the profile takes the readme from the test
    // mod and that text file from the game's own release (P6.1), so the
    // game sees neither of the rival's, though it sees a file of its own.
    const std::string rivalled = copied.empty() ? std::string() : *copied.rbegin();
    std::map<std::string, std::string> rivalFiles{{"readme.txt", marker}, {"reluva-rival.txt", "the rival's own\r\n"}};
    if (!rivalled.empty())
        rivalFiles[rivalled] = marker;
    std::printf("a rival mod above it changes readme.txt and %s\n",
                rivalled.empty() ? "nothing else" : rivalled.c_str());
    if (Error err = check.open(scratch, base);
        err || (err = check.addMod("test", testFiles, true)) || (err = check.addMod("rival", rivalFiles, true)) ||
        (err = check.choose("readme.txt", "test")) ||
        (err = rivalled.empty() ? Error::success() : check.choose(rivalled, "")) ||
        (err = check.addMod("unused", {{"readme.txt", marker}}, false)))
        return fail(err);
    const FileDigests modsBefore = tool::digestFiles(scratch / "mods");
    for (const bool withMod : {false, true}) {
        GameTarget target;
        std::vector<ContentFolderLayer> layers;
        if (Error err = check.launch(*meta, withMod, target); err || (err = nfs::startContent(target, layers)))
            return fail(err);
        nfs::GameFolders profile = folders;
        profile.layers = layers;
        profile.patches = target.content->approvedPatches();
        if (profile.patches.size() != (withMod && !patch.empty() ? 1u : 0u)) {
            std::printf("  %zu patch(es) agreed to\n", profile.patches.size());
            ++problems;
        }
        const auto cached = std::count_if(layers.begin(), layers.end(), [&](const auto &layer) {
            return layer.folder.parent_path() == target.savePath / "cache";
        });
        // The archive rebuilt, and the script's files.
        if (withMod && cached != (rebuilt.empty() ? 1 : 2)) {
            std::printf("  %zd folder(s) of the cache read, not the rebuilt archive's and the script's\n", cached);
            ++problems;
        }
        if (target.content->approvedScripts().size() != (withMod ? 1u : 0u)) {
            std::printf("  %zu script(s) agreed to\n", target.content->approvedScripts().size());
            ++problems;
        }
        const FileDigests seen = viewFiles(profile, target.savePath / "game", problems);
        if (!withMod) {
            problems += tool::compareDigests(vanilla, seen, "the game's files with an empty profile, against none");
            continue;
        }
        problems += tool::compareDigests(vanilla, seen, "the game's files with the test mod, against none",
                                         {"readme.txt", "reluva-check.txt", "nfs3.exe.rpatch", "reluva.mod.lua",
                                          "reluva-script.txt", kAddedCar, "reluva-rival.txt"});
        if (seen.count("readme.txt") == 0 || seen.at("readme.txt") != tool::digestBytes(testFiles["readme.txt"]) ||
            seen.count("reluva-check.txt") == 0) {
            std::printf("  the test mod's files aren't the game's\n");
            ++problems;
        }
        if (seen.count("reluva-rival.txt") == 0) {
            std::printf("  the rival mod's own file isn't the game's\n");
            ++problems;
        }
        const std::string scriptFile = "written by the test mod's script from " +
                                       std::to_string(testFiles["readme.txt"].size()) + " bytes of readme.txt\r\n";
        if (seen.count("reluva-script.txt") == 0 || seen.at("reluva-script.txt") != tool::digestBytes(scriptFile)) {
            std::printf("  the test mod's script's file isn't the game's\n");
            ++problems;
        }

        // The program itself under the profile, for a while: which of the
        // files it opened came from the mod. It runs only with its CD.
        if (folders.cd.empty()) {
            std::printf("the game run with the test mod: not run, no copy of the CD beside the install\n");
            continue;
        }
        nfs::GameHost::Options options;
        options.saveFolder = target.savePath / "game";
        options.instructionLimit = instructions;
        // On the game's test's clock, so a run is the same each time.
        options.instructionsPerMs = 50000;
        options.commandLine = "nfs3.exe -nomovie";
        nfs::GameHost host(profile, options);
        // What the game tells the player, its stops among it.
        std::vector<std::string> boxes;
        host.log = [&](const std::string &line) {
            if (line.find("message box") != std::string::npos)
                boxes.push_back(line.substr(0, line.find_last_not_of("\r\n") + 1));
        };
        int opened = 0;
        std::set<std::string> fromMod;
        std::set<std::string> fromCache;
        host.process().fileOpened = [&](const std::string &path, bool found) {
            if (!found)
                return;
            ++opened;
            const auto file = host.process().hostPath(path, false);
            const auto within = file.lexically_relative(check.modFolder("test"));
            if (!within.empty() && *within.begin() != "..")
                fromMod.insert(lowerAscii(within.generic_string()));
            // <cache>/<key>/<name>
            const auto cached = file.lexically_relative(target.savePath / "cache");
            if (!cached.empty() && *cached.begin() != ".." && std::distance(cached.begin(), cached.end()) > 1)
                fromCache.insert(
                    lowerAscii(std::filesystem::path(cached).lexically_relative(*cached.begin()).generic_string()));
        };
        uint32_t exitCode = 0;
        Error err = host.load();
        if (!err && !patch.empty()) {
            const bool patched = host.cpu().read8(kPatched) == 0x35;
            std::printf("the program as loaded: %s\n", patched ? "patched by the test mod" : "not patched");
            problems += patched ? 0 : 1;
        }
        if (!err)
            err = host.run(exitCode);
        std::printf("the game run with the test mod: %s, %d files opened, %zu of them the mod's\n",
                    err ? err.message.c_str() : "ok", opened, fromMod.size());
        for (const std::string &box : boxes)
            std::printf(" %s\n", box.c_str());
        // The menus wait for the player: a program that ends by itself has stopped.
        if (!err) {
            std::printf("  the game stopped with the test mod\n");
            ++problems;
        }
        for (const std::string &name : fromMod)
            std::printf("  from the mod: %s\n", name.c_str());
        for (const std::string &name : fromCache)
            std::printf("  from the cache: %s\n", name.c_str());
        if (fromMod.empty() && !copied.empty()) {
            std::printf("  none of the mod's files was read\n");
            ++problems;
        }
        if (!rebuilt.empty() && fromMod.count(kAddedCar) == 0) {
            std::printf("  the car the mod adds wasn't read\n");
            ++problems;
        }
        for (const auto &[name, digest] : tool::digestFiles(scratch / "saves")) {
            const auto within = (scratch / "saves" / name).lexically_relative(target.savePath);
            if (within.empty() || *within.begin() == "..") {
                std::printf("  written outside the profile's folder: %s\n", name.c_str());
                ++problems;
            }
        }
    }
    // Safe mode, the modded profile selected: what the game's Windows finds
    // without a profile, the game's own save folder, no mod's code, and the
    // profile left as it was (P6.2).
    {
        if (Error err = check.select(true))
            return fail(err);
        const FileDigests dataBefore = tool::digestFiles(check.dataFolder());
        GameTarget target;
        if (Error err = check.launchSafe(*meta, target))
            return fail(err);
        problems += tool::compareDigests(vanilla, viewFiles(folders, target.savePath / "game", problems),
                                         "the game's files in safe mode, against none");
        if (target.savePath != sharedSavePath(target)) {
            std::printf("  safe mode isn't the game without a profile\n");
            ++problems;
        }
        problems += tool::compareDigests(dataBefore, tool::digestFiles(check.dataFolder()),
                                         "the content system after safe mode");
    }
    problems += tool::compareDigests(modsBefore, tool::digestFiles(scratch / "mods"), "the mods after");
    problems += tool::compareDigests(installBefore, tool::digestFiles(folders.install), "the install after");
    if (!folders.cd.empty())
        problems += tool::compareDigests(cdBefore, tool::digestFiles(folders.cd), "the CD after");
    std::printf("content check: %d problem(s)\n", problems);
    return problems ? 1 : 0;
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool nfs capture-check <release folder> <changed copy> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path release = argv[2];
    const std::filesystem::path scratch =
        argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::temp_directory_path() / "reluva-nfs-capture";
    const MetaEngine *meta = findEngine("nfs");
    if (!meta || !std::filesystem::exists(release / "nfs3.exe")) {
        std::fprintf(stderr, "No Need for Speed III in %s\n", argv[2]);
        return 1;
    }
    const GameTarget base{
        "Need for Speed III (capture check)", "nfs", "nfs3", "Need for Speed III", release, {}, {}, {}};
    return tool::captureCheck(*meta, base, argv[3], scratch);
}

const tool::Commands kCommands("nfs", {
                                          {"content-check", "<game folder> [scratch folder] [instructions]",
                                           "Need for Speed III under mod profiles of a scratch content system, "
                                           "started as the launcher starts them: the files its own Windows "
                                           "functions find with an empty profile and a test mod (with a car's "
                                           "archive rebuilt, a car added, a patch to the program and a script) "
                                           "against none, its "
                                           "program run with the mod (3,000,000,000 instructions unless told), and "
                                           "the install, CD and mods unchanged after",
                                           cmdContentCheck},
                                          {"capture-check", "<release folder> <changed copy> [scratch folder]",
                                           "a copy of Need for Speed III changed outside Reluva against a release: "
                                           "what is the same, what is kept as a mod, the official files still "
                                           "missing and the programs left out; the mod kept, and both folders "
                                           "unchanged after",
                                           cmdCaptureCheck},
                                      });

} // namespace
