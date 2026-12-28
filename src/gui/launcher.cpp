// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"

#include "gui/launcher_parts.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "engines/registry.h"
#include "gui/addon_layers.h"
#include "gui/desktop_integration.h"
#include "gui/game_icon.h"
#include "gui/library_layout.h"
#include "gui/library_maintenance.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <utility>

namespace reluva {

using namespace launcher_parts;

// How long after every game's been looked for they're looked for again.
constexpr std::chrono::seconds kAvailabilityEvery(10);

Launcher::Launcher(SdlSystem &system, Config &config, LauncherPurpose purpose)
    : _sys(system), _config(config), _purpose(purpose) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.IniFilename = nullptr; // the launcher keeps its sizes in Reluva's own settings

    float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    if (!std::isfinite(scale) || scale <= 0)
        scale = 1.0f;
    _dpiScale = scale;
    const auto section = Config::kGlobalSection;
    auto number = [&](const char *key, float fallback, float low, float high) {
        try {
            const float value = std::stof(_config.get(section, key));
            if (std::isfinite(value))
                return std::clamp(value, low, high);
        } catch (const std::exception &) {}
        return fallback;
    };
    _theme = _config.get(section, "launcher_theme", "dark");
    if (_theme != "dark" && _theme != "light" && _theme != "system" && _theme != "custom")
        _theme = "dark";
    _interfaceScale = number("interface_scale", 1.0f, 0.75f, 2.0f);
    _sidebarWidth = number("sidebar_width", 240.0f, 180.0f, 800.0f);
    const std::pair<const char *, float *> palette[] = {
        {"accent", _customAccent}, {"background", _customBackground}, {"text", _customText},
        {"panel", _customPanel},   {"selection", _customSelection},   {"button", _customButton}};
    for (const auto &[key, rgb] : palette)
        for (int i = 0; i < 3; ++i)
            rgb[i] = number((std::string("theme_") + key + "_" + std::to_string(i)).c_str(), rgb[i], 0, 1);
    _minimizeToTray = _config.get(section, "minimize_to_tray", "0") == "1";
    _windowW = static_cast<int>(number("launcher_w", 0, 0, 32768));
    _windowH = static_cast<int>(number("launcher_h", 0, 0, 32768));
    _windowX = static_cast<int>(number("launcher_x", 0, -65536, 65536));
    _windowY = static_cast<int>(number("launcher_y", 0, -65536, 65536));
    _windowPositionValid = _config.get(section, "launcher_position_valid") == "1";
    _windowMaximized = _config.get(section, "launcher_maximized") == "1";
    applyAppearance();

    ImGui_ImplSDL3_InitForSDLRenderer(_sys.window(), _sys.renderer());
    ImGui_ImplSDLRenderer3_Init(_sys.renderer());

    _portableAtStartup = desktop::portableMode();
    _lastSelected =
        _config.get(Config::kGlobalSection, "last_selected", _config.get(Config::kGlobalSection, "last_target"));
    if (!_config.hasSection(_lastSelected) || Config::isEngineSection(_lastSelected) ||
        _lastSelected == Config::kGlobalSection)
        _lastSelected.clear();
    _selected = _lastSelected;
    _libraryView = _config.get(Config::kGlobalSection, "library_view", "details");
    if (_libraryView != "details" && _libraryView != "compact" && _libraryView != "icons")
        _libraryView = "details";
    _favouritesFirst = _config.get(Config::kGlobalSection, "favourites_first") == "1";
    _collections = decodeCollections(_config.get(Config::kGlobalSection, "library_collections"));
    for (const auto &target : _config.targets())
        for (const auto &name : decodeCollections(_config.get(target, "collections")))
            if (std::find(_collections.begin(), _collections.end(), name) == _collections.end())
                _collections.push_back(name);
    for (const auto &column : kColumns)
        _columnVisible[column.key] = _config.get(Config::kGlobalSection, std::string("column_") + column.key,
                                                 column.defaultVisible ? "1" : "0") != "0";
    _columnVisible["name"] = true;
    for (const auto &column : kColumns) {
        float width = column.width;
        try {
            const auto saved = std::stof(
                _config.get(Config::kGlobalSection, std::string("column_width_") + column.key, std::to_string(width)));
            if (std::isfinite(saved))
                width = std::clamp(saved, 25.0f, 4000.0f);
        } catch (const std::exception &) {}
        _columnWidths[column.key] = width;
    }
    _rememberFilters = _config.get(Config::kGlobalSection, "remember_filters", "1") != "0";
    if (_rememberFilters) {
        const auto search = decodeCollections(_config.get(Config::kGlobalSection, "library_search"));
        if (!search.empty()) {
            auto text = search.front();
            if (!text.empty() && text.back() == '\x01') // see saveLibraryFilters
                text.pop_back();
            SDL_strlcpy(_librarySearch, text.c_str(), sizeof(_librarySearch));
        }
        _favouritesOnly = _config.get(Config::kGlobalSection, "filter_favourites") == "1";
        _activeCollection = _config.get(Config::kGlobalSection, "filter_collection");
        if (std::find(_collections.begin(), _collections.end(), _activeCollection) == _collections.end())
            _activeCollection.clear();
        for (const auto &[label, key] : kLibraryFilters)
            _libraryFilters[key] = _config.get(Config::kGlobalSection, std::string("filter_") + key);
    }
    const auto savedSort = _config.get(Config::kGlobalSection, "library_sort", "name");
    for (int i = 0; i < kColumnCount; ++i)
        if (savedSort == kColumns[i].key && i != kVersion && _columnVisible[kColumns[i].key])
            _sortColumn = i;
    _sortAscending = _config.get(Config::kGlobalSection, "library_sort_ascending", "1") != "0";
}

