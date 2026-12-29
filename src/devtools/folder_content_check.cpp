// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "devtools/folder_content_check.h"

#include "common/content_session.h"
#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace reluva::tool {

namespace {

namespace stdfs = std::filesystem;

int fail(const Error &err) {
    std::fprintf(stderr, "%s\n", err.message.c_str());
    return 1;
}

bool within(const stdfs::path &file, const stdfs::path &folder) {
    const auto rest = file.lexically_relative(folder);
    return !file.empty() && !folder.empty() && !rest.empty() && *rest.begin() != "..";
}

// Each file's name under `root` ('/', lower case).
void names(const stdfs::path &root, std::set<std::string> &out) {
    std::error_code ec;
    for (stdfs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec))
            out.insert(fs::toLower(it->path().lexically_relative(root).generic_string()));
}

// What the program finds by each name the game folder or a layer has, with
// its bytes' SHA-256; a name it finds and can't read is counted in `problems`.
FileDigests seenFiles(const FolderContentGame &game, const GameTarget &target, const ContentFolderStart &content,
                      int &problems) {
    std::set<std::string> all;
    names(target.path, all);
    for (const ContentFolderLayer &layer : content.layers)
        names(layer.folder, all);
    FileDigests out;
    for (const auto &[name, file] : game.find(target, content, all)) {
        std::vector<uint8_t> bytes;
        if (!readFile(file, bytes)) {
            std::printf("  found, not read: %s\n", name.c_str());
            ++problems;
            continue;
        }
        out.emplace(name, digestBytes(std::string(bytes.begin(), bytes.end())));
    }
    return out;
}

// The files a run opened from `folder`, by their names there ('/', lower case).
std::set<std::string> openedFrom(const FolderRun &run, const stdfs::path &folder) {
    std::set<std::string> out;
    for (const stdfs::path &file : run.opened)
        if (within(file, folder))
            out.insert(fs::toLower(file.lexically_relative(folder).generic_string()));
    return out;
}

} // namespace

