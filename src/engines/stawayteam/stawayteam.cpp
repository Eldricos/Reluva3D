// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Away Team: the engine's MetaEngine (its name, the releases it
// recognises, making an Engine to run one) and its Engine, which so far
// reads the game's rules, plays its opening movies and shows the main
// menu, of which only Quit works.

#include "engines/engine.h"

#include "audio/mixer.h"
#include "common/developer.h"
#include "common/fs.h"
#include "common/native_binding_sync.h"
#include "common/settings.h"
#include "common/verify.h"
#include "common/zip.h"
#include "engines/stawayteam/formats/text_object.h"
#include "engines/stawayteam/game/bindings.h"
#include "engines/stawayteam/game/campaign.h"
#include "engines/stawayteam/game/options.h"
#include "engines/stawayteam/ui/movies.h"
#include "engines/stawayteam/ui/main_menu.h"
#include "video/bink.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <system_error>

namespace reluva::stawayteam {

namespace {

// The releases it recognises: files that must be there, with the MD5 of
// their start and their size, as `reluva --hash <files...>` prints them.
// A folder matching every file of a variant is that release.
const std::vector<GameVariant> kVariants = {
    {"stawayteam",
     "Star Trek: Away Team",
     "en",
     "windows",
     {{"Star Trek.exe", "fb8c91668fc25623c2a094f9adab12f2", 2437120},
      {"DATA.dat", "d50706fe22ae0ed084e162ba088eb8e0", 325841399}}},
};

// The same game by its files' names alone, for releases not in kVariants
// (another language, a patch): used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {"stawayteam",
     "Star Trek: Away Team (unknown release)",
     "",
     "windows",
     {{"Star Trek.exe", "", -1}, {"DATA.dat", "", -1}}},
};

// The files of the game Reluva uses, in the folder it runs from. The CD
// and the install have more (Bink's, Ogg's and the registration's DLLs,
// installers, help pages) that it doesn't.
const char *const kGameFiles[] = {"Star Trek.exe", "DATA.dat", "texture.dat"};
// The movies' folder: loose files, beside DATA.dat.
constexpr const char *kMoviesFolder = "DATA/Movies";
// The readme and the manual, as the install has them (research/file-survey.md).
constexpr const char *kReadme = "readme.rtf";
constexpr const char *kManual = "Extras/Help/Manuals/manual.pdf";

// The folder in `source` holding the game: the source itself (an install,
// or a copy of the CD's Setup folder), or its Setup folder (the CD, which
// has the install there uncompressed as well as in data1.cab).
std::optional<std::filesystem::path> findGameFolder(const std::filesystem::path &source) {
    for (const char *sub : {"", "Setup"}) {
        const auto dir = *sub ? fs::findDirectory(source, sub) : std::optional(source);
        if (dir && fs::findFile(*dir, "Star Trek.exe") && fs::findFile(*dir, "DATA.dat"))
            return dir;
    }
    return std::nullopt;
}

// The engine's settings (MetaEngine::engineOptions), as kept in reluva.ini.
constexpr const char *kOpeningMovies = "opening_movies";
// Developer setting: not part of the game. The mission a new game starts
// at (2 to 18), to reach the screens before the later ones; not in release
// builds.
constexpr const char *kFirstMission = "first_mission";
constexpr int kMissions = 18;

// Where Reluva keeps the game's saves, under where it keeps its files.
constexpr const char *kSaveFolder = "Save Games";

/**
 * Reluva's own saves, for Continue Game, the newest first: each by its file
 * name in Save Games, read far enough to know it's whole and of one of the
 * game's missions. The original program's are left to the load screen, as
 * Reluva reads them only in part.
 */
std::vector<SavedGameInfo> resumableSaves(const std::filesystem::path &savePath) {
    std::vector<SavedGameInfo> out;
    if (savePath.empty())
        return out;
    for (const auto &[file, save] : listSaveGames(savePath / kSaveFolder)) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(file, ec)) || ec ||
            save.campaign.mission < 1 || save.campaign.mission > kMissions)
            continue;
        out.push_back({file.filename().string(), save.name.empty() ? save.missionName : save.name, save.savedAt});
    }
    return out;
}

/**
 * The game running: for now its archive opened and its rules read, its
 * opening movies, then the main menu until the player quits.
 */
