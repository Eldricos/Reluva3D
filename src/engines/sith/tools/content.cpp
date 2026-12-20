// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's sith content-check and capture-check: Jedi Knight or
// Mysteries of the Sith under mod profiles of a content system of its
// own, as the launcher starts them, checked with the real game against
// the content system's adapter obligations
// (docs/common/content-system.md): its files as the game's own Windows
// functions find them on C:, and a run of its program.

#include "common/events.h"
#include "common/fs.h"
#include "common/sha256.h"
#include "devtools/content_check.h"
#include "devtools/tool.h"
#include "emulation/x86/win32.h"
#include "engines/registry.h"
#include "engines/sith/content.h"
#include "engines/sith/folders.h"
#include "engines/sith/game_files.h"
#include "engines/sith/games.h"
#include "engines/sith/host/game_process.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using reluva::tool::ContentCheck;
using reluva::tool::FileDigests;

constexpr uint32_t kInvalid = 0xffffffffu;
constexpr uint32_t kChunk = 1u << 20;

int fail(const Error &err) {
    std::fprintf(stderr, "%s\n", err.message.c_str());
    return 1;
}

bool within(const std::filesystem::path &file, const std::filesystem::path &folder) {
    const auto rest = file.lexically_relative(folder);
    return !file.empty() && !rest.empty() && *rest.begin() != "..";
}

// The game's Windows, without running the game: what its own functions
// find on C:.
class View {
public:
    View(const sith::GameFolders &folders, const std::filesystem::path &saves) {
        _game = std::make_unique<sith::GameProcess>(folders, saves);
        _buffer = _game->process().memory().alloc(kChunk);
        _data = _game->process().memory().alloc(320);
        _done = _game->process().memory().alloc(4);
        _text = _game->process().memory().alloc(1024);
    }

    // Every file listed under `folder`, by its path below it ('/', lower
    // case) after `below`, with its bytes' SHA-256. A name listed twice,
    // or listed and not read, is counted in `problems`.
    void files(const std::string &folder, const std::string &below, FileDigests &out, int &problems) {
        std::vector<std::pair<std::string, bool>> entries;
        const uint32_t find = call("FindFirstFileA", {text(folder + "\\*.*"), _data});
        if (find != kInvalid) {
            do
                entries.emplace_back(_game->cpu().string(_data + 44), (_game->cpu().read32(_data) & 0x10) != 0);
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
            } else if (!out.emplace(fs::toLower(path), digest).second) {
                std::printf("  listed twice: %s\n", path.c_str());
                ++problems;
            }
        }
    }

private:
    std::unique_ptr<sith::GameProcess> _game;
    uint32_t _buffer = 0;
    uint32_t _data = 0;
    uint32_t _done = 0;
    uint32_t _text = 0;

    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        if (_game->cpu().call(_game->process().provided("KERNEL32.dll", name), args, result))
            return kInvalid;
        return result;
    }
    // A name for a call, in the one place every call's is.
    uint32_t text(const std::string &s) {
        _game->cpu().writeString(_text, s, 1024);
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
            const uint32_t got = _game->cpu().read32(_done);
            if (!got)
                break;
            hash.update(_game->cpu().memory().data() + _buffer, got);
        }
        call("CloseHandle", {handle});
        digest = hash.hexDigest();
        return true;
    }
};

FileDigests viewFiles(const sith::GameFolders &folders, const std::filesystem::path &saves, int &problems) {
    View view(folders, saves);
    FileDigests out;
    view.files("C:", "", out, problems);
    return out;
}

// What a run of the program did: the files it opened, where they came
// from, and what it told the player.
struct Run {
    Error error;
    bool stopped = false; // still running when stopped, as the menus wait for the player
    int opened = 0;
    // The names (lower case, '/') it read from the test mod's folder and
    // the rival's; and those it looked for loose at C:'s top and didn't
    // find, which it then found in its archives, in the order it asked.
    std::set<std::string> fromMod;
    std::set<std::string> fromRival;
    std::vector<std::string> notLoose;
    std::vector<std::string> boxes;
};

