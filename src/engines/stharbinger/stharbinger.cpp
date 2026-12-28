// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Deep Space Nine - Harbinger (Viacom New Media, 1996, DOS, two
// CDs): the engine's MetaEngine (its name, recognising the game and copying
// it from its CDs, its settings, making an Engine to run it) and its Engine.
// The game itself is Harbinger (harbinger.h) and Game (game/game.h).

#include "common/bytes.h"
#include "common/developer.h"
#include "audio/mixer.h"
#include "common/content_code.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/settings.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/stharbinger/content.h"
#include "engines/stharbinger/detection.h"
#include "engines/stharbinger/harbinger.h"
#include "engines/stharbinger/game/game.h"
#include "engines/stharbinger/platform.h"
#include "engines/stharbinger/translation.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::stharbinger {

namespace {

constexpr const char *kGameId = "ds9harbinger";
constexpr const char *kTitle = "Star Trek: Deep Space Nine - Harbinger";

// The releases it recognises by their files' signatures, as `reluva --hash
// <files...>` prints them. A release not listed is still recognised by the
// files it has (findGameParts), as the game with no release named.
//
// Each entry's files are relative to one CD (or an install) as it is, not
// to the folder added: recogniseRelease looks for them in each part of the
// game found, so a CD is recognised alone, beside the other, or in an
// import (disc1/, disc2/). The files to hash, from disc 1, for each
// release and language the game was sold in: SSE/SSE.ALL (the installer's
// archive: DEEP.EXE, the scripts and the dialogue text are inside it, so
// another build or language changes its size), and SSE/SSE.LST and
// SSE/SSE.CAT (small: where each file inside it starts, and their names).
// DS9/TORPEDOS/CD only says which disc a CD is, the same in every release:
// leave it out.
const std::vector<GameVariant> kVariants = {
    // The English release, from its disc 1.
    {"ds9harbinger",
     "Star Trek: Deep Space Nine - Harbinger",
     "en",
     "dos",
     {{"SSE/SSE.ALL", "0919fbe659e77bf6538441e6636039c6", 2865766},
      {"SSE/SSE.LST", "638945e4fb2e7a965da5b6c26a1b649d", 308},
      {"SSE/SSE.CAT", "73439fbcff8912977f44888eae834f38", 779}}},
};

// The settings (MetaEngine::engineOptions), as kept in reluva.ini.
constexpr const char *kOriginal = "original";
constexpr const char *kMusicVolume = "music_volume";
constexpr const char *kSpeechVolume = "speech_volume";
constexpr const char *kEffectsVolume = "effects_volume";
// Developer settings: not part of the game. A start scene (start_scene, a
// scene's name or CC.ALL slot) has no place in the launcher: it's set in
// reluva.ini.
constexpr const char *kStartScene = "start_scene";
// The viewer's (pages/meta_viewer.cpp): with start_mode=video, start_scene
// names a video for reluva-viewer to play, not a scene.
constexpr const char *kStartMode = "start_mode";
constexpr const char *kDebug = "debug";
constexpr const char *kDebugLevel = "debug_level";

GameOption volumeOption(const char *key, const char *label, const char *tooltip) {
    GameOption o{key, label, tooltip, true, {{"100", "100%"}}};
    for (int p = 0; p <= 200; p += 10)
        if (p != 100)
            o.choices.push_back({std::to_string(p), std::to_string(p) + "%"});
    return o;
}

std::string setting(const GameTarget &target, const char *key) {
    const auto it = target.settings.find(key);
    return it == target.settings.end() ? std::string() : it->second;
}

bool flag(const GameTarget &target, const char *key) {
    const std::string v = setting(target, key);
    return !v.empty() && v != "0";
}

// Where each part goes in a folder Reluva copies the game into: a folder
// per CD, or "install", each found again by findGameParts.
std::string partFolder(const GamePart &part) {
    return part.disc >= 0 ? "disc" + std::to_string(part.disc + 1) : "install";
}

// Every file of a part, to be copied under its partFolder, in name order
// (the same on every system).
void addPart(ImportPlan &plan, const GamePart &part) {
    const std::string to = partFolder(part);
    const size_t first = plan.files.size();
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(part.folder, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec))
            continue;
        const uint64_t size = it->file_size(ec);
        const std::string rel = it->path().lexically_relative(part.folder).generic_string();
        plan.files.push_back(
            {it->path(), to + "/" + std::string(fs::withoutIsoVersion(rel)), size, std::nullopt, std::nullopt});
    }
    std::stable_sort(
        plan.files.begin() + std::ptrdiff_t(first), plan.files.end(),
        [](const ImportPlan::File &a, const ImportPlan::File &b) { return fs::windowsNameLess(a.to, b.to); });
}