int folderContentCheck(const FolderContentGame &game, const stdfs::path &scratch) {
    const stdfs::path release = game.base.path;
    const FileDigests installBefore = digestFiles(release);
    int problems = 0;
    GameTarget plain = game.base;
    plain.savePath = scratch / "plain";
    const FileDigests vanilla = seenFiles(game, plain, {}, problems);
    std::printf("the game's files without a profile: %zu\n", vanilla.size());
    // What the program reads in its first frames: the test mod has a copy
    // of one, the rival mod a marker for another, which the profile takes
    // from the release.
    const FolderRun probe = game.run(plain, {}, game.frames);
    std::vector<std::string> read;
    for (const stdfs::path &file : probe.opened)
        if (within(file, release))
            read.push_back(fs::toLower(file.lexically_relative(release).generic_string()));
    std::printf("the game run without a profile: %s, %zu of its files opened\n", probe.passed ? "ok" : "failed",
                read.size());
    FolderCopies copies;
    if (!probe.passed)
        return fail(Error::fail("The game didn't start as expected"));
    if (Error err = game.copies(read, copies))
        return fail(err);
    std::printf("the test mod's copy of a file it reads: %s\n", copies.copied.c_str());
    std::printf("a rival mod above it has %s, which the profile takes from the release\n", copies.rivalled.c_str());
    std::map<std::string, std::string> testFiles{{"reluva-check.txt", "added by the test mod\r\n"},
                                                 {copies.copied, copies.copiedBytes}};
    // A patch to the program (P6.7), its time stamp's.
    uint32_t patchedAt = 0;
    uint8_t patchedTo = 0;
    const auto programFile = game.program.empty() ? std::nullopt : fs::findFile(release, game.program);
    std::string patch;
    if (programFile && game.testPatch) {
        uint8_t before = 0;
        if (Error err = game.testPatch(patchedAt, before, patchedTo))
            return fail(err);
        std::ifstream in(*programFile, std::ios::binary);
        char edit[64];
        std::snprintf(edit, sizeof edit, "%08x %02x %02x\n", patchedAt, before, patchedTo);
        patch = "reluva-patch 1\nprogram " +
                digestBytes({std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()}) + "\n" + edit;
    } else if (programFile) {
        patch = stampPatch(*programFile, patchedAt, patchedTo);
    }
    if (!game.program.empty())
        std::printf("a patch to %s in the test mod: %s\n", game.program.c_str(),
                    patch.empty() ? "no, none made" : "yes");
    if (!patch.empty())
        testFiles[game.program + ".rpatch"] = patch;
    FolderBelowPatch below;
    if (game.belowPatch) {
        if (Error err = game.belowPatch(below))
            return fail(err);
        char line[64];
        std::snprintf(line, sizeof line, "%08x %02x %02x\n", below.address, below.before, below.after);
        testFiles[below.program + ".rpatch"] =
            "reluva-patch 1\nprogram " + digestBytes(std::string(below.file.begin(), below.file.end())) + "\n" + line;
        std::printf("a patch to %s, below the top, in the test mod: %s\n", below.program.c_str(), line);
    }
    // A script (P6.8), which adds a file made from the mod's own. Code runs
    // only from a mod with a version.
    testFiles["reluva.mod.ini"] = "[mod]\nschema=1\nname=Test\nversion=1\n";
    testFiles["reluva.mod.lua"] =
        "-- reluva-script 1\n-- level content\n"
        "function build()\n"
        "    local added = reluva.read('reluva-check.txt')\n"
        "    reluva.write('reluva-script.txt', 'written by the test mod\\'s script from ' ..\n"
        "        #added .. ' bytes\\r\\n')\n"
        "end\n";
    const std::string marker = "RELUVA-UNUSED-MOD-MARKER";
    const std::map<std::string, std::string> rivalFiles{{"reluva-rival.txt", "the rival's own\r\n"},
                                                        {copies.rivalled, marker}};
    ContentCheck check;
    check.runCode = true;
    if (Error err = check.open(scratch, game.base);
        err || (err = check.addMod("test", testFiles, true)) || (err = check.addMod("rival", rivalFiles, true)) ||
        (err = check.choose(copies.rivalChoice, "")) ||
        (err = check.addMod("unused", {{"reluva-check.txt", marker}, {copies.copied, marker}}, false)))
        return fail(err);
    const FileDigests modsBefore = digestFiles(scratch / "mods");
    const auto readCopy = [&](const FolderRun &run, const ContentFolderStart &content) {
        return game.readCopy ? game.readCopy(run, check, copies, content)
                             : openedFrom(run, check.modFolder("test")).count(fs::toLower(copies.copied)) != 0;
    };
    const auto readRival = [&](const FolderRun &run, const ContentFolderStart &content) {
        return game.readRival ? game.readRival(run, check, copies, content)
                              : openedFrom(run, check.modFolder("rival")).count(fs::toLower(copies.rivalled)) != 0;
    };
    for (const bool withMod : {false, true}) {
        GameTarget target;
        ContentFolderStart content;
        std::vector<std::string> log;
        if (Error err = check.launch(*game.meta, withMod, target); err || (err = game.start(target, content, log)))
            return fail(err);
        for (const std::string &line : log)
            std::printf("  script: %s\n", line.c_str());
        const size_t patches = withMod ? (patch.empty() ? 0 : 1) + (game.belowPatch ? 1 : 0) : 0;
        if (content.patches.size() != patches) {
            std::printf("  %zu patch(es) agreed to\n", content.patches.size());
            ++problems;
        }
        if (target.content->approvedScripts().size() != (withMod ? 1u : 0u)) {
            std::printf("  %zu script(s) agreed to\n", target.content->approvedScripts().size());
            ++problems;
        }
        const FileDigests seen = seenFiles(game, target, content, problems);
        if (!withMod) {
            problems += compareDigests(vanilla, seen, "the game's files with an empty profile, against none");
            continue;
        }
        // The mods' names, and the folders at the top they're in (an
        // archive rebuilt from its members' folder).
        std::set<std::string> changed{"reluva-script.txt"};
        for (const std::map<std::string, std::string> *files : {&std::as_const(testFiles), &rivalFiles})
            for (const auto &[name, bytes] : *files) {
                changed.insert(fs::toLower(name));
                changed.insert(fs::toLower(name.substr(0, name.find('/'))));
            }
        problems += compareDigests(vanilla, seen, "the game's files with the test mod, against none", changed);
        const auto has = [&](const std::string &name, const std::string &bytes) {
            const auto it = seen.find(name);
            return it != seen.end() && (bytes.empty() || it->second == digestBytes(bytes));
        };
        if (!has("reluva-check.txt", testFiles["reluva-check.txt"]) || !has("reluva-rival.txt", "")) {
            std::printf("  the mods' own files aren't the game's\n");
            ++problems;
        }
        const std::string scriptFile = "written by the test mod's script from " +
                                       std::to_string(testFiles["reluva-check.txt"].size()) + " bytes\r\n";
        if (!has("reluva-script.txt", scriptFile)) {
            std::printf("  the test mod's script's file isn't the game's\n");
            ++problems;
        }
        if (!patch.empty()) {
            uint8_t byte = 0;
            const Error e = game.loadedByte(target, content, patchedAt, byte);
            const bool patched = !e && byte == patchedTo;
            std::printf("%s as loaded: %s\n", game.program.c_str(),
                        e         ? e.message.c_str()
                        : patched ? "patched by the test mod"
                                  : "not patched");
            problems += patched ? 0 : 1;
        }
        // The program itself under the profile: whether what it read came from the mods.
        const FolderRun run = game.run(target, content, game.frames);
        std::printf("the game run with the test mod: %s\n", run.passed ? "ok" : "failed");
        problems += run.passed ? 0 : 1;
        for (const std::string &name : openedFrom(run, check.modFolder("test")))
            std::printf("  opened from the test mod: %s\n", name.c_str());
        if (game.belowPatch) {
            const std::string name = below.program + ".rpatch";
            const bool applied = std::any_of(run.said.begin(), run.said.end(), [&](const std::string &line) {
                return line.starts_with("patched by ") && line.find(": " + name) != std::string::npos;
            });
            const bool shown = applied && game.belowShown && game.belowShown(run);
            std::printf("%s as the game loaded it: %s\n", below.program.c_str(),
                        !applied ? "not patched"
                        : shown  ? "patched by the test mod, and its effect seen"
                                 : "patched, its effect not seen");
            problems += shown ? 0 : 1;
        }
        for (const std::string &name : openedFrom(run, target.savePath))
            std::printf("  opened from the profile's folder: %s\n", name.c_str());
        if (!readCopy(run, content)) {
            std::printf("  the test mod's %s wasn't read\n", copies.copied.c_str());
            ++problems;
        }
        if (readRival(run, content)) {
            std::printf("  the rival's %s was read\n", copies.rivalled.c_str());
            ++problems;
        }
        for (const auto &[name, digest] : digestFiles(scratch / "saves"))
            if (!within(scratch / "saves" / name, target.savePath)) {
                std::printf("  written outside the profile's folder: %s\n", name.c_str());
                ++problems;
            }
    }
    // Safe mode, the modded profile selected: what the game finds without a
    // profile, the game's own save folder, no mod's code, and the profile
    // left as it was (P6.2).
    {
        if (Error err = check.select(true))
            return fail(err);
        const FileDigests dataBefore = digestFiles(check.dataFolder());
        GameTarget target;
        ContentFolderStart content;
        std::vector<std::string> log;
        if (Error err = check.launchSafe(*game.meta, target); err || (err = game.start(target, content, log)))
            return fail(err);
        problems += compareDigests(vanilla, seenFiles(game, target, content, problems),
                                   "the game's files in safe mode, against none");
        if (target.content || !content.layers.empty() || !content.patches.empty() ||
            target.savePath != sharedSavePath(target)) {
            std::printf("  safe mode isn't the game without a profile\n");
            ++problems;
        }
        problems += compareDigests(dataBefore, digestFiles(check.dataFolder()), "the content system after safe mode");
    }
    problems += compareDigests(modsBefore, digestFiles(scratch / "mods"), "the mods after");
    problems += compareDigests(installBefore, digestFiles(release), "the game's folder after");
    std::printf("content check: %d problem(s)\n", problems);
    return problems ? 1 : 0;
}

} // namespace reluva::tool