class StawayteamEngine : public Engine {
public:
    StawayteamEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        // Continue Game's save, made sure of again: it may have gone since
        // it was listed.
        std::optional<SaveGame> resume;
        if (!_target.resumeSave.empty()) {
            const auto saves = resumableSaves(_target.savePath);
            if (std::none_of(saves.begin(), saves.end(), [&](const auto &s) { return s.id == _target.resumeSave; }))
                return Error::fail("The saved game to continue is gone or won't read: " + _target.resumeSave);
            SaveGame save;
            if (Error err = readSaveGame(_target.savePath / kSaveFolder / _target.resumeSave, save, true))
                return err;
            resume = std::move(save);
        }
        const auto data = fs::findFile(_target.path, "DATA.dat");
        if (!data)
            return Error::fail("No DATA.dat in " + _target.path.string());
        if (Error err = _data.open(*data))
            return err;
        if (!_data.has("Rules.txt"))
            return Error::fail("DATA.dat has no Rules.txt");
        std::vector<uint8_t> rules;
        if (Error err = _data.read("Rules.txt", rules))
            return Error::fail("DATA.dat: Rules.txt: " + err.message);
        if (Error err = readTextObject(std::string(rules.begin(), rules.end()), _rules))
            return Error::fail("DATA.dat: Rules.txt: " + err.message);
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kRGBA32))
            return err;
        Surface screen;
        screen.create(kWidth, kHeight, PixelFormat::kRGBA32);

        // One mixer for the whole game; without an audio device it plays
        // silently.
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, audioOut};
        audio::Mixer *sound = audioOut ? &mixer : nullptr;

        // The game's options, kept where Reluva keeps its files.
        const std::filesystem::path optionsFile =
            _target.savePath.empty() ? std::filesystem::path() : _target.savePath / "options.ini";
        // Two-way synchronization with the keyboard screen's bindings there,
        // opted into per target: as play starts, then once it's over.
        auto settings = _target.settings;
        bool blocked = false;
        const auto synchronize = [&](bool entering) {
            if (blocked || !_target.bindingConfig || optionsFile.empty() ||
                _target.bindingConfig->get(_target.target, "native_binding_sync") != "1")
                return;
            const auto actions = launcherActions();
            Config &config = *_target.bindingConfig;
            OptionsBindingAdapter native(optionsFile);
            if (!input::synchronizeNativeBindings(config, _target.target, actions, native, entering, blocked) ||
                !entering)
                return;
            // Bindings both sides now hold are the game's to play.
            settings = config.settingsFor(_target.target);
            input::ConfigBindingAdapter launcher(config, _target.target, actions);
            std::set<std::string> invalid;
            input::useAcknowledgedNativeBindings(settings, launcher.readBaseline(invalid), native.readBindings());
        };
        synchronize(true);
        GameOptions options;
        if (!optionsFile.empty())
            options.load(optionsFile);
        // The sound's volumes as the game sets them as it starts (0x56e7b5).
        options.applySound(mixer);
        // No pointer over the opening movies: the game's starts hidden
        // (SetCursor with none, 0x510a44) until the main menu shows its own.
        _sys.setMouseCursorVisible(false);
        // Not before a game continued: straight to it.
        const auto opening = _target.settings.find(kOpeningMovies);
        if (!resume && (opening == _target.settings.end() || opening->second != "0")) {
            for (const char *name : kOpeningMovieNames) {
                // A movie that isn't there is passed over, as the game does.
                const auto file = movieFile(_target.path, name);
                if (file && !playMovie(_sys, screen, sound, *file))
                    return Error::success();
            }
        }
        int firstMission = 1;
        if (kDeveloperKeys)
            if (const auto it = _target.settings.find(kFirstMission); it != _target.settings.end())
                firstMission = std::clamp(std::atoi(it->second.c_str()), 1, kMissions);
        // Saved games in Save Games where Reluva keeps the game's files, as
        // the game keeps them by its own (0x501a4a); each written again for
        // the original program in Save Game beside it, not in the install,
        // so Backup takes them and the game's folder is left as it was.
        const bool saves = !_target.savePath.empty();
        MainMenu menu(_sys, screen, _data, _target.path, _rules, options, sound, firstMission,
                      saves ? _target.savePath / kSaveFolder : std::filesystem::path(),
                      saves ? _target.savePath / "Save Game" : std::filesystem::path());
        menu.setLauncherBindings(settings);
        if (resume)
            menu.continueGame(std::move(*resume));
        menu.run();
        synchronize(false);
        return Error::success();
    }

private:
    static constexpr int kWidth = 640;
    static constexpr int kHeight = 480;
    System &_sys;
    GameTarget _target;
    ZipArchive _data;  // DATA.dat: nearly all the game's files
    TextObject _rules; // Rules.txt: the first map, the menus, the screen's layout
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a StawayteamEngine to run one.
 */
class StawayteamMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "stawayteam"; }
    const char *name() const override { return "Star Trek: Away Team"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), kVariants, dir);
        if (found.empty())
            found = detectFromTable(id(), kFallback, dir);
        return found;
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        const auto dir = findGameFolder(source);
        if (!dir)
            return {};
        const auto found = detect(*dir);
        if (found.empty())
            return {};
        ImportPlan plan;
        plan.game = found[0];
        std::error_code ec;
        auto add = [&](const std::filesystem::path &from, std::string to) {
            ImportPlan::File file;
            file.from = from;
            file.to = std::move(to);
            file.size = std::filesystem::file_size(from, ec);
            plan.files.push_back(std::move(file));
        };
        for (const char *name : kGameFiles)
            if (const auto file = fs::findFile(*dir, name))
                add(*file, name);
        for (const char *name : {kReadme, kManual})
            if (const auto file = fs::findFile(*dir, name))
                add(*file, name);
        // The movies keep their own names and folders ("Mission 01/...").
        if (const auto movies = fs::findDirectory(*dir, kMoviesFolder)) {
            for (const auto &entry : std::filesystem::recursive_directory_iterator(*movies, ec)) {
                if (!entry.is_regular_file(ec))
                    continue;
                std::string to = std::string(kMoviesFolder);
                for (const auto &part : entry.path().lexically_relative(*movies))
                    to += "/" + std::string(fs::withoutIsoVersion(part.string()));
                add(entry.path(), to);
            }
        } else {
            plan.notes.push_back("No movies were found (DATA/Movies): the game plays without them.");
        }
        plan.addPatchLabel.clear();
        plan.addFolderLabel.clear();
        return {plan};
    }

    // The game had no official patch or expansion (research/file-survey.md),
    // so there's none to offer, add or find installed.
    GameAddons addons(const std::string & /*gameId*/, const std::filesystem::path & /*dir*/) const override {
        return {};
    }

    bool addToImport(ImportPlan & /*plan*/, const std::filesystem::path & /*file*/,
                     std::string &message) const override {
        message = "Star Trek: Away Team had no official patch or expansion, so Reluva has none to add.";
        return false;
    }

    // The program and DATA.dat as the release has them, every file in the
    // archive read back, and each movie there opening as Bink. A movie
    // that isn't there is missing content (missingContent), not damage.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "stawayteam")
            return MetaEngine::verifyGameFiles(gameId, dir);
        std::vector<FileCheck> checks = releaseChecks(kVariants, kFallback, gameId, dir);
        const FileTest archive = archiveTest<ZipArchive>();
        for (FileCheck &check : checks)
            if (check.name == "DATA.dat")
                check.test = [release = check.test, archive](const std::filesystem::path &file) {
                    std::string wrong = release ? release(file) : std::string();
                    return wrong.empty() ? archive(file) : wrong;
                };
        const FileTest movie = [](const std::filesystem::path &file) -> std::string {
            std::ifstream in(file, std::ios::binary);
            std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            bink::Movie bik;
            const Error err = bik.open(std::move(bytes));
            return err ? (err.message.empty() ? "isn't a Bink movie" : err.message) : std::string();
        };
        for (FileCheck &check : filesIn(dir, kMoviesFolder, {".bik"}, movie, true))
            checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    // The game plays on without them, passing over a movie that isn't there
    // as the program does; an install without DATA/Movies has
    // none of its opening, briefings' or ending's.
    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "stawayteam" || movieFile(dir, "Intro"))
            return {};
        return "Its movies (DATA/Movies) aren't here, so it plays without its opening, briefing and ending movies. "
               "Import the game from its CD (Import Game...) to have them.";
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != "stawayteam")
            return {};
        return {{kManual, "Manual (PDF)", ""}, {kReadme, "Readme", ""}};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != "stawayteam")
            return {};
        // The release's version isn't known: the executable's resources
        // haven't been read for one.
        return {"Star Trek: Away Team", "", "", ""};
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != "stawayteam")
            return {};
        // The import copies the executable too, so an imported game has it.
        return {"Star Trek.exe"};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != "stawayteam")
            return caps;
        // Every action of the game's keyboard screen, which Reluva reads
        // and writes in options.ini; the game reads the joystick's events
        // as they come.
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kSynced;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.resume = true;
        // Its time is the system's clock, which stands still while paused,
        // and its world moves by the time passed, the camera and zoom in
        // steps of a thirtieth of a second: tested alike from 30 to 60.
        caps.manualPause = true;
        caps.minimumSafeFps = 30;
        caps.maximumSafeFps = 60;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        return target.gameId == "stawayteam" ? resumableSaves(target.savePath) : std::vector<SavedGameInfo>{};
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == "stawayteam" ? launcherActions() : std::vector<InputAction>{};
    }

    std::vector<GameOption> engineOptions() const override {
        std::vector<GameOption> options = {
            {kOpeningMovies, "Opening Movies", "The logos and the introduction, as the game starts", true, {}}};
        if (!kDeveloperKeys)
            return options;
        GameOption first{
            kFirstMission, "Developer: First Mission", "The mission a new game starts at", true, {{"1", "Mission 1"}}};
        for (int m = 2; m <= kMissions; ++m)
            first.choices.push_back({std::to_string(m), "Mission " + std::to_string(m)});
        options.push_back(std::move(first));
        return options;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StawayteamEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::stawayteam

namespace reluva {

const MetaEngine &stawayteamMetaEngine() {
    static const stawayteam::StawayteamMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
