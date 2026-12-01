// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"
#include "gui/game_icon.h"

#include "backends/platform/sdl3/sdl_system.h"
#include "common/settings.h"
#include "engines/registry.h"

#include <imgui.h>
#include <algorithm>
#include <ctime>
#include <exception>
#include <sstream>
#include <string_view>
#include <utility>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

namespace reluva {

namespace {

// The settings every engine has (common/settings.h), as the launcher shows
// them. Each one's first choice is Reluva's default.
const std::vector<GameOption> &sharedSettings() {
    static const std::vector<GameOption> kList = [] {
        std::vector<GameOption> v;
        v.push_back({settings::kFullscreen,
                     "Start in",
                     "Alt+Enter switches between the two in a game.",
                     true,
                     {{"0", "A window"}, {"1", "Full screen"}}});
        v.push_back({settings::kWindowScale,
                     "Window size",
                     "The window's size for a game, as a multiple of the game's own picture.",
                     true,
                     {{"", "As it is"},
                      {"auto", "2x where it fits, else 1x"},
                      {"1", "1x"},
                      {"2", "2x"},
                      {"3", "3x"},
                      {"4", "4x"}}});
        v.push_back({settings::kIntegerScaling,
                     "Scaling",
                     "Whole multiples keep every pixel sharp, with black borders.\n"
                     "They only show where the picture is scaled by an uneven amount (most full screens).",
                     true,
                     {{"0", "Any size, letterboxed"}, {"1", "Whole multiples only"}}});
        v.push_back({settings::kSmooth,
                     "Pixels",
                     "Smoothing only shows where the picture is scaled by an uneven amount.",
                     true,
                     {{"0", "Sharp"}, {"1", "Smoothed"}}});
        v.push_back({settings::kVsync,
                     "Vertical sync",
                     "Wait for the display's refresh: no tearing.",
                     true,
                     {{"1", "On"}, {"0", "Off"}}});
        v.push_back({settings::kPauseOnFocusLoss,
                     "Pause when window loses focus",
                     "Suspend gameplay and its clock when switching to another window. Games may hide their picture or disallow pausing during multiplayer.",
                     true,
                     {{"1", "Yes"}, {"0", "No"}}});
        v.push_back({settings::kTitleLanguage, "Window title: language",
                     "Include the detected game language.", false, {{"0", "No"}, {"1", "Yes"}}});
        v.push_back({settings::kTitleVersion, "Window title: version",
                     "Include the detected game release or patch version.", false, {{"0", "No"}, {"1", "Yes"}}});
        v.push_back({settings::kTitleFps, "Window title: FPS",
                     "Include the measured frame presentation rate in windowed mode.", false, {{"0", "No"}, {"1", "Yes"}}});
        GameOption volume{
            settings::kMasterVolume, "Master volume", "Every sound, as a share of how the game plays it.", true, {}};
        volume.choices.push_back({"100", "100%"});
        for (int p = 0; p <= 200; p += 10)
            if (p != 100)
                volume.choices.push_back({std::to_string(p), std::to_string(p) + "%"});
        v.push_back(volume);
        return v;
    }();
    return kList;
}

// A checkbox option as a list, for showing it beside its inherited value.
GameOption asChoices(const GameOption &o) {
    if (!o.choices.empty())
        return o;
    GameOption c = o;
    c.choices = o.defaultOn ? std::vector<std::pair<std::string, std::string>>{{"1", "On"}, {"0", "Off"}}
                            : std::vector<std::pair<std::string, std::string>>{{"0", "Off"}, {"1", "On"}};
    return c;
}

long long statValue(const Config &config, const std::string &name, const char *key) {
    try { return std::max(0LL, std::stoll(config.get(name, key, "0"))); }
    catch (const std::exception &) { return 0; }
}

std::string playedDate(long long value) {
    if (!value) return "Never";
    const std::time_t stamp = static_cast<std::time_t>(value);
    char date[64]{};
    const auto *local = std::localtime(&stamp);
    if (!local || !std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M", local))
        return "Unknown";
    return date;
}

std::string playDuration(long long seconds) {
    if (seconds < 60) return std::to_string(seconds) + " s";
    return std::to_string(seconds / 3600) + " h " + std::to_string(seconds / 60 % 60) + " m";
}

// Each engine supplies one INI record per game, compiled into the launcher.
const std::map<std::string, std::string> &metadataRecords() {
    static const std::map<std::string, std::string> records = {
#include "game_metadata.inc"
    };
    return records;
}

std::map<std::string, std::string> gameDetails(const std::string &engine, const std::string &id) {
    const auto &records = metadataRecords();
    // Clue and its UK release (Cluedo) share the original PC credits.
    const auto key = engine + "/" + (engine == "clue" && id == "clue-uk" ? "clue" : id);
    const auto it = records.find(key);
    if (it == records.end()) return {};
    std::map<std::string, std::string> result;
    std::istringstream input(it->second);
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line.front() == '#' || line.front() == ';' || line.front() == '[') continue;
        const auto eq = line.find('=');
        if (eq != std::string::npos)
            result[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return result;
}

void drawGameDetails(const Config &config, const std::string &target) {
    ImGui::SeparatorText("Game details");
    if (target.empty() || !config.hasSection(target) || target == Config::kGlobalSection ||
        Config::isEngineSection(target)) {
        ImGui::TextDisabled("Select a game.");
        return;
    }
    const auto details = gameDetails(config.get(target, "engine"), config.get(target, "gameid"));
    const std::pair<const char *, const char *> fields[] = {
        {"Developer", "developer"}, {"Publisher", "publisher"}, {"Release Year", "release_year"},
        {"Genre", "genre"}, {"Theme", "theme"}, {"ESRB", "esrb"}
    };
    for (const auto &[label, key] : fields) {
        ImGui::TextDisabled("%s", label);
        const auto it = details.find(key);
        ImGui::TextWrapped("%s", it == details.end() || it->second.empty() ? "Unknown" : it->second.c_str());
    }
}

std::string shownValue(const GameOption &o, const std::string &value) {
    for (const auto &[v, text] : o.choices)
        if (v == value)
            return text;
    return value;
}

} // namespace

Launcher::Launcher(SdlSystem &system, Config &config, LauncherPurpose purpose)
    : _sys(system), _config(config), _purpose(purpose) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.IniFilename = nullptr; // our layout is fixed; don't litter imgui.ini

