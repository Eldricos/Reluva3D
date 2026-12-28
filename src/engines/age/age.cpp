// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Angel Game Engine: Angel Studios' games, starting with Midtown Madness 2.
// The game opens on its own menus and races (ui/screen.h); its data viewer
// (pages/) is in reluva-viewer.
//
// Sources: the file formats are worked out from the game's own data, and
// its behaviour from public footage (docs/engines/age/). The program is
// encrypted by its copy protection, so nothing comes from it. See
// CONTRIBUTING.md: never use leaked or unlicensed code.

#include "audio/mixer.h"
#include "common/content_code.h"
#include "common/log.h"
#include "common/detection.h"
#include "common/fs.h"
#include "common/settings.h"
#include "common/config.h"
#include "common/log.h"
#include "common/verify.h"
#include "engines/age/filesystem.h"
#include "engines/age/game/options.h"
#include "engines/age/formats/ar_archive.h"
#include "engines/age/games.h"
#include "engines/age/translation.h"
#include "graphics/font.h"
#include "engines/age/ui/screen.h"
#include "engines/content_network.h"
#include "engines/engine.h"
#include "video/movie.h"

#include <algorithm>
#include <cctype>

#include <memory>

namespace reluva {

namespace {

using namespace age;

// The *same files* option, a checkbox: as options() shows it and run reads it.
GameOption sameFilesOption() {
    return {kSameFilesOption,
            "Network Play: Only Players with the Same Files",
            "Hosting, let in only players whose copies of Reluva play the same files: the same\n"
            "release, the same mods in the same order, the same choices and the same code. Off,\n"
            "anyone is let in, and both sides are told when the files differ.",
            false,
            {}};
}

// The engine's setting for the opening movie: "0" leaves it out.
constexpr const char *kOpeningMovie = "opening_movie";
// The English release's Midtown2.exe, by its version resource.
constexpr const char *kEnglishVersion = "1.00.3200";

bool knownRelease(const std::string &gameId, const std::filesystem::path &dir) {
    for (const auto &found : detectFromTable("age", detectionTable(), dir))
        if (found.gameId == gameId)
            return true;
    return false;
}

// The game folder's file of that name, in any letter case; empty if none.
std::filesystem::path findInFolder(const std::filesystem::path &dir, const std::string &name) {
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
        std::string file = entry.path().filename().string();
        std::transform(file.begin(), file.end(), file.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (file == name && entry.is_regular_file(ec))
            return entry.path();
    }
    return {};
}

class AgeEngine : public Engine {
public:
    AgeEngine(System &system, GameTarget target, const GameInfo &game)
        : _sys(system), _target(std::move(target)), _game(game) {}

    Error run() override {
        std::vector<std::string> warnings;
        std::vector<std::string> printed;
        const Error started = startContent(_target, _files, warnings, printed);
        for (const std::string &line : printed)
            log::warning("Mod script, %s", line.c_str());
        if (started)
            return started;
        // A translation's text over the files, in Reluva's font with the
        // letters it needs; the tools name a pack where there's no profile.
        const auto pack = _target.settings.find("translation-pack");
        font::ExtraLetters letters;
        std::vector<std::string> told;
        if (Error err = translateFiles(_files, _target.content.get(),
                                       pack == _target.settings.end() ? "" : pack->second, told, letters))
            return err;
        for (const std::string &line : told)
            log::warning("%s", line.c_str());
        struct LettersOff { // the font's own again once the game is left
            bool on;
            ~LettersOff() {
                if (on)
                    font::setExtraLetters(nullptr);
            }
        } lettersOff{bool(letters)};
        font::setExtraLetters(std::move(letters));
        if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
            return err;
        _screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);

        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioOff { // stops the output before the mixer goes
            System &sys;
            bool on;
            ~AudioOff() {
                if (on)
                    sys.stopAudio();
            }
        } audioOff{_sys, audioOut};

