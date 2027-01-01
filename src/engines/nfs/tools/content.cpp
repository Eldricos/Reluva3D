// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's nfs content-check: Need for Speed III or II SE under mod
// profiles of a content system of its own, as the launcher starts them, checked with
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
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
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
// find on C: and D:.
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

    // Every file listed under `folder`, by its path below it ('/', as
    // listed) after `below`, with its bytes' SHA-256. A name listed twice, or listed and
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

    // The host file the game reads for a Windows path.
    std::filesystem::path hostPath(const std::string &windowsPath) const {
        return _host->process().hostPath(windowsPath, false);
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

// What the CD's files are called in viewFiles: "cd/" and their path.
constexpr const char *kCd = "cd";

FileDigests viewFiles(const nfs::GameFolders &folders, const std::filesystem::path &saves, int &problems) {
    View view(folders, saves);
    FileDigests out;
    view.files("C:", "", out, problems);
    if (!folders.cd.empty())
        view.files("D:", kCd, out, problems);
    return out;
}

// Whether `file` is within `folder`.
bool within(const std::filesystem::path &file, const std::filesystem::path &folder) {
    const auto relative = file.lexically_relative(folder);
    return !relative.empty() && *relative.begin() != "..";
}

// A player's package given to the check, and the name of the car or track it adds.
struct GivenPackage {
    std::filesystem::path file;
    std::string slot;
};

int cmdContentCheck(int argc, char **argv) {
    std::vector<char *> args;
    std::vector<GivenPackage> given;
    for (int i = 0; i < argc; ++i) {
        if (std::string_view(argv[i]) == "-package" && i + 2 < argc) {
            given.push_back({argv[i + 1], argv[i + 2]});
            i += 2;
        } else {
            args.push_back(argv[i]);
        }
    }
    argc = static_cast<int>(args.size());
    argv = args.data();
    if (argc < 3 || argc > 5) {
        std::fprintf(stderr, "usage: reluva-tool nfs content-check <game folder> [scratch folder] [instructions] "
                             "[-package <file> <name>]...\n");
        return 2;
    }
    const std::filesystem::path scratch =
        argc >= 4 ? std::filesystem::path(argv[3]) : std::filesystem::temp_directory_path() / "reluva-nfs-content";
    const uint64_t told = argc == 5 ? std::strtoull(argv[4], nullptr, 0) : 0;
    // NFS II SE's software program in a folder without NFS III's.
    const bool second = !reluva::fs::findFile(argv[2], "nfs3.exe") && reluva::fs::findFile(argv[2], "nfs2sen.exe");
    const std::string program = second ? "nfs2sen.exe" : "nfs3.exe";
    nfs::GameFolders folders = nfs::findFolders(argv[2], {}, program.c_str());
    const MetaEngine *meta = findEngine("nfs");
    if (!meta || !reluva::fs::findFile(folders.install, program)) {
        std::fprintf(stderr, "No Need for Speed III or II SE in %s\n", argv[2]);
        return 1;
    }
    std::printf("the game: %s\n", second ? "Need for Speed II SE" : "Need for Speed III");
    // NFS II SE's run goes on into a race, where it reads the CD's track.
    const uint64_t instructions = told ? told : second ? 9000000000ull : 3000000000ull;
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
    const std::string texts = second ? "fedata/pc/text/" : "fedata/text/";
    for (const auto &[name, digest] : vanilla)
        if (name.rfind(texts, 0) == 0)
            if (auto path = reluva::fs::findFile(folders.install, name)) {
                std::ifstream in(*path, std::ios::binary);
                testFiles[name] = {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
                copied.insert(name);
            }
    // And a folder named as the first car's archive, with a copy of its
    // first member: the game reads the archive rebuilt, the same as the
    // install's.
    std::string rebuilt;
    // NFS II SE's: its speech's archive and a track, which only its CD has
    // (P7.3a), copied byte for byte, so the game reads them through the
    // mod from D:.
    const std::string track = "gamedata/tracks/se/tr00.trk";
    const auto cdFile = [&](const std::string &name, std::string &out) {
        const auto path = folders.cd.empty() ? std::nullopt : reluva::fs::findFile(folders.cd, name);
        if (!path)
            return false;
        std::ifstream in(*path, std::ios::binary);
        out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return true;
    };
    if (second) {
        const std::string archive = "fedata/pc/audio/english/english.viv";
        std::string bytes;
        nfs::VivArchive viv;
        std::vector<uint8_t> member;
        if (!cdFile(archive, bytes) || !cdFile(track, testFiles[track]))
            return fail(Error::fail("The CD's files beside the install haven't " + archive + " and " + track));
        if (Error err = viv.open(std::vector<uint8_t>(bytes.begin(), bytes.end()), archive);
            err || viv.entries().empty() || (err = viv.read(viv.entries()[0].name, member)))
            return fail(err ? err : Error::fail(archive + " is empty"));
        testFiles[archive + "/" + viv.entries()[0].name] = std::string(member.begin(), member.end());
        rebuilt = archive;
        std::printf("a member of the CD's %s and its %s in the test mod: %s\n", archive.c_str(), track.c_str(),
                    viv.entries()[0].name.c_str());
    } else if (const auto cars = nfs::carFolders(folders.install); !cars.empty()) {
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
    // NFS II SE's: its two programs' time stamps, the 3dfx one on the CD alone.
    struct Stamp {
        std::string program;
        std::filesystem::path file;
        uint32_t address = 0;
        uint8_t after = 0;
    };
    std::vector<Stamp> stamps;
    if (second) {
        for (const auto &[name, root] : {std::pair{std::string("nfs2sen.exe"), folders.install},
                                         std::pair{std::string("nfs2sea.exe"), folders.cd}}) {
            const auto file = root.empty() ? std::nullopt : reluva::fs::findFile(root, name);
            Stamp stamp{name, file ? *file : std::filesystem::path(), 0, 0};
            const std::string made = file ? tool::stampPatch(*file, stamp.address, stamp.after) : std::string();
            std::printf("a patch to %s in the test mod: %s\n", name.c_str(), made.empty() ? "no, none found" : "yes");
            if (made.empty())
                continue;
            testFiles[name + ".rpatch"] = made;
            stamps.push_back(stamp);
        }
    } else {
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
    const size_t patches = second ? stamps.size() : patch.empty() ? 0 : 1;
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
    const std::string title = second ? "Need for Speed II SE" : "Need for Speed III";
    const GameTarget base{
        title + " (content check)", "nfs", second ? "nfs2se" : "nfs3", title, folders.install, {}, {}, {}};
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
    // And in NFS II SE, a track only the CD has, which the profile takes
    // from the release too: the CD's.
    const std::string rivalTrack = second ? "gamedata/tracks/se/tr02.trk" : "";
    if (second) {
        rivalFiles[rivalTrack] = marker;
        std::printf("and the CD's %s, taken from the release\n", rivalTrack.c_str());
    }
    if (Error err = check.open(scratch, base);
        err || (err = check.addMod("test", testFiles, true)) || (err = check.addMod("rival", rivalFiles, true)) ||
        (err = check.choose("readme.txt", "test")) ||
        (err = rivalled.empty() ? Error::success() : check.choose(rivalled, "")) ||
        (err = rivalTrack.empty() ? Error::success() : check.choose(rivalTrack, "")) ||
        (err = check.addMod("unused", {{"readme.txt", marker}}, false)))
        return fail(err);
    // The player's own packages, above the test mod, each its own car or track.
    const ContentLayout layout = nfs::nfs3ContentLayout(folders.install);
    std::vector<std::string> packageNames;
    std::vector<std::string> packageFiles;
    for (const GivenPackage &package : given) {
        const std::string name = "package-" + package.slot;
        if (second)
            return fail(Error::fail("A package is checked with Need for Speed III only"));
        if (Error err = check.addPackageFile(name, package.file, true, layout, package.slot))
            return fail(err);
        packageNames.push_back(name);
        std::printf("a package, %s, as %s:\n", package.file.filename().string().c_str(), package.slot.c_str());
        for (const auto &[file, digest] : tool::digestFiles(check.modFolder(name))) {
            std::printf("  %s\n", file.c_str());
            packageFiles.push_back(lowerAscii(file));
        }
    }
    const FileDigests modsBefore = tool::digestFiles(scratch / "mods");
    for (const bool withMod : {false, true}) {
        GameTarget target;
        ContentFolderStart content;
        if (Error err = check.launch(*meta, withMod, target); err || (err = nfs::startContent(target, content)))
            return fail(err);
        // As the engine's run takes them.
        const std::vector<ContentFolderLayer> &layers = content.layers;
        nfs::GameFolders profile = folders;
        profile.layers = layers;
        profile.patches = content.patches;
        if (profile.patches.size() != (withMod ? patches : 0u)) {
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
        // The mods' files are on both drives; NFS II SE's of the CD on C: too.
        std::vector<std::string> changed{
            "readme.txt",     "reluva-check.txt",  "nfs3.exe.rpatch", "nfs2sen.exe.rpatch", "nfs2sea.exe.rpatch",
            "reluva.mod.lua", "reluva-script.txt", kAddedCar,         "reluva-rival.txt"};
        if (second)
            changed.insert(changed.end(), {track, rebuilt});
        changed.insert(changed.end(), packageFiles.begin(), packageFiles.end());
        for (size_t i = 0, n = changed.size(); i < n; ++i)
            changed.push_back(std::string(kCd) + "/" + changed[i]);
        problems += tool::compareDigests(vanilla, seen, "the game's files with the test mod, against none",
                                         {changed.begin(), changed.end()});
        if (seen.count("readme.txt") == 0 || seen.at("readme.txt") != tool::digestBytes(testFiles["readme.txt"]) ||
            seen.count("reluva-check.txt") == 0) {
            std::printf("  the test mod's files aren't the game's\n");
            ++problems;
        }
        if (seen.count("reluva-rival.txt") == 0) {
            std::printf("  the rival mod's own file isn't the game's\n");
            ++problems;
        }
        // The CD's track as the game finds it on D:, from the test mod, and
        // its archive rebuilt, byte for byte the CD's.
        if (second) {
            View view(profile, target.savePath / "game");
            const bool fromTest = within(view.hostPath("D:\\" + track), check.modFolder("test"));
            std::printf("D:'s %s: %s\n", track.c_str(), fromTest ? "the test mod's" : "not the test mod's");
            problems += fromTest ? 0 : 1;
            // Its members': the CD's is laid out with gaps a rebuilt one hasn't.
            const auto members = [](const std::filesystem::path &file) {
                nfs::VivArchive viv;
                std::vector<std::pair<std::string, std::vector<uint8_t>>> out;
                if (file.empty() || viv.open(file))
                    return out;
                for (const auto &entry : viv.entries()) {
                    std::vector<uint8_t> bytes;
                    if (viv.read(entry.name, bytes))
                        return decltype(out)();
                    out.emplace_back(entry.name, std::move(bytes));
                }
                return out;
            };
            const auto file = view.hostPath("D:\\" + rebuilt);
            const auto cdArchive = reluva::fs::findFile(folders.cd, rebuilt);
            const auto played = members(file);
            const bool same = cdArchive && !played.empty() && played == members(*cdArchive);
            std::printf("D:'s %s: %s\n", rebuilt.c_str(),
                        !within(file, target.savePath / "cache") ? "not rebuilt"
                        : same                                   ? "rebuilt, with the CD's members"
                                                                 : "rebuilt, not with the CD's members");
            problems += within(file, target.savePath / "cache") && same ? 0 : 1;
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
        options.program = program;
        options.commandLine = second ? program : program + " -nomovie";
        if (second) {
            options.driveLabel = "NFS2SE";
            options.diskBytesPerMs = 2000;
            // As its game test's run: on that clock, Enter skips the movie,
            // four Downs and Enter start a race at Proving Grounds.
            options.instructionsPerMs = 300000;
        }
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
        std::map<std::string, std::set<std::string>> fromPackage;
        host.process().fileOpened = [&](const std::string &path, bool found) {
            if (!found)
                return;
            ++opened;
            const auto file = host.process().hostPath(path, false);
            if (within(file, check.modFolder("test")))
                fromMod.insert(lowerAscii(file.lexically_relative(check.modFolder("test")).generic_string()));
            for (const std::string &name : packageNames)
                if (within(file, check.modFolder(name)))
                    fromPackage[name].insert(
                        lowerAscii(file.lexically_relative(check.modFolder(name)).generic_string()));
            // <cache>/<key>/<name>
            const auto cached = file.lexically_relative(target.savePath / "cache");
            if (!cached.empty() && *cached.begin() != ".." && std::distance(cached.begin(), cached.end()) > 1)
                fromCache.insert(
                    lowerAscii(std::filesystem::path(cached).lexically_relative(*cached.begin()).generic_string()));
        };
        if (second)
            for (const auto &[ms, key] : std::vector<std::pair<uint64_t, std::string>>{{6000, "enter"},
                                                                                       {14000, "down"},
                                                                                       {14500, "down"},
                                                                                       {15000, "down"},
                                                                                       {15500, "down"},
                                                                                       {17000, "enter"}})
                if (!host.queueKey(key, true, ms) || !host.queueKey(key, false, ms + 100))
                    return fail(Error::fail("Unknown key " + key));
        uint32_t exitCode = 0;
        Error err = host.load();
        if (!err && !patch.empty()) {
            const bool patched = host.cpu().read8(kPatched) == 0x35;
            std::printf("the program as loaded: %s\n", patched ? "patched by the test mod" : "not patched");
            problems += patched ? 0 : 1;
        }
        // Each of NFS II SE's programs, loaded as it is played.
        for (const Stamp &stamp : stamps) {
            nfs::GameHost::Options loading = options;
            loading.program = stamp.program;
            loading.programFile = stamp.file;
            nfs::GameHost loaded(profile, loading);
            loaded.log = [](const std::string &) {};
            const Error e = loaded.load();
            const bool patched = !e && loaded.cpu().read8(stamp.address) == stamp.after;
            std::printf("%s as loaded: %s\n", stamp.program.c_str(),
                        e         ? e.message.c_str()
                        : patched ? "patched by the test mod"
                                  : "not patched");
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
        if (!second && !rebuilt.empty() && fromMod.count(kAddedCar) == 0) {
            std::printf("  the car the mod adds wasn't read\n");
            ++problems;
        }
        for (size_t i = 0; i < packageNames.size(); ++i) {
            for (const std::string &name : fromPackage[packageNames[i]])
                std::printf("  from %s: %s\n", given[i].file.filename().string().c_str(), name.c_str());
            const std::string car = "gamedata/carmodel/" + lowerAscii(given[i].slot) + "/car.viv";
            if (fromPackage[packageNames[i]].count(car) == 0) {
                std::printf("  %s's car wasn't read\n", given[i].file.filename().string().c_str());
                ++problems;
            }
        }
        if (second && fromMod.count(track) == 0) {
            std::printf("  the CD's track wasn't read from the mod\n");
            ++problems;
        }
        for (const auto &[name, digest] : tool::digestFiles(scratch / "saves")) {
            if (!within(scratch / "saves" / name, target.savePath)) {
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
    const bool second = !reluva::fs::findFile(release, "nfs3.exe") && reluva::fs::findFile(release, "nfs2sen.exe");
    if (!meta || !reluva::fs::findFile(release, second ? "nfs2sen.exe" : "nfs3.exe")) {
        std::fprintf(stderr, "No Need for Speed III or II SE in %s\n", argv[2]);
        return 1;
    }
    const std::string title = second ? "Need for Speed II SE" : "Need for Speed III";
    const GameTarget base{title + " (capture check)", "nfs", second ? "nfs2se" : "nfs3", title, release, {}, {}, {}};
    return tool::captureCheck(*meta, base, argv[3], scratch);
}

const tool::Commands
    kCommands("nfs", {
                         {"content-check", "<game folder> [scratch folder] [instructions] [-package <file> <name>]...",
                          "Need for Speed III or II SE under mod profiles of a scratch content "
                          "system, started as the launcher starts them: the files its own Windows "
                          "functions find on C: and D: with an empty profile and a test mod (with "
                          "an archive rebuilt, NFS III's car added or NFS II SE's CD's track, a "
                          "patch to each program and a script) against none, its "
                          "program run with the mod (3,000,000,000 instructions unless told, NFS II SE's into a race "
                          "with 9,000,000,000), and "
                          "the install, CD and mods unchanged after; each -package a player's car package, "
                          "laid out as the car <name>, whose car.viv the run must read",
                          cmdContentCheck},
                         {"capture-check", "<release folder> <changed copy> [scratch folder]",
                          "a copy of Need for Speed III or II SE changed outside Reluva against a "
                          "release: "
                          "what is the same, what is kept as a mod, the official files still "
                          "missing and the programs left out; the mod kept, and both folders "
                          "unchanged after",
                          cmdCaptureCheck},
                     });

} // namespace