std::string describeParts(const std::vector<GamePart> &parts) {
    std::string out;
    for (const GamePart &p : parts) {
        if (!out.empty())
            out += ", ";
        out += p.disc >= 0 ? "disc " + std::to_string(p.disc + 1)
                           : "an installed copy (" + p.folder.filename().string() + ")";
    }
    return out;
}

void addNotes(ImportPlan &plan, const std::vector<GamePart> &parts) {
    plan.notes.clear();
    plan.notes.push_back("Found: " + describeParts(parts) + ".");
    const bool disc1 = std::any_of(parts.begin(), parts.end(), [](const GamePart &p) { return p.disc == 0; });
    const bool disc2 = std::any_of(parts.begin(), parts.end(), [](const GamePart &p) { return p.disc == 1; });
    if (!disc1 || !disc2)
        plan.notes.push_back(std::string("Add disc ") + (disc1 ? "2" : "1") +
                             " too (Add Other Disc...): the game needs both for all of its scenes.");
    plan.incomplete.clear();
    if (!playable(parts))
        plan.notes.push_back("This isn't enough to play yet: the game needs disc 1 (its scene scripts) and the "
                             "data on the discs.");
    if (!disc1 || !disc2)
        plan.incomplete = "Add both of the game's CDs (or copies of them) to import it.";
}

class StharbingerEngine : public Engine {
public:
    StharbingerEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        Options options;
        for (const GamePart &part : findGameParts(_target.path))
            options.paths.push_back(part.folder.string());
        if (options.paths.empty())
            return Error::fail("Harbinger isn't found in " + _target.path.string() + " any more");
        options.original = flag(_target, kOriginal);
        options.debug = developerMode() && flag(_target, kDebug);
        if (!text::equalsIgnoreCase(setting(_target, kStartMode), "video"))
            options.startScene = setting(_target, kStartScene);
        if (!_target.resumeSave.empty()) {
            if (!options.startScene.empty() || text::equalsIgnoreCase(setting(_target, kStartMode), "video"))
                return Error::fail("Continue Game is unavailable with a developer start mode");
            options.resumeSave = _target.resumeSave;
        }
        log::setDebugLevel(options.debug ? std::atoi(setting(_target, kDebugLevel).c_str()) : 0);
        options.content = _target.content;
        if (const auto pack = _target.settings.find("translation-pack"); pack != _target.settings.end())
            options.translation = pack->second;
        if (const auto choice = _target.settings.find("subtitles"); choice != _target.settings.end())
            options.subtitles = choice->second;
        if (!_target.savePath.empty())
            options.translationFolder = _target.savePath / ".reluva-cache" / "translation";
        if (_target.content) {
            std::vector<std::string> printed;
            if (Error err = Resources::runContentScripts(
                    *_target.content, options.paths,
                    {scriptLimits(), "stharbinger", _target.savePath, _target.savePath / ".reluva-cache"},
                    options.scripts, printed))
                return err;
            for (const std::string &line : printed)
                log::warning("Mod script, %s", line.c_str());
            startSettingsFrom(_target.savePath, _target.gameSavePath);
        }

