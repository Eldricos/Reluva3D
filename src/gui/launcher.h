// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/config.h"
#include "common/content_layout.h"
#include "common/content_manager.h"
#include "common/detection.h"
#include "engines/content_start.h"
#include "engines/engine.h"

#include <SDL3/SDL_dialog.h>

#include <array>
#include <functional>
#include <atomic>
#include <filesystem>
#include <future>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace reluva {

class SdlSystem;

/** What the launcher's games are started for. */
enum class LauncherPurpose {
    kPlay, ///< reluva: playing them
    kView  ///< reluva-viewer: their engines' data viewers, and the testbed
};

/**
 * What a program adds to the launcher: reluva-viewer's Tests window, which
 * reluva, built without it, never has.
 */
class LauncherExtension {
public:
    virtual ~LauncherExtension() = default;
    /**
     * Its buttons, in the launcher's column of them.
     * @param selected The entry selected in the list ("" if none).
     */
    virtual void drawButtons(const std::string &selected) = 0;
    /** Its windows, over the launcher, each frame. */
    virtual void drawWindows() = 0;
};

/** The kinds of file dialog the launcher asks for. */
enum class LauncherDialog { kOpenFolder, kOpenFile, kSaveFile };

/**
 * Answers a file dialog in the system's place: the path chosen, or nothing
 * for a dialog cancelled. For tests, which have no dialogs to show.
 */
using LauncherChooser = std::function<std::optional<std::string>(LauncherDialog)>;

/** The game list UI, drawn with Dear ImGui on the SDL renderer. */
class Launcher {
public:
    /**
     * Sets Dear ImGui up on `system`'s window and renderer, for as long as
     * the launcher lives; the selection starts at the game last started.
     * `system` and `config` must outlive it.
     */
    Launcher(SdlSystem &system, Config &config, LauncherPurpose purpose = LauncherPurpose::kPlay);
    ~Launcher();
    Launcher(const Launcher &) = delete;
    Launcher &operator=(const Launcher &) = delete;

    /**
     * Shows the launcher until the user starts a game or quits.
     * @return The game to start (remembered as the last one started), or
     *         nothing if the user quit.
     */
    std::optional<GameTarget> run();

    /**
     * One frame of what run() shows: the events SDL has waiting, then the
     * launcher drawn once. For tests, which give it input between frames.
     * @param quit Set if the user quit.
     * @return The game the user started in this frame, if they did.
     */
    std::optional<GameTarget> frame(bool &quit);

    /** Answers the launcher's file dialogs with `chooser`'s paths instead of the system's dialogs. */
    void setChooser(LauncherChooser chooser) { _chooser = std::move(chooser); }

    /** Shown in the status bar next time the launcher appears. */
    void setStatus(std::string message) { _status = std::move(message); }
    /** What the status bar shows: what the last action did, or why it failed. */
    const std::string &status() const { return _status; }
    /** Where imported games go by default (a folder each). */
    void setLibraryDir(std::filesystem::path dir) { _libraryDir = std::move(dir); }
    /**
     * Where mod profiles and the mod registry are kept, and reluva.ini's
     * path; the Mods button shows only once these are set.
     */
    void setContentStorage(ContentStorageRoots roots, std::filesystem::path mainIni) {
        _contentRoots = std::move(roots);
        _contentMainIni = std::move(mainIni);
    }
    /** Adds `extension`'s buttons and windows; it must outlive the launcher's use of it. */
    void setExtension(LauncherExtension *extension) { _extension = extension; }

private:
    void drawUi(std::optional<GameTarget> &launch, bool &quit);
    void handlePickedFolder();
    void addGame(const DetectedGame &game, const std::string &path);
    GameTarget targetFromConfig(const std::string &name) const;
    // The target as stored, its description first brought up to date with
    // what's in its folder now (a patch added since, say).
    GameTarget launchTarget(const std::string &name);
    void offerImport(std::vector<ImportPlan> plans, const std::string &source);
    void drawImport();
    void startImport();
    void finishImport();

    static void pickFolderCallback(void *userdata, const char *const *files, int filter);
    // A file dialog of `kind`, the system's or the chooser's, answered
    // through pickFolderCallback.
    void choose(LauncherDialog kind, const SDL_DialogFileFilter *filters = nullptr, int count = 0);
    LauncherChooser _chooser;

    SdlSystem &_sys;
    Config &_config;
    LauncherPurpose _purpose;
    LauncherExtension *_extension = nullptr;
    std::string _selected;
    std::string _status;

