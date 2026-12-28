// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Murder at Boddy Mansion (Hasbro Interactive, 1998), a clean-room
// reimplementation.
//
// Everything in this engine must come from the game's data files, observed
// behaviour of the original, or documented reverse engineering of a legally
// owned copy. Never from leaked source code. See CONTRIBUTING.md and
// docs/engines/clue/REVERSE_ENGINEERING.md.
//
// The game starts as the original does: its intro, then its menus, the
// players' set-up and the game in the mansion, alone or over a network
// (frontend.h, play.h). Its data viewer is pages/viewer.cpp's, in
// reluva-viewer.
//
// Every control can be bound to any input: the view's moves (play.h), and
// a pointer with its button, Esc and Enter (common/adventure_pointer.h),
// whose mapped inputs arrive as the mouse's and the keyboard's events, so
// a controller plays the menus and the board alike.

#include "common/content_code.h"
#include "common/adventure_pointer.h"
#include "common/detection.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/settings.h"
#include "engines/clue/content.h"
#include "common/stream.h"
#include "common/verify.h"
#include "engines/clue/formats/level.h"
#include "engines/clue/formats/resi.h"
#include "engines/clue/formats/resources.h"
#include "engines/clue/translation.h"
#include "engines/clue/ui/frontend.h"
#include "graphics/subtitle_overlay.h"
#include "engines/content_network.h"
#include "engines/engine.h"

#include <memory>
#include <optional>
#include <algorithm>