// The program from a new state for `seconds` of this machine's time,
// Esc pressed at 4 s to end the opening, as the game-files test's start
// step runs it: it waits at New Player after reading its strings, fonts
// and menus' pictures.
Run runGame(const sith::GameFolders &folders, const std::filesystem::path &saves, double seconds,
            const std::filesystem::path &mod, const std::filesystem::path &rival) {
    Run out;
    sith::GameProcess game(folders, saves);
    x86::Win32Process &process = game.process();
    std::mutex mutex;
    process.output = [](const std::string &) {};
    process.messageBox = [&](const std::string &caption, const std::string &text) {
        const std::lock_guard lock(mutex);
        out.boxes.push_back(caption + ": " + text);
    };
    process.fileOpened = [&](const std::string &path, bool found) {
        const std::lock_guard lock(mutex);
        std::string name = fs::toLower(path);
        std::replace(name.begin(), name.end(), '\\', '/');
        if (!found) {
            if (name.starts_with("c:/") && !name.starts_with("c:/resource/") &&
                std::find(out.notLoose.begin(), out.notLoose.end(), name.substr(3)) == out.notLoose.end())
                out.notLoose.push_back(name.substr(3));
            return;
        }
        ++out.opened;
        const auto file = process.hostPath(path, false);
        if (within(file, mod))
            out.fromMod.insert(fs::toLower(file.lexically_relative(mod).generic_string()));
        if (within(file, rival))
            out.fromRival.insert(fs::toLower(file.lexically_relative(rival).generic_string()));
    };
    if ((out.error = game.load()))
        return out;
    uint32_t virtualKey = 0;
    uint32_t scanCode = 0;
    x86::windowsKey(key::kEscape, virtualKey, scanCode);
    const auto start = std::chrono::steady_clock::now();
    int pressed = 0; // 1 down, 2 up
    auto tick = [&](x86::Cpu &cpu) {
        const std::lock_guard lock(mutex);
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (pressed == 0 && now >= 4)
            process.key(virtualKey, scanCode, true), pressed = 1;
        else if (pressed == 1 && now >= 4.1)
            process.key(virtualKey, scanCode, false), pressed = 2;
        if (now > seconds) {
            out.stopped = true;
            cpu.requestStop();
            process.requestExit();
        }
    };
    process.onSlice = tick;
    process.idleTick = [&] {
        tick(game.cpu());
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    };
    uint32_t exitCode = 0;
    out.error = game.run(exitCode);
    return out;
}

