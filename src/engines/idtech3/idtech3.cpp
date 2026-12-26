// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// id Tech 3 engine: games built on the Quake III Arena engine, starting
// with Star Trek: Voyager - Elite Force.
//
// Sources: the file formats are documented in docs/engines/idtech3/formats/, from
// the game's own data and from the Quake III Arena source code id Software
// released under the GPL (version 2 or later, so usable in this GPLv3
// project). See CONTRIBUTING.md: never use leaked or unlicensed code.
//
// A game runs in a Session (client/session.h): the Start page, then
// single player or Holomatch, with the game's own code. The data viewer,
// pages showing the game's files, is reluva-viewer's (pages/viewer.cpp).

#include "common/content_patch.h"
#include "common/fs.h"
#include "common/verify.h"
#include "common/zip.h"
#include "engines/engine.h"
#include "engines/idtech3/client/session.h"
#include "engines/idtech3/eliteforce/translation.h"
#include "engines/idtech3/client/sp_play_page.h"
#include "engines/idtech3/client/player_input.h"
#include "engines/idtech3/filesystem.h"
#include "engines/idtech3/games.h"

#include <memory>

namespace reluva {

namespace {

using namespace idtech3;

// How many paks and saved games an import brings.
std::string countNote(const ImportPlan &plan) {
    size_t paks = 0;
    size_t saves = 0;
    for (const ImportPlan::File &f : plan.files) {
        const std::string to = fs::toLower(f.to);
        paks += to.size() > 4 && to.compare(to.size() - 4, 4, ".pk3") == 0;
        saves += to.find("/saves/") != std::string::npos;
    }
    return std::to_string(paks) + " pak file" + (paks == 1 ? "" : "s") +
           (saves ? ", " + std::to_string(saves) + " saved game" + (saves == 1 ? "" : "s") : std::string());
}

class IdTech3MetaEngine : public MetaEngine {
public:
    const char *id() const override { return "idtech3"; }
    const char *name() const override { return "id Tech 3"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == "stvef" ? std::vector<std::string>{"stvoy.exe"} : std::vector<std::string>{};
    }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), detectionTable(), dir);
        if (found.empty())
            found = detectFromTable(id(), fallbackTable(), dir);
        // With the patch level and what's missing: "... (1.2)".
        for (DetectedGame &g : found)
            if (const GameInfo *game = findGame(g.gameId))
                g.description += " (" + describeRelease(dir, *game).summary + ")";
        return found;
    }

    // The help an install made by its setup has, as web pages
    // (docs/engines/idtech3/games/stvef/README.md).
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != "stvef")
            return {};
        return {{"Extras/Help/Help/Default.htm", "Help (opens in the web browser)", ""}};
    }

    // The release's files, and every pak the game mounts (filesystem.cpp),
    // each file in it read back against its CRC.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        auto checks = releaseChecks(detectionTable(), fallbackTable(), gameId, dir);
        for (auto &check : filesIn(dir, "baseEF", {".pk3"}, archiveTest<ZipArchive>()))
            checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    std::vector<GameOption> options(const std::string &gameId, const std::filesystem::path &dir) const override {
        const GameInfo *game = findGame(gameId);
        if (!game)
            return {};
        std::vector<GameOption> out;
        // With the Expansion Pack there: whether to use it (an entry each,
        // the same folder added twice, gives both versions).
        if (describeRelease(dir, *game).expansion)
            out.push_back({"expansion",
                           "Use the Expansion Pack",
                           "Its maps, Virtual Voyager and holodeck missions, and its menus' options.\n"
                           "Off: the game as patch 1.2 left it, for matches with players without it.",
                           true,
                           {}});
        // The mods beside the game's folder: which to play, as the
        // original's +set fs_game (the menus' Mods screens change it too).
        const std::vector<ModFolder> mods = listMods(dir, game->baseDir);
        if (!mods.empty()) {
            GameOption mod{"mod",
                           "Mod",
                           "A mod in the game's folder to play: its files over the game's, its own saved games\n"
                           "and settings. The Mods screens in the game's menus change it while it runs.",
                           true,
                           {{"", "None"}}};
            for (const ModFolder &m : mods) {
                // Its description on one line, if it says more than its name.
                std::string text;
                for (const char c : m.description)
                    text += static_cast<unsigned char>(c) < 32 ? ' ' : c;
                while (!text.empty() && text.back() == ' ')
                    text.pop_back();
                mod.choices.emplace_back(m.name, text.empty() || text == m.name ? m.name : m.name + " - " + text);
            }
            out.push_back(std::move(mod));
        }
        return out;
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        const auto *game = findGame(gameId);
        if (!game || gameId != "stvef")
            return {};
        const auto release = describeRelease(dir, *game);
        return {game->name, release.expansion ? "Expansion Pack" : "", release.patch, ""};
    }

    GameAddons addons(const std::string &gameId, const std::filesystem::path &dir) const override {
        const auto *game = findGame(gameId);
        if (!game || gameId != "stvef")
            return {};
        const Release release = describeRelease(dir, *game);
        return {release.patch == "1.2" ? AddonStatus::kInstalled : AddonStatus::kAvailable,
                release.expansion ? AddonStatus::kInstalled : AddonStatus::kAvailable};
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        // The game's folder (baseEF) under the folder picked: an install
        // (its folder), the CD (SETUP/BaseEF), or the game folder itself;
        // the first that holds the game. What Reluva needs of it: the
        // game folder's paks, the players' saved games and recordings,
        // the CD key files; beside it, single player's game code.
        for (const GameInfo &game : games()) {
            std::vector<std::filesystem::path> roots{source};
            if (const auto setup = fs::findDirectory(source, "SETUP"))
                roots.push_back(*setup);
            if (fs::toLower(source.filename().string()) == fs::toLower(game.baseDir))
                roots.push_back(source.parent_path());
            for (const std::filesystem::path &root : roots) {
                const auto found = detect(root);
                const auto base = fs::findDirectory(root, game.baseDir);
                if (!base)
                    continue;
                for (const DetectedGame &g : found) {
                    if (g.gameId != game.gameId)
                        continue;
                    ImportPlan plan;
                    plan.game = g;
                    auto add = [&](const std::filesystem::path &from, const std::string &to) {
                        std::error_code ec;
                        const auto size = std::filesystem::file_size(from, ec);
                        if (!ec)
                            plan.files.push_back({from, to, size, std::nullopt, std::nullopt});
                    };
                    // Files in a folder with one of `extensions` (lower case).
                    auto addAll = [&](const std::filesystem::path &dir, const std::string &to,
                                      std::initializer_list<const char *> extensions) {
                        std::error_code ec;
                        for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
                            if (!it->is_regular_file(ec))
                                continue;
                            const std::string ext = fs::toLower(it->path().extension().string());
                            for (const char *e : extensions)
                                if (ext == e)
                                    add(it->path(), to + it->path().filename().string());
                        }
                    };
                    const std::string baseTo = game.baseDir + "/";
                    addAll(*base, baseTo, {".pk3", ".key"});
                    if (const auto saves = fs::findDirectory(*base, "saves"))
                        addAll(*saves, baseTo + "saves/", {".sav"});
                    if (const auto demos = fs::findDirectory(*base, "demos"))
                        addAll(*demos, baseTo + "demos/", {".efdemo", ".dm_24"});
                    const Release release = describeRelease(root, game);
                    // Single player's code; the Expansion Pack's kept apart
                    // (expansion/), so the game can be run without it too.
                    for (const std::string &dll : {game.spGameDll, game.spUiDll})
                        if (!dll.empty())
                            if (const auto path = fs::findFile(root, dll))
                                add(*path, (isExpansionDll(*path) ? "expansion/" : "") + fs::toLower(dll));
                    plan.notes.push_back("Patch level " + release.patch +
                                         (release.patch == "1.0" ? " (as on the CD; online play needs 1.2)" : ""));
                    if (!release.singlePlayer && release.expansionSinglePlayer)
                        plan.notes.push_back("Single player only with the Expansion Pack (the 1.x code isn't there: "
                                             "add patch 1.2 to have it without)");
                    else if (!release.singlePlayer)
                        plan.notes.push_back("No single player: " + game.spGameDll + " and " + game.spUiDll +
                                             " weren't found beside " + base->filename().string());
                    else if (!release.singlePlayerPatch.empty())
                        plan.notes.push_back("Single player " + release.singlePlayerPatch);
                    plan.notes.push_back(countNote(plan));
                    // A patch beside it (eliteforcepatch1_2.exe in the
                    // folder picked) is applied as it's copied.
                    std::error_code ec;
                    for (std::filesystem::directory_iterator it(source, ec), end; !ec && it != end; it.increment(ec)) {
                        std::string ignored;
                        if (it->is_regular_file(ec) && fs::toLower(it->path().extension().string()) == ".exe")
                            addToImport(plan, it->path(), ignored);
                    }
                    return {plan};
                }
            }
        }
        return {};
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        const GameInfo *game = findGame(plan.game.gameId);
        std::error_code ec;
        if (game && std::filesystem::is_directory(file, ec))
            return addExpansion(plan, *game, file, message);
        // A patch's installer: the files it holds that Reluva uses, told
        // by their signatures, in place of the plan's.
        const auto &wanted = game ? patchFiles(*game) : std::vector<PatchFile>{};
        if (wanted.empty()) {
            message = "Reluva doesn't know this game's patches";
            return false;
        }
        std::vector<WiseStream> streams;
        if (Error err = readWiseInstaller(file, streams)) {
            message = err.message;
            return false;
        }
        std::string patch;
        int found = 0;
        for (const WiseStream &s : streams)
            for (const PatchFile &f : wanted) {
                if (int64_t(s.size) != f.size || s.headMd5 != f.md5)
                    continue;
                std::erase_if(plan.files,
                              [&](const ImportPlan::File &p) { return fs::toLower(p.to) == fs::toLower(f.to); });
                plan.files.push_back({file, f.to, s.size, s, std::nullopt});
                ++found;
                if (std::string(f.patch) > patch)
                    patch = f.patch;
            }
        if (patch.empty()) {
            message = file.filename().string() + " isn't a patch Reluva knows for " + game->name;
            return false;
        }
        // The plan now gives that patch level (and single player, which
        // the patch brings).
        const bool expansion = plan.game.description.find("Expansion Pack") != std::string::npos;
        if (const size_t at = plan.game.description.rfind(" ("); at != std::string::npos)
            plan.game.description = plan.game.description.substr(0, at);
        plan.game.description += " (" + patch + (expansion ? " + Expansion Pack" : "") + ")";
        std::erase_if(plan.notes, [](const std::string &n) {
            return n.rfind("Patch level", 0) == 0 || n.rfind("No single player", 0) == 0 ||
                   n.rfind("Single Player", 0) == 0;
        });
        // (Its DLLs are single player's 1.x code, beside any Expansion
        // Pack's.)
        plan.notes.insert(plan.notes.begin(), "Patch " + patch + " applied from " + file.filename().string() + " (" +
                                                  std::to_string(found) + " files)");
        for (std::string &n : plan.notes)
            if (n.find(" pak file") != std::string::npos)
                n = countNote(plan);
        message.clear();
        return true;
    }

    // The Expansion Pack, from its CD (Setup/baseef: pak1 and pak2 as
    // patch 1.2's, pak3 its own; its single-player code in Setup/) or an
    // install it was added to.
    bool addExpansion(ImportPlan &plan, const GameInfo &game, const std::filesystem::path &folder,
                      std::string &message) const {
        std::vector<std::filesystem::path> roots{folder};
        if (const auto setup = fs::findDirectory(folder, "Setup"))
            roots.push_back(*setup);
        for (const std::filesystem::path &root : roots) {
            const auto base = fs::findDirectory(root, game.baseDir);
            const auto pak = base ? fs::findFile(*base, kExpansionPak) : std::nullopt;
            if (!pak || !isExpansionPak(*pak))
                continue;
            auto replace = [&](const std::filesystem::path &from, const std::string &to) {
                std::erase_if(plan.files,
                              [&](const ImportPlan::File &p) { return fs::toLower(p.to) == fs::toLower(to); });
                std::error_code e;
                plan.files.push_back({from, to, std::filesystem::file_size(from, e), std::nullopt, std::nullopt});
            };
            bool patched = false;
            std::error_code e;
            for (std::filesystem::directory_iterator it(*base, e), end; !e && it != end; it.increment(e)) {
                const std::string name = fs::toLower(it->path().filename().string());
                if (it->is_regular_file(e) && (it->path().extension() == ".pk3" || name.ends_with(".pk3") ||
                                               name == "efq3.key" || name == "expefq3.key")) {
                    replace(it->path(), game.baseDir + "/" + it->path().filename().string());
                    patched |= name == "pak2.pk3";
                }
            }
            for (const std::string &dll : {game.spGameDll, game.spUiDll})
                if (const auto path = fs::findFile(root, dll); path && isExpansionDll(*path))
                    replace(*path, "expansion/" + fs::toLower(dll));
            // The description and notes: with it now.
            std::string summary;
            if (const size_t at = plan.game.description.rfind(" ("); at != std::string::npos) {
                summary = plan.game.description.substr(at + 2, plan.game.description.size() - at - 3);
                plan.game.description = plan.game.description.substr(0, at);
            }
            std::string patch = summary.substr(0, summary.find_first_of(" ,"));
            if (patched)
                patch = "1.2";
            plan.game.description += " (" + patch + " + Expansion Pack)";
            std::erase_if(plan.notes, [](const std::string &n) { return n.rfind("Patch level", 0) == 0; });
            plan.notes.insert(plan.notes.begin(), "Expansion Pack from " + folder.filename().string() +
                                                      (patched ? " (with patch 1.2's paks)" : ""));
            for (std::string &n : plan.notes)
                if (n.find(" pak file") != std::string::npos)
                    n = countNote(plan);
            message.clear();
            return true;
        }
        message = "the Expansion Pack isn't found in " + folder.filename().string();
        return false;
    }

    // Mod folders and fs_game mods both, through a launch session
    // (mountContentGame, NativeContentBridge). A translation's text is
    // written into copies of its tables, searched before every archive.
    ContentSupport contentSupport() const override { return {true, true, true}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        const GameInfo *game = findGame(target.gameId);
        if (!game || game->gameId != "stvef")
            return Error::fail("No Elite Force in " + target.path.string());
        std::vector<OfficialContent> official = target.official;
        for (const std::filesystem::path &folder : over) {
            OfficialContent layer;
            layer.id = "over:" + folder.string();
            layer.folder = folder;
            official.push_back(std::move(layer));
        }
        auto set = std::make_shared<SearchSet>();
        std::vector<std::string> warnings;
        if (Error e = mountGame(*set, target.path, {}, game->baseDir, {}, warnings, {}, official))
            return e;
        files = eliteforce::textFiles(std::move(set));
        adapter = eliteforce::translationAdapter();
        return Error::success();
    }
    // Holomatch runs mods' QVMs, single player their patches to its DLLs,
    // and the game their scripts as it starts, once the player has agreed
    // to each. The release its folder is (its paks' signatures), which
    // official layers then build on.
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentCodeCapability);
        game.capabilities.emplace_back(kContentPatchCapability);
        game.capabilities.emplace_back(kContentScriptCapability);
        if (const GameInfo *info = findGame(target.gameId); info && info->gameId == "stvef") {
            const std::string release = releaseId(describeRelease(target.path, *info));
            game.release = release;
            game.graph.releases = {{release, {}, {}, {}}};
            game.evidence.baseRelease = release;
        }
        return game;
    }
    // Its 1.2 patch and Expansion Pack, kept as layers in place of the
    // *Use the Expansion Pack* setting.
    std::vector<OfficialLayerSplit> officialLayersIn(const GameTarget &target,
                                                     std::vector<std::string> &played) const override {
        const GameInfo *game = findGame(target.gameId);
        if (!game) {
            played.clear();
            return {};
        }
        const auto setting = target.settings.find("expansion");
        const bool expansion = setting == target.settings.end() || setting->second != "0";
        return idtech3::officialLayersIn(target.path, *game, expansion, played);
    }
    AddonLayers addonLayers(const std::string &gameId) const override {
        if (gameId != "stvef")
            return {};
        return {kPatchLayer, kExpansionLayer};
    }
    Error addOnLayers(const GameTarget &target, const ImportPlan &plan, bool expansion,
                      std::vector<OfficialLayerPlan> &out) const override {
        const GameInfo *game = findGame(target.gameId);
        if (!game)
            return Error::fail("Not a game of this engine's");
        return idtech3::addOnLayers(std::make_shared<const ImportPlan>(plan), *game,
                                    describeRelease(target.path, *game), expansion, out);
    }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        const GameInfo *game = findGame(gameId);
        return game ? idtech3::officialFiles(*game) : std::vector<FileSignature>{};
    }
    std::vector<std::string> secretFiles(const std::string &gameId) const override {
        const GameInfo *game = findGame(gameId);
        return game ? idtech3::secretFiles(*game) : std::vector<std::string>{};
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        const GameInfo *game = findGame(target.gameId);
        return game ? idtech3::contentLayout(*game) : std::nullopt;
    }
    // And what servers sent into the profile's save folder, the patches
    // to the DLLs single player would run, and the mods' scripts.
    Error reviewContentCode(const GameTarget &target, const ContentSession &session,
                            ContentCodeReview &out) const override {
        const GameInfo *game = findGame(target.gameId);
        ContentCodeReview review;
        if (Error e = reviewGameCode(session, target.savePath, game ? game->baseDir : games().front().baseDir, review))
            return e;
        if (game) {
            const auto setting = target.settings.find("expansion");
            const bool expansion = setting == target.settings.end() || setting->second != "0";
            std::filesystem::path singlePlayer;
            if (Error e = playedSinglePlayerDir(session.plan().officialContent(), target.path, *game, expansion,
                                                singlePlayer);
                e || (e = reviewSinglePlayerPatches(session, singlePlayer, *game, review)))
                return e;
        }
        if (Error e = reviewContentScripts(session, scriptLimits().scriptBytes, review))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return scriptLimits(); }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "stvef";
        if (caps.actionBindings)
            caps.nativeControls = NativeControls::kSynced;
        caps.resume = caps.actionBindings;
        caps.manualPause = caps.actionBindings;
        caps.minimumSafeFps = 60;
        caps.maximumSafeFps = caps.actionBindings ? 120 : 0;
        if (caps.actionBindings)
            caps.joystickEventMode = JoystickEventMode::kRaw;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        return SpPlayPage::localSaves(target);
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameplayCapabilities(gameId).actionBindings ? PlayerInput::inputActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<Session>(system, target);
    }
};

} // namespace

const MetaEngine &idTech3MetaEngine() {
    static const IdTech3MetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