namespace reluva {

namespace {

// The *same files* option, a checkbox: as options() shows it and run reads it.
GameOption sameFilesOption() {
    return {kSameFilesOption,
            "Network Play: Only Players with the Same Files",
            "Hosting, let in only players whose copies of Reluva play the same files: the same\n"
            "mods in the same order, the same choices and the same code. Off, anyone is let in,\n"
            "and both sides are told when the files differ.",
            false,
            {}};
}

// Detection. Clue.exe tells the version (the 2.2 patch replaces it): its
// signature (the size and the MD5 of the first kDetectionHashBytes bytes,
// as `reluva --hash` prints them). The language's own files tell US from
// UK: the UK's have one file the US's don't, Sounds/end turn.wav (a spoken
// "end turn": Clue.exe 2.0 and 2.2 name it in their table of voices,
// 0x45ECE0, but nothing plays it). An install copies the chosen language's
// files into Data/Classic; the CD has both, in Data/US and Data/UK. The UK
// installs are inferred from the CD's UK files: no UK install has been seen
// yet. The UK's is named as it was sold: Cluedo: Murder at Blackwell Grange.
const std::vector<GameVariant> kExecutables = {
    {"clue", "2.2", "", "windows", {{"Clue.exe", "cb43d1d845b786193353ac221e5f0ac1", 391168}}},
    {"clue", "2.0", "", "windows", {{"Clue.exe", "7ddb4f359cfd8827b4f7b054e95b1cba", 386048}}},
};
constexpr const char *kUkOnlyFile = "Sounds/end turn.wav";

// The 2.2 patch's files: all it holds but its copier (Patch.exe) and its
// readme (README.md, What the game is made of). Its copier puts clue.lvl
// and the UI's four in the install's Levels and UI folders (the registry's
// levels_path and ui_path), the rest beside Clue.exe; Reluva puts them
// all beside it, which GameData searches first, so an install and a copy
// of the CD are patched alike.
// Its official layer's ID, once kept apart from the folder (P9.2).
constexpr const char *kPatchLayer = "patch-2.2";
const char *const kPatchFiles[] = {"Clue.exe", "!EagleM.dll", "dialogInfo.res", "clue.lvl",
                                   "small.a",  "small.res",   "ticker.a",       "ticker.res"};

// The patch's folder: its Clue.exe is 2.2's, and it holds no game data
// (a patched install does). A file picked in it stands for the folder.
std::optional<std::filesystem::path> findPatchFolder(const std::filesystem::path &picked) {
    std::error_code ec;
    const std::filesystem::path dir = std::filesystem::is_regular_file(picked, ec) ? picked.parent_path() : picked;
    if (fs::findDirectory(dir, "Data"))
        return std::nullopt;
    const std::vector<DetectedGame> exe = detectFromTable("clue", kExecutables, dir);
    if (exe.empty() || exe[0].description != "2.2")
        return std::nullopt;
    for (const char *name : kPatchFiles)
        if (!fs::findFile(dir, name))
            return std::nullopt;
    return dir;
}

// Adds the patch's files over the plan's own (the game's folder's top),
// each where the plan has it already. Cluedo's keep its own dialogInfo.res:
// the patch's is the US game's text ("exit Clue?", Mr. Green), and the
// rest is the same for both (the CD's UI files are, and it has one
// Clue.exe and one clue.lvl).
bool addPatch(ImportPlan &plan, const std::filesystem::path &patch) {
    bool added = false;
    for (const char *name : kPatchFiles) {
        if (plan.game.gameId == "clue-uk" && fs::toLower(name) == "dialoginfo.res")
            continue;
        const auto from = fs::findFile(patch, name);
        std::error_code ec;
        const uint64_t size = std::filesystem::file_size(*from, ec);
        const auto it = std::find_if(plan.files.begin(), plan.files.end(),
                                     [&](const ImportPlan::File &f) { return fs::toLower(f.to) == fs::toLower(name); });
        if (it == plan.files.end()) {
            plan.files.push_back({*from, name, size, std::nullopt, std::nullopt});
            added = true;
        } else if (it->from != *from) {
            it->from = *from;
            it->size = size;
            added = true;
        }
    }
    return added;
}

bool patched(const ImportPlan &plan) {
    return std::any_of(plan.files.begin(), plan.files.end(), [](const ImportPlan::File &f) {
        return fs::toLower(f.to) == "clue.exe" && findPatchFolder(f.from.parent_path());
    });
}

void noteClueImport(ImportPlan &plan, bool fromCd) {
    plan.notes.clear();
    plan.notes.push_back(fromCd ? "The CD's files, copied whole: the game plays from them as from the CD."
                                : "The installed game's folder, copied whole.");
    const bool uk = plan.game.gameId == "clue-uk";
    plan.notes.push_back(!patched(plan) ? "Add the 2.2 patch too (Add Patch..., then its Patch.exe or any "
                                          "file beside it), if you have it."
                         : uk           ? "With the 2.2 patch's files, over the game's own, but for its dialogs: the "
                                          "patch's are the US game's, so Cluedo keeps its own."
                                        : "With the 2.2 patch's files, over the game's own.");
    plan.notes.push_back("Its music is the CD's audio tracks, which a copy of the files doesn't hold: rip them into "
                         "the game's folder with reluva-tool cue-rip.");
}

class ClueEngine : public Engine {
public:
    ClueEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        const auto language = _target.gameId == "clue-uk" ? clue::Language::kUK : clue::Language::kUS;
        // A mod profile's folders, over the game's.
        std::vector<ContentFolderLayer> layers;
        std::vector<std::string> unmet;
        std::vector<std::string> printed;
        if (Error err = clue::startContent(_target, layers, &unmet, &printed))
            return err;
        for (const std::string &line : printed)
            log::warning("Mod script, %s", line.c_str());
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        if (Error err = _data.open(_target.path, language, layers))
            return err;
        // A translation's files, written where the profile keeps its own,
        // read over the mods'. Without a profile's, the tools name a pack.
        const auto pack = _target.settings.find("translation-pack");
        TranslationLettering lettering;
        std::shared_ptr<ttf::Font> made;
        if (_target.content || pack != _target.settings.end()) {
            std::vector<std::string> told;
            const std::filesystem::path folder =
                (_target.savePath.empty() ? std::filesystem::temp_directory_path() / "reluva-clue"
                                          : _target.savePath / ".reluva-cache") /
                "translation";
            const size_t before = layers.size();
            const std::filesystem::path packFolder = pack == _target.settings.end() ? "" : pack->second;
            if (Error err =
                    clue::translateFiles(_data, _target.content.get(), packFolder, folder, layers, &told, &lettering))
                return err;
            for (const std::string &line : told)
                log::warning("%s", line.c_str());
            if (lettering.adapter)
                if (Error err = lettersFont(*lettering.adapter, made))
                    return err;
            if (layers.size() != before)
                if (Error err = _data.open(_target.path, language, layers))
                    return err;
        }
        if (Error err = _sys.initGraphics(clue::kScreenW, clue::kScreenH, PixelFormat::kRGBA32))
            return err;
        _screen.create(clue::kScreenW, clue::kScreenH, PixelFormat::kRGBA32);
        audio::Mixer mixer(_sys.audioRate());
        // The launcher's master volume, over the game's own sliders.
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

