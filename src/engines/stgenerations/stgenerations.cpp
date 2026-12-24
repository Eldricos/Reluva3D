// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Generations (MicroProse, 1997, Windows, two CDs): the engine's
// MetaEngine (its name, recognising the game and copying it with its CDs,
// its settings, making an Engine to run it) and its Engine. The game itself
// is Generations (game/generations.h), ported from STG-Engine; its data
// viewer is in pages/, for reluva-viewer.

#include "audio/mixer.h"
#include "common/developer.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/native_binding_sync.h"
#include "common/settings.h"
#include "common/text.h"
#include "common/verify.h"
#include "common/zip.h"
#include "engines/engine.h"
#include "engines/stgenerations/debug.h"
#include "engines/stgenerations/detection.h"
#include "engines/stgenerations/formats/resources.h"
#include "engines/stgenerations/game/controls.h"
#include "engines/stgenerations/game/generations.h"
#include "engines/stgenerations/game/progress.h"
#include "engines/stgenerations/platform.h"
#include "engines/stgenerations/play_files.h"
#include "engines/stgenerations/stgenerations.h"

#include <algorithm>
#include <cstdlib>
#include <set>

namespace reluva::stgenerations {

namespace {

constexpr const char *kGameId = "stgenerations";

// The releases it recognises by their files' signatures, as `reluva --hash
// <files...>` prints them, relative to the installed game. A release not
// listed is still recognised by its executable (detectInstall), as one
// Reluva doesn't know.
const std::vector<GameVariant> kVariants = {
    // The 2 CD Windows release, installed. English, as its README is; no
    // other language's copy has been seen.
    {kGameId,
     "Star Trek: Generations",
     "en",
     "windows",
     {{"sgens.exe", "5044cd4e8cd2ef067dc79d86b38cc44d", 1571328},
      {"DATA/COMMON.DAT", "fc40c9b9bf0dad97830037a4d7a7483f", 11410717}}},
};

// The settings (MetaEngine::engineOptions), as kept in reluva.ini. The
// game's own menu changes the first five; what it sets is kept in the
// game's folder and wins over these from then on.
constexpr const char *kMusicVolume = "music_volume";
constexpr const char *kEffectsVolume = "effects_volume";
constexpr const char *kSpeechVolume = "speech_volume";
constexpr const char *kDifficulty = "difficulty";
constexpr const char *kSubtitles = "subtitles";
// Developer settings: not part of the game. The story's section to start
// at (story=..., story=list names them), a space combat to start in
// (combat=1..), and the CDs' folders when they aren't in the game's
// (cd1=..., cd2=...) have no place in the launcher: they're set in
// reluva.ini.
constexpr const char *kStory = "story";
constexpr const char *kCombat = "combat";
constexpr const char *kCd1 = "cd1";
constexpr const char *kCd2 = "cd2";
constexpr const char *kDebugLevel = "debug_level";
constexpr const char *kDebugChannels = "debug_channels";
// For tests: saved games dated this, not by the clock.
constexpr const char *kFixedSaveDate = "fixed_save_date";

GameOption volumeOption(const char *key, const char *label, const char *tooltip) {
    // The original's default is three quarters of the way up.
    GameOption o{key, label, tooltip, true, {{"75", "75%"}}};
    for (int p = 0; p <= 100; p += 5)
        if (p != 75)
            o.choices.push_back({std::to_string(p), std::to_string(p) + "%"});
    return o;
}

std::string setting(const GameTarget &target, const char *key) {
    const auto it = target.settings.find(key);
    return it == target.settings.end() ? std::string() : it->second;
}

int percent(const GameTarget &target, const char *key, int fallback) {
    const std::string v = setting(target, key);
    if (v.empty())
        return fallback;
    return std::clamp(std::atoi(v.c_str()), 0, 100);
}

// The game, as the launcher's settings set it up.
Options optionsFor(const GameTarget &target) {
    Options o;
    o.gameDir = target.path;
    o.description = target.description;
    bool unknown = false;
    detectInstall("stgenerations", kVariants, target.path, &unknown);
    o.unknownVariant = unknown;
    const std::string cd1 = setting(target, kCd1);
    const std::string cd2 = setting(target, kCd2);
    o.cd1 = cd1;
    o.cd2 = cd2;
    o.story = setting(target, kStory);
    o.combat = std::atoi(setting(target, kCombat).c_str());
    o.resumeSave = target.resumeSave;
    o.achievements = target.achievements;
    o.fixedSaveDate = setting(target, kFixedSaveDate);
    // Percent to the game's 0..256 volumes.
    o.musicVolume = percent(target, kMusicVolume, 75) * 256 / 100;
    o.effectsVolume = percent(target, kEffectsVolume, 75) * 256 / 100;
    o.speechVolume = percent(target, kSpeechVolume, 75) * 256 / 100;
    const std::string difficulty = setting(target, kDifficulty);
    if (!difficulty.empty())
        o.difficulty = std::clamp(std::atoi(difficulty.c_str()), 0, 2);
    const std::string subtitles = setting(target, kSubtitles);
    if (!subtitles.empty())
        o.subtitles = subtitles != "0";
    return o;
}

class StgenerationsEngine : public Engine {
public:
    StgenerationsEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        return runGame(_sys, _target, [](Platform *platform, Options options) {
            return std::make_unique<Generations>(platform, std::move(options));
        });
    }

private:
    System &_sys;
    GameTarget _target;
};

class StgenerationsMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "stgenerations"; }
    const char *name() const override { return "Star Trek: Generations"; }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        return gameId == kGameId ? GameTitleInfo{"Star Trek: Generations", "", "", ""} : GameTitleInfo{};
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == "stgenerations" ? std::vector<std::string>{"sgens.exe"} : std::vector<std::string>{};
    }

    // The setup copies the CD's README.TXT beside sgens.exe and opens it in
    // Notepad (SETUP.INS); the import copies it too.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"readme.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        std::vector<DetectedGame> found = detectInstall(id(), kVariants, dir);
        // Without its CDs the game has no story to play: say so.
        if (!found.empty() && !missingParts(kGameId, dir, {}).empty())
            found.front().description += " (without its CDs: import it with them to play)";
        return found;
    }

    // As the game looks for its files when it starts: the install's, then
    // its CDs' where the entry's cd1/cd2 say, else in the folder's disc1/
    // and disc2/, as an import keeps them.
    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> &settings) const override {
        if (gameId != kGameId)
            return {};
        const auto cd = [&](const char *key) {
            const auto it = settings.find(key);
            return it == settings.end() ? std::filesystem::path() : std::filesystem::path(it->second);
        };
        ResourceManager resources;
        resources.addSearchPaths(dir, cd(kCd1), cd(kCd2));
        if (resources.missingDataFiles().empty())
            return {};
        return "Star Trek: Generations reads its story, space combat, music and movies from its two CDs as it runs, "
               "and their files aren't in this folder.";
    }

    // The release's files, each data file the installer copies to DATA
    // (resources.cpp), and in an import the CDs' files too, each the copy the
    // game reads (ResourceManager::addSearchPaths). CDs found through the
    // entry's settings aren't seen here, so without disc1/ and disc2/ only
    // the install is checked.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        // An unlisted release is known by its program alone (detectInstall).
        static const std::vector<GameVariant> kByName = {{kGameId, "", "", "", {{"DATA/COMMON.DAT", "", -1}}}};
        auto checks = releaseChecks(kVariants, kByName, gameId, dir);
        for (const DataFileLocation *f = dataFiles(); f->name; f++)
            if (f->installed)
                checks.push_back({std::string("DATA/") + f->name, archiveTest<ZipArchive>()});
        if (!fs::findDirectory(dir, "disc1") && !fs::findDirectory(dir, "disc2"))
            return verifyFiles(dir, checks);
        for (const DataFileLocation *f = dataFiles(); f->name; f++) {
            if (f->installed)
                continue;
            // Missing everywhere, it's named on the first disc that has it.
            std::string where = std::string(f->onDisc1 ? "disc1" : "disc2") + "/GENS/" + f->name;
            for (const char *folder : {"DATA/", "disc1/GENS/", "disc2/GENS/"})
                if (fs::findFile(dir, std::string(folder) + f->name)) {
                    where = std::string(folder) + f->name;
                    break;
                }
            const bool archive = text::hasSuffixIgnoreCase(f->name, ".dat") || text::matchGlob(f->name, "MUSIC.?");
            checks.push_back({where, archive ? archiveTest<ZipArchive>() : FileTest()});
        }
        return verifyFiles(dir, checks);
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        const std::vector<GamePart> parts = findGameParts(source);
        if (parts.empty())
            return {};
        ImportPlan plan;
        plan.game = DetectedGame{id(), kGameId, "Star Trek: Generations", "en", "windows"};
        for (const GamePart &part : parts)
            addPartToImport(plan, part);
        noteImport(plan);
        plan.addPatchLabel.clear(); // the game had no patches
        plan.addFolderLabel = "Add CD or Installed Game...";
        plan.addFolderTooltip =
            "Copy one of the game's CDs too (or a copy of it), or the game as its setup installed it";
        return {plan};
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        const std::vector<GamePart> parts = findGameParts(file);
        if (parts.empty()) {
            message = "not one of Star Trek: Generations' CDs, nor the game as its setup installed it";
            return false;
        }
        const size_t before = plan.files.size();
        for (const GamePart &part : parts)
            addPartToImport(plan, part);
        if (plan.files.size() == before) {
            message = "its files are being copied already";
            return false;
        }
        noteImport(plan);
        return true;
    }

    std::vector<GameOption> engineOptions() const override {
        std::vector<GameOption> options = {
            volumeOption(kMusicVolume, "Music Volume", "The music, and the movies' soundtracks"),
            volumeOption(kEffectsVolume, "Effects Volume", "Every other sound"),
            volumeOption(kSpeechVolume, "Speech Volume",
                         "The crew's voices (the game's menu sets it with the effects)"),
            {kDifficulty,
             "Difficulty",
             "As the game's Settings set it, until they do",
             true,
             {{"1", "Lieutenant"}, {"0", "Captain"}, {"2", "Ensign"}}},
            {kSubtitles, "Subtitles", "The crew's words written under the picture", true, {}},
        };
        // Developer settings (docs/engines/stgenerations/README.md): not
        // part of the game, for studying it; in developer mode only.
        if (!developerMode())
            return options;
        options.insert(options.end(), {
                                          {kDebugLevel,
                                           "Developer: Console Output",
                                           "Messages on the console as the game runs",
                                           true,
                                           {{"0", "None"}, {"1", "Some"}, {"2", "More"}, {"3", "Everything"}}},
                                          {kDebugChannels,
                                           "Developer: About",
                                           "Which topics the console output covers (with it on)",
                                           true,
                                           {{"", "Warnings Only"},
                                            {"resources,scripts,sound", "Everything"},
                                            {"resources", "Files and Archives"},
                                            {"scripts", "The Missions' Scripts"},
                                            {"sound", "Sound"}}},
                                      });
        return options;
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == kGameId;
        if (caps.actionBindings)
            caps.nativeControls = NativeControls::kSynced;
        caps.resume = caps.actionBindings;
        caps.manualPause = caps.actionBindings;
        if (caps.actionBindings)
            caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.fpsRestriction = "Generations paces itself at 60 frames a second, and its punch moves on at most one "
                              "picture a frame, so a lower cap would slow it.";
        caps.achievementFacts = progressFacts();
        return caps;
    }

    std::vector<std::string> fairPlayProblems(const GameTarget &target) const override {
        if (target.gameId != kGameId)
            return MetaEngine::fairPlayProblems(target);
        std::vector<std::string> problems =
            alteredPlayFiles(playFiles(target.path, setting(target, kCd1), setting(target, kCd2)), playReleases());
        // Read from reluva.ini whatever the build.
        if (!setting(target, kStory).empty() || std::atoi(setting(target, kCombat).c_str()) > 0)
            problems.push_back("Its story or combat setting is set, in reluva.ini.");
        return problems;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        if (target.gameId != kGameId || !setting(target, kStory).empty() ||
            std::atoi(setting(target, kCombat).c_str()) > 0)
            return {};
        return Generations::localSaves(target.savePath);
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        if (!gameplayCapabilities(gameId).actionBindings)
            return {};
        auto actions = input::AdventurePointer::actions(true);
        const auto controls = controlActions();
        actions.insert(actions.end(), controls.begin(), controls.end());
        return actions;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StgenerationsEngine>(system, target);
    }
};

} // namespace