Launcher::~Launcher() {
    // Signal every cancellable worker before waiting for any of them.
    _portableCancel = true;
    _moveCancel = true;
    _maintenanceCancel = true;
    _sizeCancel = true;
    _importCancel = true;
    _updateCancel = true;
    stopResumeScan();
    _sys.stopForceTest();
    destroyTray();
    if (_screenshotPreview)
        SDL_DestroyTexture(_screenshotPreview);
    if (_portableThread.joinable())
        _portableThread.join();
    saveLibraryFilters();
    if (_widthsDirty)
        saveColumnWidths();
    if (_moveThread.joinable())
        _moveThread.join();
    if (_updateThread.joinable())
        _updateThread.join();
    if (_maintenanceThread.joinable())
        _maintenanceThread.join();
    if (_sizeThread.joinable())
        _sizeThread.join();
    if (_importThread.joinable())
        _importThread.join();
    for (const auto &[name, texture] : _gameIcons) {
        (void)name;
        if (texture)
            SDL_DestroyTexture(texture);
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

std::optional<GameTarget> Launcher::run() {
    _sys.resetForLauncher();
    restoreLauncherWindow();
    _nextUpdatePoll = {};
    _nextAvailabilityCheck = {};
    stopResumeScan();
    _resumeContext.reset();
    _resumePickerTarget.clear();
    _resumePickerOpen = false;
    std::optional<GameTarget> launch;
    bool quit = false;
    while (!launch && !quit)
        launch = frame(quit);
    _sys.stopForceTest();
    SDL_SetRenderScale(_sys.renderer(), 1.0f, 1.0f);
    rememberLauncherWindow();
    saveLauncherSession();
    destroyTray();
    saveLibraryFilters();
    if (_widthsDirty)
        saveColumnWidths();

    if (launch) {
        _config.set(Config::kGlobalSection, "last_target", launch->target);
        saveConfig();
    }
    stopResumeScan();
    return launch;
}

std::optional<GameTarget> Launcher::frame(bool &quit) {
    SDL_Renderer *renderer = _sys.renderer();
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        ImGui_ImplSDL3_ProcessEvent(&ev);
        if (ev.type == SDL_EVENT_QUIT)
            quit = true;
        if (ev.type == SDL_EVENT_WINDOW_MINIMIZED && ev.window.windowID == SDL_GetWindowID(_sys.window()) &&
            _minimizeToTray && !_trayHidden)
            hideToTray();
        if (ev.type == SDL_EVENT_SYSTEM_THEME_CHANGED && _theme == "system")
            _appearanceDirty = true;
    }
    _sys.updateForceTest();
    if (_trayQuit)
        quit = true;
    if (_trayRestore) {
        _trayRestore = false;
        _trayHidden = false;
        SDL_ShowWindow(_sys.window());
        SDL_RestoreWindow(_sys.window());
        if (_windowMaximized)
            SDL_MaximizeWindow(_sys.window());
        SDL_RaiseWindow(_sys.window());
        destroyTray();
    }
    if (quit)
        return std::nullopt;
    if (_trayHidden || (SDL_GetWindowFlags(_sys.window()) & SDL_WINDOW_MINIMIZED)) {
        SDL_Delay(40);
        return std::nullopt;
    }
    rememberLauncherWindow();
    const float dpi = SDL_GetWindowDisplayScale(_sys.window());
    if (std::isfinite(dpi) && dpi > 0 && std::abs(dpi - _dpiScale) > 0.01f) {
        _dpiScale = dpi;
        _appearanceDirty = true;
    }
    if (_appearanceDirty) {
        applyAppearance();
        ++_tableRevision;
        _appearanceDirty = false;
    }

    handlePickedFolder();
    finishImport();
    finishMoveGame();
    finishUpdateCheck();
    if (std::chrono::steady_clock::now() >= _nextUpdatePoll) {
        _nextUpdatePoll = std::chrono::steady_clock::now() + std::chrono::minutes(1);
        const auto now =
            std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
                .count();
        if (!_updateRunning && !_updateNotice && desktop::updateCheckAvailable() &&
            _purpose == LauncherPurpose::kPlay && _config.get(Config::kGlobalSection, "check_updates", "1") == "1" &&
            desktop::updateCheckDue(_config, now))
            startUpdateCheck(false);
    }
    updateMaintenance();
    finishSizeScan();
    if (_columnVisible["install_size"] && !_sizeThread.joinable() && !_importRunning &&
        std::chrono::steady_clock::now() >= _nextSizeScan)
        startSizeScan();
    if (!_importRunning && !_maintenanceRunning && !_moveRunning) {
        if (_nextAvailabilityCheck == std::chrono::steady_clock::time_point{}) // something changed
            refreshAvailability();
        else if (std::chrono::steady_clock::now() >= _nextAvailabilityCheck)
            refreshNextAvailability();
    }

    std::optional<GameTarget> launch;
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    // While a binding is captured, the arrows and the pad's buttons are
    // what's being bound, not moves through the window.
    constexpr ImGuiConfigFlags kNavigation = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    if (_inputBindingsOpen && !_bindingCapture.empty())
        ImGui::GetIO().ConfigFlags &= ~kNavigation;
    else
        ImGui::GetIO().ConfigFlags |= kNavigation;
    ImGui::NewFrame();
    drawUi(launch, quit);
    if (!_selected.empty() && _config.hasSection(_selected))
        _lastSelected = _selected;
    if (_portableChoiceOpen || _portableMigrationRunning || _portableRestartRequired)
        launch.reset();
    ImGui::Render();

    ImGuiIO &io = ImGui::GetIO();
    SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
    const auto bg = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
    SDL_SetRenderDrawColor(renderer, static_cast<Uint8>(bg.x * 255), static_cast<Uint8>(bg.y * 255),
                           static_cast<Uint8>(bg.z * 255), 255);
    SDL_RenderClear(renderer);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
    SDL_RenderPresent(renderer);
    return launch;
}

void Launcher::stopResumeScan() {
    if (_resumeThread.joinable())
        _resumeThread.join();
    _resumeDone = false;
    _resumeScanContext.reset();
    _resumeScanResult.clear();
    _resumeScanError.clear();
    _resumePendingRefresh = false;
}

void Launcher::finishResumeScan() {
    if (!_resumeDone)
        return;
    if (_resumeThread.joinable())
        _resumeThread.join();
    _resumeDone = false;
    if (_resumeContext && _resumeScanContext && maintenance::sameSaveContext(*_resumeContext, *_resumeScanContext) &&
        !_resumePendingRefresh) {
        _resumeSaves = std::move(_resumeScanResult);
        _resumeError = std::move(_resumeScanError);
        _resumeNextScan = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    }
    _resumeScanContext.reset();
    _resumeScanResult.clear();
    _resumeScanError.clear();
}

void Launcher::refreshResumeSaves(const GameTarget &target, bool force) {
    const auto now = std::chrono::steady_clock::now();
    const bool changed = !_resumeContext || !maintenance::sameSaveContext(*_resumeContext, target);
    if (changed) {
        _resumeContext = target;
        _resumeChoice.clear();
        _resumeSaves.clear();
        _resumeError.clear();
        _resumeNextScan = {};
    }
    if (force || changed)
        _resumePendingRefresh = true;
    finishResumeScan();
    if (_resumeThread.joinable() || (!_resumePendingRefresh && now < _resumeNextScan))
        return;
    _resumePendingRefresh = false;
    _resumeScanContext = target;
    _resumeDone = false;
    _resumeSaves.clear();
    _resumeError.clear();
    GameTarget scanned = target;
    if (Error err = setPlayedContent(scanned)) {
        _resumeScanContext.reset();
        _resumeError = "Saved games can't be listed as the profile plays: " + err.message;
        _resumeNextScan = now + std::chrono::seconds(10);
        return;
    }
    try {
        _resumeThread = std::thread([this, target = std::move(scanned)] {
            try {
                const auto *meta = findEngine(target.engineId);
                if (meta && meta->gameplayCapabilities(target.gameId).resume)
                    _resumeScanResult = maintenance::normalizeSaves(meta->savedGames(target));
            } catch (const std::exception &err) {
                _resumeScanError = "Save discovery failed: " + std::string(err.what());
            } catch (...) {
                _resumeScanError = "Save discovery failed.";
            }
            _resumeDone = true;
        });
    } catch (const std::exception &err) {
        _resumeScanContext.reset();
        _resumeError = "Could not start save discovery: " + std::string(err.what());
        _resumeNextScan = now + std::chrono::seconds(10);
    }
}

bool Launcher::launchResume(const GameTarget &target, const std::string &id, std::optional<GameTarget> &launch) {
    const auto requested = id;
    if (!maintenance::safeTarget(target.target) || !_config.hasSection(target.target) ||
        !gameAvailable(target.target)) {
        _status = "The selected game is no longer available.";
        return false;
    }
    auto current = launchTarget(target.target);
    setStartSavePaths(current);
    if (!maintenance::sameSaveContext(current, target)) {
        refreshResumeSaves(current, true);
        _status = "Game settings changed. Select a save again after discovery completes.";
        return false;
    }
    stopResumeScan();
    std::vector<SavedGameInfo> fresh;
    _resumeError.clear();
    GameTarget scanned = current;
    if (Error err = setPlayedContent(scanned))
        _resumeError = "Saved games can't be listed as the profile plays: " + err.message;
    try {
        const auto *meta = findEngine(current.engineId);
        if (_resumeError.empty() && meta && meta->gameplayCapabilities(current.gameId).resume)
            fresh = maintenance::normalizeSaves(meta->savedGames(scanned));
    } catch (const std::exception &err) {
        _resumeError = "Save discovery failed: " + std::string(err.what());
    } catch (...) {
        _resumeError = "Save discovery failed.";
    }
    _resumeContext = current;
    _resumeSaves = std::move(fresh);
    _resumeNextScan = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    if (!_resumeError.empty() || std::none_of(_resumeSaves.begin(), _resumeSaves.end(),
                                              [&](const auto &save) { return save.id == requested; })) {
        _status = _resumeError.empty() ? "The selected save is no longer available or compatible." : _resumeError;
        return false;
    }
    current.resumeSave = requested;
    requestStart(std::move(current), launch, false);
    return launch.has_value() || _start.step() != ContentStart::Step::kIdle;
}

void Launcher::drawResumePicker(std::optional<GameTarget> &launch, bool busy) {
    if (_resumePickerOpen) {
        ImGui::OpenPopup("Saved Games");
        _resumePickerOpen = false;
    }
    ImGui::SetNextWindowSize(ImVec2(480, 360), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Saved Games", nullptr)) {
        _resumePickerTarget.clear();
        return;
    }
    const bool eligible = !busy && _config.hasSection(_resumePickerTarget) &&
                          maintenance::safeTarget(_resumePickerTarget) && gameAvailable(_resumePickerTarget);
    if (eligible) {
        auto target = targetFromConfig(_config, _resumePickerTarget);
        setStartSavePaths(target);
        refreshResumeSaves(target, false);
        ImGui::TextWrapped("%s", target.description.c_str());
        if (ImGui::Button("Refresh"))
            refreshResumeSaves(target, true);
        ImGui::SameLine();
        if (_resumeThread.joinable() || _resumePendingRefresh)
            ImGui::TextDisabled("Checking saved games...");
        else
            ImGui::TextDisabled("%zu compatible saves", _resumeSaves.size());
        if (!_resumeError.empty())
            ImGui::TextWrapped("%s", _resumeError.c_str());
        else if (_resumeSaves.empty() && !_resumeThread.joinable() && !_resumePendingRefresh)
            ImGui::TextWrapped("No compatible local saves found for these game settings.");
        ImGui::BeginChild("save_list", ImVec2(0, -2 * ImGui::GetFrameHeightWithSpacing()));
        for (size_t i = 0; i < _resumeSaves.size(); ++i) {
            const auto &save = _resumeSaves[i];
            ImGui::PushID(static_cast<int>(i));
            auto label = save.label.empty() ? save.id : save.label;
            std::replace(label.begin(), label.end(), '#', ' ');
            label += "###save";
            if (ImGui::Selectable(label.c_str(), _resumeChoice == save.id))
                _resumeChoice = save.id;
            ImGui::TextDisabled("%s | %s", save.id.c_str(), maintenance::saveDateLabel(save.modified).c_str());
            ImGui::PopID();
        }
        ImGui::EndChild();
        const bool selected = std::any_of(_resumeSaves.begin(), _resumeSaves.end(),
                                          [&](const auto &save) { return save.id == _resumeChoice; });
        ImGui::BeginDisabled(!selected || !_resumeError.empty() || _resumeThread.joinable() || _resumePendingRefresh);
        if (ImGui::Button("Load Selected") && launchResume(target, _resumeChoice, launch))
            ImGui::CloseCurrentPopup();
        ImGui::EndDisabled();
        ImGui::SameLine();
    } else {
        ImGui::TextWrapped("The selected game is unavailable or the library is busy.");
    }
    if (ImGui::Button("Close"))
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void Launcher::drawUi(std::optional<GameTarget> &launch, bool &quit) {
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("Reluva", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus |
                     (_windows.empty() ? ImGuiWindowFlags_None : ImGuiWindowFlags_NoNavFocus));

    const bool viewing = _purpose == LauncherPurpose::kView;
    ImGui::TextUnformatted(viewing ? "Reluva Data Viewer" : "Reluva");
    if (ImGui::GetContentRegionAvail().x > 550 * ImGui::GetStyle().FontScaleDpi) {
        ImGui::SameLine();
        ImGui::TextDisabled(viewing ? "Game data and engine diagnostics" : "Classic game engine reimplementations");
    }
    ImGui::Separator();

    const float scale = ImGui::GetStyle().FontScaleDpi;
    const float availableWidth = ImGui::GetContentRegionAvail().x;
    const float splitterWidth = 6.0f * scale;
    const float maxSidebar = std::max(1.0f, availableWidth * 0.55f);
    const float minSidebar = std::min(180.0f * scale, maxSidebar);
    const float buttonsWidth = std::clamp(_sidebarWidth * scale, minSidebar, maxSidebar);
    const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;

    const bool narrow = layout::narrow(availableWidth, scale);
    // On narrow windows stack the two independently scrollable panels.
    const float libraryHeight =
        narrow ? layout::stackedLibraryHeight(ImGui::GetContentRegionAvail().y - footer, scale) : -footer;
    ImGui::BeginChild(
        "games",
        ImVec2(narrow ? 0.0f : -buttonsWidth - splitterWidth - 2 * ImGui::GetStyle().ItemSpacing.x, libraryHeight),
        ImGuiChildFlags_Borders);
    auto targets = _config.targets();
    drawLibraryToolbar(targets);
    const bool libraryEmpty = targets.empty();
    const auto filter = libraryFilter();
    std::erase_if(targets,
                  [&](const std::string &name) { return !matchesFilter(_config, name, filter, gameAvailable(name)); });
    if (libraryEmpty)
        ImGui::TextDisabled("No games yet. Use \"Add Game...\" and pick a game's install folder.");
    if (!libraryEmpty && targets.empty())
        ImGui::TextDisabled("No games match the current filters.");
    if (std::find(targets.begin(), targets.end(), _selected) == targets.end())
        _selected.clear();
    if (_selected.empty() && std::find(targets.begin(), targets.end(), _lastSelected) != targets.end())
        _selected = _lastSelected;
    if (_selected.empty() && targets.size() == 1)
        _selected = targets.front();
    ImGui::TextDisabled("%zu matching games", targets.size());
    std::vector<int> visible;
    float tableWidth = 0;
    for (int i = 0; i < kColumnCount; ++i)
        if (_columnVisible[kColumns[i].key]) {
            visible.push_back(i);
            tableWidth += _columnWidths.at(kColumns[i].key) * ImGui::GetStyle().FontScaleDpi +
                          2 * ImGui::GetStyle().CellPadding.x;
        }
    std::map<std::string, library::Cells> cells;
    for (const auto &name : targets) {
        auto &row = cells[name];
        row[kName] = listLabel(name);
        const auto details = gameDetails(_config.get(name, "engine"), _config.get(name, "gameid"));
        for (int i = kDeveloper; i <= kESRB; ++i)
            if (auto it = details.find(kColumns[i].key); it != details.end())
                row[i] = it->second;
        const auto language = _columnLanguages.find(name);
        row[kLanguage] =
            languageName(language == _columnLanguages.end() ? _config.get(name, "language") : language->second);
        if (auto it = _columnTitles.find(name); it != _columnTitles.end())
            row[kVersion] = it->second.version;
        row[kLastPlayed] = playedDate(statValue(_config, name, "last_played"));
        row[kPlayTime] = playDuration(statValue(_config, name, "play_seconds"));
        row[kDateAdded] = addedDate(statValue(_config, name, "date_added"));
        if (auto it = _installSizes.find(name); it != _installSizes.end() && gameAvailable(name))
            row[kInstallSize] = sizeLabel(it->second);
    }
    auto sortTargets = [&] {
        library::sortTargets(targets, _config, cells, _installSizes, {_sortColumn, _sortAscending, _favouritesFirst});
    };
    const bool canLaunch = !libraryBusy();
    // Enter and Delete act on the selection only from a row, or with no
    // item focused, so Enter on a toolbar button still presses it.
    bool rowFocused = false;
    if (_libraryView != "details") {
        sortTargets();
        if (ImGui::BeginChild("alternative_library", ImVec2(0, 0))) {
            const float scale = ImGui::GetStyle().FontScaleDpi;
            if (_libraryView == "compact") {
                for (const auto &name : targets) {
                    ImGui::PushID(name.c_str());
                    const bool available = gameAvailable(name);
                    const std::string label = (isFavourite(_config, name) ? "* " : "") + cells.at(name)[kName];
                    const auto pos = ImGui::GetCursorScreenPos();
                    const float size = ImGui::GetTextLineHeight();
                    if (!available)
                        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                    ImGui::SetCursorScreenPos(ImVec2(pos.x + size + ImGui::GetStyle().ItemInnerSpacing.x, pos.y));
                    if (ImGui::Selectable((label + "##compact").c_str(), _selected == name,
                                          ImGuiSelectableFlags_AllowDoubleClick)) {
                        _selected = name;
                        if (available && canLaunch && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                            requestStart(name, launch);
                    }
                    rowFocused = rowFocused || ImGui::IsItemFocused();
                    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
                        _selected = name;
                    drawGameContext(name);
                    drawLibraryIcon(name, label, pos, size, available);
                    if (!available)
                        ImGui::PopStyleColor();
                    ImGui::PopID();
                }
            } else {
                const int perRow = layout::gridColumns(ImGui::GetContentRegionAvail().x, scale);
                if (ImGui::BeginTable("icon_grid", perRow, ImGuiTableFlags_SizingStretchSame)) {
                    for (const auto &name : targets) {
                        ImGui::TableNextColumn();
                        ImGui::PushID(name.c_str());
                        const bool available = gameAvailable(name);
                        const std::string label = (isFavourite(_config, name) ? "* " : "") + cells.at(name)[kName];
                        const auto pos = ImGui::GetCursorScreenPos();
                        const float iconSize = 48 * scale;
                        const float cellWidth = ImGui::GetContentRegionAvail().x;
                        if (ImGui::Selectable("##tile", _selected == name, ImGuiSelectableFlags_AllowDoubleClick,
                                              ImVec2(cellWidth, 94 * scale))) {
                            _selected = name;
                            if (available && canLaunch && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                                requestStart(name, launch);
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip("%s", label.c_str());
                        rowFocused = rowFocused || ImGui::IsItemFocused();
                        if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
                            _selected = name;
                        drawGameContext(name);
                        drawLibraryIcon(name, label,
                                        ImVec2(pos.x + std::max(0.0f, (cellWidth - iconSize) / 2), pos.y + 4 * scale),
                                        iconSize, available);
                        auto *draw = ImGui::GetWindowDrawList();
                        const ImVec2 textPos(pos.x + 3 * scale, pos.y + iconSize + 8 * scale);
                        const ImVec4 clip(pos.x, pos.y, pos.x + cellWidth, pos.y + 94 * scale);
                        draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), textPos,
                                      ImGui::GetColorU32(available ? ImGuiCol_Text : ImGuiCol_TextDisabled),
                                      label.c_str(), nullptr, std::max(1.0f, cellWidth - 6 * scale), &clip);
                        ImGui::PopID();
                    }
                    ImGui::EndTable();
                }
            }
        }
        ImGui::EndChild();
    } else if (ImGui::BeginTable(("game_details_" + std::to_string(_tableRevision)).c_str(),
                                 static_cast<int>(visible.size()),
                                 ImGuiTableFlags_Sortable | ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg |
                                     ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY | ImGuiTableFlags_ScrollX,
                                 ImVec2(0, 0), tableWidth)) {
        for (int i : visible) {
            ImGuiTableColumnFlags flags = ImGuiTableColumnFlags_WidthFixed;
            if (i == kVersion)
                flags |= ImGuiTableColumnFlags_NoSort;
            else if (i == _sortColumn)
                flags |=
                    ImGuiTableColumnFlags_DefaultSort | (_sortAscending ? ImGuiTableColumnFlags_PreferSortAscending
                                                                        : ImGuiTableColumnFlags_PreferSortDescending);
            else if (i == kLastPlayed || i == kPlayTime || i == kInstallSize || i == kReleaseYear || i == kDateAdded)
                flags |= ImGuiTableColumnFlags_PreferSortDescending;
            ImGui::TableSetupColumn(kColumns[i].label, flags,
                                    _columnWidths.at(kColumns[i].key) * ImGui::GetStyle().FontScaleDpi,
                                    // A column's id is its place in kColumns, not on screen,
                                    // so the sort follows it when others are hidden.
                                    static_cast<ImGuiID>(i + 1));
        }
        ImGui::TableSetupScrollFreeze(1, 1);
        ImGui::TableHeadersRow();
        // WidthRequest is the unpadded fixed-column width, not the clipped
        // visible width. Save in logical units so changing DPI is harmless.
        if (const auto *table = ImGui::GetCurrentTable()) {
            const float scale = ImGui::GetStyle().FontScaleDpi;
            for (size_t i = 0; i < visible.size(); ++i) {
                const float width = table->Columns[static_cast<int>(i)].WidthRequest / scale;
                auto &stored = _columnWidths[kColumns[visible[i]].key];
                if (std::isfinite(width) && width >= 25.0f && width <= 4000.0f && std::abs(stored - width) > 0.5f) {
                    stored = width;
                    _widthsDirty = true;
                }
            }
        }
        if (_widthsDirty && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
            saveColumnWidths();
        if (ImGui::IsWindowHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right) &&
            ImGui::GetMousePos().y < ImGui::GetCursorScreenPos().y)
            _columnsOpen = true;
        if (auto *spec = ImGui::TableGetSortSpecs(); spec && spec->SpecsCount && spec->SpecsDirty) {
            const int column = static_cast<int>(spec->Specs[0].ColumnUserID) - 1;
            if (column >= 0 && column < kColumnCount && column != kVersion) {
                _sortColumn = column;
                _sortAscending = spec->Specs[0].SortDirection == ImGuiSortDirection_Ascending;
                _config.set(Config::kGlobalSection, "library_sort", kColumns[column].key);
                _config.set(Config::kGlobalSection, "library_sort_ascending", _sortAscending ? "1" : "0");
                saveConfig();
            }
            spec->SpecsDirty = false;
        }
        sortTargets();
        for (const auto &name : targets) {
            const bool available = gameAvailable(name);
            ImGui::PushID(name.c_str());
            if (!available)
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            const std::string label = (isFavourite(_config, name) ? "* " : "") + cells.at(name)[kName];
            const auto iconPos = ImGui::GetCursorScreenPos();
            const float iconSize = ImGui::GetTextLineHeight();
            drawLibraryIcon(name, label, iconPos, iconSize, available);
            ImGui::SetCursorScreenPos(ImVec2(iconPos.x + iconSize + ImGui::GetStyle().ItemInnerSpacing.x, iconPos.y));
            if (ImGui::Selectable((label + "##game").c_str(), _selected == name,
                                  ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick)) {
                _selected = name;
                if (available && canLaunch && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                    requestStart(name, launch);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s%s", available ? "" : "Game files missing or not recognized.\n",
                                  _config.get(name, "path").c_str());
            rowFocused = rowFocused || ImGui::IsItemFocused();
            if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
                _selected = name;
            drawGameContext(name);
            for (size_t i = 1; i < visible.size(); ++i) {
                if (!ImGui::TableSetColumnIndex(static_cast<int>(i)))
                    continue;
                const auto &value = cells.at(name)[visible[i]];
                ImGui::TextUnformatted(value.empty() ? "-" : value.c_str());
            }
            if (!available)
                ImGui::PopStyleColor();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    const bool listKeys = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && !ImGui::GetIO().WantTextInput &&
                          !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) &&
                          (rowFocused || !ImGui::IsAnyItemFocused()) && !_selected.empty();
    if (listKeys && canLaunch && gameAvailable(_selected) && !ImGui::GetIO().KeyAlt &&
        (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)))
        requestStart(_selected, launch);
    // Delete only opens Remove's confirmation.
    if (listKeys && canLaunch && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
        _removeTarget = _selected;
    ImGui::EndChild();

    if (!narrow) {
        ImGui::SameLine();
        const float splitterHeight = std::max(1.0f, ImGui::GetContentRegionAvail().y - footer);
        ImGui::InvisibleButton("sidebar_splitter", ImVec2(splitterWidth, splitterHeight));
        if (ImGui::IsItemHovered() || ImGui::IsItemActive())
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            _sidebarWidth = 240.0f;
            saveLauncherSession();
        } else if (ImGui::IsItemActive())
            _sidebarWidth = std::clamp((buttonsWidth - ImGui::GetIO().MouseDelta.x) / scale, minSidebar / scale,
                                       maxSidebar / scale);
        if (ImGui::IsItemDeactivated())
            saveLauncherSession();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Drag to resize Game Details; double-click to reset");
        ImGui::GetWindowDrawList()->AddRectFilled(
            ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
            ImGui::GetColorU32(ImGui::IsItemActive() ? ImGuiCol_SeparatorActive : ImGuiCol_Separator));
        ImGui::SameLine();
    }
    ImGui::BeginChild("game_sidebar", ImVec2(0, -footer), ImGuiChildFlags_Borders,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    // Reserve space for details even when accessibility scaling or a short
    // window makes the action group taller than the available sidebar.
    const float sidebarHeight = ImGui::GetContentRegionAvail().y;
    const float actionRow = ImGui::GetFrameHeightWithSpacing();
    const float actionHeight = layout::actionHeight(sidebarHeight, actionRow, viewing ? 14.0f : 12.0f);
    ImGui::BeginChild("game_actions", ImVec2(0, actionHeight), ImGuiChildFlags_None);
    const ImVec2 bsize(-1, 0);
    const bool haveSelection = _config.hasSection(_selected) && _selected != Config::kGlobalSection;

    const bool busy = libraryBusy();
    const bool locating = haveSelection && !gameAvailable(_selected);
    ImGui::BeginDisabled(!haveSelection || busy);
    if (ImGui::Button(locating ? "Locate Game..." : viewing ? "View" : "Start", bsize)) {
        if (locating) {
            _pickedGameTarget = _selected;
            pickMaintenance(Pick::kLocateGame);
        } else {
            requestStart(_selected, launch);
        }
    }
    if (!viewing && !locating && ImGui::Button("Start in Safe Mode", bsize))
        requestStart(_selected, launch, true);
    if (!viewing && !locating && ImGui::IsItemHovered())
        ImGui::SetTooltip("Start the game as it is without a mod profile: no mods and none of their code,\n"
                          "its own saves. The selected profile is left as it is.");
    ImGui::EndDisabled();
    if (!viewing && haveSelection) {
        auto target = targetFromConfig(_config, _selected);
        const auto *meta = findEngine(target.engineId);
        const bool supported = meta && meta->gameplayCapabilities(target.gameId).resume;
        const bool eligible = supported && !busy && gameAvailable(_selected) && maintenance::safeTarget(target.target);
        if (eligible) {
            setStartSavePaths(target);
            if (_resumePickerTarget.empty() || _resumePickerTarget == target.target)
                refreshResumeSaves(target, false);
        }
        const bool ready = eligible && _resumeContext && maintenance::sameSaveContext(*_resumeContext, target) &&
                           !_resumeSaves.empty() && _resumeError.empty() && !_resumeThread.joinable() &&
                           !_resumePendingRefresh;
        ImGui::BeginDisabled(!ready);
        if (ImGui::Button("Continue Game", bsize))
            launchResume(target, _resumeSaves.front().id, launch);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", !supported  ? "This game has no supported direct save restoration."
                                    : !eligible ? "Game unavailable or library operation in progress."
                                    : _resumeThread.joinable() || _resumePendingRefresh ? "Checking saved games..."
                                    : !_resumeError.empty()                             ? _resumeError.c_str()
                                    : !ready ? "No compatible local saved games found."
                                             : _resumeSaves.front().label.c_str());
        ImGui::BeginDisabled(!eligible);
        if (ImGui::Button("Saved Games...", bsize)) {
            _resumePickerTarget = _selected;
            _resumeChoice.clear();
            _resumePickerOpen = true;
            refreshResumeSaves(target, true);
        }
        ImGui::EndDisabled();
    }

    ImGui::BeginDisabled(busy);
    if (ImGui::Button("Add Game...", bsize)) {
        openFolderDialog(Pick::kAddGame);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Play a game from the folder it's in");
    if (ImGui::Button("Import Game...", bsize)) {
        openFolderDialog(Pick::kImportSource);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Copy a game's files from its CD or an install into a folder of Reluva's,\n"
                          "only those Reluva needs; nothing is installed");
    if (ImGui::Button("Scan for Games...", bsize))
        pickMaintenance(Pick::kScanGames);
    ImGui::EndDisabled();

    const auto addonIt = _addons.find(_selected);
    const GameAddons addons = addonIt == _addons.end() ? GameAddons{} : addonIt->second;
    const bool addonBusy = !haveSelection || !gameAvailable(_selected) || busy;
    // Without the content system's folders an add-on could only be written
    // into the game's folder, which every release and profile plays from.
    const bool keepsAddOns = !_contentMainIni.empty();
    constexpr const char *kNoStore = "Needs Reluva's content folders, which keep add-ons apart from the game's";
    ImGui::BeginDisabled(addonBusy || !keepsAddOns || addons.patch != AddonStatus::kAvailable);
    if (ImGui::Button("Apply Patch...", bsize))
        pickPatch(Pick::kPatchForGame);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", !haveSelection ? "Select a game first"
                                : addons.patch == AddonStatus::kInstalled
                                    ? "Latest supported official patch already installed"
                                : addons.patch == AddonStatus::kUnsupported ? "No patch support for this game"
                                : !keepsAddOns                              ? kNoStore
                                               : "Update this game with its official patch installer");
    ImGui::EndDisabled();
    ImGui::BeginDisabled(addonBusy || !keepsAddOns || addons.expansion != AddonStatus::kAvailable);
    if (ImGui::Button("Add Expansion...", bsize))
        pickExpansion(Pick::kExpansionForGame);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", !haveSelection                                  ? "Select a game first"
                                : addons.expansion == AddonStatus::kInstalled   ? "Expansion already installed"
                                : addons.expansion == AddonStatus::kUnsupported ? "No expansion support for this game"
                                : !keepsAddOns                                  ? kNoStore
                                               : "Add an expansion from its CD or installed folder");
    ImGui::EndDisabled();

    if (!_contentMainIni.empty()) {
        ImGui::BeginDisabled(!haveSelection || busy);
        if (ImGui::Button("Mods...", bsize))
            openMods();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("The selected game's mods and mod profiles");
        ImGui::EndDisabled();
    }

    ImGui::BeginDisabled(!haveSelection || busy);
    if (ImGui::Button("Remove...", bsize))
        _removeTarget = _selected;
    ImGui::EndDisabled();

    if (_extension) {
        ImGui::Spacing();
        _extension->drawButtons(haveSelection ? _selected : std::string());
    }

    ImGui::Spacing();
    ImGui::BeginDisabled(!haveSelection || _importRunning);
    if (ImGui::Button("Game Settings...", bsize)) {
        _gameSettingsTarget = _selected;
        _gameSettingsOpen = true;
    }
    if (ImGui::Button("More...", bsize)) {
        _moreTarget = _selected;
        _moreOpen = true;
    }
    ImGui::EndDisabled();
    if (ImGui::Button("Settings...", bsize))
        _settingsOpen = true;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Display and sound settings for every game, and each engine's settings for its games");
    // The testbed checks the backend, with no game: for developers only.
    if (viewing && !busy && ImGui::Button("Run Testbed", bsize))
        launch = GameTarget{"testbed", "testbed", "testbed", "Testbed", {}, {}, _config.settingsFor("testbed")};

    ImGui::Spacing();
    if (ImGui::Button("Quit", bsize))
        quit = true;
    ImGui::EndChild();
    ImGui::Separator();
    // Details scroll independently, leaving the action group in place.
    // A target-specific child ID prevents one game's scroll state leaking
    // into another; reset on selection changes so the summary is visible.
    ImGui::BeginChild("game_details_panel", ImVec2(0, 0), ImGuiChildFlags_None);
    if (_detailsScrollTarget != _selected) {
        ImGui::SetScrollY(0.0f);
        _detailsScrollTarget = _selected;
    }
    const auto detailsAddons = _addons.find(_selected);
    const auto detailsTitle = _columnTitles.find(_selected);
    const auto detailsMissing = _missingContent.find(_selected);
    drawGameDetails(_config, _selected, gameAvailable(_selected),
                    detailsAddons == _addons.end() ? GameAddons{} : detailsAddons->second,
                    detailsTitle == _columnTitles.end() ? GameTitleInfo{} : detailsTitle->second,
                    detailsMissing == _missingContent.end() ? std::string() : detailsMissing->second,
                    [this](const std::string &url) { return openUrl(url); });
    ImGui::EndChild();
    ImGui::EndChild();

    ImGui::Separator();
    ImGui::TextUnformatted(_status.empty() ? "Ready." : _status.c_str());

    finishResumeScan();
    drawResumePicker(launch, busy);
    drawDiscsNeeded();
    drawImport();
    drawStartRecover(launch);
    drawStartWarnings(launch);
    drawStartCode(launch);
    drawSettingsWindow();
    drawModsWindow();
    drawColumnSettings();
    drawCollectionsWindow();
    drawGameSettingsWindow();
    drawMaintenance();
    drawLibraryFolders();
    drawMoveGame();
    drawPortableMigration(quit);
    drawRemoveConfirmation();
    drawResetConfirmation();
    drawScreenshotGallery();
    drawLogViewer();
    drawSystemInformation();
    drawControllerProfiles();
    drawAssignedInputMonitor();
    drawInputBindings();
    if (_updateNotice) {
        ImGui::OpenPopup("Reluva Updates");
        if (ImGui::BeginPopupModal("Reluva Updates", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("%s", _updateMessage.c_str());
            if (ImGui::Button("View Releases"))
                if (Error err = openUrl("https://github.com/Eldricos/Reluva3D/releases"))
                    _status = err.message;
            ImGui::SameLine();
            if (ImGui::Button("Close")) {
                _updateNotice = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
    if (_extension)
        _extension->drawWindows();
    finishWindows();

    // Several games matched one folder: let the user pick.
    if (!_pendingChoices.empty()) {
        ImGui::OpenPopup("Choose Game");
        if (ImGui::BeginPopupModal("Choose Game", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Several games match this folder:");
            for (const DetectedGame &g : _pendingChoices) {
                std::string label = g.description + " (" + g.language + ", " + g.platform + ")";
                if (ImGui::Selectable(label.c_str())) {
                    addFoundGame(g, _pendingPath);
                    _pendingChoices.clear();
                    ImGui::CloseCurrentPopup();
                    break;
                }
            }
            if (ImGui::Button("Cancel")) {
                _pendingChoices.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

    ImGui::End();
}

bool Launcher::beginWindow(const char *name, bool *open, WindowSize size, float width) {
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    const float scale = ImGui::GetStyle().FontScaleDpi;
    _windowsDrawn.emplace_back(name);
    if (std::find(_windows.begin(), _windows.end(), name) == _windows.end())
        _windows.emplace_back(name);
    const bool top = _windows.back() == name;
    // Recentred every frame, so it follows the launcher being resized.
    ImGui::SetNextWindowPos(vp->GetWorkCenter(), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoSavedSettings;
    const float most = layout::largeWindowHeight(vp->WorkSize.y);
    if (size == WindowSize::kLarge) {
        ImGui::SetNextWindowSize(ImVec2(layout::largeWindowWidth(vp->WorkSize.x, scale), most), ImGuiCond_Always);
    } else {
        const float fixed = layout::dialogExtent(width * scale, vp->WorkSize.x);
        ImGui::SetNextWindowSizeConstraints(ImVec2(fixed, 0), ImVec2(fixed, most));
        flags |= ImGuiWindowFlags_AlwaysAutoResize;
    }
    if (!top)
        flags |= ImGuiWindowFlags_NoNavFocus;
    const bool shown = ImGui::Begin(name, open, flags);
    // Escape stops an edit or closes a list first; only then the window.
    if (top && open && *open && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
        !ImGui::IsAnyItemActive() &&
        !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) &&
        ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        *open = false;
    return shown;
}

void Launcher::finishWindows() {
    std::erase_if(_windows, [&](const std::string &name) {
        return std::find(_windowsDrawn.begin(), _windowsDrawn.end(), name) == _windowsDrawn.end();
    });
    _windowsDrawn.clear();
    if (_windows.empty()) {
        _windowsFront.clear();
        return;
    }
    // A window over the launcher and every window but the newest: it dims
    // them and takes the clicks meant for them.
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, .45f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
    ImGui::Begin("##dim", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse);
    if (ImGui::IsWindowHovered() &&
        (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right)))
        ImGui::SetWindowFocus(_windows.back().c_str());
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    // Only when the newest changes: every frame would put the window over
    // its own open lists.
    if (_windowsFront != _windows.back()) {
        if (ImGuiWindow *dim = ImGui::FindWindowByName("##dim"))
            ImGui::BringWindowToDisplayFront(dim);
        if (ImGuiWindow *front = ImGui::FindWindowByName(_windows.back().c_str())) {
            ImGui::BringWindowToDisplayFront(front);
            ImGui::SetWindowFocus(_windows.back().c_str());
        }
        _windowsFront = _windows.back();
    }
}

Error Launcher::openUrl(const std::string &url) {
    if (_opener)
        return _opener(url) ? Error::success() : Error::fail("Can't open " + url);
    return SDL_OpenURL(url.c_str()) ? Error::success() : Error::fail(SDL_GetError());
}

Error Launcher::openFolder(const std::filesystem::path &path) {
    std::string url;
    if (Error err = maintenance::folderUrl(path, url))
        return err;
    return openUrl(url);
}

Error Launcher::openFile(const std::filesystem::path &path) {
    std::string url;
    if (Error err = maintenance::fileUrl(path, url))
        return err;
    return openUrl(url);
}

void Launcher::openFolderDialog(Pick purpose) {
    choose(purpose, LauncherDialog::kOpenFolder);
}

void Launcher::choose(Pick purpose, LauncherDialog kind, const SDL_DialogFileFilter *filters, int count) {
    _pickState->pending = true;
    _pickFor = purpose;
    auto *state = new std::shared_ptr<PickState>(_pickState);
    if (_chooser) {
        const std::optional<std::string> path = _chooser(kind);
        const char *files[] = {path ? path->c_str() : "", nullptr};
        pickFolderCallback(state, files, -1);
        return;
    }
    switch (kind) {
    case LauncherDialog::kOpenFolder:
        SDL_ShowOpenFolderDialog(pickFolderCallback, state, _sys.window(), nullptr, false);
        break;
    case LauncherDialog::kOpenFile:
        SDL_ShowOpenFileDialog(pickFolderCallback, state, _sys.window(), filters, count, nullptr, false);
        break;
    case LauncherDialog::kSaveFile:
        SDL_ShowSaveFileDialog(pickFolderCallback, state, _sys.window(), filters, count, nullptr);
        break;
    }
}

void SDLCALL Launcher::pickFolderCallback(void *userdata, const char *const *files, int) {
    const std::unique_ptr<std::shared_ptr<PickState>> owner(static_cast<std::shared_ptr<PickState> *>(userdata));
    const auto &state = *owner;
    try {
        std::lock_guard lock(state->mutex);
        if (!files)
            state->error = std::string("Folder dialog failed: ") + SDL_GetError();
        // Some SDL dialog backends report cancellation as an empty path.
        else if (files[0] && *files[0])
            state->folder = files[0];
    } catch (...) {
        // Never allow an exception to cross SDL's callback boundary.
    }
    state->pending = false;
}

void Launcher::storeColumnWidths() {
    for (const auto &[key, width] : _columnWidths)
        _config.set(Config::kGlobalSection, "column_width_" + key, std::to_string(width));
}

void Launcher::saveColumnWidths() {
    storeColumnWidths();
    if (Error err = _config.save())
        _status = err.message;
    else
        _widthsDirty = false;
}

void Launcher::saveConfig() {
    if (Error err = _config.save())
        _status = err.message;
}

bool Launcher::saveOrRestore(const Config &before, std::string &message) {
    if (Error err = _config.save()) {
        _config = before;
        message = err.message;
        return false;
    }
    return true;
}

void Launcher::forgetFolderFacts(const std::string &target) {
    _listOptions.erase(target);
    _optionsFor.clear();
    _installSizes.erase(target);
    _nextSizeScan = {};
    _nextAvailabilityCheck = {};
}

bool Launcher::libraryBusy() const {
    return _importRunning || _maintenanceRunning || _moveRunning || _portableMigrationRunning || _pickState->pending ||
           _importPlan.has_value() || _discsNeeded.has_value();
}

void Launcher::handlePickedFolder() {
    std::optional<std::string> folder;
    std::optional<std::string> error;
    {
        std::lock_guard lock(_pickState->mutex);
        folder.swap(_pickState->folder);
        error.swap(_pickState->error);
    }
    if (error)
        _status = *error;
    if (!folder)
        return;

    if (handleModsPick(*folder))
        return;
    if (_pickFor == Pick::kLocateGame || _pickFor == Pick::kScanGames || _pickFor == Pick::kBackupGame ||
        _pickFor == Pick::kRestoreGame || _pickFor == Pick::kExportLibrary || _pickFor == Pick::kImportLibrary ||
        _pickFor == Pick::kAddLibraryFolder) {
        handleMaintenancePick(*folder);
        return;
    }
    if (_pickFor == Pick::kSettingFile) {
        saveSetting(_pickedGameTarget, _pickedSetting, *folder);
        return;
    }
    const bool installedAddon = _pickFor == Pick::kPatchForGame || _pickFor == Pick::kExpansionForGame;
    if (_pickFor == Pick::kPatchForImport || installedAddon) {
        // A patch for the import shown, or for the selected game (a plan
        // of the patch's files alone, into its folder).
        if (installedAddon) {
            const std::string target = _pickedGameTarget;
            const std::string path = _config.get(target, "path");
            const std::string engine = _config.get(target, "engine");
            const std::string gameId = _config.get(target, "gameid");
            const auto *meta = findEngine(engine);
            const auto current = meta ? meta->addons(gameId, path) : GameAddons{};
            const auto state = _pickFor == Pick::kPatchForGame ? current.patch : current.expansion;
            if (!_config.hasSection(target) || state != AddonStatus::kAvailable) {
                _status = "This add-on is no longer available for the selected game";
                return;
            }
            ImportPlan plan;
            for (const DetectedGame &g : detectGames(path))
                if (g.engineId == engine && g.gameId == gameId)
                    plan.game = g;
            if (plan.game.gameId.empty()) {
                _status = "The game isn't found in " + path + " any more";
                return;
            }
            _importPlan = std::move(plan);
            _importSource = *folder;
            _importDest = path;
            _patchTarget = target;
            _patchExpansion = _pickFor == Pick::kExpansionForGame;
        }
        std::string message;
        const MetaEngine *meta = _importPlan ? findEngine(_importPlan->game.engineId) : nullptr;
        if (!meta || !meta->addToImport(*_importPlan, *folder, message)) {
            _status = std::filesystem::path(*folder).filename().string() + ": " + message;
            if (installedAddon) {
                _importPlan.reset();
                _patchTarget.clear();
            }
        }
        return;
    }
    if (_pickFor == Pick::kDiscForAdd) {
        addDiscForImport(*folder);
        return;
    }
    if (_pickFor == Pick::kImportDestination) {
        // A folder of the game's own inside the one chosen.
        if (_importPlan)
            _importDest = std::filesystem::path(*folder) / _importDest.filename();
        return;
    }
    if (_pickFor == Pick::kImportSource) {
        auto plans = planImports(*folder);
        if (plans.empty())
            _status = "Nothing Reluva can import found in " + *folder;
        else
            offerImport(std::move(plans), *folder);
        return;
    }
    auto found = detectGames(*folder);
    if (found.empty()) {
        // Perhaps the game's CD, or an install that isn't laid out to run
        // from: offered as an import instead.
        auto plans = planImports(*folder);
        if (!plans.empty())
            offerImport(std::move(plans), *folder);
        else
            _status = "No supported game found in " + *folder;
    } else if (found.size() == 1) {
        addFoundGame(found.front(), *folder);
    } else {
        _pendingPath = *folder;
        _pendingChoices = std::move(found);
    }
}

void Launcher::addGame(const DetectedGame &game, const std::string &path) {
    if (const auto existing = maintenance::duplicateTarget(_config, game, path); !existing.empty()) {
        _duplicateTarget = existing;
        return;
    }
    const auto before = _config;
    const auto removed = Config::engineSection("removed-targets");
    std::string name;
    std::string contentId;
    for (const auto &[candidate, record] : _config.values(removed)) {
        const auto parts = decodeCollections(record);
        if (maintenance::safeTarget(candidate) && !maintenance::targetTaken(_config, candidate, false) &&
            (parts.size() == 3 || parts.size() == 4) && parts[0] == game.engineId && parts[1] == game.gameId &&
            maintenance::sameFolder(parts[2], path)) {
            name = candidate;
            if (parts.size() == 4)
                contentId = maintenance::freeContentId(_config, parts[3]);
            _config.unset(removed, candidate);
            break;
        }
    }
    if (name.empty()) {
        const auto base = maintenance::safeTarget(game.gameId) ? game.gameId : std::string("game");
        name = base;
        for (int n = 2; maintenance::targetTaken(_config, name); ++n)
            name = base + "-" + std::to_string(n);
    }

    _config.set(name, "engine", game.engineId);
    _config.set(name, "gameid", game.gameId);
    _config.set(name, "date_added",
                std::to_string(std::chrono::duration_cast<std::chrono::seconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count()));
    _config.set(name, "description", game.description);
    _config.set(name, "language", game.language);
    _config.set(name, "platform", game.platform);
    desktop::setInstallPath(_config, name, path, _libraryDir.parent_path());
    // Its mod profiles, kept under this ID, are its own again.
    if (!contentId.empty())
        _config.set(name, "content.target_id", contentId);
    maintenance::restorePlayHistory(_config, name);
    if (Error err = _config.save()) {
        _config = before;
        _status = err.message;
        return;
    }
    _status = "Added " + game.description;
    if (const auto *meta = findEngine(game.engineId); meta && !meta->missingContent(game.gameId, path).empty())
        _status += ". Some of its content is missing: see Installation in its details.";
    _selected = name;
    cacheGameIcon(name, path);
    _available[name] = true;
    _nextSizeScan = {};
    _listOptions.erase(name);
    _nextAvailabilityCheck = {};
}

std::filesystem::path Launcher::iconCachePath(const std::string &name) const {
    // Hex-encode the target name: config sections cannot escape the cache directory.
    std::string safe;
    static constexpr char kHex[] = "0123456789abcdef";
    for (unsigned char c : name) {
        safe += kHex[c >> 4];
        safe += kHex[c & 15];
    }
    return _libraryDir.parent_path() / "icons" / (safe + ".png");
}

void Launcher::cacheGameIcon(const std::string &name, const std::filesystem::path &source) {
    if (_libraryDir.empty())
        return;
    const auto engine = _config.get(name, "engine");
    const auto game = _config.get(name, "gameid");
    std::vector<std::string> candidates;
    if (const auto *meta = findEngine(engine))
        candidates = meta->iconCandidates(game);
    image::Image icon;
    if (!discoverGameIcon(source, candidates, icon) || !saveGameIcon(iconCachePath(name), icon))
        return;
    if (auto it = _gameIcons.find(name); it != _gameIcons.end()) {
        if (it->second)
            SDL_DestroyTexture(it->second);
        _gameIcons.erase(it);
    }
}

SDL_Texture *Launcher::gameIcon(const std::string &name) {
    if (auto it = _gameIcons.find(name); it != _gameIcons.end())
        return it->second;
    if (_libraryDir.empty())
        return nullptr;
    image::Image icon;
    if (!decodeGameIcon(iconCachePath(name), icon)) {
        cacheGameIcon(name, _config.get(name, "path"));
        if (!decodeGameIcon(iconCachePath(name), icon)) {
            _gameIcons[name] = nullptr;
            return nullptr;
        }
    }
    auto *texture =
        SDL_CreateTexture(_sys.renderer(), SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, icon.w, icon.h);
    if (texture) {
        if (!SDL_UpdateTexture(texture, nullptr, icon.rgba.data(), icon.w * 4)) {
            SDL_DestroyTexture(texture);
            texture = nullptr;
        } else {
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        }
    }
    _gameIcons[name] = texture;
    return texture;
}

bool Launcher::gameAvailable(const std::string &name) const {
    auto it = _available.find(name);
    std::error_code ec;
    return it != _available.end() && it->second && std::filesystem::is_directory(_config.get(name, "path"), ec);
}

void Launcher::refreshAvailability() {
    _available.clear();
    _addons.clear();
    _missingContent.clear();
    _columnTitles.clear();
    _columnLanguages.clear();
    for (const auto &name : _config.targets())
        refreshAvailability(name);
    _nextToRefresh = 0;
    _nextAvailabilityCheck = std::chrono::steady_clock::now() + kAvailabilityEvery;
}

void Launcher::refreshNextAvailability() {
    const auto targets = _config.targets();
    if (_nextToRefresh < targets.size())
        refreshAvailability(targets[_nextToRefresh++]);
    if (_nextToRefresh >= targets.size()) {
        _nextToRefresh = 0;
        _nextAvailabilityCheck = std::chrono::steady_clock::now() + kAvailabilityEvery;
    }
}

void Launcher::refreshAvailability(const std::string &name) {
    _addons.erase(name);
    _missingContent.erase(name);
    _columnTitles.erase(name);
    _columnLanguages.erase(name);
    const auto *meta = findEngine(_config.get(name, "engine"));
    bool found = false;
    std::error_code ec;
    const auto path = _config.get(name, "path");
    if (meta && std::filesystem::is_directory(path, ec))
        for (const auto &game : meta->detect(path))
            if (game.gameId == _config.get(name, "gameid")) {
                found = true;
                _columnLanguages[name] = game.language;
                break;
            }
    _available[name] = found;
    if (meta) {
        GameTitleInfo title = meta->titleInfo(_config.get(name, "gameid"), path);
        // Without its files only the name still holds, for the list.
        _columnTitles[name] = found ? title : GameTitleInfo{title.name, "", "", ""};
    }
    if (found && meta) {
        _addons[name] = meta->addons(_config.get(name, "gameid"), path);
        if (!_contentMainIni.empty()) {
            // Kept as layers, an add-on leaves the folder as it was.
            std::vector<std::string> stored;
            (void)storedOfficialLayers(_contentRoots, _config, name, stored);
            _addons[name] = addonsWithLayers(_addons[name], meta->addonLayers(_config.get(name, "gameid")), stored);
        }
        if (auto missing = meta->missingContent(_config.get(name, "gameid"), path); !missing.empty())
            _missingContent[name] = std::move(missing);
    }
    if (found) {
        auto it = _gameIcons.find(name);
        if (it != _gameIcons.end() && !it->second)
            _gameIcons.erase(it);
    }
}

std::string Launcher::listLabel(const std::string &name) {
    // The game's name and expansion, then the options turned from their
    // defaults (two entries for one folder, one without the Expansion Pack,
    // told apart). Version and language have their own columns; an engine
    // without a structured title has only its description to give.
    auto it = _listOptions.find(name);
    if (it == _listOptions.end()) {
        const MetaEngine *meta = findEngine(_config.get(name, "engine"));
        it = _listOptions
                 .emplace(name, meta ? meta->options(_config.get(name, "gameid"), _config.get(name, "path"))
                                     : std::vector<GameOption>{})
                 .first;
    }
    const auto title = _columnTitles.find(name);
    std::string label = title == _columnTitles.end() || title->second.name.empty()
                            ? _config.get(name, "description", name)
                            : title->second.name;
    if (title != _columnTitles.end() && !title->second.expansion.empty())
        label += " (" + title->second.expansion + ")";
    for (const GameOption &o : it->second) {
        if (!o.choices.empty()) {
            const std::string value = _config.get(name, o.key, o.choices.front().first);
            for (const auto &[v, shown] : o.choices)
                if (v == value && v != o.choices.front().first)
                    label += " [" + o.label + ": " + shown + "]";
            continue;
        }
        const bool on = _config.get(name, o.key, o.defaultOn ? "1" : "0") != "0";
        if (on != o.defaultOn)
            label += " [" + o.label + ": " + (on ? "on" : "off") + "]";
    }
    return label;
}

GameTarget Launcher::launchTarget(const std::string &name) {
    // A patch (or more of the game) may have been added to the folder since.
    const std::string engine = _config.get(name, "engine");
    const std::string gameId = _config.get(name, "gameid");
    const std::string language = _config.get(name, "language");
    for (const DetectedGame &g : detectGames(_config.get(name, "path")))
        if (g.engineId == engine && g.gameId == gameId && (language.empty() || g.language == language) &&
            g.description != _config.get(name, "description")) {
            _config.set(name, "description", g.description);
            saveConfig();
            break;
        }
    return targetFromConfig(_config, name);
}

void Launcher::pickSettingFile(const std::string &section, const GameOption &option) {
    _pickedGameTarget = section;
    _pickedSetting = option.key;
    _pickState->filterName = option.label;
    _pickState->filterPattern = option.fileTypes;
    _pickState->filters = {{{_pickState->filterName.c_str(), _pickState->filterPattern.c_str()}, {"All Files", "*"}}};
    _pickState->pending = true;
    _pickFor = Pick::kSettingFile;
    SDL_ShowOpenFileDialog(pickFolderCallback, new std::shared_ptr<PickState>(_pickState), _sys.window(),
                           _pickState->filters.data(), int(_pickState->filters.size()), nullptr, false);
}

void Launcher::pickPatch(Pick purpose) {
    if (purpose == Pick::kPatchForGame)
        _pickedGameTarget = _selected;
    static const SDL_DialogFileFilter kFilters[] = {{"Patch Installers", "exe"}, {"All Files", "*"}};
    choose(purpose, LauncherDialog::kOpenFile, kFilters, 2);
}

void Launcher::pickExpansion(Pick purpose) {
    if (purpose == Pick::kExpansionForGame)
        _pickedGameTarget = _selected;
    openFolderDialog(purpose);
}

void Launcher::setLibraryDir(std::filesystem::path dir) {
    _libraryDir = std::move(dir);
    _libraryFolders = decodeCollections(_config.get(Config::kGlobalSection, "library_folders"));
    const auto root = _libraryDir.parent_path();
    auto resolve = [&](std::string &value) {
        if (value.rfind("@data/", 0) == 0) {
            const auto relative = std::filesystem::path(value.substr(6)).lexically_normal();
            if (!relative.empty() && !relative.is_absolute() && !relative.has_root_name() && *relative.begin() != "..")
                value = (root / relative).string();
        }
    };
    for (auto &folder : _libraryFolders)
        resolve(folder);
    if (std::none_of(_libraryFolders.begin(), _libraryFolders.end(),
                     [&](const auto &folder) { return maintenance::sameFolder(folder, _libraryDir); }))
        _libraryFolders.insert(_libraryFolders.begin(), _libraryDir.string());
    _defaultLibrary = _config.get(Config::kGlobalSection, "default_library", _libraryDir.string());
    resolve(_defaultLibrary);
    if (std::none_of(_libraryFolders.begin(), _libraryFolders.end(),
                     [&](const auto &folder) { return maintenance::sameFolder(folder, _defaultLibrary); }))
        _defaultLibrary = _libraryDir.string();
}

GameTarget targetFromConfig(const Config &config, const std::string &name) {
    return GameTarget{name,
                      config.get(name, "engine"),
                      config.get(name, "gameid"),
                      config.get(name, "description", name),
                      config.get(name, "path"),
                      {},
                      config.settingsFor(name)};
}

} // namespace reluva