    // The folder dialog answers on another thread.
    std::mutex _pickMutex;
    std::optional<std::string> _pickedFolder;
    std::optional<std::string> _pickError;
    std::atomic<bool> _pickInProgress{false};

    // Folder with several matches, waiting for the user to choose one.
    std::string _pendingPath;
    std::vector<DetectedGame> _pendingChoices;

    // What the next folder picked is for.
    enum class Pick {
        kAddGame,
        kImportSource,
        kImportDestination,
        kPatchForImport,
        kPatchForGame,
        kModFolder,
        kModPackage,
        kMovedModFolder,
        kExportProfile,
        kImportProfile,
        kLocateImportMod,
        kImportModPackage,
        kCaptureInstall
    } _pickFor = Pick::kAddGame;
    void pickPatch(Pick purpose);
    void pickExpansion(Pick purpose); // a folder: an expansion's CD or install

    // Importing: what was found and where it goes; then the copying, on a
    // thread of its own, and how it ended.
    std::filesystem::path _libraryDir;
    // Sharing identical files in Reluva's own stores, while it runs.
    std::future<ContentDedupReport> _sharing;
    std::optional<ImportPlan> _importPlan;
    std::vector<ImportPlan> _importLanguages;
    size_t _importLanguage = 0;
    std::string _importSource;
    std::filesystem::path _importDest;
    std::thread _importThread;
    std::atomic<bool> _importRunning{false};
    std::atomic<bool> _importCancel{false};
    std::atomic<bool> _importDone{false};
    std::atomic<uint64_t> _importBytes{0};
    std::atomic<uint64_t> _importTotal{0};
    std::mutex _importMutex;
    std::string _importError;
    // Applying a patch to a game already added (into its own folder),
    // rather than importing a new one.
    std::string _patchTarget;

    // The selected game's options (MetaEngine::options), found again when
    // the selection or its folder's contents may have changed.
    std::string _optionsFor;
    std::vector<GameOption> _options;
    void drawOptions();
    // Every game's options, for the list (found once per game).
    std::map<std::string, std::vector<GameOption>> _listOptions;
    std::string listLabel(const std::string &name);

