// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/filesystem.h"

#include "common/content_fingerprint.h"
#include "common/content_generated.h"
#include "common/content_patch.h"
#include "common/content_search.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/mod_directory_archive.h"
#include "engines/idtech3/eliteforce/translation.h"
#include "engines/idtech3/games.h"
#include "common/zip.h"

#include <algorithm>
#include <fstream>
#include <memory>
#include <set>

namespace reluva::idtech3 {

namespace {

// The first 48 bytes of a mod's description.txt, as they are (to a NUL);
// `fallback` if it's empty.
std::string readDescription(const std::filesystem::path &file, const std::string &fallback) {
    std::ifstream in(file, std::ios::binary);
    char text[48] = {};
    in.read(text, sizeof text);
    if (in.gcount() <= 0)
        return fallback;
    std::string description(text, size_t(in.gcount()));
    return description.substr(0, description.find('\0'));
}

// A folder's files that `keep` takes: single player's DLLs, or a mod's
// patches to them, without the rest of a game folder.
class SomeFiles : public Archive {
public:
    SomeFiles(std::unique_ptr<Archive> inner, std::function<bool(std::string_view)> keep)
        : _inner(std::move(inner)), _keep(std::move(keep)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (std::string &name : _inner->list())
            if (_keep(name))
                out.push_back(std::move(name));
        return out;
    }
    // The stack reads only names it was listed.
    bool has(std::string_view name) const override { return _inner->has(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override { return _inner->read(name, out); }
    Error openReader(std::string_view name, ContentReadBudget budget,
                     std::unique_ptr<ContentReader> &out) const override {
        return _inner->openReader(name, budget, out);
    }
    std::string describe() const override { return _inner->describe(); }

private:
    std::unique_ptr<Archive> _inner;
    std::function<bool(std::string_view)> _keep;
};

} // namespace

Error openGameFolder(const std::filesystem::path &dir, bool modFolder, std::vector<std::string> &warnings,
                     const std::vector<std::string> &skip, std::vector<ContentLayerArchive> &out) {
    std::vector<std::filesystem::path> paks;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (fs::toLower(it->path().extension().string()) == ".pk3" && it->is_regular_file(ec) &&
            std::find(skip.begin(), skip.end(), fs::toLower(it->path().filename().string())) == skip.end())
            paks.push_back(it->path());
    // Compared in upper case (fs::windowsNameLess): that puts '_' after the
    // letters, unlike lower case, and decides which pak overrides which.
    auto name = [](const std::filesystem::path &p) {
        const std::u8string u8 = p.filename().u8string();
        return std::string(u8.begin(), u8.end());
    };
    std::stable_sort(paks.begin(), paks.end(),
                     [&](const auto &a, const auto &b) { return fs::windowsNameLess(name(a), name(b)); });
    if (paks.size() >= kPrioritiesPerGameDir - 2)
        return Error::fail("Too many .pk3 files in " + dir.string());

    std::vector<ContentLayerArchive> opened;
    int rank = 0;
    for (const auto &p : paks) {
        auto zip = std::make_unique<ZipArchive>();
        if (Error err = zip->open(p)) {
            warnings.push_back(err.message);
            continue;
        }
        opened.push_back({std::move(zip), ++rank});
    }

    // The loose files, above the folder's own archives. They include the
    // .pk3 files themselves, which is harmless.
    std::unique_ptr<Archive> loose;
    if (modFolder) {
        auto mod = std::make_unique<ModDirectoryArchive>();
        if (Error err = mod->open(dir))
            return err;
        loose = std::move(mod);
    } else {
        auto plain = std::make_unique<DirectoryArchive>();
        if (Error err = plain->open(dir))
            return err;
        loose = std::move(plain);
    }
    opened.push_back({std::move(loose), kPrioritiesPerGameDir - 2});
    for (auto &entry : opened)
        out.push_back(std::move(entry));
    return Error::success();
}

Error mountGameDir(SearchSet &set, const std::filesystem::path &install, std::string_view gameDir, int layer,
                   std::vector<std::string> &warnings, const std::vector<std::string> &skip) {
    const auto dir = fs::findDirectory(install, gameDir);
    if (!dir)
        return Error::fail("No " + std::string(gameDir) + " folder in " + install.string());
    std::vector<ContentLayerArchive> archives;
    if (Error err = openGameFolder(*dir, false, warnings, skip, archives))
        return err;
    for (auto &entry : archives)
        set.add(std::move(entry.archive), layer * kPrioritiesPerGameDir + entry.rank);
    return Error::success();
}

Error openOfficialLayer(const ContentSearchLayer &layer, std::string_view baseDir, std::vector<std::string> &warnings,
                        std::vector<ContentLayerArchive> &out) {
    // A layer of only single player's DLLs has no game folder.
    const auto dir = fs::findDirectory(layer.folder, baseDir);
    if (!dir)
        return Error::success();
    return openGameFolder(*dir, true, warnings, {}, out);
}

Error officialSinglePlayerDir(const std::vector<OfficialContent> &official, const std::filesystem::path &install,
                              const GameInfo &game, std::optional<std::filesystem::path> &out) {
    ContentExecutable dll;
    if (Error err = contentExecutable(official, kSpGameRole, dll))
        return err;
    if (dll.name.empty())
        out.reset();
    else if (dll.layer.empty())
        out = singlePlayerDir(install, game, false);
    else
        out = dll.path.parent_path();
    return Error::success();
}

Error playedSinglePlayerDir(const std::vector<OfficialContent> &official, const std::filesystem::path &install,
                            const GameInfo &game, bool expansion, std::filesystem::path &out) {
    std::optional<std::filesystem::path> layers;
    if (Error err = officialSinglePlayerDir(official, install, game, layers))
        return err;
    out = layers ? *layers : singlePlayerDir(install, game, expansion);
    return Error::success();
}

Error reviewSinglePlayerPatches(const ContentSession &session, const std::filesystem::path &singlePlayer,
                                const GameInfo &game, ContentCodeReview &review) {
    std::vector<std::string> dlls;
    for (const std::string &dll : {game.spGameDll, game.spUiDll})
        if (!dll.empty())
            dlls.push_back(fs::toLower(dll));
    const auto isDll = [dlls](std::string_view name) {
        return std::find(dlls.begin(), dlls.end(), fs::toLower(name)) != dlls.end();
    };
    ContentStack stack;
    auto folder = std::make_unique<DirectoryArchive>();
    // A game without single player, or an install without its DLLs, has
    // nothing to patch; a mod's patch is then refused as made for nothing.
    if (!singlePlayer.empty() && std::filesystem::is_directory(singlePlayer))
        if (Error e = folder->open(singlePlayer))
            return e;
    if (Error e = stack.add({"base", ContentKind::kBase, std::make_unique<SomeFiles>(std::move(folder), isDll), {}}))
        return e;
    const auto isPatch = [isDll](std::string_view name) { return isDll(contentPatchTarget(name)); };
    for (const ModInfo &mod : session.plan().mountedMods()) {
        auto files = std::make_unique<ModDirectoryArchive>();
        if (Error e = files->open(mod.folder);
            e ||
            (e = stack.add({"mod:" + mod.id, mod.kind, std::make_unique<SomeFiles>(std::move(files), isPatch), {}})))
            return Error::fail(mod.id + ": " + e.message);
    }
    return reviewContentPatches(session, std::move(stack), isDll, review);
}

Error mountGame(SearchSet &set, const std::filesystem::path &install, const std::filesystem::path &home,
                std::string_view baseDir, std::string_view mod, std::vector<std::string> &warnings,
                const std::vector<std::string> &skip, const std::vector<OfficialContent> &official) {
    SearchSet next;
    if (Error err = mountGameDir(next, install, baseDir, 0, warnings, skip))
        return err;
    const auto open = [&](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
        return openOfficialLayer(layer, baseDir, warnings, out);
    };
    if (Error err = mountOfficialContent(official, next, kPrioritiesPerGameDir, kPrioritiesPerGameDir, open))
        return err;
    // The home and mod folders above the layers, as they are above the
    // install; over the game's own, which plays without them.
    const int above = static_cast<int>(official.size());
    const auto mountOver = [&](const std::filesystem::path &root, std::string_view folder, int layer) {
        if (Error err = mountGameDir(next, root, folder, above + layer, warnings))
            warnings.push_back(err.message);
    };
    if (!home.empty() && fs::findDirectory(home, baseDir))
        mountOver(home, baseDir, 1);
    if (!mod.empty()) {
        if (fs::findDirectory(install, mod))
            mountOver(install, mod, 2);
        if (!home.empty() && fs::findDirectory(home, mod))
            mountOver(home, mod, 3);
    }
    set = std::move(next);
    return Error::success();
}

std::string homeCodeContainer(const std::filesystem::path &home, const Archive &archive) {
    const auto relative = std::filesystem::path(archive.describe()).lexically_relative(home);
    return "home:" + fs::toLower(relative.generic_string());
}

namespace {

// A save folder's game folder (`gameDir` in `home`), its game code gated
// by `session`: under a mod profile, what was downloaded runs only once
// the player agreed to it.
void mountHomeDir(SearchSet &set, const std::filesystem::path &home, std::string_view gameDir, int layer,
                  std::vector<std::string> &warnings, const ContentSession &session) {
    const auto dir = fs::findDirectory(home, gameDir);
    std::vector<ContentLayerArchive> archives;
    if (!dir || openGameFolder(*dir, false, warnings, {}, archives))
        return;
    for (auto &entry : archives) {
        const std::string container = homeCodeContainer(home, *entry.archive);
        set.add(gateContentCode(std::move(entry.archive), session, container, isGameCode),
                layer * kPrioritiesPerGameDir + entry.rank);
    }
}

} // namespace

namespace {

// Above a game folder's loose files (openGameFolder).
constexpr int kScriptRank = kPrioritiesPerGameDir - 1;

// The session's files as mountContentGame mounts them; with `top`, only
// the layers up to that one, and no save folder's mod above them.
Error mountUpTo(SearchSet &set, const std::filesystem::path &install, const std::filesystem::path &home,
                std::string_view baseDir, const NativeContentBridge &content, std::vector<std::string> &warnings,
                const std::vector<std::string> &skip, const ScriptFolders &scripts, const std::string *top) {
    if (!content.active())
        return Error::fail("No content session to mount");
    const auto &session = *content.session();
    const auto layers = contentSearchLayers(session).size();
    std::set<std::string> shown;
    for (const ContentSearchLayer &layer : contentSearchLayers(session)) {
        shown.insert(layer.id);
        if (top && layer.id == *top)
            break;
    }
    if (top && !shown.contains(*top))
        return Error::fail(*top + " isn't in the profile");
    // The home folder's mod above the session's layers, and downloads above that.
    if (static_cast<int64_t>(layers + 3) * kPrioritiesPerGameDir > kDownloadPriority)
        return Error::fail("Too many mods for one game");
    SearchSet next;
    if (Error err = mountGameDir(next, install, baseDir, 0, warnings, skip))
        return err;
    if (!home.empty())
        mountHomeDir(next, home, baseDir, 1, warnings, session);
    const auto open = [&](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
        if (!shown.contains(layer.id))
            return Error::success();
        // The game's own code, from what was imported: nothing to agree to.
        if (!layer.mod)
            return openOfficialLayer(layer, baseDir, warnings, out);
        std::vector<ContentLayerArchive> opened;
        if (Error err = openGameFolder(layer.folder, true, warnings, {}, opened))
            return err;
        for (auto &entry : opened)
            out.push_back({gateContentCode(std::move(entry.archive), session, contentCodeContainer(layer, entry.rank),
                                           isGameCode),
                           entry.rank});
        if (const auto it = scripts.find(layer.id); it != scripts.end()) {
            auto written = std::make_unique<ModDirectoryArchive>();
            if (Error err = written->open(it->second))
                return err;
            out.push_back({std::move(written), kScriptRank});
        }
        return Error::success();
    };
    if (Error err =
            mountContentSession(session, next, 2 * kPrioritiesPerGameDir, kPrioritiesPerGameDir, open, &warnings))
        return err;
    const std::string mod = content.current();
    if (!mod.empty() && !home.empty() && !top)
        mountHomeDir(next, home, mod, static_cast<int>(layers) + 2, warnings, session);
    set = std::move(next);
    return Error::success();
}

} // namespace

Error mountContentGame(SearchSet &set, const std::filesystem::path &install, const std::filesystem::path &home,
                       std::string_view baseDir, const NativeContentBridge &content, std::vector<std::string> &warnings,
                       const std::vector<std::string> &skip, const ScriptFolders &scripts) {
    return mountUpTo(set, install, home, baseDir, content, warnings, skip, scripts, nullptr);
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    limits.readBytes = 64 * 1024 * 1024;
    limits.readFiles = 4096;
    limits.writeBytes = 64 * 1024 * 1024;
    limits.writeFiles = 1024;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    limits.writable = [](std::string_view name) {
        const std::string lower = fs::toLower(name);
        // What runs as code, which only the player's agreement may add, and
        // paks, which the game would list but never open from there.
        for (const std::string_view kind :
             {std::string_view(".exe"), std::string_view(".dll"), std::string_view(".qvm"), std::string_view(".pk3"),
              std::string_view(".lua"), kContentPatchSuffix})
            if (lower.ends_with(kind))
                return false;
        return portableContentScriptName(name);
    };
    return limits;
}

Error runContentScripts(const NativeContentBridge &content, const std::filesystem::path &install,
                        const std::filesystem::path &home, std::string_view baseDir, const std::filesystem::path &cache,
                        ScriptFolders &out, std::vector<std::string> &log) {
    if (!content.active())
        return Error::fail("No content session to run scripts in");
    const ContentScriptLimits limits = scriptLimits();
    ScriptFolders written;
    std::vector<std::string> lines;
    for (const ContentApprovedScript &script : content.session()->approvedScripts()) {
        const std::string layer = "mod:" + script.localId;
        std::vector<std::string> warnings;
        auto view = std::make_shared<SearchSet>();
        if (Error e = mountUpTo(*view, install, home, baseDir, content, warnings, {}, written, &layer))
            return Error::fail(script.mod + "'s script: " + e.message);
        const ContentScriptFiles files = contentScriptFiles(view);
        const auto dataFile = contentScriptDataPath(home, script.localId);
        ContentScriptRun run{script.level, limits, &files, {}};
        if (Error e = loadContentScriptData(dataFile, 4 * limits.storedBytes + 64 * 1024, run.data))
            return Error::fail(script.mod + "'s script: " + e.message);
        ContentScriptResult result;
        if (Error e = runContentScript(*script.bytes, std::string(kContentScriptName), run, result))
            return Error::fail(script.mod + "'s script: " + e.message);
        for (const std::string &line : result.log)
            lines.push_back(script.mod + ": " + line);
        if (!result.problem.empty())
            return Error::fail(script.mod + ": " + result.problem);
        if (result.data != run.data)
            if (Error e = saveContentScriptData(dataFile, result.data))
                return Error::fail(script.mod + "'s script: " + e.message);
        if (result.files.empty())
            continue;
        const ContentCacheDescriptor descriptor{"idtech3", "as installed", "1",           "script",
                                                "1",       "files",        script.digest, {}};
        std::filesystem::path kept;
        if (Error e = keepContentFiles(descriptor, result.files, cache, kept))
            return Error::fail(script.mod + "'s script: " + e.message);
        written[layer] = kept;
    }
    out = std::move(written);
    log.insert(log.end(), lines.begin(), lines.end());
    return Error::success();
}

Error reviewGameCode(const ContentSession &session, const std::filesystem::path &home, std::string_view baseDir,
                     ContentCodeReview &out) {
    // Opened as mountContentGame opens them, so a container names the same archive.
    const auto open = [](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &archives) {
        std::vector<std::string> warnings;
        return openGameFolder(layer.folder, true, warnings, {}, archives);
    };
    ContentCodeReview review;
    if (Error err = reviewContentCode(session, open, isGameCode, review))
        return err;
    if (!home.empty()) {
        // The save folder's game folders the session can mount: the base
        // game's, and each native mod's it may switch to.
        std::vector<std::string> folders{std::string(baseDir)};
        NativeContentBridge bridge;
        auto shared = std::make_shared<const ContentSession>(session);
        if (!bridge.bind(shared, nativeModNamer(std::string(baseDir))))
            for (const auto &mod : listContentMods(bridge))
                if (!mod.name.empty())
                    folders.push_back(mod.name);
        for (const auto &folder : folders) {
            const auto dir = fs::findDirectory(home, folder);
            std::vector<std::string> warnings;
            std::vector<ContentLayerArchive> archives;
            if (!dir || openGameFolder(*dir, false, warnings, {}, archives))
                continue;
            for (const auto &entry : archives) {
                const auto relative = std::filesystem::path(entry.archive->describe()).lexically_relative(home);
                reviewLocalCode(*entry.archive, homeCodeContainer(home, *entry.archive),
                                "From the save folder, " + relative.generic_string(), isGameCode, review);
            }
        }
    }
    out = std::move(review);
    return Error::success();
}

bool isGameCode(std::string_view name) {
    return name.size() > 7 && name.substr(0, 3) == "vm/" && name.substr(name.size() - 4) == ".qvm";
}

NativeContentNamer nativeModNamer(std::string baseDir) {
    return [baseDir = std::move(baseDir)](const ModInfo &mod, const std::filesystem::path &folder, std::string &name) {
        std::string folderName;
        if (Error err = nativeContentFolderName(mod, folder, folderName))
            return err;
        name = modFolderName(folderName, baseDir);
        if (name.empty())
            return Error::fail("fs_game can't name a mod in a folder called " + folderName);
        return Error::success();
    };
}

std::string modFolderName(std::string_view value, std::string_view baseDir) {
    if (value.empty() || value[0] == '.' || value.find_first_of("/\\:") != std::string_view::npos ||
        fs::toLower(value) == fs::toLower(baseDir))
        return {};
    return std::string(value);
}

std::filesystem::path modSavePath(const std::filesystem::path &savePath, std::string_view mod) {
    if (savePath.empty() || mod.empty())
        return savePath;
    return savePath / "mods" / std::filesystem::path(std::u8string(mod.begin(), mod.end()));
}

std::string startingMod(const NativeContentBridge &content, std::string_view setting, std::string_view baseDir) {
    return content.active() ? content.current() : modFolderName(setting, baseDir);
}

Error bindContent(const GameTarget &target, const GameInfo &game, ContentGameStart &out) {
    out = {};
    const auto expansion = target.settings.find("expansion");
    out.expansion = expansion == target.settings.end() || expansion->second != "0";
    if (!out.expansion)
        out.skip = {kExpansionPak};
    if (target.content) {
        if (Error err = out.content.bind(target.content, nativeModNamer(game.baseDir))) {
            out = {};
            return err;
        }
        out.patches = target.content->approvedPatches();
    }
    const auto mod = target.settings.find("mod");
    out.mod = startingMod(out.content, mod == target.settings.end() ? "" : mod->second, game.baseDir);
    if (Error err = playedSinglePlayerDir(target.content ? target.content->plan().officialContent() : target.official,
                                          target.path, game, out.expansion, out.singlePlayer)) {
        out = {};
        return err;
    }
    return Error::success();
}

Error startContent(const GameTarget &target, const GameInfo &game, ContentGameStart &out,
                   std::vector<std::string> &log) {
    if (Error err = bindContent(target, game, out))
        return err;
    if (target.content)
        if (Error err = runContentScripts(out.content, target.path, target.savePath, game.baseDir,
                                          target.savePath / "cache", out.scripts, log)) {
            out = {};
            return err;
        }
    return Error::success();
}

Error mountStarted(SearchSet &set, const GameTarget &target, const GameInfo &game, const ContentGameStart &start,
                   std::string_view mod, std::vector<std::string> &warnings, std::optional<text::CodePage> *typed) {
    if (typed)
        typed->reset();
    if (!start.content.active())
        return mountGame(set, target.path, target.savePath, game.baseDir, mod, warnings, start.skip, target.official);
    if (Error err = mountContentGame(set, target.path, target.savePath, game.baseDir, start.content, warnings,
                                     start.skip, start.scripts))
        return err;
    std::vector<std::string> told;
    const Error err = eliteforce::translateMounted(set, start.content.session().get(), {}, &told, typed);
    for (const std::string &line : told)
        log::warning("%s", line.c_str());
    return err;
}

StartedSettings startedSettings(const GameTarget &target, std::string_view mod) {
    StartedSettings out;
    out.own = modSavePath(target.savePath, mod);
    out.from = settingsFolder(out.own, mod, target.savePath, sharedSavePath(target));
    out.launcher = target.settings;
    return out;
}

std::string startedFingerprint(const GameTarget &target, const ContentGameStart &start, std::string_view mod) {
    ContentFingerprint fingerprint;
    Error err;
    if (start.content.active()) {
        err = fingerprintContentSession(*start.content.session(), fingerprint);
    } else {
        std::vector<ContentFingerprintFolder> mods;
        // Its folder in the install, as mountGame finds it.
        if (const auto folder = mod.empty() ? std::nullopt : fs::findDirectory(target.path, mod))
            mods.push_back({std::string(mod), ContentKind::kNativeMod, *folder});
        err = fingerprintGameContent(target.engineId, target.gameId, target.official, mods, fingerprint);
    }
    if (err)
        log::warning("Can't tell what the game's files are, to compare with other players': %s", err.message.c_str());
    return fingerprint.digest;
}

std::string switchedMod(NativeContentBridge &content, std::string_view value, std::string_view baseDir,
                        std::string &refused) {
    refused.clear();
    std::string next = modFolderName(value, baseDir);
    if (!content.active())
        return next;
    if (Error err = content.select(next))
        refused = err.message;
    return content.current();
}

std::string serverModRefusal(const std::function<bool(const std::string &mod)> &allowed, const std::string &serverMod) {
    if (!allowed || allowed(serverMod))
        return {};
    return "This server plays " + (serverMod.empty() ? std::string("the game without mods") : "the mod " + serverMod) +
           ", which the selected mod profile doesn't include";
}

std::filesystem::path settingsFolder(const std::filesystem::path &own, std::string_view gameDir,
                                     const std::filesystem::path &home, const std::filesystem::path &shared) {
    std::filesystem::path from = own;
    if (!gameDir.empty() && !std::filesystem::exists(from / "reluva.cfg"))
        from = home;
    if (!shared.empty() && !std::filesystem::exists(from / "reluva.cfg"))
        from = shared;
    return from;
}

std::vector<ModFolder> listMods(const std::filesystem::path &install, std::string_view baseDir) {
    auto utf8 = [](const std::filesystem::path &p) {
        const std::u8string u8 = p.u8string();
        return std::string(u8.begin(), u8.end());
    };
    std::vector<std::filesystem::path> folders;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(install, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = utf8(it->path().filename());
        if (it->is_directory(ec) && !name.empty() && name[0] != '.' && fs::toLower(name) != fs::toLower(baseDir))
            folders.push_back(it->path());
    }
    std::stable_sort(folders.begin(), folders.end(), [&](const auto &a, const auto &b) {
        return fs::windowsNameLess(utf8(a.filename()), utf8(b.filename()));
    });
    std::vector<ModFolder> out;
    for (const std::filesystem::path &folder : folders) {
        // Only folders with paks of their own.
        bool paks = false;
        for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end && !paks; it.increment(ec))
            paks = fs::toLower(it->path().extension().string()) == ".pk3" && it->is_regular_file(ec);
        if (!paks)
            continue;
        ModFolder mod;
        mod.name = utf8(folder.filename());
        // The first 48 bytes of description.txt, as they are (to a NUL); the
        // folder's name if there's none or it's empty.
        mod.description = mod.name;
        if (const auto file = fs::findFile(folder, "description.txt"))
            mod.description = readDescription(*file, mod.name);
        out.push_back(std::move(mod));
    }
    return out;
}

std::vector<ModFolder> listContentMods(const NativeContentBridge &content) {
    std::vector<ModFolder> out;
    for (const auto &choice : content.choices()) {
        ModFolder mod{choice.nativeName, choice.title};
        if (const auto file = fs::findFile(choice.folder, "description.txt"))
            mod.description = readDescription(*file, choice.title);
        out.push_back(std::move(mod));
    }
    return out;
}

uint32_t packModList(const std::vector<ModFolder> &mods, uint32_t size, std::vector<uint8_t> &out) {
    out.assign(size ? 1 : 0, 0);
    if (!size)
        return 0;
    out.clear();
    uint32_t count = 0;
    for (const ModFolder &mod : mods) {
        // The list ends at the first that doesn't leave more than 2 bytes.
        if (out.size() + mod.name.size() + 1 + mod.description.size() + 1 + 2 >= size)
            break;
        out.insert(out.end(), mod.name.begin(), mod.name.end());
        out.push_back(0);
        out.insert(out.end(), mod.description.begin(), mod.description.end());
        out.push_back(0);
        ++count;
    }
    if (out.empty())
        out.push_back(0);
    return count;
}

} // namespace reluva::idtech3