        clue::FrontEnd game(_sys, _screen, _data, audioOut ? &mixer : nullptr,
                            _target.savePath.empty() ? std::filesystem::path()
                                                     : _target.savePath / clue::kPreferencesFile);
        game.configureInput(_target.settings);
        game.setLettering(std::move(lettering), std::move(made));
        // The butler's lines over the picture, clear of the bar he's heard over;
        // the tools name a pack and a setting. His words aren't on file: a pack's are shown.
        {
            constexpr int kBar = clue::kScreenH - clue::kBarTop;
            const SubtitleStart start{
                .game = clue::translationAdapter()->subtitles(
                    *clue::gameFiles(std::shared_ptr<const clue::GameData>(&_data, [](const clue::GameData *) {}))),
                .keepClear = kBar};
            std::vector<std::string> told;
            const auto choice = _target.settings.find("subtitles");
            if (_target.content)
                game.setSubtitles(startSubtitles(_sys, *_target.content, &told, start));
            else if (pack != _target.settings.end())
                game.setSubtitles(startSubtitles(_sys, pack->second,
                                                 choice == _target.settings.end() ? "" : choice->second, &told, start));
            for (const std::string &line : told)
                log::warning("%s", line.c_str());
        }
        const ContentNetwork network = contentNetwork(_target, sameFilesOption());
        game.setContent(network.fingerprint, network.sameFilesOnly);
        if (Error err = game.open(_target.resumeSave))
            return err;
        input::AdventurePointer pointer;
        pointer.configure(input::PointerCommands::kBasic, _target.settings);

        while (true) {
            pointer.textInput(game.typing());
            Event ev;
            while (pointer.poll(_sys, ev, clue::kScreenW, clue::kScreenH)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    return Error::success();
                game.handleEvent(ev);
                pointer.textInput(game.typing());
            }
            game.update(_sys.getMillis());
            if (game.quit())
                return Error::success();
            _sys.updateScreen(_screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
    clue::GameData _data;
};

class ClueMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "clue"; }
    const char *name() const override { return "Clue"; }

    // The UK edition's program is Clue.exe too.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == "clue" || gameId == "clue-uk" ? std::vector<std::string>{"Clue.exe"}
                                                       : std::vector<std::string>{};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        std::vector<DetectedGame> found;
        if (!fs::findFile(dir, "Clue.exe"))
            return found;
        // The version, by Clue.exe; one not in the table is still Clue.
        const std::vector<DetectedGame> exe = detectFromTable(id(), kExecutables, dir);
        const std::string version = exe.empty() ? "unknown release" : exe[0].description;
        const auto add = [&](bool uk, bool cd) {
            std::string what = version;
            if (cd && !exe.empty())
                what += ", CD";
            const clue::Language language = uk ? clue::Language::kUK : clue::Language::kUS;
            found.push_back({id(), uk ? "clue-uk" : "clue", std::string(clue::gameTitle(language)) + " (" + what + ")",
                             uk ? "en-gb" : "en", "windows"});
        };
        if (fs::findDirectory(dir, "Data/Classic")) {
            // An install: the language its files are.
            add(bool(fs::findFile(dir, std::string("Data/Classic/") + kUkOnlyFile)), false);
            return found;
        }
        // The CD, run from the disc or a copy of it: each language it has.
        if (fs::findDirectory(dir, "Data/US"))
            add(false, true);
        if (fs::findFile(dir, std::string("Data/UK/") + kUkOnlyFile))
            add(true, true);
        return found;
    }

    std::vector<GameOption> options(const std::string & /*gameId*/,
                                    const std::filesystem::path & /*dir*/) const override {
        return {sameFilesOption()};
    }

