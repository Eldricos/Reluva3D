// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "gui/binding_capture.h"
#include "gui/library_view.h"
#include "gui/system_info.h"

#include "common/config.h"
#include "common/content_layout.h"
#include "common/content_manager.h"
#include "common/settings.h"
#include "backends/platform/sdl3/sdl_system.h"
#include <SDL3/SDL.h>
#include "common/detection.h"
#include "engines/content_start.h"
#include "engines/engine.h"

#include <SDL3/SDL_dialog.h>

#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

struct ImVec2;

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

/**
 * Opens a URL in the system's place (a file:// one in its file manager, a
 * web page in its browser): whether it was. For tests, which mustn't start
 * the system's programs.
 */
using LauncherOpener = std::function<bool(const std::string &url)>;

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
    /** Have `opener` open what the launcher would hand the system's programs. */
    void setOpener(LauncherOpener opener) { _opener = std::move(opener); }

    /** Shown in the status bar next time the launcher appears. */
    void setStatus(std::string message) { _status = std::move(message); }
    /** What the status bar shows: what the last action did, or why it failed. */
    const std::string &status() const { return _status; }
    /** What the Mods window's Language section says of the chosen translation: how far it is, or why not known. */
    const std::string &languageText() const { return _languageText; }
    /** Where imported games go by default (a folder each). */
    void setLibraryDir(std::filesystem::path dir);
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
    void refreshResumeSaves(const GameTarget &target, bool force);
    void finishResumeScan();
    void stopResumeScan();
    void drawResumePicker(std::optional<GameTarget> &launch, bool busy);
    bool launchResume(const GameTarget &target, const std::string &id, std::optional<GameTarget> &launch);
    std::optional<GameTarget> _resumeContext;
    std::optional<GameTarget> _resumeScanContext;
    std::thread _resumeThread;
    std::atomic<bool> _resumeDone{false};
    std::vector<SavedGameInfo> _resumeScanResult;
    std::string _resumeScanError;
    bool _resumePendingRefresh = false;
    std::vector<SavedGameInfo> _resumeSaves;
    std::chrono::steady_clock::time_point _resumeNextScan{};
    std::string _resumeError;
    std::string _resumePickerTarget;
    std::string _resumeChoice;
    bool _resumePickerOpen = false;
    void handlePickedFolder();
    // A copy, import, move, migration or folder pick is under way, so the
    // library must stay as it is: no launching, adding or maintenance.
    bool libraryBusy() const;
    // `target`'s folder moved or changed: what was found in it (options,
    // size, whether it's there) is looked for again.
    void forgetFolderFacts(const std::string &target);
    // Saves the settings; if that fails, puts `before` back and gives the
    // reason in `message`. True when saved.
    bool saveOrRestore(const Config &before, std::string &message);
    // The library's column widths into the settings; saving them too, and
    // saying so if that fails.
    void storeColumnWidths();
    void saveColumnWidths();
    // Saves the settings; if they can't be, the status line says why.
    void saveConfig();
    // Where each game's own files (settings, saves, screenshots) go, a
    // folder per target.
    std::filesystem::path savesRoot() const { return _libraryDir.parent_path() / "games"; }
    // The content system's mod profiles folder; empty without it.
    std::filesystem::path profilesRoot() const;
    void addGame(const DetectedGame &game, const std::string &path);
    // Adds a game found by Add Game or a scan, unless it can't be played
    // from its folder as it is: then asks for its discs (Discs Needed).
    void addFoundGame(const DetectedGame &game, const std::string &path);
    void drawDiscsNeeded();
    void addDiscForImport(const std::string &disc);
    void relocateToImport(const std::string &target);
    // Locate Game's pick: `target` pointed at `path`, or Discs Needed opened
    // when the game can't be played from there (unless !requireParts).
    void locateTo(const std::string &target, const std::string &path, bool requireParts);
    // The target as stored, its description first brought up to date with
    // what's in its folder now (a patch added since, say).
    GameTarget launchTarget(const std::string &name);
    void offerImport(std::vector<ImportPlan> plans, const std::string &source);
    void drawImport();
    void drawMaintenance();
    void handleMaintenancePick(const std::string &path);
    enum class Pick;
    void pickMaintenance(Pick purpose);
    void startLibraryScan(const std::filesystem::path &root);
    void updateMaintenance();
    void startVerification();
    bool _maintenanceIsScan = false;
    bool _maintenanceResultOpen = false;
    void openGameFolder(bool saves);
    bool _moreOpen = false;
    std::string _moreTarget;
    std::string _duplicateTarget;
    std::string _maintenanceMessage;
    std::filesystem::path _maintenanceFolder; // Offered by the result's Open Folder; empty for none.
    std::string _restoreSource;
    std::string _restoreTarget;
    bool _columnsOpen = false;
    std::thread _maintenanceThread;
    std::atomic<bool> _maintenanceRunning{false};
    std::atomic<bool> _maintenanceDone{false};
    std::atomic<bool> _maintenanceCancel{false};
    std::vector<std::pair<DetectedGame, std::string>> _scanResults;
    std::vector<bool> _scanSelected;
    // Why each one found can't be added as it is (MetaEngine::missingParts), or "".
    std::vector<std::string> _scanMissing;
    bool _scanOpen = false;
    std::string _maintenanceResult;
    std::map<std::string, uint64_t> _installSizes;
    std::map<std::string, bool> _columnVisible;
    void startSizeScan();
    void finishSizeScan();
    void drawColumnSettings();
    void drawLibraryToolbar(const std::vector<std::string> &targets);
    void drawGameContext(const std::string &target);
    void drawCollectionsWindow();
    void saveCollections();
    void saveLibraryFilters();
    void drawLibraryFolders();
    void drawMoveGame();
    void startMoveGame();
    void finishMoveGame();
    // Saves the library folders; puts them back as `previous` and
    // `previousDefault` say, settings too, if saving fails.
    void saveLibraryFolders(const std::vector<std::string> &previous, const std::string &previousDefault);
    void startUpdateCheck(bool manual);
    void finishUpdateCheck();
    void drawDesktopSettings();
    void drawAppearanceSettings();
    void applyAppearance();
    void restoreLauncherWindow();
    void rememberLauncherWindow();
    void saveLauncherSession();
    bool hideToTray();
    void destroyTray();
    void drawRemoveConfirmation();
    void drawResetConfirmation();
    std::string _resetTarget; // The game whose settings Reset is asking about; empty for none.
    void drawScreenshotGallery();
    void drawLogViewer();
    void drawSystemInformation();
    // Sets a player's choice and saves it; if the save fails, puts the old
    // value back (none, if it had none) and says why.
    // With no `value`, the key is unset.
    bool saveSetting(const std::string &section, const std::string &key, const std::optional<std::string> &value);
    // Saves a diagnostic report, about `target`'s game too unless it's empty, and says where.
    void saveDiagnosticReport(const std::string &target);
    bool _systemInfoOpen = false;
    std::vector<sysinfo::Section> _systemInfo; // Gathered on opening and on Refresh.
    bool _logsOpen = false;
    std::string _logsTarget;
    std::filesystem::path _logChosen;
    std::filesystem::path _logLoaded;
    std::vector<std::string> _logLines;
    bool _logCut = false; // Whether the loaded log's start was left out, being large.
    char _logFilter[128]{};
    std::string _logFilterApplied;   // The filter _logVisible was made for.
    std::vector<size_t> _logVisible; // Indexes of _logLines that match the filter.
    bool _screenshotsOpen = false;
    std::string _screenshotsTarget;
    std::filesystem::path _screenshotSelected;
    std::filesystem::path _screenshotLoaded;
    SDL_Texture *_screenshotPreview = nullptr;
    bool _screenshotDelete = false;
    std::string _removeTarget;
    bool _removeOwned = false;    // its files are Reluva's to delete, as the window appeared
    bool _removeShortcuts = true; // Remove's choice to delete the game's recorded shortcuts too.
    std::string _lastSelected;
    int _windowX = 0;
    int _windowY = 0;
    int _windowW = 0;
    int _windowH = 0;
    bool _windowPositionValid = false;
    bool _windowMaximized = false;
    bool _trayHidden = false;
    bool _trayRestore = false;
    bool _trayQuit = false;
    SDL_Tray *_tray = nullptr;
    std::string _theme = "dark";
    float _customAccent[3] = {0.26f, 0.52f, 0.85f};
    float _customBackground[3] = {0.08f, 0.09f, 0.11f};
    float _customText[3] = {0.94f, 0.94f, 0.94f};
    std::string _detailsScrollTarget;
    float _sidebarWidth = 240.0f;
    float _interfaceScale = 1.0f;
    float _customPanel[3] = {0.12f, 0.13f, 0.16f};
    float _customSelection[3] = {0.19f, 0.36f, 0.62f};
    float _customButton[3] = {0.20f, 0.30f, 0.45f};
    float _dpiScale = 1.0f;
    bool _appearanceDirty = false;
    bool _minimizeToTray = false;
    void drawPortableMigration(bool &quit);
    bool _portableChoiceOpen = false;
    bool _portableMigrationRunning = false;
    bool _portableRestartRequired = false;
    std::thread _portableThread;
    std::atomic<bool> _portableDone{false};
    std::atomic<bool> _portableCancel{false};
    std::string _portableError;
    std::vector<std::string> _libraryFolders;
    std::string _defaultLibrary;
    bool _libraryFoldersOpen = false;
    bool _moveOpen = false;
    std::string _moveTarget;
    std::string _moveLibrary;
    std::filesystem::path _moveSource;
    std::filesystem::path _moveDestination;
    std::thread _moveThread;
    std::atomic<bool> _moveRunning{false};
    std::atomic<bool> _moveDone{false};
    std::atomic<bool> _moveCancel{false};
    std::string _moveError;
    // Whether the move may delete the old copy: Reluva made it (checked again
    // once copied), and how it was when copying began.
    bool _moveOwned = false;
    std::optional<std::string> _moveSourceState;
    bool _moveMarked = false; // the copy holds its owner marker
    std::thread _updateThread;
    std::atomic<bool> _updateDone{false};
    std::atomic<bool> _updateCancel{false};
    bool _updateAvailable = false;
    bool _updateManual = false;
    bool _updateRunning = false;
    bool _updateSuccess = false;
    std::chrono::steady_clock::time_point _nextUpdatePoll{};
    bool _updateNotice = false;
    std::string _updateResult;
    std::string _updateMessage;
    bool _portableAtStartup = false;
    bool _rememberFilters = true;
    std::map<std::string, float> _columnWidths;
    int _tableRevision = 0;
    bool _widthsDirty = false;
    char _renameCollection[128]{};
    std::string _renameFrom;
    // What the toolbar narrows the list to now.
    library::FilterState libraryFilter() const;
    // Draws with the draw list only, at pos, so the cursor stays where the caller's items left it.
    void drawLibraryIcon(const std::string &target, const std::string &label, const ImVec2 &pos, float size,
                         bool available);
    std::string _libraryView = "details";
    bool _favouritesFirst = false;
    bool _favouritesOnly = false;
    char _librarySearch[256]{};
    std::map<std::string, std::string> _libraryFilters;
    std::vector<std::string> _collections;
    std::string _activeCollection;
    bool _collectionsOpen = false;
    char _collectionName[128]{};
    std::string _collectionError;
    std::string _collectionEdit;
    std::thread _sizeThread;
    std::atomic<bool> _sizeCancel{false};
    std::atomic<bool> _sizeDone{false};
    std::map<std::string, uint64_t> _sizeResults;
    std::chrono::steady_clock::time_point _nextSizeScan{};
    std::map<std::string, GameTitleInfo> _columnTitles;
    std::map<std::string, std::string> _columnLanguages;
    void startImport();
    void finishImport();

    // Asks the system for a folder, for `purpose`; handlePickedFolder takes
    // the answer on a later frame.
    void openFolderDialog(Pick purpose);
    static void pickFolderCallback(void *userdata, const char *const *files, int filter);
    // A file dialog of `kind` for `purpose`, the system's or the chooser's,
    // answered through pickFolderCallback.
    void choose(Pick purpose, LauncherDialog kind, const SDL_DialogFileFilter *filters = nullptr, int count = 0);
    LauncherChooser _chooser;
    LauncherOpener _opener;
    // `url` opened by the system's program for it (or the opener).
    Error openUrl(const std::string &url);
    // The folder or file `path` opened so.
    Error openFolder(const std::filesystem::path &path);
    Error openFile(const std::filesystem::path &path);

    SdlSystem &_sys;
    Config &_config;
    LauncherPurpose _purpose;
    LauncherExtension *_extension = nullptr;
    std::string _selected;
    std::string _status;

    // SDL may answer after the launcher has been destroyed. The callback owns
    // a separate reference to this state, never a pointer to the launcher.
    struct PickState {
        std::mutex mutex;
        std::optional<std::string> folder;
        std::optional<std::string> error;
        std::atomic<bool> pending{false};
        // What the file dialog offers, which SDL reads until it answers.
        std::string filterName;
        std::string filterPattern;
        std::array<SDL_DialogFileFilter, 2> filters{};
    };
    std::shared_ptr<PickState> _pickState = std::make_shared<PickState>();

    // Folder with several matches, waiting for the user to choose one.
    std::string _pendingPath;
    std::vector<DetectedGame> _pendingChoices;

    // A game Add Game or Locate Game found that needs its discs to be
    // played: the engine's reason, what went wrong with a disc picked for
    // it, and for Locate Game the entry the import is to be pointed at.
    struct DiscsNeeded {
        DetectedGame game;
        std::string path;
        std::string reason;
        std::string problem;
        std::string locateTarget;
    };
    std::optional<DiscsNeeded> _discsNeeded;

    // What the next folder picked is for.
    enum class Pick {
        kAddGame,
        kImportSource,
        kImportDestination,
        kPatchForImport,
        kPatchForGame,
        kExpansionForGame,
        kLocateGame,
        kScanGames,
        kBackupGame,
        kRestoreGame,
        kExportLibrary,
        kImportLibrary,
        kAddLibraryFolder,
        kDiscForAdd,
        kModFolder,
        kModPackage,
        kMovedModFolder,
        kExportProfile,
        kImportProfile,
        kLocateImportMod,
        kImportModPackage,
        kCaptureInstall,
        kSettingFile
    } _pickFor = Pick::kAddGame;
    std::string _pickedGameTarget; // the game the folder or file being picked is for
    std::string _pickedSetting;    // kSettingFile: the setting's key, in the section _pickedGameTarget
    void pickSettingFile(const std::string &section, const GameOption &option);
    void pickPatch(Pick purpose);
    void pickExpansion(Pick purpose); // a folder: an expansion's CD or install

    // Importing: what was found and where it goes; then the copying, on a
    // thread of its own, and how it ended.
    std::filesystem::path _libraryDir;
    // Sharing identical files in Reluva's own stores, while it runs.
    std::future<ContentDedupReport> _sharing;
    std::optional<ImportPlan> _importPlan;
    std::vector<ImportPlan> _importLanguages;
    // The library entry an import is for, from Locate Game's Discs Needed:
    // pointed at the imported folder instead of a new entry added.
    std::string _importLocateTarget;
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
    // Applying a patch or an expansion to a game already added (into its
    // own folder), rather than importing a new one.
    std::string _patchTarget;
    bool _patchExpansion = false;
    // While the content system keeps the game's mods, the add-on is kept
    // as official layers instead, by this manager, on the import's thread.
    std::unique_ptr<ContentManager> _addOnManager;

    // The selected game's options (MetaEngine::options), found again when
    // the selection or its folder's contents may have changed.
    std::string _optionsFor;
    std::vector<GameOption> _options;
    /** The selected game's own options, read again when Game Settings shows another game. */
    void loadOptions();
    void drawOptionList();
    void drawGameSettingsWindow();
    void drawControllerProfiles();
    void drawAssignedInputMonitor();
    void drawInputBindings();
    /** How one of the launcher's own windows is sized. */
    enum class WindowSize {
        kLarge, ///< most of the launcher (layout::largeWindowWidth)
        kFit,   ///< its content's height, at a given width
    };
    /**
     * Begins one of the launcher's own windows: centred, its size set by
     * `size`, over a dimmed launcher. Only the newest one open takes input;
     * Escape closes it. Always followed by ImGui::End.
     * @param width for kFit, unscaled
     */
    bool beginWindow(const char *name, bool *open, WindowSize size, float width = 0);
    /** Drops the windows not drawn this frame and keeps the dimming under the newest. */
    void finishWindows();
    /**
     * Add Binding's popup: listens for one input for the action
     * _bindingCapture names, on the devices of the player _bindingPlayer,
     * and binds it with `assign`. Escape or Cancel stops it with `cancel`.
     */
    void drawBindingCapture(const std::vector<InputAction> &actions, const GameplayCapabilities &capabilities,
                            int players, const std::function<void(const std::string &)> &assign,
                            const std::function<void()> &cancel);
    bool _controllerProfilesOpen = false;
    std::string _editingProfile;
    std::string _monitorDevice;
    std::string _identifySection;
    std::string _identifyKey;
    SdlSystem::ControllerPreview _profilePreview;
    SdlSystem::ControllerPreview _assignedPreview[2];
    settings::AnalogueFilter _assignedFilter[2];
    std::map<std::string, std::string> _assignedFilterSettings[2];
    int _assignedFilterFrame[2] = {-1, -1};
    SdlSystem::ForceCapabilities _forceCapabilities;
    std::string _forceCapabilityDevice;
    std::string _forceTestMessage;
    std::string _forceTestMessageDevice;
    std::string _assignedMonitorTarget;
    bool _assignedMonitorOpen = false;
    bool _identifyArmed = false;
    bool _gearCaptureArmed = false;
    int _gearCaptureSelector = -1;
    std::string _gearCaptureDevice;
    std::string _gearCaptureSection;
    std::string _gearCaptureMessage;
    int _calibrationStep = -1;
    int _calibrationSteeringAxis = -1;
    std::string _calibrationDevice;
    std::string _calibrationProfile;
    std::vector<float> _calibrationRest;
    std::map<std::string, std::string> _calibrationValues;
    std::string _calibrationError;
    settings::StableAxes _calibrationSamples;
    int _calibrationSampleFrame = -1;
    int _calibrationSampleStep = -1;
    settings::StablePosition _shifterCapture[2];
    std::string _shifterCaptureIdentity[2];
    int _shifterCaptureFrame[2] = {-1, -1};
    char _newProfileName[80]{};
    bool _inputBindingsOpen = false;
    std::vector<std::string> _windows;      // the launcher's own windows open, oldest first
    std::vector<std::string> _windowsDrawn; // those begun this frame
    std::string _windowsFront;              // the one the dimming was last put under
    std::string _bindingsTarget;
    std::string _bindingCapture;  // the binding key Add Binding is listening for, "" when it isn't
    int _bindingPlayer = 0;       // whose controllers Add Binding listens to
    bool _bindingResting = false; // the devices' rest samples below are taken
    // Each device's sample when listening began, by device key; what's held
    // in it is ignored until it's let go and used again.
    std::map<std::string, GamepadState> _bindingRest;
    std::map<std::string, capture::Device> _bindingDeviceRest;
    std::map<std::string, SdlSystem::ControllerPreview> _bindingPreview;
    int _bindingModifierCandidate = 0;
    std::string _bindingError;
    std::string _bindingErrorFor; // the binding key the error is about, shown beside it
    std::map<std::string, std::string> _pendingBindings;
    /** Controller assignments, profiles and actions for a level of the settings. */
    void drawControllerSettings(const std::string &section, const std::string &engineId,
                                const GameplayCapabilities *capabilities);
    void drawGameplaySettings(const std::string &section, const std::string &engineId,
                              const GameplayCapabilities *capabilities);
    bool _gameSettingsOpen = false;
    std::string _gameSettingsTarget;
    // Every game's options, for the list (found once per game).
    std::map<std::string, std::vector<GameOption>> _listOptions;
    std::string listLabel(const std::string &name);
    SDL_Texture *gameIcon(const std::string &name);
    void cacheGameIcon(const std::string &name, const std::filesystem::path &source);
    std::filesystem::path iconCachePath(const std::string &name) const;
    std::map<std::string, SDL_Texture *> _gameIcons;
    bool gameAvailable(const std::string &name) const;
    // Which games are there, with their titles, add-ons and what's missing:
    // every game's at once; or, from time to time, the next one's, so that
    // no frame waits for all their folders.
    void refreshAvailability();
    void refreshAvailability(const std::string &name);
    void refreshNextAvailability();
    size_t _nextToRefresh = 0; // refreshNextAvailability's, in the order of the settings
    std::map<std::string, bool> _available;
    std::map<std::string, GameAddons> _addons;
    std::map<std::string, std::string> _missingContent; // MetaEngine::missingContent, for games found
    std::chrono::steady_clock::time_point _nextAvailabilityCheck{};
    int _sortColumn = 0;
    bool _sortAscending = true;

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
    // Whether the game shows a profile's translation (ContentSupport::translations),
    // and how far the chosen one is with its text, worked out on a thread of
    // its own, as reading the game's text can take a second or two.
    bool _modsTranslations = false;
    bool _modsSubtitles = false; // ContentSupport::subtitles
    struct LanguageProgress {
        std::string error;
        TranslationProgress progress;
    };
    std::string _languageFor; // the translation's local ID and folder the progress is of
    std::future<LanguageProgress> _languageWork;
    std::optional<LanguageProgress> _language;
    std::string _languageText;
    void drawModsLanguage(const StoredContentProfile *editing);
    void drawModsSubtitles(const StoredContentProfile *editing);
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
    // A folder or file picked for the Mods window: true if it was one.
    bool handleModsPick(const std::string &path);
    // Where `target`'s saves are as its start would set them: with the
    // selected mod profile's folder, when its engine applies mods.
    void setStartSavePaths(GameTarget &target) const;
    // What a start of `target` would play, read from its saved choices
    // (ContentManager::playedContent): for listing its saves. Nothing
    // without the content system.
    Error setPlayedContent(GameTarget &target) const;
    // The game started from `target` as requestStart starts it: through
    // its mod profile, when its engine applies mods.
    void requestStart(GameTarget target, std::optional<GameTarget> &launch, bool safe);

    // Settings at three levels (common/settings.h): for every game, for an
    // engine's games, and with each game. The Settings window edits the
    // first two; the Game Settings window edits the selected target.
    bool _settingsOpen = false;
    std::string _settingsEngine; // the engine whose games' settings the window shows; "" for every game
    void drawSettingsWindow();
    // One setting kept in `section`: its value there, or the one above it
    // (`engineId`'s, then every game's, then the default) when unset.
    // `button`, if given, goes beside the dropdown; returns whether it was pressed.
    bool drawSetting(const std::string &section, const std::string &engineId, const GameOption &option,
                     const char *button = nullptr);
    // `option` with choices (asChoices); `from`: where its value comes from
    // ("default", "every game's", "engine's").
    std::string inheritedValue(const std::string &section, const std::string &engineId, const GameOption &option,
                               std::string &from) const;
};

/** A configured game as the engines take it, its settings merged (Config::settingsFor); no save folder yet. */
GameTarget targetFromConfig(const Config &config, const std::string &name);

} // namespace reluva
