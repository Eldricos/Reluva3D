// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's id Tech 3 content-check and capture-check: Elite Force
// under mod profiles of a content system of its own, as the launcher
// starts them, held with the real game to the content system's adapter
// obligations (docs/common/content-system.md); and a copy patched outside
// Reluva surveyed against a release, its changes kept as a mod.

#include "common/archive.h"
#include "common/content_capture.h"
#include "common/content_fingerprint.h"
#include "common/content_native.h"
#include "common/content_provenance.h"
#include "common/sha256.h"
#include "devtools/content_check.h"
#include "devtools/tool.h"
#include "engines/idtech3/cvars.h"
#include "engines/idtech3/eliteforce/game_host.h"
#include "engines/idtech3/filesystem.h"
#include "engines/idtech3/formats/bsp.h"
#include "engines/registry.h"

#include <cstdio>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using reluva::tool::Bytes;
using reluva::tool::compareDigests;
using reluva::tool::ContentCheck;
using reluva::tool::digestBytes;
using reluva::tool::digestFiles;
using reluva::tool::FileDigests;
using reluva::tool::storedZip;

constexpr const char *kBaseDir = "baseEF";
constexpr const char *kMap = "hm_voy1";
constexpr int kFrames = 40;
const std::string kMarker = "RELUVA-UNUSED-MOD-MARKER";

int fail(const Error &err) {
    std::fprintf(stderr, "%s\n", err.message.c_str());
    return 1;
}

// Every name the game lists, by its name, with its bytes' SHA-256. One it
// can't read (1.2's pak0.pk3 has a damaged video) is kept as such, as it
// must be as unreadable with a profile as without.
FileDigests playedFiles(const SearchSet &set) {
    FileDigests out;
    for (const std::string &name : set.list()) {
        Bytes bytes;
        if (Error err = set.read(name, bytes)) {
            out[normalizeArchiveName(name)] = "unreadable: " + err.message;
            continue;
        }
        Sha256 hash;
        hash.update(bytes.data(), bytes.size());
        out[normalizeArchiveName(name)] = hash.hexDigest();
    }
    return out;
}

// Holomatch's game code on a map, a player in, for a few frames: what it
// did, as the instructions it ran, which any file it reads differently
// would change.
std::string runHolomatch(const SearchSet &set) {
    namespace ef = idtech3::eliteforce;
    Bytes data;
    auto bsp = std::make_shared<idtech3::Bsp>();
    if (Error err = set.read(std::string("maps/") + kMap + ".bsp", data); err || (err = idtech3::parseBsp(data, *bsp)))
        return "no " + std::string(kMap) + ": " + err.message;
    idtech3::CvarStore cvars;
    ef::GameHost game(set, cvars);
    game.print = [](const std::string &) {};
    game.reserveClient(0);
    std::string refused;
    // executed() counts a call's instructions: added up after each.
    uint64_t total = 0;
    Error err = game.load();
    if (!err && !(err = game.startLevel(kMap, bsp)))
        total += game.vm().executed();
    if (!err && !(err = game.connectClient(0, "\\name\\Reluva\\model\\munro\\ip\\localhost", refused)))
        total += game.vm().executed();
    if (!err && refused.empty() && !(err = game.beginClient(0)))
        total += game.vm().executed();
    for (int f = 0; !err && refused.empty() && f < kFrames; ++f)
        if (!(err = game.runFrame()))
            total += game.vm().executed();
    if (err || !refused.empty())
        return err ? err.message : "the player refused: " + refused;
    return std::to_string(total) + " instructions";
}

// The game as `target` plays it: with a session as the engine mounts one
// (its client's Session), else as the game is.
Error mountTarget(const GameTarget &target, SearchSet &set, std::vector<std::string> &warnings) {
    set.clear();
    if (!target.content)
        return idtech3::mountGame(set, target.path, target.savePath, kBaseDir, "", warnings, {}, target.official);
    NativeContentBridge content;
    if (Error err = content.bind(target.content, idtech3::nativeModNamer(kBaseDir)))
        return err;
    return idtech3::mountContentGame(set, target.path, target.savePath, kBaseDir, content, warnings);
}

std::string shortDigest(const ContentFingerprint &fingerprint) {
    return fingerprint.digest.substr(0, 16);
}