    // The Mods window: the selected game's mods and profiles. Each change is
    // saved at once by ContentManager, whose content keys are then copied
    // into _config so the launcher's own saves keep them.
    ContentStorageRoots _contentRoots;
    std::filesystem::path _contentMainIni;
    bool _modsOpen = false;
    ContentManager _mods;
    std::string _modsError; // why the game's mods can't be shown
    std::vector<ContentConflict> _modsConflicts;
    RegisteredModResolution _modsReview;
    // The releases the game's stored official layers make, its own first.
    std::vector<OfficialReleaseChoice> _modsReleases;
    std::vector<OfficialLayerProblem> _modsOfficialProblems;
    std::string _modsOfficialError;
    // Layers the game's own folder holds that it can keep apart instead
    // (MetaEngine::officialLayersIn): only for a folder Reluva imported.
    std::vector<std::string> _modsSplitLayers;
    // Add-ons in the game's folder no mod is a copy of yet, which a
    // profile leaves out (MetaEngine::addOnsIn).
    std::vector<ContentAddOn> _modsAddOns;
    std::string _modsRelocating; // the local ID a Find... dialog is for
    std::string _modsDetail;     // the mod whose details are shown
    std::string _modsExporting;  // the profile an Export... dialog is for
    bool _exportLinks = false;   // whether an export names where each mod's package came from
    std::optional<ContentProfileImport> _profileImport;
    std::vector<std::string> _importChoice; // the copy confirmed for each slot
    size_t _importLocating = 0;             // the slot a Locate... dialog is for
    std::string _confirmSelect;             // a profile with missing mods, awaiting confirmation
    enum class NamePrompt { kNone, kCreate, kRename, kDuplicate } _namePrompt = NamePrompt::kNone;
    std::array<char, 64> _nameBuffer{};
    void openMods();
    void reviewMods();
    void drawModsAdvice(const StoredContentProfile &editing);
    void drawModsWindow();
    void drawModsProfiles();
    void drawModsList(const StoredContentProfile *editing);
    void drawModsOfficial(const StoredContentProfile *editing);
    void drawModsAddOns();
    bool importedFolder(const std::filesystem::path &path) const;
    Error keepSelectedLayers();
    void drawModsOrder(const StoredContentProfile &editing);
    void drawNamePrompt();
    void drawProfileImport();
    void drawSelectConfirm();
    void openImport(ContentProfileImport import, std::vector<std::string> selected);
    std::string modNames(const std::vector<std::string> &ids) const;
    void drawModDetails(const RegisteredModObservation &mod);
    // The script of the mod whose details are shown (P6.8): the level it
    // wants, or why it can't run, read once.
    struct ModScript {
        std::string localId;
        ContentScriptLevel wants = ContentScriptLevel::kNone;
        std::string problem; // empty: none, or a script that can run
        bool present = false;
    };
    ModScript _modScript;
    // A script's settings being changed, for the selected profile.
    struct ScriptSettings {
        std::string label; // the mod's
        std::filesystem::path file;
        std::vector<ContentScriptOption> options;
        ContentScriptData data;
        std::string error;
    };
    std::optional<ScriptSettings> _scriptSettings;
    void drawModScript(const RegisteredModObservation &mod);
    // Where the mod whose details are shown came from (P6.9a), read once,
    // and the player's note as it is being edited.
    struct ModSource {
        std::string localId;
        ContentProvenance provenance;
        std::string problem;
        std::vector<char> note;
    };
    ModSource _modSource;
    void drawModSource(const RegisteredModObservation &mod);
    // What the last package import has to tell the player: a signer changed (P6.9b).
    std::vector<std::string> _importWarnings;
    void drawImportWarnings();
    // A package being added (P6.9d): where the game's layout says its files
    // go, and the player's choices where it can't tell.
    struct PackageLayout {
        std::string package;
        ContentLayout layout;
        ContentLayoutCheck check;
        std::vector<ContentLayoutChoice> choices;
        std::vector<std::vector<char>> names; // each slot's name as it is typed
        bool forImport = false;               // for the profile import's slot `_importLocating`
        std::string error;
    };
    std::optional<PackageLayout> _packageLayout;
    // Adds the package at `path`, checked against the game's layout first;
    // asks the player where it can't tell where its files go.
    void addPackage(const std::string &path, bool forImport);
    void unpackPackage(const std::string &path, const std::map<std::string, std::string> *placement, bool forImport);
    void drawPackageLayout();
    // A copy of the game patched outside Reluva (P6.9g), as compared with
    // the game's own files, and the name its changes are to be kept under;
    // offered only for a game Reluva imported, whose files are the originals.
    bool _modsCanCapture = false;
    std::optional<ContentCaptureSurvey> _capture;
    std::vector<char> _captureName;
    void surveyCapture(const std::string &folder);
    void drawCapture();
    // The import's slot `i`: its package and where to get it, and how the copy chosen compares.
    void drawImportSource(size_t i);
    // A mod just added for the import's slot `_importLocating`: chosen there if it's the one.
    void takeForImport(const std::string &id, const std::string &from);
    void openScriptSettings(const RegisteredModObservation &mod);
    void drawScriptSettings();
    // Shows what happened in the status bar; after a change, takes its keys.
    void modsChanged(const Error &error, const std::string &done);
    // Changes refresh the lists the window is drawing from, so each waits
    // until the window is drawn.
    std::function<Error()> _modsAction;
    std::string _modsActionDone;
    void modsLater(std::function<Error()> action, std::string done);

    // Starting a game with its selected mod profile, and the questions
    // _start asks on the way.
    ContentManager _starter; // apart from _mods, so an open Mods window is left alone
    ContentStart _start;
    // `safe`: safe mode, without the selected profile's mods (ContentStart::beginSafe).
    void requestStart(const std::string &name, std::optional<GameTarget> &launch, bool safe = false);
    void afterStart(std::optional<GameTarget> &launch);
    void drawStartRecover(std::optional<GameTarget> &launch);
    void drawStartWarnings(std::optional<GameTarget> &launch);
    void drawStartCode(std::optional<GameTarget> &launch);

    // Settings at three levels (common/settings.h): for every game, for an
    // engine's games, and with each game. The Settings window edits the
    // first two; the selected game's own are shown with its options.
    bool _settingsOpen = false;
    std::string _settingsEngine; // the engine whose games' settings the window shows; "" for every game
    void drawSettingsWindow();
    // One setting kept in `section`: its value there, or the one above it
    // (`engineId`'s, then every game's, then the default) when unset.
    void drawSetting(const std::string &section, const std::string &engineId, const GameOption &option);
    // `from`: where it comes from ("default", "every game's", "engine's").
    std::string inheritedValue(const std::string &section, const std::string &engineId, const GameOption &option,
                               std::string *from = nullptr) const;
};

} // namespace reluva