    float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    if (scale <= 0)
        scale = 1.0f;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().ScaleAllSizes(scale);
    ImGui::GetStyle().FontScaleDpi = scale;

    ImGui_ImplSDL3_InitForSDLRenderer(_sys.window(), _sys.renderer());
    ImGui_ImplSDLRenderer3_Init(_sys.renderer());

    _selected = _config.get(Config::kGlobalSection, "last_target");
}

Launcher::~Launcher() {
    // An import still copying stops first.
    _importCancel = true;
    if (_importThread.joinable())
        _importThread.join();
    for (const auto &[name, texture] : _gameIcons) {
        (void)name;
        if (texture) SDL_DestroyTexture(texture);
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

std::optional<GameTarget> Launcher::run() {
    _sys.resetForLauncher();
    _nextAvailabilityCheck = {};
    SDL_Renderer *renderer = _sys.renderer();

    std::optional<GameTarget> launch;
    bool quit = false;
    while (!launch && !quit) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL3_ProcessEvent(&ev);
            if (ev.type == SDL_EVENT_QUIT)
                quit = true;
        }
        if (SDL_GetWindowFlags(_sys.window()) & SDL_WINDOW_MINIMIZED) {
            SDL_Delay(16);
            continue;
        }

        handlePickedFolder();
        finishImport();
        if (!_importRunning && std::chrono::steady_clock::now() >= _nextAvailabilityCheck)
            refreshAvailability();

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        drawUi(launch, quit);
        ImGui::Render();

        ImGuiIO &io = ImGui::GetIO();
        SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(renderer, 20, 22, 28, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
    }
    SDL_SetRenderScale(renderer, 1.0f, 1.0f);

    if (launch) {
        _config.set(Config::kGlobalSection, "last_target", launch->target);
        _config.save();
    }
    return launch;
}

void Launcher::drawUi(std::optional<GameTarget> &launch, bool &quit) {
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("Reluva", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

    const bool viewing = _purpose == LauncherPurpose::kView;
    ImGui::TextUnformatted(viewing ? "Reluva data viewer" : "Reluva");
    ImGui::SameLine();
    ImGui::TextDisabled(viewing ? "v0.1 - what the games' files hold, for working on the engines"
                                : "v0.1 - classic game engine reimplementations");
    ImGui::Separator();

    const float buttonsWidth = 240.0f * ImGui::GetStyle().FontScaleDpi;
    const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;

    // Game list
    ImGui::BeginChild("games", ImVec2(-buttonsWidth - ImGui::GetStyle().ItemSpacing.x, -footer), ImGuiChildFlags_Borders);
    auto targets = _config.targets();
    if (targets.empty())
        ImGui::TextDisabled("No games yet. Use \"Add Game...\" and pick a game's install folder.");
    if (ImGui::BeginTable("game_details", 3, ImGuiTableFlags_Sortable | ImGuiTableFlags_Resizable |
                         ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY)) {
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Last Played", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_PreferSortDescending);
        ImGui::TableSetupColumn("Time Spent Playing", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_PreferSortDescending);
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        if (auto *spec = ImGui::TableGetSortSpecs(); spec && spec->SpecsCount) {
            _sortColumn = spec->Specs[0].ColumnIndex;
            _sortAscending = spec->Specs[0].SortDirection == ImGuiSortDirection_Ascending;
            spec->SpecsDirty = false;
        }
        std::sort(targets.begin(), targets.end(), [&](const std::string &a, const std::string &b) {
            int cmp = 0;
            if (_sortColumn == 0)
                cmp = SDL_strcasecmp(_config.get(a, "description", a).c_str(),
                                     _config.get(b, "description", b).c_str());
            else {
                const char *key = _sortColumn == 1 ? "last_played" : "play_seconds";
                const auto av = statValue(_config, a, key), bv = statValue(_config, b, key);
                cmp = (av > bv) - (av < bv);
            }
            if (!cmp) return a < b;
            return _sortAscending ? cmp < 0 : cmp > 0;
        });
        for (const auto &name : targets) {
            const bool available = gameAvailable(name);
            ImGui::PushID(name.c_str());
            if (!available)
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            const std::string label = listLabel(name);
            // A small, deterministic game-specific tile when no artwork is bundled.
            const auto iconPos = ImGui::GetCursorScreenPos();
            const float iconSize = ImGui::GetTextLineHeight();
            const auto gameId = _config.get(name, "gameid", name);
            unsigned hash = 2166136261u;
            for (unsigned char c : gameId) hash = (hash ^ c) * 16777619u;
            const ImU32 color = available ? IM_COL32(70 + (hash & 63), 70 + ((hash >> 8) & 63),
                                                      90 + ((hash >> 16) & 63), 255)
                                          : IM_COL32(75, 75, 75, 255);
            if (auto *texture = gameIcon(name)) {
                ImGui::GetWindowDrawList()->AddImage((ImTextureID)(intptr_t)texture, iconPos,
                    ImVec2(iconPos.x + iconSize, iconPos.y + iconSize), ImVec2(0, 0), ImVec2(1, 1),
                    available ? IM_COL32_WHITE : IM_COL32(150, 150, 150, 130));
            } else {
            ImGui::GetWindowDrawList()->AddRectFilled(iconPos, ImVec2(iconPos.x + iconSize, iconPos.y + iconSize), color, 3);
            const char initial[] = {label.empty() ? '?' : static_cast<char>(SDL_toupper(static_cast<unsigned char>(label[0]))), 0};
            ImGui::GetWindowDrawList()->AddText(ImVec2(iconPos.x + (iconSize - ImGui::CalcTextSize(initial).x) * 0.5f, iconPos.y),
                                               ImGui::GetColorU32(ImGuiCol_Text), initial);
            }
            ImGui::SetCursorScreenPos(ImVec2(iconPos.x + iconSize + ImGui::GetStyle().ItemInnerSpacing.x, iconPos.y));
            if (ImGui::Selectable((label + "##game").c_str(), _selected == name,
                                  ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick)) {
                _selected = name;
                if (available && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !_importRunning)
                    launch = launchTarget(name);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s%s", available ? "" : "Game files missing or not recognized.\n",
                                  _config.get(name, "path").c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(playedDate(statValue(_config, name, "last_played")).c_str());
            ImGui::TableSetColumnIndex(2);
            ImGui::TextUnformatted(playDuration(statValue(_config, name, "play_seconds")).c_str());
            if (!available) ImGui::PopStyleColor();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();

    // Buttons
    ImGui::SameLine();
    ImGui::BeginChild("game_sidebar", ImVec2(0, -footer), ImGuiChildFlags_Borders);
    const ImVec2 bsize(-1, 0);
    const bool haveSelection = _config.hasSection(_selected) && _selected != Config::kGlobalSection;

    ImGui::BeginDisabled(!haveSelection || !gameAvailable(_selected) || _importRunning);
    if (ImGui::Button(viewing ? "View" : "Start", bsize))
        launch = launchTarget(_selected);
    ImGui::EndDisabled();

    ImGui::BeginDisabled(_pickInProgress || _importRunning || _importPlan);
    if (ImGui::Button("Add Game...", bsize)) {
        _pickInProgress = true;
        _pickFor = Pick::kAddGame;
        SDL_ShowOpenFolderDialog(pickFolderCallback, this, _sys.window(), nullptr, false);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Play a game from the folder it's in");
    if (ImGui::Button("Import Game...", bsize)) {
        _pickInProgress = true;
        _pickFor = Pick::kImportSource;
        SDL_ShowOpenFolderDialog(pickFolderCallback, this, _sys.window(), nullptr, false);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Copy a game's files from its CD or an install into a folder of Reluva's,\n"
                          "only those Reluva needs; nothing is installed");
    ImGui::EndDisabled();

    const auto addonIt = _addons.find(_selected);
    const GameAddons addons = addonIt == _addons.end() ? GameAddons{} : addonIt->second;
    const bool addonBusy = !haveSelection || !gameAvailable(_selected) || _importRunning || _importPlan || _pickInProgress;
    ImGui::BeginDisabled(addonBusy || addons.patch != AddonStatus::kAvailable);
    if (ImGui::Button("Apply Patch...", bsize))
        pickPatch(Pick::kPatchForGame);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", !haveSelection ? "Select a game first" :
            addons.patch == AddonStatus::kInstalled ? "Latest supported official patch already installed" :
            addons.patch == AddonStatus::kUnsupported ? "No patch support for this game" :
            "Update this game with its official patch installer");
    ImGui::EndDisabled();
    ImGui::BeginDisabled(addonBusy || addons.expansion != AddonStatus::kAvailable);
    if (ImGui::Button("Add Expansion...", bsize))
        pickExpansion(Pick::kExpansionForGame);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", !haveSelection ? "Select a game first" :
            addons.expansion == AddonStatus::kInstalled ? "Expansion already installed" :
            addons.expansion == AddonStatus::kUnsupported ? "No expansion support for this game" :
            "Add an expansion from its CD or installed folder");
    ImGui::EndDisabled();

    ImGui::BeginDisabled(!haveSelection || _importRunning);
    if (ImGui::Button("Remove", bsize)) {
        if (auto it = _gameIcons.find(_selected); it != _gameIcons.end()) {
            if (it->second) SDL_DestroyTexture(it->second);
            _gameIcons.erase(it);
        }
        std::error_code iconError;
        std::filesystem::remove(iconCachePath(_selected), iconError);
        _available.erase(_selected);
        _addons.erase(_selected);
        _listOptions.erase(_selected);
        _config.removeSection(_selected);
        _config.save();
        _status = "Removed " + _selected;
        _selected.clear();
    }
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
    ImGui::EndDisabled();
    if (ImGui::Button("Settings...", bsize))
        _settingsOpen = true;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Display and sound settings for every game, and each engine's settings for its games");
    // The testbed checks the backend, with no game: for developers only.
    if (viewing && ImGui::Button("Run Testbed", bsize))
        launch = GameTarget{"testbed", "testbed", "testbed", "Testbed", {}, {}, _config.settingsFor("testbed")};

    ImGui::Spacing();
    if (ImGui::Button("Quit", bsize))
        quit = true;
    ImGui::Spacing();
    drawGameDetails(_config, _selected);
    ImGui::EndChild();

    // Status bar
    ImGui::Separator();
    ImGui::TextUnformatted(_status.empty() ? "Ready." : _status.c_str());

    drawImport();
    drawSettingsWindow();
    drawGameSettingsWindow();
    if (_extension)
        _extension->drawWindows();

    // Several games matched one folder: let the user pick.
    if (!_pendingChoices.empty()) {
        ImGui::OpenPopup("Choose game");
        if (ImGui::BeginPopupModal("Choose game", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Several games match this folder:");
            for (const DetectedGame &g : _pendingChoices) {
                std::string label = g.description + " (" + g.language + ", " + g.platform + ")";
                if (ImGui::Selectable(label.c_str())) {
                    addGame(g, _pendingPath);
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

void SDLCALL Launcher::pickFolderCallback(void *userdata, const char *const *files, int) {
    auto *self = static_cast<Launcher *>(userdata);
    {
        std::lock_guard lock(self->_pickMutex);
        if (!files)
            self->_pickError = std::string("Folder dialog failed: ") + SDL_GetError();
        else if (files[0])
            self->_pickedFolder = files[0];
    }
    self->_pickInProgress = false;
}

void Launcher::handlePickedFolder() {
    std::optional<std::string> folder;
    std::optional<std::string> error;
    {
        std::lock_guard lock(_pickMutex);
        folder.swap(_pickedFolder);
        error.swap(_pickError);
    }
    if (error)
        _status = *error;
    if (!folder)
        return;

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
        addGame(found.front(), *folder);
    } else {
        _pendingPath = *folder;
        _pendingChoices = std::move(found);
    }
}

void Launcher::addGame(const DetectedGame &game, const std::string &path) {
    std::string name = game.gameId;
    for (int n = 2; _config.hasSection(name); ++n)
        name = game.gameId + "-" + std::to_string(n);

    _config.set(name, "engine", game.engineId);
    _config.set(name, "gameid", game.gameId);
    _config.set(name, "description", game.description);
    _config.set(name, "language", game.language);
    _config.set(name, "platform", game.platform);
    _config.set(name, "path", path);
    if (Error err = _config.save())
        _status = err.message;
    else
        _status = "Added " + game.description;
    _selected = name;
    cacheGameIcon(name, path);
    _available[name] = true;
    _listOptions.erase(name);
    _nextAvailabilityCheck = {};
}

std::filesystem::path Launcher::iconCachePath(const std::string &name) const {
    // Hex-encode the target name: config sections cannot escape the cache directory.
    std::string safe;
    static constexpr char hex[] = "0123456789abcdef";
    for (unsigned char c : name) {
        safe += hex[c >> 4];
        safe += hex[c & 15];
    }
    return _libraryDir.parent_path() / "icons" / (safe + ".png");
}

void Launcher::cacheGameIcon(const std::string &name, const std::filesystem::path &source) {
    if (_libraryDir.empty()) return;
    const auto engine = _config.get(name, "engine");
    const auto game = _config.get(name, "gameid");
    auto candidates = gameIconCandidates(engine, game);
    if (const auto *meta = findEngine(engine)) {
        auto preferred = meta->iconCandidates(game);
        candidates.insert(candidates.begin(), preferred.begin(), preferred.end());
    }
    image::Image icon;
    if (!discoverGameIcon(source, candidates, icon) || !saveGameIcon(iconCachePath(name), icon)) return;
    if (auto it = _gameIcons.find(name); it != _gameIcons.end()) {
        if (it->second) SDL_DestroyTexture(it->second);
        _gameIcons.erase(it);
    }
}

SDL_Texture *Launcher::gameIcon(const std::string &name) {
    if (auto it = _gameIcons.find(name); it != _gameIcons.end()) return it->second;
    if (_libraryDir.empty()) return nullptr;
    image::Image icon;
    if (!decodeGameIcon(iconCachePath(name), icon)) {
        cacheGameIcon(name, _config.get(name, "path"));
        if (!decodeGameIcon(iconCachePath(name), icon)) {
            _gameIcons[name] = nullptr;
            return nullptr;
        }
    }
    auto *texture = SDL_CreateTexture(_sys.renderer(), SDL_PIXELFORMAT_RGBA32,
                                      SDL_TEXTUREACCESS_STATIC, icon.w, icon.h);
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
    return it != _available.end() && it->second &&
           std::filesystem::is_directory(_config.get(name, "path"), ec);
}

void Launcher::refreshAvailability() {
    _available.clear();
    _addons.clear();
    for (const auto &name : _config.targets()) {
        const auto *meta = findEngine(_config.get(name, "engine"));
        bool found = false;
        std::error_code ec;
        const auto path = _config.get(name, "path");
        if (meta && std::filesystem::is_directory(path, ec))
            for (const auto &game : meta->detect(path))
                if (game.gameId == _config.get(name, "gameid")) {
                    found = true;
                    break;
                }
        _available[name] = found;
        if (found && meta)
            _addons[name] = meta->addons(_config.get(name, "gameid"), path);
        if (found) {
            auto it = _gameIcons.find(name);
            if (it != _gameIcons.end() && !it->second) _gameIcons.erase(it);
        }
    }
    _nextAvailabilityCheck = std::chrono::steady_clock::now() + std::chrono::seconds(10);
}

std::string Launcher::listLabel(const std::string &name) {
    // The description, and the options turned from their defaults (two
    // entries for one folder, one without the Expansion Pack, told apart).
    auto it = _listOptions.find(name);
    if (it == _listOptions.end()) {
        const MetaEngine *meta = findEngine(_config.get(name, "engine"));
        it = _listOptions
                 .emplace(name, meta ? meta->options(_config.get(name, "gameid"), _config.get(name, "path"))
                                     : std::vector<GameOption>{})
                 .first;
    }
    std::string label = _config.get(name, "description", name);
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

void Launcher::drawOptions() {
    if (_optionsFor != _gameSettingsTarget) {
        _optionsFor = _gameSettingsTarget;
        _options.clear();
        if (_config.hasSection(_gameSettingsTarget) && _gameSettingsTarget != Config::kGlobalSection)
            if (const MetaEngine *meta = findEngine(_config.get(_gameSettingsTarget, "engine")))
                _options = meta->options(_config.get(_gameSettingsTarget, "gameid"), _config.get(_gameSettingsTarget, "path"));
    }
    const bool haveGame =
        _config.hasSection(_gameSettingsTarget) && _gameSettingsTarget != Config::kGlobalSection && !Config::isEngineSection(_gameSettingsTarget);
    if (!haveGame)
        return;
    if (!_options.empty())
        ImGui::SeparatorText("Game options");
    for (const GameOption &o : _options) {
        if (!o.choices.empty()) {
            // A list: the value kept, or the first (the default).
            const std::string value = _config.get(_gameSettingsTarget, o.key, o.choices.front().first);
            std::string shown = o.choices.front().second;
            for (const auto &[v, text] : o.choices)
                if (v == value)
                    shown = text;
            ImGui::TextUnformatted(o.label.c_str());
            if (!o.tooltip.empty() && ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", o.tooltip.c_str());
            ImGui::SetNextItemWidth(-1);
            if (ImGui::BeginCombo(("##" + o.key).c_str(), shown.c_str())) {
                for (const auto &[v, text] : o.choices)
                    if (ImGui::Selectable(text.c_str(), v == value)) {
                        _config.set(_gameSettingsTarget, o.key, v);
                        _config.save();
                        _listOptions.erase(_gameSettingsTarget);
                    }
                ImGui::EndCombo();
            }
            continue;
        }
        bool on = _config.get(_gameSettingsTarget, o.key, o.defaultOn ? "1" : "0") != "0";
        if (ImGui::Checkbox(o.label.c_str(), &on)) {
            _config.set(_gameSettingsTarget, o.key, on ? "1" : "0");
            _config.save();
            _listOptions.erase(_gameSettingsTarget);
        }
        if (!o.tooltip.empty() && ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", o.tooltip.c_str());
    }
}

void Launcher::drawGameSettingsWindow() {
    if (!_gameSettingsOpen)
        return;
    if (!_config.hasSection(_gameSettingsTarget) || _gameSettingsTarget == Config::kGlobalSection ||
        Config::isEngineSection(_gameSettingsTarget)) {
        _gameSettingsOpen = false;
        return;
    }
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(ImVec2(460 * scale, 560 * scale), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Game Settings", &_gameSettingsOpen)) {
        ImGui::TextWrapped("%s", _config.get(_gameSettingsTarget, "description", _gameSettingsTarget).c_str());
        drawOptions();
        const std::string engineId = _config.get(_gameSettingsTarget, "engine");
        if (const MetaEngine *meta = findEngine(engineId)) {
            const auto own = meta->engineOptions();
            if (!own.empty()) {
                ImGui::SeparatorText(meta->name());
                for (const GameOption &o : own)
                    drawSetting(_gameSettingsTarget, engineId, o);
            }
        }
        ImGui::SeparatorText("Display and sound");
        for (const GameOption &o : sharedSettings())
            drawSetting(_gameSettingsTarget, engineId, o);
    }
    ImGui::End();
}

std::string Launcher::inheritedValue(const std::string &section, const std::string &engineId, const GameOption &option,
                                     std::string *from) const {
    const GameOption o = asChoices(option);
    const std::string engineSection = engineId.empty() ? std::string() : Config::engineSection(engineId);
    if (section != engineSection && !engineSection.empty() && _config.has(engineSection, o.key)) {
        if (from)
            *from = "engine's";
        return _config.get(engineSection, o.key);
    }
    if (section != Config::kGlobalSection && _config.has(Config::kGlobalSection, o.key)) {
        if (from)
            *from = "every game's";
        return _config.get(Config::kGlobalSection, o.key);
    }
    if (from)
        *from = "default";
    return o.choices.front().first;
}

void Launcher::drawSetting(const std::string &section, const std::string &engineId, const GameOption &option) {
    const GameOption o = asChoices(option);
    const bool set = _config.has(section, o.key);
    std::string from;
    const std::string inherited = inheritedValue(section, engineId, o, &from);
    // Unset, it's what the level above has: shown with where that is.
    const std::string inheritedText = shownValue(o, inherited) + " (" + from + ")";
    const std::string shown = set ? shownValue(o, _config.get(section, o.key)) : inheritedText;
    ImGui::TextUnformatted(o.label.c_str());
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s%s", o.tooltip.empty() ? "" : (o.tooltip + "\n\n").c_str(),
                          set ? "Set here; the first choice in the list takes the level above's again."
                              : "Not set here: as the level above has it (engine's: all this engine's games; "
                                "every game's: Settings..., Every game).");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo(("##" + section + o.key).c_str(), shown.c_str())) {
        if (ImGui::Selectable(inheritedText.c_str(), !set)) {
            _config.unset(section, o.key);
            _config.save();
        }
        for (const auto &[v, text] : o.choices)
            if (ImGui::Selectable((text + "##" + v).c_str(), set && _config.get(section, o.key) == v)) {
                _config.set(section, o.key, v);
                _config.save();
            }
        ImGui::EndCombo();
    }
}

void Launcher::drawSettingsWindow() {
    if (!_settingsOpen)
        return;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(ImVec2(460 * scale, 560 * scale), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Settings", &_settingsOpen)) {
        ImGui::End();
        return;
    }
    // Whose settings: every game's, or one engine's games' (those it has).
    const MetaEngine *engine = _settingsEngine.empty() ? nullptr : findEngine(_settingsEngine);
    const std::string current = engine ? std::string("All ") + engine->name() + " games" : "Every game";
    ImGui::TextUnformatted("Settings for");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##settingsfor", current.c_str())) {
        if (ImGui::Selectable("Every game", !engine))
            _settingsEngine.clear();
        for (const MetaEngine *e : allEngines()) {
            if (std::string(e->id()) == "testbed")
                continue;
            if (ImGui::Selectable((std::string("All ") + e->name() + " games").c_str(), engine == e))
                _settingsEngine = e->id();
        }
        ImGui::EndCombo();
    }
    ImGui::TextDisabled("For individual games, select a game and open Game Settings...");
    ImGui::Separator();
    const std::string section = engine ? Config::engineSection(engine->id()) : Config::kGlobalSection;
    if (engine) {
        const auto own = engine->engineOptions();
        if (!own.empty()) {
            ImGui::SeparatorText(engine->name());
            for (const GameOption &o : own)
                drawSetting(section, engine->id(), o);
        }
    }
    ImGui::SeparatorText("Display and sound");
    for (const GameOption &o : sharedSettings())
        drawSetting(section, engine ? engine->id() : "", o);
    ImGui::End();
}

GameTarget Launcher::launchTarget(const std::string &name) {
    // A patch (or more of the game) may have been added to the folder since.
    const std::string engine = _config.get(name, "engine");
    const std::string gameId = _config.get(name, "gameid");
    for (const DetectedGame &g : detectGames(_config.get(name, "path")))
        if (g.engineId == engine && g.gameId == gameId && g.description != _config.get(name, "description")) {
            _config.set(name, "description", g.description);
            _config.save();
            break;
        }
    return targetFromConfig(name);
}

void Launcher::pickPatch(Pick purpose) {
    if (purpose == Pick::kPatchForGame) _pickedGameTarget = _selected;
    static const SDL_DialogFileFilter kFilters[] = {{"Patch installers", "exe"}, {"All files", "*"}};
    _pickInProgress = true;
    _pickFor = purpose;
    SDL_ShowOpenFileDialog(pickFolderCallback, this, _sys.window(), kFilters, 2, nullptr, false);
}

void Launcher::pickExpansion(Pick purpose) {
    if (purpose == Pick::kExpansionForGame) _pickedGameTarget = _selected;
    _pickInProgress = true;
    _pickFor = purpose;
    SDL_ShowOpenFolderDialog(pickFolderCallback, this, _sys.window(), nullptr, false);
}

void Launcher::offerImport(std::vector<ImportPlan> plans, const std::string &source) {
    _patchTarget.clear();
    _importPlan = std::move(plans.front());
    _importSource = source;
    // A new folder in the library, named after the game.
    std::filesystem::path dest = _libraryDir / _importPlan->game.gameId;
    std::error_code ec;
    for (int n = 2; std::filesystem::exists(dest, ec); ++n)
        dest = _libraryDir / (_importPlan->game.gameId + "-" + std::to_string(n));
    _importDest = dest;
}

void Launcher::drawImport() {
    if (!_importPlan) {
        // Done or given up: the window goes.
        if (ImGui::IsPopupOpen("Import game") && ImGui::BeginPopupModal("Import game")) {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        return;
    }
    ImGui::OpenPopup("Import game");
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetMainViewport()->WorkSize.x * 0.8f, 0));
    if (!ImGui::BeginPopupModal("Import game", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    const ImportPlan &plan = *_importPlan;
    const bool patching = !_patchTarget.empty();
    ImGui::TextUnformatted(plan.game.description.c_str());
    ImGui::TextDisabled("%s %s", patching ? "adding from" : "from", _importSource.c_str());
    ImGui::Spacing();
    for (const std::string &note : plan.notes)
        ImGui::BulletText("%s", note.c_str());
    ImGui::Spacing();
    ImGui::Text("%zu files, %.0f MB, %s:", plan.files.size(), double(plan.totalBytes()) / (1024 * 1024),
                patching ? "written into the game's folder" : "copied to");
    ImGui::TextWrapped("%s", _importDest.string().c_str());
    ImGui::Spacing();
    if (_importRunning) {
        const uint64_t total = std::max<uint64_t>(_importTotal, 1);
        ImGui::ProgressBar(float(double(_importBytes) / double(total)), ImVec2(-1, 0));
        ImGui::BeginDisabled(_importCancel);
        if (ImGui::Button("Cancel"))
            _importCancel = true;
        ImGui::EndDisabled();
    } else {
        ImGui::BeginDisabled(plan.files.empty() || _pickInProgress);
        if (ImGui::Button(patching ? "Apply" : "Import"))
            startImport();
        ImGui::EndDisabled();
        ImGui::BeginDisabled(_pickInProgress);
        if (!patching) {
            if (!plan.addPatchLabel.empty()) {
                ImGui::SameLine();
                if (ImGui::Button(plan.addPatchLabel.c_str()))
                    pickPatch(Pick::kPatchForImport);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", plan.addPatchTooltip.c_str());
            }
            if (!plan.addFolderLabel.empty()) {
                ImGui::SameLine();
                if (ImGui::Button(plan.addFolderLabel.c_str()))
                    pickExpansion(Pick::kPatchForImport);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", plan.addFolderTooltip.c_str());
            }
            ImGui::SameLine();
            if (ImGui::Button("Change folder...")) {
                _pickInProgress = true;
                _pickFor = Pick::kImportDestination;
                SDL_ShowOpenFolderDialog(pickFolderCallback, this, _sys.window(), nullptr, false);
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            _importPlan.reset();
            _patchTarget.clear();
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndPopup();
}

void Launcher::startImport() {
    std::error_code ec;
    if (_patchTarget.empty() && std::filesystem::exists(_importDest, ec) &&
        !std::filesystem::is_empty(_importDest, ec)) {
        _status = _importDest.string() + " isn't empty: choose another folder";
        return;
    }
    _importCancel = false;
    _importDone = false;
    _importBytes = 0;
    _importTotal = _importPlan->totalBytes();
    _importRunning = true;
    _status = "Importing " + _importPlan->game.description + "...";
    _importThread = std::thread([this, plan = *_importPlan, dest = _importDest] {
        Error err = runImport(plan, dest, [this](uint64_t done, uint64_t total) {
            _importBytes = done;
            _importTotal = total;
            return !_importCancel;
        });
        {
            std::lock_guard lock(_importMutex);
            _importError = err ? err.message : std::string();
        }
        _importDone = true;
    });
}

void Launcher::finishImport() {
    if (!_importDone)
        return;
    _importThread.join();
    _importDone = false;
    _importRunning = false;
    std::string error;
    {
        std::lock_guard lock(_importMutex);
        error.swap(_importError);
    }
    const ImportPlan plan = std::move(*_importPlan);
    _importPlan.reset();
    const std::string patched = std::exchange(_patchTarget, std::string());
    if (!error.empty()) {
        _status = error +
                  (_importCancel && patched.empty() ? "; the files copied so far are in " + _importDest.string() : "");
        return;
    }
    _optionsFor.clear(); // what the folder holds may have changed
    _listOptions.clear();
    _nextAvailabilityCheck = {};
    if (!patched.empty()) {
        // The game's description brought up to date ("... (1.2)").
        launchTarget(patched);
        _status = "Patched " + _config.get(patched, "description");
        return;
    }
    // Added as the folder it went to, as detected there.
    for (const DetectedGame &g : detectGames(_importDest))
        if (g.engineId == plan.game.engineId && g.gameId == plan.game.gameId) {
            addGame(g, _importDest.string());
            cacheGameIcon(_selected, _importSource);
            _status = "Imported " + g.description + " to " + _importDest.string();
            return;
        }
    _status = "Imported to " + _importDest.string() + ", but the game isn't found there";
}

GameTarget Launcher::targetFromConfig(const std::string &name) const {
    return GameTarget{name,
                      _config.get(name, "engine"),
                      _config.get(name, "gameid"),
                      _config.get(name, "description", name),
                      _config.get(name, "path"),
                      {},
                      _config.settingsFor(name)};
}

} // namespace reluva