Error runGame(System &system, const GameTarget &target, const MakeGame &make) {
    if (developerMode()) {
        log::setDebugLevel(std::atoi(setting(target, kDebugLevel).c_str()));
        for (const std::string &channel : text::split(setting(target, kDebugChannels), ','))
            if (!text::trim(channel).empty())
                enableDebugChannel(text::trim(channel));
    }

    audio::Mixer mixer(system.audioRate());
    mixer.setMasterVolume(settings::volume(target.settings, settings::kMasterVolume));
    // No sound card shouldn't stop anyone playing.
    const Error audioErr = audio::startMixerOutput(system, mixer);
    if (audioErr)
        log::warning("No sound: %s", audioErr.message.c_str());
    // Two-way synchronization with the Controls screen's maps, opted into
    // per target: as play starts, then once it's over.
    auto settings = target.settings;
    bool blocked = false;
    auto synchronize = [&](bool entering) {
        if (blocked || !target.bindingConfig || target.gameId != kGameId || target.savePath.empty() ||
            target.bindingConfig->get(target.target, "native_binding_sync") != "1")
            return;
        const auto actions = controlActions();
        Config &config = *target.bindingConfig;
        input::ConfigBindingAdapter launcher(config, target.target, actions);
        KeyMapBindingAdapter native(target.savePath);
        native.preferOrder(launcher.readBindings());
        if (!input::synchronizeNativeBindings(config, target.target, actions, native, entering, blocked) || !entering)
            return;
        // Bindings both sides now hold are the game's to play.
        settings = config.settingsFor(target.target);
        std::set<std::string> invalid;
        input::useAcknowledgedNativeBindings(settings, launcher.readBaseline(invalid), native.readBindings());
    };
    synchronize(true);
    Options options = optionsFor(target);
    std::vector<std::pair<std::string, std::vector<std::string>>> controls;
    for (const auto &action : controlTable()) {
        const auto key = std::string("binding.") + action.context + "." + action.id;
        std::vector<std::string> unmapped; // what a key map can't hold
        if (const auto found = settings.find(key); found != settings.end()) {
            options.bindings[key] = found->second;
            for (const auto &token : input::bindings(found->second))
                if (tokenVirtualKey(token) < 0)
                    unmapped.push_back(token);
        }
        controls.emplace_back(std::string(action.context) + "." + action.id, std::move(unmapped));
    }
    Platform platform(system, &mixer, target.savePath);
    platform.configureInput(settings);
    platform.configureControls(controls);
    platform.setSoundOutput(!audioErr);
    platform.setWindowCaption("Reluva - " + target.description);
    // The game goes before the mixer it plays through.
    Error result = make(&platform, std::move(options))->run();
    system.stopAudio();
    system.setMouseCursor(nullptr);
    if (!result)
        synchronize(false);
    return result;
}

} // namespace reluva::stgenerations

namespace reluva {

const MetaEngine &stgenerationsMetaEngine() {
    static const stgenerations::StgenerationsMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