// A file's bytes, from the install's archives.
bool member(const sith::GameFiles &files, const std::string &name, std::string &out) {
    std::vector<uint8_t> bytes;
    if (files.read(name, bytes))
        return false;
    out.assign(bytes.begin(), bytes.end());
    return true;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc < 3 || argc > 5) {
        std::fprintf(stderr, "usage: reluva-tool sith content-check <install> [scratch folder] [seconds]\n");
        return 2;
    }
    const std::filesystem::path scratch =
        argc >= 4 ? std::filesystem::path(argv[3]) : std::filesystem::temp_directory_path() / "reluva-sith-content";
    const double seconds = argc == 5 ? std::atof(argv[4]) : 30;
    const sith::GameInfo *game = sith::gameInstalled(argv[2]);
    const MetaEngine *meta = findEngine("sith");
    if (!game || !meta) {
        std::fprintf(stderr, "No Jedi Knight or Mysteries of the Sith in %s\n", argv[2]);
        return 1;
    }
    const sith::GameFolders folders = sith::findFolders(argv[2], {});
    std::printf("the game: %s\n", game->title);
    // Not the CDs' paths: their folders may have any name, and records compare this.
    for (int i = 0; i < sith::kCdCount; ++i)
        std::printf("CD %d: %s\n", i + 1, folders.cds[size_t(i)].empty() ? "not found" : "found");
    sith::GameFiles archives;
    if (Error err = archives.open(folders.install))
        return fail(err);
    const FileDigests installBefore = tool::digestFiles(folders.install);
    int problems = 0;

    const FileDigests vanilla = viewFiles(folders, scratch / "vanilla", problems);
    std::printf("the game's files without a profile: %zu\n", vanilla.size());
    // The files it reads from its archives as it starts, having looked for
    // each loose at C:'s top first: the test mod has a copy, byte for byte,
    // of the first, the rival mod a marker for the second, which the
    // profile takes from the release.
    const Run probe = runGame(folders, scratch / "probe", seconds, {}, {});
    std::vector<std::string> read;
    for (const std::string &name : probe.notLoose)
        if (archives.find(name))
            read.push_back(name);
    std::printf("the game run without a profile: %s, %zu of its archives' files looked for loose first\n",
                probe.error ? probe.error.message.c_str() : "ok", read.size());
    if (probe.error || read.size() < 2)
        return fail(Error::fail("The game didn't start as expected"));
    const std::string copied = read[0];
    const std::string rivalled = read[1];
    std::printf("the test mod's copy of an archive's file: %s\n", copied.c_str());
    std::printf("a rival mod above it changes readme.txt and %s, taken from the release\n", rivalled.c_str());
    std::map<std::string, std::string> testFiles{{"readme.txt", "changed by the test mod\r\n"},
                                                 {"reluva-check.txt", "added by the test mod\r\n"}};
    if (!member(archives, copied, testFiles[copied]))
        return fail(Error::fail("Can't read " + copied + " from the archives"));
    // And a patch to the program (P6.7), its time stamp's.
    const std::string program = fs::toLower(game->program);
    uint32_t patchedAt = 0;
    uint8_t patchedTo = 0;
    const auto programFile = fs::findFile(folders.install, program);
    const std::string patch = programFile ? tool::stampPatch(*programFile, patchedAt, patchedTo) : std::string();
    std::printf("a patch to %s in the test mod: %s\n", program.c_str(), patch.empty() ? "no, none made" : "yes");
    if (!patch.empty())
        testFiles[program + ".rpatch"] = patch;
    // And a script (P6.8): it adds a file made from the mod's readme.
    // Code runs only from a mod with a version.
    testFiles["reluva.mod.ini"] = "[mod]\nschema=1\nname=Test\nversion=1\n";
    testFiles["reluva.mod.lua"] =
        "-- reluva-script 1\n-- level content\n"
        "function build()\n"
        "    local readme = reluva.read('readme.txt')\n"
        "    reluva.write('reluva-script.txt', 'written by the test mod\\'s script from ' ..\n"
        "        #readme .. ' bytes of readme.txt\\r\\n')\n"
        "end\n";
    const std::string marker = "RELUVA-UNUSED-MOD-MARKER";
    const std::map<std::string, std::string> rivalFiles{
        {"readme.txt", marker}, {"reluva-rival.txt", "the rival's own\r\n"}, {rivalled, marker}};
    ContentCheck check;
    check.runCode = true;
    const GameTarget base{
        std::string(game->title) + " (content check)", "sith", game->gameId, game->title, folders.install, {}, {}, {}};
    if (Error err = check.open(scratch, base);
        err || (err = check.addMod("test", testFiles, true)) || (err = check.addMod("rival", rivalFiles, true)) ||
        (err = check.choose("readme.txt", "test")) || (err = check.choose(rivalled, "")) ||
        (err = check.addMod("unused", {{"readme.txt", marker}, {copied, marker}}, false)))
        return fail(err);
    const FileDigests modsBefore = tool::digestFiles(scratch / "mods");
    for (const bool withMod : {false, true}) {
        GameTarget target;
        sith::GameFolders profile = folders;
        ContentFolderStart content;
        if (Error err = check.launch(*meta, withMod, target); err || (err = sith::startContent(target, content)))
            return fail(err);
        // As the engine's run takes them.
        profile.layers = std::move(content.layers);
        profile.patches = std::move(content.patches);
        const size_t patches = withMod && !patch.empty() ? 1 : 0;
        if (profile.patches.size() != patches) {
            std::printf("  %zu patch(es) agreed to\n", profile.patches.size());
            ++problems;
        }
        if (target.content->approvedScripts().size() != (withMod ? 1u : 0u)) {
            std::printf("  %zu script(s) agreed to\n", target.content->approvedScripts().size());
            ++problems;
        }
        const FileDigests seen = viewFiles(profile, target.savePath, problems);
        if (!withMod) {
            problems += tool::compareDigests(vanilla, seen, "the game's files with an empty profile, against none");
            continue;
        }
        problems += tool::compareDigests(vanilla, seen, "the game's files with the test mod, against none",
                                         {"readme.txt", "reluva-check.txt", program + ".rpatch", "reluva.mod.lua",
                                          "reluva-script.txt", "reluva-rival.txt", copied});
        if (seen.count("readme.txt") == 0 || seen.at("readme.txt") != tool::digestBytes(testFiles["readme.txt"]) ||
            seen.count("reluva-check.txt") == 0 || seen.count(copied) == 0) {
            std::printf("  the test mod's files aren't the game's\n");
            ++problems;
        }
        if (seen.count("reluva-rival.txt") == 0 || seen.count(rivalled) != 0) {
            std::printf("  the rival mod's files aren't as the profile chose\n");
            ++problems;
        }
        const std::string scriptFile = "written by the test mod's script from " +
                                       std::to_string(testFiles["readme.txt"].size()) + " bytes of readme.txt\r\n";
        if (seen.count("reluva-script.txt") == 0 || seen.at("reluva-script.txt") != tool::digestBytes(scriptFile)) {
            std::printf("  the test mod's script's file isn't the game's\n");
            ++problems;
        }
        // The program as loaded, patched.
        if (!patch.empty()) {
            sith::GameProcess loaded(profile, target.savePath);
            loaded.process().output = [](const std::string &) {};
            const Error e = loaded.load();
            const bool patched = !e && loaded.cpu().read8(patchedAt) == patchedTo;
            std::printf("%s as loaded: %s\n", program.c_str(),
                        e         ? e.message.c_str()
                        : patched ? "patched by the test mod"
                                  : "not patched");
            problems += patched ? 0 : 1;
        }
        // The program itself under the profile, as it starts: which of the
        // files it opened came from the mods.
        const Run run = runGame(profile, target.savePath, seconds, check.modFolder("test"), check.modFolder("rival"));
        std::printf("the game run with the test mod: %s, %s\n", run.error ? run.error.message.c_str() : "ok",
                    run.stopped ? "still running when stopped" : "ended by itself");
        for (const std::string &box : run.boxes)
            std::printf("  message box: %s\n", box.c_str());
        problems += run.error || !run.stopped ? 1 : 0;
        for (const std::string &name : run.fromMod)
            std::printf("  from the test mod: %s\n", name.c_str());
        for (const std::string &name : run.fromRival)
            std::printf("  from the rival mod: %s\n", name.c_str());
        if (run.fromMod.count(copied) == 0) {
            std::printf("  the test mod's %s wasn't read\n", copied.c_str());
            ++problems;
        }
        if (run.fromRival.count(rivalled) != 0) {
            std::printf("  the rival's %s was read\n", rivalled.c_str());
            ++problems;
        }
        for (const auto &[name, digest] : tool::digestFiles(scratch / "saves"))
            if (!within(scratch / "saves" / name, target.savePath)) {
                std::printf("  written outside the profile's folder: %s\n", name.c_str());
                ++problems;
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
        problems += tool::compareDigests(vanilla, viewFiles(folders, target.savePath, problems),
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
    std::printf("content check: %d problem(s)\n", problems);
    return problems ? 1 : 0;
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr,
                     "usage: reluva-tool sith capture-check <release folder> <changed copy> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path release = argv[2];
    const std::filesystem::path scratch =
        argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::temp_directory_path() / "reluva-sith-capture";
    const MetaEngine *meta = findEngine("sith");
    const sith::GameInfo *game = sith::gameInstalled(release);
    if (!meta || !game) {
        std::fprintf(stderr, "No Jedi Knight or Mysteries of the Sith in %s\n", argv[2]);
        return 1;
    }
    const GameTarget base{
        std::string(game->title) + " (capture check)", "sith", game->gameId, game->title, release, {}, {}, {}};
    return tool::captureCheck(*meta, base, argv[3], scratch);
}

const tool::Commands kCommands("sith",
                               {
                                   {"content-check", "<install> [scratch folder] [seconds]",
                                    "Jedi Knight or Mysteries of the Sith under mod profiles of a scratch content "
                                    "system, started as the launcher starts them: the files its own Windows "
                                    "functions find on C: with an empty profile and a test mod (a copy of a file "
                                    "it reads from its archives, a patch to its program and a script) against "
                                    "none, a rival's file taken from the release, its program run as it starts "
                                    "(30 seconds unless told), and the install and mods unchanged after",
                                    cmdContentCheck},
                                   {"capture-check", "<release folder> <changed copy> [scratch folder]",
                                    "a copy of Jedi Knight or Mysteries of the Sith changed outside Reluva "
                                    "against a release: what is the same, what is kept as a mod, the official "
                                    "files still missing and the programs left out; the mod kept, and both "
                                    "folders unchanged after",
                                    cmdCaptureCheck},
                               });

} // namespace
