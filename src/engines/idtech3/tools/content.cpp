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
#include "common/fs.h"
#include "common/pe.h"
#include "common/sha256.h"
#include "devtools/content_check.h"
#include "devtools/tool.h"
#include "engines/idtech3/cvars.h"
#include "engines/idtech3/eliteforce/game_host.h"
#include "engines/idtech3/eliteforce/sp_game_host.h"
#include "engines/idtech3/filesystem.h"
#include "engines/idtech3/formats/bsp.h"
#include "engines/idtech3/games.h"
#include "engines/registry.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using reluva::tool::Bytes;
using reluva::tool::captureCheck;
using reluva::tool::compareDigests;
using reluva::tool::ContentCheck;
using reluva::tool::digestBytes;
using reluva::tool::digestFiles;
using reluva::tool::FileDigests;
using reluva::tool::storedZip;

constexpr const char *kBaseDir = "baseEF";
constexpr const char *kMap = "hm_voy1";
constexpr const char *kSpMap = "borg1";
// A line single player's game code prints as its level starts, and the
// word of it the test mod's patch changes.
constexpr std::string_view kSpLine = "ICARUS Instance successfully created";
constexpr std::string_view kSpWord = "successfully";
constexpr std::string_view kSpPatched = "SUCCESSFULLY";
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

// Single player's game code starting its first level, with `patches`:
// the line it prints there (kSpLine, as patched), or why it didn't start.
std::string runSinglePlayer(const SearchSet &set, const Bytes &dll, const std::vector<ContentApprovedPatch> &patches) {
    namespace ef = idtech3::eliteforce;
    Bytes data;
    auto bsp = std::make_shared<idtech3::Bsp>();
    if (Error err = set.read(std::string("maps/") + kSpMap + ".bsp", data);
        err || (err = idtech3::parseBsp(data, *bsp)))
        return "no " + std::string(kSpMap) + ": " + err.message;
    idtech3::CvarStore cvars;
    ef::SpGameHost game(set, cvars);
    std::string printed;
    game.print = [&](const std::string &text) { printed += text; };
    game.clock = [] { return 0u; };
    game.patches = patches;
    if (Error err = game.load(dll); err || (err = game.startLevel(kSpMap, bsp, ef::SpGameHost::mapChecksum(data))))
        return err.message;
    std::string lower = printed;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    const size_t at = lower.find(fs::toLower(kSpLine));
    return at == std::string::npos ? "no line \"" + std::string(kSpLine) + "\"" : printed.substr(at, kSpLine.size());
}

// A patch to `dll` that makes kSpLine's word kSpPatched, where the file
// has it; empty if it hasn't.
std::string singlePlayerPatch(const Bytes &dll) {
    PeImage pe;
    const auto at = std::search(dll.begin(), dll.end(), kSpLine.begin(), kSpLine.end());
    if (parsePe(dll, pe) || at == dll.end())
        return {};
    const auto offset = uint32_t(at - dll.begin() + std::ptrdiff_t(kSpLine.find(kSpWord)));
    for (const PeImage::Section &section : pe.sections)
        if (offset >= section.rawOffset && offset - section.rawOffset < section.rawSize) {
            const uint64_t address = pe.imageBase + section.virtualAddress + (offset - section.rawOffset);
            const auto hex = [](std::string_view text) {
                std::string out;
                char byte[3];
                for (const char c : text) {
                    std::snprintf(byte, sizeof byte, "%02x", unsigned(uint8_t(c)));
                    out += byte;
                }
                return out;
            };
            Sha256 hash;
            hash.update(dll.data(), dll.size());
            char line[16];
            std::snprintf(line, sizeof line, "%08llx", static_cast<unsigned long long>(address));
            return "reluva-patch 1\nprogram " + hash.hexDigest() + "\n" + line + " " + hex(kSpWord) + " " +
                   hex(kSpPatched) + "\n";
        }
    return {};
}

// The game as `target` plays it, started and mounted as the engine's run
// does (its client's Session): with a session, its mods' scripts run
// first. `started` is what the start gave it.
Error mountTarget(const GameTarget &target, SearchSet &set, std::vector<std::string> &warnings,
                  idtech3::ContentGameStart *started = nullptr) {
    set.clear();
    const idtech3::GameInfo *game = idtech3::findGame(target.gameId);
    if (!game)
        return Error::fail("No game " + target.gameId);
    idtech3::ContentGameStart start;
    std::vector<std::string> printed;
    if (Error err = idtech3::startContent(target, *game, start, printed);
        err || (err = idtech3::mountStarted(set, target, *game, start, start.mod, warnings)))
        return err;
    if (started)
        *started = std::move(start);
    return Error::success();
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
    std::string spPatch; // to single player's game code (singlePlayerPatch)
    std::string script;  // a mod's, above the rest
};