        // The sound: the game's three kinds at the player's volumes.
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        mixer.setTypeVolume(audio::SoundType::kMusic, settings::volume(_target.settings, kMusicVolume));
        mixer.setTypeVolume(audio::SoundType::kSpeech, settings::volume(_target.settings, kSpeechVolume));
        mixer.setTypeVolume(audio::SoundType::kEffects, settings::volume(_target.settings, kEffectsVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioOff { // stops the output before the mixer goes
            System &sys;
            ~AudioOff() { sys.stopAudio(); }
        } audioOff{_sys};

        Platform platform(_sys, audioOut ? &mixer : nullptr, _target.savePath);
        platform.configureInput(_target.settings);
        try {
            Harbinger game(&platform, options);
            game.run();
        } catch (const FatalError &e) {
            log::setDebugLevel(0);
            return Error::fail(e.what());
        }
        log::setDebugLevel(0);
        return Error::success();
    }

private:
    System &_sys;
    GameTarget _target;
};

class StharbingerMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "stharbinger"; }
    const char *name() const override { return kTitle; }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        return gameId == kGameId ? GameTitleInfo{kTitle, "", "", ""} : GameTitleInfo{};
    }

    // DEEP.EXE is a DOS program with no icon, and on the CDs it's packed
    // in SSE/SSE.ALL; the CDs have no icon file. So an installed copy's
    // DEEP.EXE is all there is to name, and the launcher draws an icon of
    // its own (README.md, "Using it").
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"DEEP.EXE", "install/DEEP.EXE"}
                                 : std::vector<std::string>{};
    }

    // Disc 1's readme (README.md, "Using it"): at the top of the CD, and of
    // its copy under disc1/, which an import copies whole. Where an install
    // keeps one isn't recorded.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"README.TXT", "Readme", ""}, {"disc1/README.TXT", "Readme", ""}};
    }

    // Disc 2's scenes are read from it when they're reached, and the game
    // can't ask for it (KNOWN_DIFFERENCES.md): a folder with only disc 1
    // stops partway. An install or extracted copy (no CD's mark) is taken
    // as it is.
    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        if (gameId != kGameId)
            return {};
        const std::vector<GamePart> parts = findGameParts(dir);
        const bool cd = std::any_of(parts.begin(), parts.end(), [](const GamePart &p) { return p.disc >= 0; });
        const bool disc2 = std::any_of(parts.begin(), parts.end(), [](const GamePart &p) { return p.disc == 1; });
        if (!cd || disc2)
            return {};
        return "Harbinger reads its later scenes from its second CD as it plays, and that CD's files aren't in "
               "this folder.";
    }

    // Every archive in each part of the game (each CD, or the install) as
    // its reader takes it (formats/archives.md): its .ALL there, and each
    // offset its .LST gives ascending and within it. Disc 1's installer
    // archive, where the release is known, by its signature too.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        const std::vector<GamePart> parts = findGameParts(dir);
        if (!playable(parts))
            return Error::fail("Harbinger's scene scripts and data aren't in " + dir.string());
        std::vector<FileCheck> checks;
        const FileTest lstTest = [](const std::filesystem::path &lst) -> std::string {
            const auto all = fs::findFile(lst.parent_path(), lst.stem().string() + ".ALL");
            if (!all)
                return "its " + lst.stem().string() + ".ALL is missing";
            std::vector<uint8_t> offsets;
            std::error_code ec;
            const uintmax_t size = std::filesystem::file_size(*all, ec);
            if (ec || !readFile(lst, offsets))
                return "can't be read";
            uint32_t last = 0;
            for (size_t i = 0; i + 4 <= offsets.size(); i += 4) {
                const uint32_t at = readLE32(&offsets[i]);
                if (at < last || at > size)
                    return "doesn't match its .ALL (cut short or damaged)";
                last = at;
            }
            return {};
        };
        static const std::vector<GameVariant> kAnyRelease = {
            {kGameId, kTitle, "", "dos", {{"SSE/SSE.ALL", "", -1}, {"SSE/SSE.LST", "", -1}}}};
        for (const GamePart &part : parts) {
            const std::string prefix =
                part.folder == dir ? "" : part.folder.lexically_relative(dir).generic_string() + "/";
            if (fs::findFile(part.folder, "SSE/SSE.LST"))
                for (FileCheck check : releaseChecks(kVariants, kAnyRelease, kGameId, part.folder)) {
                    check.name = prefix + check.name;
                    checks.push_back(std::move(check));
                }
            for (FileCheck check : filesIn(part.folder, "", {".lst"}, lstTest, true)) {
                check.name = prefix + check.name;
                checks.push_back(std::move(check));
            }
        }
        return verifyFiles(dir, checks);
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        // Enough to play from (disc 1, or an install beside the CDs'
        // data); then which release, by its parts' file signatures where
        // they're known, else by the files it has.
        const std::vector<GamePart> parts = findGameParts(dir);
        if (!playable(parts))
            return {};
        DetectedGame game =
            recogniseRelease(id(), parts, kVariants).value_or(DetectedGame{id(), kGameId, kTitle, "en", "dos"});
        const bool disc1 = std::any_of(parts.begin(), parts.end(), [](const GamePart &p) { return p.disc == 0; });
        const bool disc2 = std::any_of(parts.begin(), parts.end(), [](const GamePart &p) { return p.disc == 1; });
        if (disc1 != disc2)
            game.description += disc1 ? " (disc 1)" : " (disc 2)";
        return {game};
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        const std::vector<GamePart> parts = findGameParts(source);
        if (parts.empty())
            return {};
        ImportPlan plan;
        plan.game = DetectedGame{id(), kGameId, kTitle, "en", "dos"};
        for (const GamePart &part : parts)
            addPart(plan, part);
        addNotes(plan, parts);
        plan.addPatchLabel.clear(); // the game had no patches
        plan.addFolderLabel = "Add Other Disc...";
        plan.addFolderTooltip = "Copy the game's other CD too (or a copy of it)";
        return {plan};
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        std::vector<GamePart> added = findGameParts(file);
        if (added.empty()) {
            message = "not one of Harbinger's CDs, nor a copy of one";
            return false;
        }
        // What the plan has already: the parts it copies, by their folders.
        std::vector<GamePart> parts;
        for (const ImportPlan::File &f : plan.files) {
            const std::string folder = f.to.substr(0, f.to.find('/'));
            if (std::none_of(parts.begin(), parts.end(), [&](const GamePart &p) { return partFolder(p) == folder; })) {
                GamePart p;
                p.disc = folder.rfind("disc", 0) == 0 ? std::atoi(folder.c_str() + 4) - 1 : -1;
                p.folder = folder;
                p.scripts = p.data = true; // as found when planned
                parts.push_back(p);
            }
        }
        bool any = false;
        for (const GamePart &part : added) {
            if (std::any_of(parts.begin(), parts.end(),
                            [&](const GamePart &p) { return partFolder(p) == partFolder(part); }))
                continue;
            addPart(plan, part);
            parts.push_back(part);
            any = true;
        }
        if (!any) {
            message = describeParts(added) + " is being copied already";
            return false;
        }
        addNotes(plan, parts);
        return true;
    }

    // Mods are folders of files read over the game's: it has no mods of its
    // own to switch between.
    // A translation's text is written into the game's files.
    ContentSupport contentSupport() const override { return {true, false, true, true}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        std::vector<std::string> paths;
        for (const GamePart &part : findGameParts(target.path))
            paths.push_back(part.folder.string());
        if (paths.empty())
            return Error::fail("Harbinger isn't found in " + target.path.string());
        if (Error e = releaseFiles(paths, over, files))
            return e;
        adapter = translationAdapter();
        return Error::success();
    }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return stharbinger::officialFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget & /*target*/) const override {
        return contentLayoutFor();
    }
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentScriptCapability);
        return game;
    }
    Error reviewContentCode(const GameTarget & /*target*/, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = reviewContentScripts(session, scriptLimits().scriptBytes, review))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return scriptLimits(); }

    std::vector<GameOption> engineOptions() const override {
        std::vector<GameOption> options = {
            {kOriginal,
             "Play Exactly as the Original",
             "Leaves out what Reluva adds: Esc for the game menu (and back), Y/N/Enter/Esc for its\n"
             "questions, M to close the deck map too, the menu on the very first start, and the\n"
             "menu's own colours behind a saved game's picture.",
             false,
             {}},
            volumeOption(kMusicVolume, "Music Volume", "The action sequences' music and the videos' soundtracks"),
            volumeOption(kSpeechVolume, "Speech Volume", "The conversations and the action sequences' voices"),
            volumeOption(kEffectsVolume, "Effects Volume", "Every other sound"),
        };
        // Developer settings (docs/engines/stharbinger/README.md): not part
        // of the game, for studying it; in developer mode only.
        if (!developerMode())
            return options;
        options.insert(options.end(),
                       {
                           {kDebug,
                            "Developer: Debug Keys",
                            "F2 shows the hotspots, F10 prints the variables that are set, and the title bar\n"
                            "names the scene, the hotspot under the mouse and anything skipped.",
                            false,
                            {}},
                           {kDebugLevel,
                            "Developer: Console Output",
                            "How much the engine prints, with the debug keys on.",
                            true,
                            {{"0", "None"}, {"1", "Some"}, {"2", "More"}, {"3", "All"}}},
                       });
        return options;
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == kGameId;
        if (caps.actionBindings)
            caps.nativeControls = NativeControls::kLauncherOnly; // M, the deck map, is its one key
        caps.resume = gameId == kGameId;
        caps.manualPause = caps.resume;
        caps.minimumSafeFps = 50;
        caps.maximumSafeFps = caps.resume ? 60 : 0;
        if (caps.actionBindings)
            caps.joystickEventMode = JoystickEventMode::kRaw;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        if (target.gameId != kGameId || !setting(target, kStartScene).empty() ||
            text::equalsIgnoreCase(setting(target, kStartMode), "video"))
            return {};
        return Game::localSaves(target.savePath);
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameplayCapabilities(gameId).actionBindings
                   ? input::AdventurePointer::actions(input::PointerCommands::kHarbinger)
                   : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StharbingerEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::stharbinger

namespace reluva {

const MetaEngine &stharbingerMetaEngine() {
    static const stharbinger::StharbingerMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