// The game in `dir` as reluva-tool's detection finds it.
bool findEliteForce(const std::filesystem::path &dir, GameTarget &out) {
    for (const DetectedGame &game : detectGames(dir))
        if (game.engineId == "idtech3" && game.gameId == "stvef") {
            out = {"Elite Force (content check)", "idtech3", game.gameId, game.description, dir, {}, {}, {}};
            std::printf("game: %s %s\n", game.gameId.c_str(), game.description.c_str());
            return true;
        }
    std::fprintf(stderr, "No Elite Force in %s\n", dir.string().c_str());
    return false;
}

// The test mods over `install` in a content system in `scratch`, as the
// check sets them up, so two of them, in other folders, can be compared.
struct TestMods {
    std::string shader; // the script the test mod changes, and a rival too
    std::string second; // another the rival changes, played as the release has it
    std::map<std::string, std::string> testPak;
};

Error setUp(ContentCheck &check, const std::filesystem::path &scratch, const GameTarget &base, const TestMods &mods) {
    // The test mod comes as a player's package would (P6.4): a .zip with
    // the mod's pak and a loose file. A rival, enabled after it so above
    // it, changes the same script and another; the profile takes the first
    // from the test mod and the second from the release (P6.1).
    const std::map<std::string, std::string> rivalPak{
        {mods.shader, kMarker}, {mods.second, kMarker}, {"reluva-rival.txt", "the rival's own"}};
    const std::map<std::string, std::string> unusedPak{{mods.shader, kMarker}, {"reluva-unused.txt", kMarker}};
    Error err = check.open(scratch, base);
    if (!err)
        err = check.addPackage(
            "test",
            {{"zz-reluva-test.pk3", storedZip(mods.testPak)}, {"reluva-loose.txt", "a loose file of the test mod"}},
            true);
    if (!err)
        err = check.addMod("rival", {{"zzz-reluva-rival.pk3", storedZip(rivalPak)}}, true);
    if (!err)
        err = check.choose(mods.shader, "test");
    if (!err)
        err = check.choose(mods.second, "");
    if (!err)
        err = check.addMod("unused", {{"unused.pk3", storedZip(unusedPak)}}, false);
    return err;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool idtech3 content-check <install folder> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path install = argv[2];
    const std::filesystem::path scratch =
        argc == 4 ? std::filesystem::path(argv[3]) : std::filesystem::temp_directory_path() / "reluva-idtech3-content";
    GameTarget base;
    const MetaEngine *meta = findEngine("idtech3");
    if (!meta || !findEliteForce(install, base))
        return 1;
    const FileDigests installBefore = digestFiles(install);
    std::printf("install: %zu files\n", installBefore.size());
    int problems = 0;

    std::vector<std::string> warnings;
    SearchSet set;
    GameTarget plain = base;
    plain.savePath = scratch / "plain";
    if (Error err = mountTarget(plain, set, warnings))
        return fail(err);
    const FileDigests vanilla = playedFiles(set);
    const std::string vanillaRun = runHolomatch(set);
    std::printf("played without a profile: %zu files; Holomatch on %s: %s\n", vanilla.size(), kMap, vanillaRun.c_str());
    for (const auto &[name, digest] : vanilla)
        if (digest.starts_with("unreadable"))
            std::printf("  %s can't be read, as in the original\n", name.c_str());
    ContentFingerprint vanillaPrint;
    if (Error err = fingerprintGameContent("idtech3", base.gameId, {}, {}, vanillaPrint))
        return fail(err);

    TestMods mods;
    for (const auto &[name, digest] : vanilla)
        if (name.starts_with("scripts/") && name.ends_with(".shader")) {
            if (mods.shader.empty())
                mods.shader = name;
            else if (mods.second.empty())
                mods.second = name;
        }
    if (mods.second.empty())
        return fail(Error::fail("Fewer than two shader scripts to change"));
    Bytes original;
    if (Error err = set.read(mods.shader, original))
        return fail(err);
    const std::string changed = std::string(original.begin(), original.end()) + "\n// changed by the test mod\n";
    mods.testPak = {{mods.shader, changed}, {"reluva-check.txt", "added by the test mod"}};
    std::printf("the test mod changes %s; a rival above it, %s too and %s\n", mods.shader.c_str(), mods.shader.c_str(),
                mods.second.c_str());

    ContentCheck check;
    if (Error err = setUp(check, scratch / "content", base, mods))
        return fail(err);
    const FileDigests modsBefore = digestFiles(scratch / "content" / "mods");
    const FileDigests packageBefore = digestFiles(check.modFolder("test"));
    ContentFingerprint moddedPrint;
    for (const bool withMod : {false, true}) {
        GameTarget target;
        if (Error err = check.launch(*meta, withMod, target); err || (err = mountTarget(target, set, warnings)))
            return fail(err);
        const FileDigests played = playedFiles(set);
        const std::string run = runHolomatch(set);
        ContentFingerprint print;
        if (Error err = fingerprintContentSession(*target.content, print))
            return fail(err);
        if (!withMod) {
            problems += compareDigests(vanilla, played, "played with an empty profile, against none");
            std::printf("Holomatch with an empty profile: %s\n", run.c_str());
            if (run != vanillaRun) {
                std::printf("  not the same game as without a profile\n");
                ++problems;
            }
            // The same files played, so the same fingerprint (P6.3).
            if (print != vanillaPrint) {
                std::printf("  fingerprint %s, without a profile %s\n", shortDigest(print).c_str(),
                            shortDigest(vanillaPrint).c_str());
                ++problems;
            }
            continue;
        }
        problems += compareDigests(vanilla, played, "played with the test mod, against none",
                                   // A game folder's paks are among its loose files, as in the original.
                                   {mods.shader, "reluva-check.txt", "reluva-loose.txt", "reluva-rival.txt",
                                    "zz-reluva-test.pk3", "zzz-reluva-rival.pk3"});
        if (played.count(mods.shader) == 0 || played.at(mods.shader) != digestBytes(changed) ||
            played.count("reluva-check.txt") == 0 || played.count("reluva-loose.txt") == 0) {
            std::printf("  the test mod's files aren't played\n");
            ++problems;
        }
        if (played.count("reluva-rival.txt") == 0) {
            std::printf("  the rival mod's own file isn't played\n");
            ++problems;
        }
        std::printf("Holomatch with the test mod: %s\n", run.c_str());
        moddedPrint = print;
        if (print == vanillaPrint) {
            std::printf("  the test mod's fingerprint is the game's own\n");
            ++problems;
        }
    }

    // The same mods in another content system, in other folders under
    // other IDs: the same fingerprint, as nothing local goes in.
    {
        ContentCheck again;
        GameTarget target;
        if (Error err = setUp(again, scratch / "again", base, mods); err || (err = again.launch(*meta, true, target)))
            return fail(err);
        ContentFingerprint print;
        if (Error err = fingerprintContentSession(*target.content, print))
            return fail(err);
        std::printf("the test mod's fingerprint in another content system: %s\n",
                    print == moddedPrint ? "the same" : "different");
        problems += print == moddedPrint ? 0 : 1;
    }

    // Safe mode, the modded profile selected: what no profile plays, the
    // same game, the game's own save folder, and the profile left as it
    // was (P6.2).
    {
        if (Error err = check.select(true))
            return fail(err);
        const FileDigests dataBefore = digestFiles(check.dataFolder());
        GameTarget target;
        if (Error err = check.launchSafe(*meta, target); err || (err = mountTarget(target, set, warnings)))
            return fail(err);
        problems += compareDigests(vanilla, playedFiles(set), "played in safe mode, against none");
        const std::string run = runHolomatch(set);
        std::printf("Holomatch in safe mode: %s\n", run.c_str());
        ContentFingerprint print;
        if (Error err = fingerprintGameContent("idtech3", base.gameId, target.official, {}, print))
            return fail(err);
        if (run != vanillaRun || print != vanillaPrint || target.savePath != sharedSavePath(target)) {
            std::printf("  safe mode isn't the game without a profile\n");
            ++problems;
        }
        problems += compareDigests(dataBefore, digestFiles(check.dataFolder()), "the content system after safe mode");
    }

    for (const auto &[name, digest] : digestFiles(scratch / "content" / "saves"))
        if (!name.starts_with(base.target + "/profiles/")) {
            std::printf("  written outside a profile's folder: %s\n", name.c_str());
            ++problems;
        }
    problems += compareDigests(modsBefore, digestFiles(scratch / "content" / "mods"), "the mods after");
    problems += compareDigests(packageBefore, digestFiles(check.modFolder("test")), "the package's mod after");
    problems += compareDigests(installBefore, digestFiles(install), "the install after");
    std::printf("content check: %d problem(s)\n", problems);
    return problems ? 1 : 0;
}