        // The opening movie (Indeo 5), as the game opens; a key or click
        // skips it. Where it can't be played the splash picture stands in,
        // as the game's own "No Movie" shortcut leaves it out.
        bool opening = false;
        const auto openingSetting = _target.settings.find(kOpeningMovie);
        const bool openingWanted = openingSetting == _target.settings.end() || openingSetting->second != "0";
        if (const auto movie = openingWanted ? findInFolder(_target.path, "logos.avi") : std::filesystem::path();
            !movie.empty()) {
            bool quit = false;
            opening = !video::playMovie(_sys, audioOut ? &mixer : nullptr, movie, quit);
            if (quit)
                return Error::success();
            if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
                return err;
        }

        ScreenContext ctx{_sys, _screen, _files, _game, warnings, audioOut ? &mixer : nullptr, _target.savePath};
        ctx.openingPlayed = opening;
        const ContentNetwork network = contentNetwork(_target, sameFilesOption());
        ctx.contentFingerprint = network.fingerprint;
        ctx.sameContentOnly = network.sameFilesOnly;
        std::vector<std::unique_ptr<Page>> pages;
        auto race = std::make_unique<RaceScreen>(ctx);
        auto *raceScreen = race.get();
        bool blocked = false;
        auto synchronize = [&](bool entering) {
            auto *config = _target.bindingConfig;
            if (blocked || !config || _target.gameId != "mm2" || _target.savePath.empty() ||
                !config->has(_target.target, "native_binding_sync") ||
                config->get(_target.target, "native_binding_sync") != "1")
                return;
            std::optional<input::BindingSyncAuthority> authority;
            if (entering) {
                const auto request = config->takeBindingAuthority(_target.target);
                if (request == "native")
                    authority = input::BindingSyncAuthority::kNative;
                else if (request == "launcher")
                    authority = input::BindingSyncAuthority::kLauncher;
            }
            input::BindingConflictResolution review;
            const bool reviewed = entering && config->takeBindingConflictReview(_target.target, review);
            // At menu commit and exit, retain the provenance of the options
            // actually used by the session rather than adopting external edits.
            GameOptions options = entering ? GameOptions{} : currentOptions();
            if (entering) {
                if (Error err = options.load(_target.savePath)) {
                    config->setBindingSyncOutcome(_target.target, err.message);
                    blocked = true;
                    return;
                }
            }
            if (!options.bindingStorageSafe(_target.savePath)) {
                config->setBindingSyncOutcome(_target.target, "AGE options changed externally or are not canonical.");
                blocked = true;
                return;
            }
            const auto actions = RaceScreen::inputActions();
            input::ConfigBindingAdapter launcher(*config, _target.target, actions);
            std::set<std::string> invalid;
            const auto baseline = launcher.readBaseline(invalid);
            if (!invalid.empty()) {
                config->setBindingSyncOutcome(_target.target, "Malformed native binding baseline.");
                blocked = true;
                return;
            }
            if (!authority && baseline.empty() && !reviewed)
                return;
            OptionsBindingAdapter native(options, _target.savePath, RaceScreen::nativeBindingControls());
            const auto launcherBefore = launcher.readBindings();
            const auto nativeBefore = native.readBindings();
            std::vector<input::Action> enrolled;
            for (const auto &action : actions)
                if (baseline.count(input::bindingKey(action)))
                    enrolled.push_back(action);
            if (reviewed && !authority) {
                input::BindingSnapshot comparison;
                if (!input::bindingResolutionBaseline(enrolled, baseline, launcherBefore, nativeBefore, review,
                                                      comparison)) {
                    blocked = true;
                    config->setBindingSyncOutcome(_target.target, "Reviewed AGE controls changed; review again.");
                    return;
                }
            }
            const auto result = synchronizeOptionsBindings(*config, _target.target, options, _target.savePath, actions,
                                                           RaceScreen::nativeBindingControls(), authority,
                                                           reviewed && !authority ? &review : nullptr);
            auto &reviews = config->bindingConflictReviews;
            if (result.status == input::BindingSyncStatus::kConflict &&
                !input::reconcileBindings(enrolled, baseline, launcherBefore, nativeBefore).conflicts.empty()) {
                // Preserve unconfirmed choices only while all reviewed snapshots remain identical.
                const auto existing = reviews.find(_target.target);
                if (existing == reviews.end() || existing->second.baseline != baseline ||
                    existing->second.launcher != launcherBefore || existing->second.native != nativeBefore)
                    reviews[_target.target] = {baseline, launcherBefore, nativeBefore, {}};
            } else if (result.status == input::BindingSyncStatus::kApplied || authority || reviewed) {
                reviews.erase(_target.target);
            }
            // Explicit authority is a one-shot operation. Do not silently retry
            // a rejected request against the ordinary baseline later this session.
            if ((reviewed || authority) && result.status != input::BindingSyncStatus::kApplied)
                blocked = true;
            std::string message;
            switch (result.status) {
            case input::BindingSyncStatus::kApplied:
                setCurrentOptions(options);
                _target.settings = config->settingsFor(_target.target);
                if (raceScreen) {
                    // Only explicit empty bindings are equivalent in both
                    // keyboard paths regardless of modifier handling.
                    std::set<std::string> invalidAcknowledged;
                    const auto acknowledged = launcher.readBaseline(invalidAcknowledged);
                    auto runtime = _target.settings;
                    if (invalidAcknowledged.empty())
                        runtime = RaceScreen::nativeRuntimeSettings(runtime, acknowledged, options);
                    raceScreen->configureInput(runtime);
                }
                if (authority || reviewed || !result.plan.toNative.empty() || !result.plan.toLauncher.empty())
                    message = "Supported AGE controls synchronized.";
                break;
            case input::BindingSyncStatus::kConflict:
                message = "Conflicting AGE controls; inspect both configurations.";
                break;
            case input::BindingSyncStatus::kRecoveryRequired:
                message = "AGE binding recovery required; inspect both configurations.";
                blocked = true;
                break;
            default:
                message = "AGE binding synchronization rejected or failed.";
                break;
            }
            for (const auto &key : result.plan.conflicts)
                message += "\nConflict: " + key;
            for (const auto &key : result.plan.unavailable)
                message += "\nUnavailable: " + key;
            if (!message.empty()) {
                config->setBindingSyncOutcome(_target.target, message);
                log::warning("%s", message.c_str());
            }
        };
        race->configureInput(_target.settings);
        synchronize(true);
        race->setOptionsCommitted([&] { synchronize(false); });
        pages.push_back(std::move(race));
        const auto result = runPages(_sys, _screen, pages, false);
        raceScreen = nullptr;
        if (!result)
            synchronize(false);
        // Destroy callbacks before their captured session state goes out of scope.
        pages.clear();
        return result;
    }

private:
    System &_sys;
    GameTarget _target;
    const GameInfo &_game;
    SearchSet _files;
    Surface _screen;
};

class AgeMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "age"; }
    const char *name() const override { return "Angel Game Engine"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == "mm2" ? std::vector<std::string>{"Midtown2.exe"} : std::vector<std::string>{};
    }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), detectionTable(), dir);
        return found.empty() ? detectFromTable(id(), fallbackTable(), dir) : found;
    }

    // Mods are folders read as the game reads its own; it has no mods of its own to switch between.
    // A translation's text is written into its files (T28).
    ContentSupport contentSupport() const override { return {true, false, true}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        if (target.gameId != "mm2")
            return Error::fail("This game can't show a translation yet");
        if (Error e = releaseFiles(target.path, over, files))
            return e;
        adapter = translationAdapter();
        return Error::success();
    }
    // A mod may have a script (P6.8), once the player has agreed.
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

    std::vector<GameOption> options(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != "mm2")
            return {};
        return {sameFilesOption()};
    }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return age::officialFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        if (target.gameId != "mm2")
            return std::nullopt;
        return mm2ContentLayout();
    }

    std::vector<ContentAddOn> addOnsIn(const GameTarget &target) const override {
        std::vector<ContentAddOn> out;
        for (const auto &archive : addOnArchivesIn(target.path))
            out.push_back({archive.filename().string(), {archive}});
        return out;
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "mm2")
            return {};
        return {"Midtown Madness 2", "", knownRelease(gameId, dir) ? kEnglishVersion : "", ""};
    }

    // The minimum install leaves mm2audex.ar on the CD; races play on
    // without it, with one of each city's announcers (of 5 and 6).
    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "mm2" || detect(dir).empty() || fs::findFile(dir, "mm2audex.ar"))
            return {};
        return "The races' other announcers (mm2audex.ar) are on the CD: the game's minimum install leaves them "
               "there, and races have one announcer for each city without them. Import the game from its CD "
               "(Import Game...) to add them.";
    }

    std::vector<GameOption> engineOptions() const override {
        return {{kOpeningMovie,
                 "Play Opening Movie",
                 "The logos the game opens with. Off, as the game's own No Movie shortcut starts it.",
                 true,
                 {}}};
    }

    // The CD's GAME folder holds the install's files, the same bytes in
    // upper-case names (docs/engines/age/games/mm2/README.md), and the game
    // reads nothing else, so either is copied whole; the CD picked at its
    // top is looked into.
    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        std::filesystem::path game = source;
        std::vector<DetectedGame> found = detect(game);
        if (found.empty())
            if (const auto onCd = fs::findDirectory(source, "GAME")) {
                game = *onCd;
                found = detect(game);
            }
        if (found.empty())
            return {};
        ImportPlan plan;
        plan.game = found.front();
        addFolderToImport(plan, game);
        // The manual and readme, which the install has beside the game
        // and the CD at its top, not in its GAME folder.
        if (game != source)
            for (const auto &[onCd, installed] :
                 {std::pair{"BOOKLET.PDF", "Booklet.pdf"}, std::pair{"README.RTF", "Readme.rtf"}})
                if (const auto file = fs::findFile(source, onCd)) {
                    std::error_code ec;
                    plan.files.emplace_back(*file, installed, std::filesystem::file_size(*file, ec));
                }
        plan.notes.push_back(
            game == source
                ? "The game's folder, copied whole: everything the game needs."
                : "The CD's GAME folder, copied whole, with the manual and readme: everything the game needs.");
        plan.addPatchLabel.clear(); // no patch is known
        plan.addFolderLabel.clear();
        return {plan};
    }

    // Its Windows help file, which Help on the game's menus shows
    // (docs/engines/age/games/mm2/systems/menus.md), and the files the
    // setup puts beside it (docs/engines/age/games/mm2/README.md).
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != "mm2")
            return {};
        return {{"Booklet.pdf", "Manual (PDF)", ""},
                {"MM2HELP.HLP", "Help file", "the Help button on the game's menus"},
                {"Readme.rtf", "Readme", ""},
                {"TROUBLE.RTF", "Troubleshooting", ""}};
    }

    // Every file the release needs, and every archive mountGame mounts
    // from the install's own folder; what the CD alone may hold only where
    // it's there.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        const bool known = knownRelease(gameId, dir);
        auto checks = releaseChecks(known ? requiredFiles() : requiredFilesFallback(), gameId, dir);
        if (known)
            for (auto &check : releaseChecks(cdOnlyFiles(), gameId, dir))
                if (fs::findFile(dir, check.name))
                    checks.push_back(std::move(check));
        for (auto &check : filesIn(dir, "", {".ar"}, archiveTest<ArArchive>()))
            checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "mm2";
        caps.drivingControls = caps.actionBindings;
        caps.manualPause = caps.actionBindings;
        if (caps.actionBindings)
            caps.nativeControls = NativeControls::kSynced;
        caps.minimumSafeFps = 60;
        caps.maximumSafeFps = caps.actionBindings ? 120 : 0;
        // docs/engines/age/games/mm2/systems/record-and-unlocking.md
        caps.resumeRestriction = "Midtown Madness 2 has no saved games: each driver's record carries over by itself.";
        if (caps.actionBindings)
            caps.joystickEventMode = JoystickEventMode::kRaw;
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameplayCapabilities(gameId).actionBindings ? RaceScreen::inputActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        const GameInfo *game = findGame(target.gameId);
        if (!game)
            game = &games().front();
        return std::make_unique<AgeEngine>(system, target, *game);
    }
};

} // namespace

const MetaEngine &ageMetaEngine() {
    static const AgeMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