    // Mods are folders of files found before the game's: it has no mods of
    // its own to switch between.
    // A translation's text is written into the game's files.
    ContentSupport contentSupport() const override { return {true, false, true, true}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        const auto language = target.gameId == "clue-uk" ? clue::Language::kUK : clue::Language::kUS;
        if (Error e = clue::releaseFiles(target.path, language, over, files))
            return e;
        adapter = clue::translationAdapter();
        return Error::success();
    }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return clue::officialFiles(gameId);
    }
    std::vector<std::string> secretFiles(const std::string &gameId) const override { return clue::secretFiles(gameId); }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        if (target.gameId != "clue" && target.gameId != "clue-uk")
            return std::nullopt;
        const auto language = target.gameId == "clue-uk" ? clue::Language::kUK : clue::Language::kUS;
        return clue::contentLayout(clue::gameTitle(language), target.path);
    }
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentScriptCapability);
        return game;
    }
    Error reviewContentCode(const GameTarget & /*target*/, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = reviewContentScripts(session, clue::scriptLimits().scriptBytes, review))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return clue::scriptLimits(); }

    // An install, or the CD (one plan for each language it has), copied
    // whole: the game plays from either as it is.
    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        std::vector<ImportPlan> plans;
        for (const DetectedGame &game : detect(source)) {
            ImportPlan plan;
            plan.game = game;
            addFolderToImport(plan, source);
            noteClueImport(plan, !fs::findDirectory(source, "Data/Classic"));
            plan.addPatchLabel = "Add Patch...";
            plan.addPatchTooltip = "The 2.2 patch, unzipped: its Patch.exe, or any file beside it";
            plan.addFolderLabel.clear();
            plan.languageGroup = "clue"; // the CD's Clue and Cluedo: one game, chosen by its language
            plans.push_back(std::move(plan));
        }
        // The US game first: the CD's default.
        std::stable_sort(plans.begin(), plans.end(), [](const ImportPlan &a, const ImportPlan &b) {
            return a.game.gameId == "clue" && b.game.gameId != "clue";
        });
        return plans;
    }

    // The 2.2 patch: for an import, or alone (Apply Patch on a game's folder).
    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        if (plan.game.gameId != "clue" && plan.game.gameId != "clue-uk") {
            message = "not a Clue game";
            return false;
        }
        const auto patch = findPatchFolder(file);
        if (!patch) {
            message = "not the Clue 2.2 patch's files (unzipped: its Patch.exe, Clue.exe and the rest)";
            return false;
        }
        const bool alone = plan.files.empty();
        if (!addPatch(plan, *patch)) {
            message = "the 2.2 patch is being copied already";
            return false;
        }
        if (alone)
            plan.notes = {plan.game.gameId == "clue-uk"
                              ? "The 2.2 patch's files, beside the game's Clue.exe: they're found before the "
                                "game's own. Cluedo keeps its own dialogs: the patch's are the US game's."
                              : "The 2.2 patch's files, beside the game's Clue.exe: they're found before the "
                                "game's own."};
        else
            noteClueImport(plan, !std::any_of(plan.files.begin(), plan.files.end(), [](const ImportPlan::File &f) {
                               return fs::toLower(f.to).rfind("data/classic/", 0) == 0;
                           }));
        return true;
    }

    // 2.2 is the last patch known, for both games (Cluedo keeps its own
    // dialogs, addPatch); a release not in the table isn't offered it.
    GameAddons addons(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "clue" && gameId != "clue-uk")
            return {};
        const std::vector<DetectedGame> exe = detectFromTable(id(), kExecutables, dir);
        if (exe.empty())
            return {};
        if (exe[0].description == "2.2")
            return {AddonStatus::kInstalled, AddonStatus::kUnsupported};
        return {AddonStatus::kAvailable, AddonStatus::kUnsupported};
    }

    // The game's readme.txt, beside Clue.exe in an install and at the CD's
    // top (docs/engines/clue/README.md, What the game is made of).
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != "clue" && gameId != "clue-uk")
            return {};
        return {{"readme.txt", "Readme", ""}};
    }

    // The 2.2 patch kept apart (P9.2): its files over the folder's, from the
    // release the folder is, which addons() offers it only on 2.0.
    AddonLayers addonLayers(const std::string &gameId) const override {
        return gameId == "clue" ? AddonLayers{kPatchLayer, ""} : AddonLayers{};
    }
    Error addOnLayers(const GameTarget &target, const ImportPlan &plan, bool expansion,
                      std::vector<OfficialLayerPlan> &out) const override {
        if (target.gameId != "clue" || expansion)
            return Error::fail("Only the US game's 2.2 patch is known");
        auto files = std::make_shared<const ImportPlan>(plan);
        OfficialLayerPlan patch;
        patch.id = kPatchLayer;
        patch.kind = ContentKind::kOfficialPatch;
        patch.sourceRelease = std::string(kBaseContentRelease);
        patch.resultRelease = "2.2";
        for (const char *name : kPatchFiles) {
            const auto it = std::find_if(files->files.begin(), files->files.end(), [&](const ImportPlan::File &f) {
                return fs::toLower(f.to) == fs::toLower(name);
            });
            if (it == files->files.end())
                return Error::fail(std::string("The 2.2 patch's ") + name + " isn't in it");
            patch.files.push_back(importLayerSource(files, *it, name));
        }
        out = {std::move(patch)};
        return Error::success();
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "clue" && gameId != "clue-uk")
            return {};
        const std::vector<DetectedGame> exe = detectFromTable(id(), kExecutables, dir);
        return {clue::gameTitle(gameId == "clue-uk" ? clue::Language::kUK : clue::Language::kUS), "",
                exe.empty() ? "" : exe[0].description, ""};
    }

    // Clue.exe as its release has it, and every file of the game's data
    // its readers take: the menus' layouts (dialogInfo.res, a RESI file),
    // the mansion (clue.lvl) and each resource drive (.res, .a, .o).
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "clue" && gameId != "clue-uk")
            return MetaEngine::verifyGameFiles(gameId, dir);
        static const std::vector<GameVariant> kAnyExecutable = {
            {"clue", "unknown release", "", "windows", {{"Clue.exe", "", -1}}}};
        std::vector<FileCheck> checks = releaseChecks(kExecutables, kAnyExecutable, "clue", dir);
        clue::GameData data;
        if (Error err = data.open(dir, gameId == "clue-uk" ? clue::Language::kUK : clue::Language::kUS))
            return err;
        const auto relative = [&](const std::filesystem::path &file) {
            return file.lexically_relative(dir).generic_string();
        };
        const FileTest drive = [](const std::filesystem::path &file) -> std::string {
            clue::DataDrive d;
            const Error err = d.open(file);
            return err ? err.message : std::string();
        };
        const auto required = [&](const char *name, const FileTest &test) {
            const std::filesystem::path *file = data.find(name);
            checks.push_back({file ? relative(*file) : name, test});
        };
        required("dialogInfo.res", [](const std::filesystem::path &file) -> std::string {
            std::vector<uint8_t> bytes;
            clue::Resi resi;
            if (!readFile(file, bytes))
                return "can't be read";
            const Error err = clue::parseResi(bytes, resi);
            return err ? err.message : std::string();
        });
        required("clue.lvl", [](const std::filesystem::path &file) -> std::string {
            clue::DataDrive d;
            clue::Level level;
            Error err = d.open(file);
            if (!err)
                err = clue::parseLevel(d, level);
            return err ? err.message : std::string();
        });
        for (const char *ext : {".res", ".a", ".o"})
            for (const std::filesystem::path &file : data.withExtension(ext))
                if (fs::toLower(file.filename().string()) != "dialoginfo.res")
                    checks.push_back({relative(file), drive});
        return verifyFiles(dir, checks);
    }

    // The music is the CD's audio tracks, which no file on the disc holds:
    // it plays only once they're ripped into the game's files
    // (KNOWN_DIFFERENCES.md), and the game is silent without them.
    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "clue" && gameId != "clue-uk")
            return {};
        clue::GameData data;
        if (data.open(dir, gameId == "clue-uk" ? clue::Language::kUK : clue::Language::kUS))
            return {};
        for (int track = 2; track <= 5; track++)
            for (const char *ext : {".wav", ".mp3"})
                if (data.find("track0" + std::to_string(track) + ext))
                    return {};
        return "Its music is the CD's audio tracks, and they aren't here. Rip them into the game's folder from an "
               "image of the CD: reluva-tool cue-rip <the image's .cue> <the game's folder>.";
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "clue" || gameId == "clue-uk";
        if (caps.actionBindings)
            caps.nativeControls = NativeControls::kLauncherOnly; // its arrows and Shift are fixed
        caps.resume = caps.actionBindings;
        caps.manualPause = caps.actionBindings;
        caps.minimumSafeFps = 30;
        caps.maximumSafeFps = caps.actionBindings ? 60 : 0;
        if (caps.actionBindings)
            caps.joystickEventMode = JoystickEventMode::kRaw;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        return gameplayCapabilities(target.gameId).resume ? clue::localSaves(target.savePath)
                                                          : std::vector<SavedGameInfo>{};
    }

    // The view's, then the pointer's; one conflict scope for both, as both
    // are read at once on the board.
    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        if (!gameplayCapabilities(gameId).actionBindings)
            return {};
        std::vector<InputAction> actions = clue::Play::inputActions();
        for (InputAction &action : input::AdventurePointer::actions(input::PointerCommands::kBasic))
            actions.push_back(std::move(action));
        for (InputAction &action : actions)
            action.conflictContext = "clue";
        return actions;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<ClueEngine>(system, target);
    }
};

} // namespace

const MetaEngine &clueMetaEngine() {
    static const ClueMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