// What `list` holds, a line each, at most `most` of them.
void printList(const char *what, const std::vector<std::string> &list, size_t most = 20) {
    std::printf("%s: %zu\n", what, list.size());
    for (size_t i = 0; i < list.size() && i < most; ++i)
        std::printf("  %s\n", list[i].c_str());
    if (list.size() > most)
        std::printf("  and %zu more\n", list.size() - most);
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr,
                     "usage: reluva-tool idtech3 capture-check <release folder> <patched copy> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path release = argv[2];
    const std::filesystem::path copy = argv[3];
    const std::filesystem::path scratch =
        argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::temp_directory_path() / "reluva-idtech3-capture";
    GameTarget base;
    const MetaEngine *meta = findEngine("idtech3");
    if (!meta || !findEliteForce(release, base))
        return 1;
    const FileDigests releaseBefore = digestFiles(release);
    const FileDigests copyBefore = digestFiles(copy);
    std::printf("release: %zu files; the patched copy: %zu\n", releaseBefore.size(), copyBefore.size());
    ContentCheck check;
    if (Error err = check.open(scratch, base))
        return fail(err);
    ContentCaptureSurvey survey;
    const ContentCaptureRules rules{meta->officialFiles(base.gameId), meta->secretFiles(base.gameId)};
    if (Error err = check.manager().surveyInstall(copy, rules, survey))
        return fail(err);
    std::vector<std::string> kept;
    for (const auto &file : survey.kept)
        kept.push_back(file.name + " " + std::to_string(file.size) +
                       (file.replaces ? ", in place of the release's" : ""));
    std::printf("the same as the release's: %zu\n", survey.same);
    printList("kept", kept);
    printList("official, still missing", survey.missing);
    printList("the game's own programs, changed, left out", survey.programs);
    printList("the player's own (a CD key), left out", survey.secret);
    printList("the release's, not in the copy", survey.absent);
    int problems = 0;
    if (survey.kept.empty()) {
        std::printf("nothing to keep\n");
    } else {
        std::string id;
        if (Error err = check.manager().captureInstall(survey, "Patched copy (captured)", id))
            return fail(err);
        const RegisteredModObservation *mod = check.manager().findMod(id);
        const FileDigests captured = mod ? digestFiles(mod->record.folder) : FileDigests();
        for (const auto &file : survey.kept)
            if (!captured.count(file.name) || captured.at(file.name) != file.sha256) {
                std::printf("  not kept as it was: %s\n", file.name.c_str());
                ++problems;
            }
        // None of the player's own files, whatever its case.
        for (const auto &[name, digest] : captured)
            for (const std::string &secret : rules.secret)
                if (normalizeArchiveName(name) == normalizeArchiveName(secret)) {
                    std::printf("  the player's own file kept: %s\n", name.c_str());
                    ++problems;
                }
        ContentProvenance provenance;
        if (Error err = check.manager().provenance(id, provenance))
            return fail(err);
        const bool recorded = provenance.capture && provenance.capture->files == survey.kept.size();
        std::printf("kept as a mod of %zu files, where they came from %s\n", captured.size() - 1,
                    recorded ? "recorded" : "not recorded");
        problems += recorded ? 0 : 1;
    }
    problems += compareDigests(releaseBefore, digestFiles(release), "the release after");
    problems += compareDigests(copyBefore, digestFiles(copy), "the patched copy after");
    std::printf("capture check: %d problem(s)\n", problems);
    return problems ? 1 : 0;
}

const reluva::tool::Commands kCommands(
    "idtech3",
    {
        {"content-check", "<install folder> [scratch folder]",
         "Elite Force under mod profiles of a scratch content system, started as the launcher starts them: what "
         "an empty profile, a test mod (from a package, with a rival's files chosen against) and safe mode play "
         "against no profile, Holomatch run with each, their fingerprints, and the install and mods unchanged "
         "after",
         cmdContentCheck},
        {"capture-check", "<release folder> <patched copy> [scratch folder]",
         "a copy of Elite Force patched outside Reluva against a release: what is the same, what is kept as a "
         "mod, the official files still missing and the programs left out; the mod kept, and both folders "
         "unchanged after",
         cmdCaptureCheck},
    });

} // namespace