Error setUp(ContentCheck &check, const std::filesystem::path &scratch, const GameTarget &base, const TestMods &mods) {
    // The test mod comes as a player's package would (P6.4): its pak and a
    // loose file in the game folder of a folder of its own, with a readme,
    // laid out by the game's layout (P7.2c). A rival, enabled after it so
    // above it, changes the same script and another; the profile takes the
    // first from the test mod and the second from the release (P6.1).
    const std::map<std::string, std::string> rivalPak{
        {mods.shader, kMarker}, {mods.second, kMarker}, {"reluva-rival.txt", "the rival's own"}};
    const std::map<std::string, std::string> unusedPak{{mods.shader, kMarker}, {"reluva-unused.txt", kMarker}};
    const std::string wrap = "Reluva Test Mod/";
    const std::string game = wrap + "baseEF/";
    const idtech3::GameInfo *info = idtech3::findGame(base.gameId);
    const auto layout = info ? idtech3::contentLayout(*info) : std::nullopt;
    if (!layout)
        return Error::fail("No layout for " + base.gameId);
    Error err = check.open(scratch, base);
    if (!err)
        err = check.addPackage("test",
                               {{game + "zz-reluva-test.pk3", storedZip(mods.testPak)},
                                {game + "reluva-loose.cfg", "a loose file of the test mod"},
                                {game + "efgamex86.dll.rpatch", mods.spPatch},
                                // Code runs only from a mod with a version.
                                {game + "reluva.mod.ini", "[mod]\nschema=1\nname=Reluva Test Mod\nversion=1\n"},
                                {wrap + "readme.txt", "the test mod's readme"}},
                               true, &*layout);
    if (!err)
        err = check.addMod("rival", {{"zzz-reluva-rival.pk3", storedZip(rivalPak)}}, true);
    if (!err)
        err = check.choose(mods.shader, "test");
    if (!err)
        err = check.choose(mods.second, "");
    if (!err)
        err = check.addMod("unused", {{"unused.pk3", storedZip(unusedPak)}}, false);
    // Code runs only from a mod with a version.
    if (!err)
        err = check.addMod(
            "scripted",
            {{"reluva.mod.ini", "[mod]\nschema=1\nname=Scripted\nversion=1\n"}, {"reluva.mod.lua", mods.script}}, true);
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
    // A script above them reads both as the profile plays them (P7.2c).
    mods.script =
        "-- reluva-script 1\n-- level content\nfunction build()\n"
        "    local first = reluva.read('" +
        mods.shader + "')\n    local second = reluva.read('" + mods.second +
        "')\n"
        "    reluva.write('reluva-script.txt', 'written by a script from ' .. #first .. ' and ' .. #second .. "
        "' bytes')\nend\n";
    Bytes secondBytes;
    if (Error err = set.read(mods.second, secondBytes))
        return fail(err);
    const std::string scriptFile = "written by a script from " + std::to_string(changed.size()) + " and " +
                                   std::to_string(secondBytes.size()) + " bytes";

    // Single player's game code as the profile runs it: with no official
    // layers, the install's for the Expansion Pack setting's default.
    const idtech3::GameInfo *info = idtech3::findGame(base.gameId);
    std::filesystem::path spDir;
    if (!info)
        return fail(Error::fail("No game " + base.gameId));
    if (Error err = idtech3::playedSinglePlayerDir(base.official, install, *info, true, spDir))
        return fail(err);
    const auto spFile = spDir.empty() ? std::nullopt : fs::findFile(spDir, info->spGameDll);
    Bytes spDll;
    if (spFile) {
        std::ifstream in(*spFile, std::ios::binary);
        spDll.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    mods.spPatch = singlePlayerPatch(spDll);
    if (mods.spPatch.empty())
        return fail(Error::fail("No \"" + std::string(kSpLine) + "\" in single player's game code"));
    const std::string vanillaSp = runSinglePlayer(set, spDll, {});
    std::printf("single player on %s: \"%s\"\n", kSpMap, vanillaSp.c_str());

    ContentCheck check;
    // The test mod's patch runs, as the player agreed to it.
    check.runCode = true;
    if (Error err = setUp(check, scratch / "content", base, mods))
        return fail(err);
    const FileDigests modsBefore = digestFiles(scratch / "content" / "mods");
    const FileDigests packageBefore = digestFiles(check.modFolder("test"));
    ContentFingerprint moddedPrint;
    for (const bool withMod : {false, true}) {
        GameTarget target;
        idtech3::ContentGameStart started;
        if (Error err = check.launch(*meta, withMod, target);
            err || (err = mountTarget(target, set, warnings, &started)))
            return fail(err);
        const size_t scripts = started.scripts.size();
        if (target.content->approvedScripts().size() != (withMod ? 1u : 0u) || scripts != (withMod ? 1u : 0u)) {
            std::printf("  %zu script(s) agreed to, %zu wrote files\n", target.content->approvedScripts().size(),
                        scripts);
            ++problems;
        }
        if (started.singlePlayer != spDir) {
            std::printf("  single player's code from %s, not %s\n", started.singlePlayer.string().c_str(),
                        spDir.string().c_str());
            ++problems;
        }
        // Its settings kept in the profile's folder, read from there or,
        // until it has its own, from the game's outside any profile.
        const idtech3::StartedSettings settings = idtech3::startedSettings(target, started.mod);
        const auto inProfile = [&](const std::filesystem::path &folder) {
            const std::filesystem::path relative = folder.lexically_normal().lexically_relative(target.savePath);
            return !relative.empty() && *relative.begin() != "..";
        };
        if (!inProfile(settings.own) || (!inProfile(settings.from) && settings.from != sharedSavePath(target)) ||
            settings.launcher != target.settings) {
            std::printf("  settings kept in %s, read from %s\n", settings.own.string().c_str(),
                        settings.from.string().c_str());
            ++problems;
        }
        const FileDigests played = playedFiles(set);
        const std::string run = runHolomatch(set);
        const std::string sp = runSinglePlayer(set, spDll, started.patches);
        std::printf("single player %s: \"%s\"\n", withMod ? "with the test mod's patch" : "with an empty profile",
                    sp.c_str());
        std::string patched(kSpLine);
        patched.replace(kSpLine.find(kSpWord), kSpWord.size(), kSpPatched);
        if (sp != (withMod ? patched : vanillaSp)) {
            std::printf("  not what single player should print\n");
            ++problems;
        }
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
                                   {mods.shader, "efgamex86.dll.rpatch", "reluva-check.txt", "reluva-loose.cfg",
                                    "reluva-rival.txt", "readme/reluva test mod/readme.txt", "zz-reluva-test.pk3",
                                    "zzz-reluva-rival.pk3", "reluva.mod.lua", "reluva-script.txt"});
        if (played.count("reluva-script.txt") == 0 || played.at("reluva-script.txt") != digestBytes(scriptFile)) {
            std::printf("  the script's file isn't played as expected\n");
            ++problems;
        }
        if (played.count(mods.shader) == 0 || played.at(mods.shader) != digestBytes(changed) ||
            played.count("reluva-check.txt") == 0 || played.count("reluva-loose.cfg") == 0 ||
            played.count("readme/reluva test mod/readme.txt") == 0) {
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
        again.runCode = true;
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
        if (run != vanillaRun || print != vanillaPrint || target.savePath != sharedSavePath(target) ||
            idtech3::startedSettings(target, {}).own != sharedSavePath(target)) {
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

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr,
                     "usage: reluva-tool idtech3 capture-check <release folder> <patched copy> [scratch folder]\n");
        return 2;
    }
    const std::filesystem::path scratch =
        argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::temp_directory_path() / "reluva-idtech3-capture";
    GameTarget base;
    const MetaEngine *meta = findEngine("idtech3");
    if (!meta || !findEliteForce(argv[2], base))
        return 1;
    return captureCheck(*meta, base, argv[3], scratch);
}

const reluva::tool::Commands kCommands(
    "idtech3",
    {
        {"content-check", "<install folder> [scratch folder]",
         "Elite Force under mod profiles of a scratch content system, started as the launcher starts them: what "
         "an empty profile, a test mod (from a package, with a rival's files chosen against) and safe mode play "
         "against no profile, Holomatch run with each, their fingerprints, where the start keeps their settings, "
         "and the install and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <patched copy> [scratch folder]",
         "a copy of Elite Force patched outside Reluva against a release: what is the same, what is kept as a "
         "mod, the official files still missing and the programs left out; the mod kept, and both folders "
         "unchanged after",
         cmdCaptureCheck},
    });

} // namespace
