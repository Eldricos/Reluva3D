// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"
#include "common/developer.h"
#include "common/log.h"
#include "gui/library_layout.h"
#include "gui/game_metadata.h"
#include "gui/game_icon.h"
#include "gui/library_maintenance.h"
#include "gui/desktop_integration.h"
#include "gui/discord_presence.h"

#include "backends/platform/sdl3/sdl_system.h"
#include "common/settings.h"
#include "engines/registry.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <algorithm>
#include <ctime>
#include <array>
#include <set>
#include "common/fs.h"
#include <limits>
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
        v.push_back({settings::kFullscreenMode,
                     "Fullscreen mode",
                     "Borderless uses the desktop mode. Exclusive requests a supported display mode.",
                     true,
                     {{"borderless", "Borderless"}, {"exclusive", "Exclusive"}}});
        v.push_back({settings::kConfineMouse,
                     "Confine mouse while focused",
                     "Keep the visible pointer inside the focused game window; engines may release it for menus.",
                     false,
                     {}});
        v.push_back({settings::kRememberGameWindow,
                     "Remember game window",
                     "Restore the last windowed size and position for this installation.",
                     true,
                     {}});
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
        v.push_back(
            {settings::kPauseOnFocusLoss,
             "Pause when window loses focus",
             "Suspend gameplay and its clock when switching to another window. Games may hide their picture or disallow pausing during multiplayer.",
             true,
             {{"1", "Yes"}, {"0", "No"}}});
        v.push_back({settings::kTitleLanguage,
                     "Window title: language",
                     "Include the detected game language.",
                     false,
                     {{"0", "No"}, {"1", "Yes"}}});
        v.push_back({settings::kTitleVersion,
                     "Window title: version",
                     "Include the detected game release or patch version.",
                     false,
                     {{"0", "No"}, {"1", "Yes"}}});
        v.push_back({settings::kTitleFps,
                     "Window title: FPS",
                     "Include the measured frame presentation rate in windowed mode.",
                     false,
                     {{"0", "No"}, {"1", "Yes"}}});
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
    try {
        return std::max(0LL, std::stoll(config.get(name, key, "0")));
    } catch (const std::exception &) {
        return 0;
    }
}

// Games added before the date was recorded show a blank, which sorts last.
std::string addedDate(long long value) {
    if (!value)
        return {};
    const std::time_t stamp = static_cast<std::time_t>(value);
    char date[32]{};
    const auto *local = std::localtime(&stamp);
    if (!local || !std::strftime(date, sizeof(date), "%Y-%m-%d", local))
        return {};
    return date;
}

std::string playedDate(long long value) {
    if (!value)
        return "Never";
    const std::time_t stamp = static_cast<std::time_t>(value);
    char date[64]{};
    const auto *local = std::localtime(&stamp);
    if (!local || !std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M", local))
        return "Unknown";
    return date;
}

std::string playDuration(long long seconds) {
    if (seconds < 60)
        return std::to_string(seconds) + " s";
    return std::to_string(seconds / 3600) + " h " + std::to_string(seconds / 60 % 60) + " m";
}

std::map<std::string, std::string> gameDetails(const std::string &engine, const std::string &id) {
    return metadata::lookup(engine, id);
}

// The documents the game's install holds: each opened by the platform, or
// named with where Reluva shows it. Looked for once per target and folder,
// not every frame.
void drawGameDocuments(const Config &config, const std::string &target) {
    struct Found {
        std::filesystem::path file;
        GameDocument document;
    };
    static std::string cachedKey;
    static std::vector<Found> cached;
    const auto path = config.get(target, "path");
    const auto key = target + '\n' + path;
    if (key != cachedKey) {
        cachedKey = key;
        cached.clear();
        if (const auto *meta = findEngine(config.get(target, "engine")))
            for (auto &document : meta->documents(config.get(target, "gameid")))
                if (auto file = fs::findFile(path, document.file))
                    cached.push_back({*file, std::move(document)});
    }
    ImGui::TextDisabled("Manual and documents");
    if (cached.empty()) {
        ImGui::TextWrapped("None found in the install");
        return;
    }
    for (const auto &found : cached) {
        if (!found.document.reader.empty()) {
            ImGui::BulletText("%s: read it from %s", found.document.label.c_str(), found.document.reader.c_str());
            continue;
        }
        ImGui::PushID(found.document.file.c_str());
        if (ImGui::SmallButton(found.document.label.c_str()))
            if (Error err = maintenance::openFile(found.file))
                SDL_Log("Opening %s: %s", found.file.string().c_str(), err.message.c_str());
        ImGui::PopID();
        ImGui::SameLine();
    }
    ImGui::NewLine();
}

void drawGameDetails(const Config &config, const std::string &target, bool available, const GameAddons &addons,
                     const GameTitleInfo &release) {
    ImGui::SeparatorText("Game details");
    if (target.empty() || !config.hasSection(target) || target == Config::kGlobalSection ||
        Config::isEngineSection(target)) {
        ImGui::TextDisabled("Select a game.");
        return;
    }
    const auto details = gameDetails(config.get(target, "engine"), config.get(target, "gameid"));
    auto value = [&](const char *key) -> std::string {
        const auto it = details.find(key);
        return it == details.end() ? std::string() : it->second;
    };
    auto field = [&](const char *label, const std::string &text) {
        ImGui::TextDisabled("%s", label);
        ImGui::TextWrapped("%s", text.empty() ? "Unknown" : text.c_str());
    };
    const auto compatibility = value("compatibility");
    const char *status = "Not assessed";
    ImVec4 colour = ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
    if (compatibility == "complete") {
        status = "Complete";
        colour = ImVec4(0.30f, 0.85f, 0.42f, 1);
    } else if (compatibility == "playable") {
        status = "Playable";
        colour = ImVec4(0.55f, 0.78f, 0.30f, 1);
    } else if (compatibility == "partial") {
        status = "Partial";
        colour = ImVec4(0.95f, 0.78f, 0.30f, 1);
    } else if (compatibility == "experimental") {
        status = "Experimental";
        colour = ImVec4(0.95f, 0.52f, 0.26f, 1);
    } else if (compatibility == "detection_only") {
        status = "Detection only";
    } else if (compatibility == "viewer_only") {
        status = "Viewer only";
    } else if (compatibility == "diagnostic") {
        status = "Diagnostic utility";
    }
    ImGui::TextWrapped("%s", config.get(target, "description", target).c_str());
    ImGui::TextColored(colour, "%s", status);
    if (!value("compatibility_notes").empty())
        ImGui::TextWrapped("%s", value("compatibility_notes").c_str());
    // Docs aren't installed with Reluva, so the page is the project site's.
    if (const auto page = value("known_issues"); !page.empty()) {
        if (ImGui::SmallButton("Known issues"))
            SDL_OpenURL(("https://github.com/Eldricos/Reluva3D/blob/main/" + page).c_str());
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("How Reluva differs from the original game, on the project's site");
    }
    if (details.empty())
        ImGui::TextDisabled("No validated metadata record is available.");
    const bool diagnostic = compatibility == "diagnostic";
    if (!diagnostic && ImGui::CollapsingHeader("Game information", ImGuiTreeNodeFlags_DefaultOpen)) {
        const std::pair<const char *, const char *> fields[] = {{"Original title", "title"},
                                                                {"Developer", "developer"},
                                                                {"Publisher", "publisher"},
                                                                {"Release Year", "release_year"},
                                                                {"Genre", "genre"},
                                                                {"Theme", "theme"},
                                                                {"ESRB", "esrb"},
                                                                {"Series / franchise", "series"}};
        for (const auto &[label, key] : fields)
            field(label, value(key));
    }
    for (const auto &[label, key] : std::initializer_list<std::pair<const char *, const char *>>{
             {"Alternative title", "alternative_title"}, {"Edition", "edition"}, {"Base game", "base_game"}})
        if (!value(key).empty())
            field(label, value(key));
    if (ImGui::CollapsingHeader("Gameplay and platforms")) {
        const std::pair<const char *, const char *> fields[] = {{"Game modes", "game_modes"},
                                                                {"Maximum players", "max_players"},
                                                                {"Input devices", "input_devices"},
                                                                {"Available languages", "languages"},
                                                                {"Original platforms", "original_platforms"}};
        for (const auto &[label, key] : fields)
            field(label, value(key));
        if (!diagnostic)
            ImGui::TextDisabled("Original game features; Reluva support may differ.");
        if (!value("feature_notes").empty())
            ImGui::TextWrapped("%s", value("feature_notes").c_str());
    }
    if (ImGui::CollapsingHeader("Reluva capabilities", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (const auto *meta = findEngine(config.get(target, "engine"))) {
            const auto caps = meta->gameplayCapabilities(config.get(target, "gameid"));
            const auto because = [](bool offered, const std::string &reason) {
                if (!offered && !reason.empty())
                    ImGui::TextWrapped("%s", reason.c_str());
            };
            field("Launcher Continue Game", caps.resume ? "Integrated; save availability varies" : "Not integrated");
            because(caps.resume, caps.resumeRestriction);
            field("Manual pause", caps.manualPause ? "Available in eligible modes" : "Not available");
            because(caps.manualPause, caps.pauseRestriction);
            field("Action remapping", caps.actionBindings ? "Integrated" : "Not integrated");
            const char *own = caps.nativeControls == NativeControls::kSynced         ? "Kept in step when sync is on"
                              : caps.nativeControls == NativeControls::kLauncherOnly ? "None: set controls in Reluva"
                              : caps.nativeControls == NativeControls::kLimited      ? "Limited"
                                                                                     : "Not reviewed";
            field("Game's own controls menu", own);
            if (caps.nativeControls == NativeControls::kLimited)
                ImGui::TextWrapped("%s", caps.nativeControlsNotice.c_str());
            if (!caps.fpsRestriction.empty())
                ImGui::TextWrapped("%s", caps.fpsRestriction.c_str());
            field("Shared FPS cap", caps.maximumSafeFps > 0
                                        ? std::to_string(caps.minimumSafeFps) + "–" +
                                              std::to_string(caps.maximumSafeFps) + " FPS (eligible modes)"
                                        : "Native pacing");
        }
    }
    if (ImGui::CollapsingHeader("Game description")) {
        const auto description = value("description");
        ImGui::TextWrapped("%s", description.empty() ? "No description available." : description.c_str());
    }
    if (diagnostic) {
        ImGui::TextDisabled("No retail installation required.");
    } else if (ImGui::CollapsingHeader("Installation", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (!available) {
            ImGui::TextWrapped("Files missing or unrecognized. Installed add-ons cannot be checked.");
        } else {
            auto addonLabel = [](AddonStatus state) {
                switch (state) {
                case AddonStatus::kInstalled:
                    return "Installed";
                case AddonStatus::kAvailable:
                    return "Not installed / update available";
                default:
                    return "Not supported / not detected";
                }
            };
            field("Detected version", release.version);
            field("Latest supported patch", addonLabel(addons.patch));
            field("Expansion",
                  release.expansion.empty() ? addonLabel(addons.expansion) : release.expansion + " (installed)");
        }
        field("Installed language", config.get(target, "language"));
        drawGameDocuments(config, target);
    }
    if (ImGui::CollapsingHeader("Play statistics", ImGuiTreeNodeFlags_DefaultOpen)) {
        field("Total play time", playDuration(statValue(config, target, "play_seconds")));
        field("Times launched", std::to_string(statValue(config, target, "launch_count")));
        if (const auto added = addedDate(statValue(config, target, "date_added")); !added.empty())
            field("Added to the library", added);
        if (!config.has(target, "launch_count"))
            ImGui::TextDisabled("Launch counting begins with this update.");
    }
}

enum LibraryColumn {
    kName,
    kLastPlayed,
    kPlayTime,
    kInstallSize,
    kDeveloper,
    kPublisher,
    kReleaseYear,
    kGenre,
    kTheme,
    kEsrb,
    kLanguage,
    kVersion,
    kDateAdded,
    kColumnCount
};
struct ColumnInfo {
    const char *label;
    const char *key;
    bool defaultVisible;
    float width;
};
constexpr std::array<ColumnInfo, kColumnCount> kColumns = {{{"Name", "name", true, 240},
                                                            {"Last Played", "last_played", true, 140},
                                                            {"Time Spent Playing", "play_time", true, 150},
                                                            {"Installation Size", "install_size", false, 125},
                                                            {"Developer", "developer", false, 150},
                                                            {"Publisher", "publisher", false, 150},
                                                            {"Release Year", "release_year", false, 100},
                                                            {"Genre", "genre", false, 150},
                                                            {"Theme", "theme", false, 150},
                                                            {"ESRB", "esrb", false, 70},
                                                            {"Language", "language", false, 100},
                                                            {"Version", "version", false, 100},
                                                            {"Date Added", "date_added", false, 100}}};

std::string languageName(const std::string &code) {
    static const std::map<std::string, std::string> kNames = {
        {"en", "English"}, {"en-gb", "English (UK)"}, {"en-us", "English (US)"}, {"de", "German"},
        {"fr", "French"},  {"es", "Spanish"},         {"it", "Italian"},         {"ja", "Japanese"},
        {"ru", "Russian"}, {"pt", "Portuguese"},      {"nl", "Dutch"},           {"pl", "Polish"},
        {"ko", "Korean"},  {"zh", "Chinese"}};
    const auto it = kNames.find(code);
    return it == kNames.end() ? code : it->second;
}

std::string sizeLabel(uint64_t bytes) {
    constexpr const char *kUnits[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024 && unit < 4) {
        value /= 1024;
        ++unit;
    }
    char buf[64];
    SDL_snprintf(buf, sizeof(buf), unit == 0 ? "%.0f %s" : "%.1f %s", value, kUnits[unit]);
    return buf;
}

std::vector<std::string> decodeCollections(const std::string &value) {
    std::vector<std::string> result;
    size_t pos = 0;
    while (pos < value.size()) {
        const auto colon = value.find(':', pos);
        if (colon == std::string::npos || colon == pos || colon - pos > 6)
            break;
        size_t length = 0;
        bool valid = true;
        for (size_t i = pos; i < colon; ++i) {
            if (value[i] < '0' || value[i] > '9') {
                valid = false;
                break;
            }
            length = length * 10 + static_cast<size_t>(value[i] - '0');
        }
        pos = colon + 1;
        if (!valid || !length || length > value.size() - pos)
            break;
        result.push_back(value.substr(pos, length));
        pos += length;
    }
    return result;
}

std::string encodeCollections(const std::vector<std::string> &names) {
    std::string value;
    for (const auto &name : names)
        value += std::to_string(name.size()) + ":" + name;
    return value;
}

bool isFavourite(const Config &config, const std::string &target) {
    return config.get(target, "favourite") == "1";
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
            if (!text.empty() && text.back() == '\x01')
                text.pop_back();
            SDL_strlcpy(_librarySearch, text.c_str(), sizeof(_librarySearch));
        }
        _favouritesOnly = _config.get(Config::kGlobalSection, "filter_favourites") == "1";
        _activeCollection = _config.get(Config::kGlobalSection, "filter_collection");
        if (std::find(_collections.begin(), _collections.end(), _activeCollection) == _collections.end())
            _activeCollection.clear();
        for (const char *key : {"genre", "developer", "publisher", "release_year", "theme", "engine", "status"})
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
    if (_widthsDirty) {
        for (const auto &[key, width] : _columnWidths)
            _config.set(Config::kGlobalSection, "column_width_" + key, std::to_string(width));
        _config.save();
    }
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
    SDL_Renderer *renderer = _sys.renderer();

    std::optional<GameTarget> launch;
    bool quit = false;
    while (!launch && !quit) {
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
            break;
        if (_trayHidden || (SDL_GetWindowFlags(_sys.window()) & SDL_WINDOW_MINIMIZED)) {
            SDL_Delay(40);
            continue;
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
                _purpose == LauncherPurpose::kPlay &&
                _config.get(Config::kGlobalSection, "check_updates", "1") == "1" &&
                desktop::updateCheckDue(_config, now))
                startUpdateCheck(false);
        }
        updateMaintenance();
        finishSizeScan();
        if (_columnVisible["install_size"] && !_sizeThread.joinable() && !_importRunning &&
            std::chrono::steady_clock::now() >= _nextSizeScan)
            startSizeScan();
        if (!_importRunning && !_maintenanceRunning && !_moveRunning &&
            std::chrono::steady_clock::now() >= _nextAvailabilityCheck)
            refreshAvailability();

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
    }
    _sys.stopForceTest();
    SDL_SetRenderScale(renderer, 1.0f, 1.0f);
    rememberLauncherWindow();
    saveLauncherSession();
    destroyTray();
    saveLibraryFilters();
    if (_widthsDirty) {
        for (const auto &[key, width] : _columnWidths)
            _config.set(Config::kGlobalSection, "column_width_" + key, std::to_string(width));
        if (Error err = _config.save())
            _status = err.message;
        else
            _widthsDirty = false;
    }

    if (launch) {
        _config.set(Config::kGlobalSection, "last_target", launch->target);
        _config.save();
    }
    stopResumeScan();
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
    try {
        _resumeThread = std::thread([this, target] {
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
    current.savePath = _libraryDir.parent_path() / "games" / current.target;
    if (!maintenance::sameSaveContext(current, target)) {
        refreshResumeSaves(current, true);
        _status = "Game settings changed. Select a save again after discovery completes.";
        return false;
    }
    stopResumeScan();
    std::vector<SavedGameInfo> fresh;
    _resumeError.clear();
    try {
        const auto *meta = findEngine(current.engineId);
        if (meta && meta->gameplayCapabilities(current.gameId).resume)
            fresh = maintenance::normalizeSaves(meta->savedGames(current));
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
    launch = std::move(current);
    return true;
}

void Launcher::drawResumePicker(std::optional<GameTarget> &launch, bool busy) {
    if (_resumePickerOpen) {
        ImGui::OpenPopup("Saved games");
        _resumePickerOpen = false;
    }
    ImGui::SetNextWindowSize(ImVec2(480, 360), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Saved games", nullptr)) {
        _resumePickerTarget.clear();
        return;
    }
    const bool eligible = !busy && _config.hasSection(_resumePickerTarget) &&
                          maintenance::safeTarget(_resumePickerTarget) && gameAvailable(_resumePickerTarget);
    if (eligible) {
        auto target = targetFromConfig(_resumePickerTarget);
        target.savePath = _libraryDir.parent_path() / "games" / target.target;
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
        if (ImGui::Button("Load selected") && launchResume(target, _resumeChoice, launch))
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
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

    const bool viewing = _purpose == LauncherPurpose::kView;
    ImGui::TextUnformatted(viewing ? "Reluva data viewer" : "Reluva");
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
    // Game list
    ImGui::BeginChild(
        "games",
        ImVec2(narrow ? 0.0f : -buttonsWidth - splitterWidth - 2 * ImGui::GetStyle().ItemSpacing.x, libraryHeight),
        ImGuiChildFlags_Borders);
    auto targets = _config.targets();
    drawLibraryToolbar(targets);
    const bool libraryEmpty = targets.empty();
    std::erase_if(targets, [&](const std::string &name) { return !matchesLibraryFilter(name); });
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
    // A stable user ID keeps sorting independent of the visible column order.
    std::vector<int> visible;
    float tableWidth = 0;
    for (int i = 0; i < kColumnCount; ++i)
        if (_columnVisible[kColumns[i].key]) {
            visible.push_back(i);
            tableWidth += _columnWidths.at(kColumns[i].key) * ImGui::GetStyle().FontScaleDpi +
                          2 * ImGui::GetStyle().CellPadding.x;
        }
    std::map<std::string, std::array<std::string, kColumnCount>> cells;
    for (const auto &name : targets) {
        auto &row = cells[name];
        row[kName] = listLabel(name);
        const auto details = gameDetails(_config.get(name, "engine"), _config.get(name, "gameid"));
        for (int i = kDeveloper; i <= kEsrb; ++i)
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
        std::sort(targets.begin(), targets.end(), [&](const std::string &a, const std::string &b) {
            if (_favouritesFirst && isFavourite(_config, a) != isFavourite(_config, b))
                return isFavourite(_config, a);
            const auto &av = cells.at(a)[_sortColumn];
            const auto &bv = cells.at(b)[_sortColumn];
            if (av.empty() != bv.empty())
                return !av.empty(); // unknown values stay last in either direction
            int cmp = 0;
            if (_sortColumn == kLastPlayed || _sortColumn == kPlayTime || _sortColumn == kDateAdded) {
                const char *key = _sortColumn == kLastPlayed ? "last_played"
                                  : _sortColumn == kPlayTime ? "play_seconds"
                                                             : "date_added";
                const auto x = statValue(_config, a, key);
                const auto y = statValue(_config, b, key);
                cmp = (x > y) - (x < y);
            } else if (_sortColumn == kInstallSize && !av.empty()) {
                const auto x = _installSizes.at(a);
                const auto y = _installSizes.at(b);
                cmp = (x > y) - (x < y);
            } else if (_sortColumn == kReleaseYear) {
                const auto x = std::strtol(av.c_str(), nullptr, 10);
                const auto y = std::strtol(bv.c_str(), nullptr, 10);
                cmp = (x > y) - (x < y);
            } else {
                cmp = SDL_strcasecmp(av.c_str(), bv.c_str());
            }
            if (!cmp)
                return a < b;
            return _sortAscending ? cmp < 0 : cmp > 0;
        });
    };
    const bool canLaunch = !_importRunning && !_maintenanceRunning && !_moveRunning && !_portableMigrationRunning &&
                           !_pickState->pending && !_importPlan;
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
                            launch = launchTarget(name);
                    }
                    rowFocused = rowFocused || ImGui::IsItemFocused();
                    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
                        _selected = name;
                    drawGameContext(name);
                    const auto after = ImGui::GetCursorScreenPos();
                    ImGui::SetCursorScreenPos(pos);
                    drawLibraryIcon(name, label, size, available);
                    ImGui::SetCursorScreenPos(after);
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
                                launch = launchTarget(name);
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip("%s", label.c_str());
                        rowFocused = rowFocused || ImGui::IsItemFocused();
                        if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
                            _selected = name;
                        drawGameContext(name);
                        const auto after = ImGui::GetCursorScreenPos();
                        ImGui::SetCursorScreenPos(
                            ImVec2(pos.x + std::max(0.0f, (cellWidth - iconSize) / 2), pos.y + 4 * scale));
                        drawLibraryIcon(name, label, iconSize, available);
                        auto *draw = ImGui::GetWindowDrawList();
                        const ImVec2 textPos(pos.x + 3 * scale, pos.y + iconSize + 8 * scale);
                        const ImVec4 clip(pos.x, pos.y, pos.x + cellWidth, pos.y + 94 * scale);
                        draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), textPos,
                                      ImGui::GetColorU32(available ? ImGuiCol_Text : ImGuiCol_TextDisabled),
                                      label.c_str(), nullptr, std::max(1.0f, cellWidth - 6 * scale), &clip);
                        ImGui::SetCursorScreenPos(after);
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
        if (_widthsDirty && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            for (const auto &[key, width] : _columnWidths)
                _config.set(Config::kGlobalSection, "column_width_" + key, std::to_string(width));
            if (Error err = _config.save())
                _status = err.message;
            else
                _widthsDirty = false;
        }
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
                _config.save();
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
            drawLibraryIcon(name, label, iconSize, available);
            ImGui::SetCursorScreenPos(ImVec2(iconPos.x + iconSize + ImGui::GetStyle().ItemInnerSpacing.x, iconPos.y));
            if (ImGui::Selectable((label + "##game").c_str(), _selected == name,
                                  ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick)) {
                _selected = name;
                if (available && canLaunch && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                    launch = launchTarget(name);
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
        launch = launchTarget(_selected);
    // Delete only opens Remove's confirmation.
    if (listKeys && canLaunch && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
        _removeTarget = _selected;
    ImGui::EndChild();

    // Reserve a narrow drag handle only in the side-by-side layout.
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
    const float actionHeight = layout::actionHeight(sidebarHeight, actionRow, viewing ? 15.0f : 13.0f);
    ImGui::BeginChild("game_actions", ImVec2(0, actionHeight), ImGuiChildFlags_None);
    const ImVec2 bsize(-1, 0);
    const bool haveSelection = _config.hasSection(_selected) && _selected != Config::kGlobalSection;

    const bool busy = _importRunning || _maintenanceRunning || _moveRunning || _portableMigrationRunning ||
                      _pickState->pending || _importPlan.has_value();
    const bool locating = haveSelection && !gameAvailable(_selected);
    if (haveSelection)
        ImGui::TextWrapped("%s", listLabel(_selected).c_str());
    else
        ImGui::TextDisabled("Select a game to see available actions.");
    ImGui::BeginDisabled(!haveSelection || busy);
    if (ImGui::Button(locating ? "Locate Game..." : viewing ? "View" : "Start", bsize)) {
        if (locating) {
            _pickedGameTarget = _selected;
            pickMaintenance(Pick::kLocateGame);
        } else {
            launch = launchTarget(_selected);
        }
    }
    ImGui::EndDisabled();
    if (!viewing && haveSelection) {
        auto target = targetFromConfig(_selected);
        const auto *meta = findEngine(target.engineId);
        const bool supported = meta && meta->gameplayCapabilities(target.gameId).resume;
        const bool eligible = supported && !busy && gameAvailable(_selected) && maintenance::safeTarget(target.target);
        if (eligible) {
            target.savePath = _libraryDir.parent_path() / "games" / target.target;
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
                                    : !ready || _resumeSaves.empty() ? "No compatible local saved games found."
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
        _pickState->pending = true;
        _pickFor = Pick::kAddGame;
        SDL_ShowOpenFolderDialog(pickFolderCallback, new std::shared_ptr<PickState>(_pickState), _sys.window(), nullptr,
                                 false);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Play a game from the folder it's in");
    if (ImGui::Button("Import Game...", bsize)) {
        _pickState->pending = true;
        _pickFor = Pick::kImportSource;
        SDL_ShowOpenFolderDialog(pickFolderCallback, new std::shared_ptr<PickState>(_pickState), _sys.window(), nullptr,
                                 false);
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
    ImGui::BeginDisabled(addonBusy || addons.patch != AddonStatus::kAvailable);
    if (ImGui::Button("Apply Patch...", bsize))
        pickPatch(Pick::kPatchForGame);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip(
            "%s", !haveSelection                              ? "Select a game first"
                  : addons.patch == AddonStatus::kInstalled   ? "Latest supported official patch already installed"
                  : addons.patch == AddonStatus::kUnsupported ? "No patch support for this game"
                                                              : "Update this game with its official patch installer");
    ImGui::EndDisabled();
    ImGui::BeginDisabled(addonBusy || addons.expansion != AddonStatus::kAvailable);
    if (ImGui::Button("Add Expansion...", bsize))
        pickExpansion(Pick::kExpansionForGame);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", !haveSelection                                ? "Select a game first"
                                : addons.expansion == AddonStatus::kInstalled ? "Expansion already installed"
                                : addons.expansion == AddonStatus::kUnsupported
                                    ? "No expansion support for this game"
                                    : "Add an expansion from its CD or installed folder");
    ImGui::EndDisabled();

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
    drawGameDetails(_config, _selected, gameAvailable(_selected),
                    detailsAddons == _addons.end() ? GameAddons{} : detailsAddons->second,
                    detailsTitle == _columnTitles.end() ? GameTitleInfo{} : detailsTitle->second);
    ImGui::EndChild();
    ImGui::EndChild();

    // Status bar
    ImGui::Separator();
    ImGui::TextUnformatted(_status.empty() ? "Ready." : _status.c_str());

    finishResumeScan();
    drawResumePicker(launch, busy);
    drawImport();
    drawSettingsWindow();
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
        ImGui::OpenPopup("Reluva updates");
        if (ImGui::BeginPopupModal("Reluva updates", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("%s", _updateMessage.c_str());
            if (ImGui::Button("View releases"))
                SDL_OpenURL("https://github.com/Eldricos/Reluva3D/releases");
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
    const std::unique_ptr<std::shared_ptr<PickState>> owner(static_cast<std::shared_ptr<PickState> *>(userdata));
    const auto &state = *owner;
    try {
        std::lock_guard lock(state->mutex);
        if (!files)
            state->error = std::string("Folder dialog failed: ") + SDL_GetError();
        else if (files[0])
            state->folder = files[0];
    } catch (...) {
        // Never allow an exception to cross SDL's callback boundary.
    }
    state->pending = false;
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

    if (_pickFor == Pick::kLocateGame || _pickFor == Pick::kScanGames || _pickFor == Pick::kBackupGame ||
        _pickFor == Pick::kRestoreGame || _pickFor == Pick::kExportLibrary || _pickFor == Pick::kImportLibrary ||
        _pickFor == Pick::kAddLibraryFolder) {
        handleMaintenancePick(*folder);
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

std::string Launcher::duplicateTarget(const DetectedGame &game, const std::string &path) const {
    for (const auto &name : _config.targets())
        if (_config.get(name, "engine") == game.engineId && _config.get(name, "gameid") == game.gameId &&
            maintenance::sameFolder(_config.get(name, "path"), path))
            return name;
    return {};
}

void Launcher::pickMaintenance(Pick purpose) {
    if (_pickState->pending || _importRunning || _maintenanceRunning || _moveRunning || _importPlan)
        return;
    _pickFor = purpose;
    if (purpose == Pick::kBackupGame || purpose == Pick::kRestoreGame)
        _pickedGameTarget = _moreTarget;
    _pickState->pending = true;
    SDL_ShowOpenFolderDialog(pickFolderCallback, new std::shared_ptr<PickState>(_pickState), _sys.window(), nullptr,
                             false);
}

void Launcher::openGameFolder(bool saves) {
    if (!_config.hasSection(_moreTarget) || !maintenance::safeTarget(_moreTarget))
        return;
    std::filesystem::path path = _config.get(_moreTarget, "path");
    if (saves) {
        if (_libraryDir.empty())
            return;
        path = _libraryDir.parent_path() / "games" / _moreTarget;
        std::error_code ec;
        std::filesystem::create_directories(path, ec);
        if (ec) {
            _maintenanceMessage = "Cannot create save folder: " + ec.message();
            _maintenanceResultOpen = true;
            return;
        }
    }
    if (Error err = maintenance::openFolder(path)) {
        _maintenanceMessage = err.message;
        _maintenanceResultOpen = true;
    }
}

void Launcher::startLibraryScan(const std::filesystem::path &root) {
    if (_maintenanceThread.joinable())
        return;
    _scanResults.clear();
    _scanSelected.clear();
    _maintenanceResult.clear();
    _maintenanceIsScan = true;
    _maintenanceCancel = false;
    _maintenanceDone = false;
    _maintenanceRunning = true;
    // Detection is run once per directory, off the UI thread. Directory
    // symlinks are not followed, avoiding cycles and unrelated drives.
    try {
        _maintenanceThread = std::thread([this, root] {
            try {
                auto check = [&](const std::filesystem::path &dir) {
                    for (const auto &game : detectGames(dir)) {
                        if (_maintenanceCancel)
                            break;
                        _scanResults.emplace_back(game, dir.string());
                    }
                };
                std::error_code ec;
                check(root);
                std::filesystem::recursive_directory_iterator it(
                    root, std::filesystem::directory_options::skip_permission_denied, ec);
                std::filesystem::recursive_directory_iterator end;
                for (; !ec && it != end && !_maintenanceCancel; it.increment(ec)) {
                    const auto st = it->symlink_status(ec);
                    if (ec)
                        break;
                    if (std::filesystem::is_directory(st))
                        check(it->path());
                }
                if (ec)
                    _maintenanceResult = "Scan ended early: " + ec.message();
            } catch (const std::exception &e) {
                _maintenanceResult = std::string("Scan failed: ") + e.what();
            } catch (...) {
                _maintenanceResult = "Scan failed unexpectedly.";
            }
            _maintenanceDone = true;
        });
    } catch (const std::exception &e) {
        _maintenanceResult = e.what();
        _maintenanceDone = true;
    }
}

void Launcher::startVerification() {
    if (_maintenanceThread.joinable() || !_config.hasSection(_moreTarget))
        return;
    const auto engine = _config.get(_moreTarget, "engine");
    const auto game = _config.get(_moreTarget, "gameid");
    const auto path = _config.get(_moreTarget, "path");
    _maintenanceResult.clear();
    _maintenanceIsScan = false;
    _maintenanceCancel = false;
    _maintenanceDone = false;
    _maintenanceRunning = true;
    try {
        _maintenanceThread = std::thread([this, engine, game, path] {
            try {
                const auto *meta = findEngine(engine);
                if (!meta)
                    _maintenanceResult = "This engine is not available in this build.";
                else if (Error err = meta->verifyGameFiles(game, path))
                    _maintenanceResult = err.message;
                else
                    _maintenanceResult = "Every file the engine checks is there and reads back whole. "
                                         "Files left on the game's CDs aren't checked.";
            } catch (const std::exception &e) {
                _maintenanceResult = std::string("Verification failed: ") + e.what();
            } catch (...) {
                _maintenanceResult = "Verification failed unexpectedly.";
            }
            _maintenanceDone = true;
        });
    } catch (const std::exception &e) {
        _maintenanceResult = e.what();
        _maintenanceDone = true;
    }
}

void Launcher::updateMaintenance() {
    if (!_maintenanceDone)
        return;
    if (_maintenanceThread.joinable())
        _maintenanceThread.join();
    _maintenanceRunning = false;
    _maintenanceDone = false;
    if (_maintenanceIsScan) {
        std::erase_if(_scanResults,
                      [&](const auto &entry) { return !duplicateTarget(entry.first, entry.second).empty(); });
        _scanSelected.assign(_scanResults.size(), true);
        _scanOpen = true;
        if (_maintenanceCancel)
            _maintenanceResult = "Scan cancelled; results found so far are shown.";
    } else {
        _maintenanceMessage = _maintenanceResult;
        _maintenanceResultOpen = true;
    }
    _nextAvailabilityCheck = {};
}

void Launcher::handleMaintenancePick(const std::string &path) {
    stopResumeScan();
    _resumeContext.reset();
    if (_pickFor == Pick::kAddLibraryFolder) {
        std::error_code ec;
        auto folder = std::filesystem::weakly_canonical(path, ec);
        if (ec || !std::filesystem::is_directory(folder, ec)) {
            _status = "Choose an existing library directory.";
            return;
        }
        for (const auto &existing : _libraryFolders)
            if (maintenance::sameFolder(existing, folder)) {
                _status = "Library folder already registered.";
                return;
            }
        const auto previous = _libraryFolders;
        _libraryFolders.push_back(folder.string());
        saveLibraryFolders(previous, _defaultLibrary);
        return;
    }
    if (_pickFor == Pick::kScanGames) {
        startLibraryScan(path);
        return;
    }
    if (_pickFor == Pick::kLocateGame) {
        const auto target = _pickedGameTarget;
        if (!_config.hasSection(target))
            return;
        const auto engine = _config.get(target, "engine");
        const auto id = _config.get(target, "gameid");
        for (const auto &game : detectGames(path)) {
            if (game.engineId != engine || game.gameId != id)
                continue;
            const auto existing = duplicateTarget(game, path);
            if (!existing.empty() && existing != target) {
                _duplicateTarget = existing;
                return;
            }
            // All of it: setInstallPath can add a portable_path the game didn't have.
            const auto before = _config;
            if (!maintenance::sameFolder(_config.get(target, "path"), path))
                _config.unset(target, "import_owned");
            desktop::setInstallPath(_config, target, path, _libraryDir.parent_path());
            _config.set(target, "description", game.description);
            _config.set(target, "language", game.language);
            _config.set(target, "platform", game.platform);
            if (Error err = _config.save()) {
                _config = before;
                _maintenanceMessage = err.message;
            } else {
                _selected = target;
                _listOptions.erase(target);
                _optionsFor.clear();
                _installSizes.erase(target);
                _nextSizeScan = {};
                _nextAvailabilityCheck = {};
                cacheGameIcon(target, path);
                _status = "Game location updated; settings and play history retained.";
                return;
            }
            _maintenanceResultOpen = true;
            return;
        }
        _maintenanceMessage = "That folder does not contain the selected game.";
        _maintenanceResultOpen = true;
        return;
    }
    if (_pickFor == Pick::kRestoreGame) {
        _restoreTarget = _pickedGameTarget;
        _restoreSource = path;
        return;
    }
    Error err = Error::success();
    if (_pickFor == Pick::kBackupGame) {
        if (_libraryDir.empty())
            err = Error::fail("Save directory is not configured");
        else
            err = maintenance::backupGame(_config, _pickedGameTarget, _libraryDir.parent_path() / "games", path);
        _maintenanceMessage = "Backup created in a new folder inside the selected directory.";
    } else if (_pickFor == Pick::kExportLibrary) {
        err = maintenance::exportLibrary(_config, path);
        _maintenanceMessage = "Library exported to a new folder inside the selected directory.";
    } else if (_pickFor == Pick::kImportLibrary) {
        size_t added = 0;
        size_t skipped = 0;
        err = maintenance::importLibrary(_config, path, added, skipped);
        _maintenanceMessage = std::to_string(added) + " entries imported; " + std::to_string(skipped) +
                              " duplicates or invalid entries skipped. "
                              "Use Locate Game for any paths that are no longer valid.";
        _nextAvailabilityCheck = {};
        _nextSizeScan = {};
    }
    if (err)
        _maintenanceMessage = err.message;
    _maintenanceResultOpen = true;
}

void Launcher::drawMaintenance() {
    const bool busy =
        _pickState->pending || _importRunning || _maintenanceRunning || _moveRunning || _importPlan.has_value();
    if (_moreOpen && !_config.hasSection(_moreTarget))
        _moreOpen = false;
    if (_moreOpen) {
        ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(420, ImGui::GetMainViewport()->WorkSize.x),
                                        layout::dialogExtent(330, ImGui::GetMainViewport()->WorkSize.y)),
                                 ImGuiCond_FirstUseEver);
        if (ImGui::Begin("More", &_moreOpen)) {
            ImGui::TextWrapped("%s", _config.get(_moreTarget, "description", _moreTarget).c_str());
            ImGui::BeginDisabled(busy);
            ImGui::SeparatorText("Game files");
            std::error_code ec;
            ImGui::BeginDisabled(!std::filesystem::is_directory(_config.get(_moreTarget, "path"), ec));
            if (ImGui::Button("Open Game Folder", ImVec2(-1, 0)))
                openGameFolder(false);
            if (ImGui::Button("Move Game...", ImVec2(-1, 0))) {
                _moveTarget = _moreTarget;
                _moveLibrary.clear();
                _moveOpen = true;
            }
            ImGui::EndDisabled();
            if (ImGui::Button("Open Save Folder", ImVec2(-1, 0)))
                openGameFolder(true);
            if (ImGui::Button("Verify Game Files", ImVec2(-1, 0)))
                startVerification();
            // Each shortcut made is recorded with the game, so removing the
            // game can offer to delete it.
            const auto makeShortcut = [&](const char *key, bool menu) {
                std::filesystem::path written;
                // One recorded at a time, so Remove can always find it.
                const std::filesystem::path recorded = _config.get(_moreTarget, key);
                std::error_code exists;
                if (!recorded.empty() && std::filesystem::exists(std::filesystem::symlink_status(recorded, exists))) {
                    _maintenanceMessage = "Reluva already made one: " + recorded.string() + ".";
                    _maintenanceResultOpen = true;
                    return;
                }
                const auto description = _config.get(_moreTarget, "description", _moreTarget);
                const bool viewer = _purpose == LauncherPurpose::kView;
                std::error_code ec;
                auto icon = std::filesystem::absolute(iconCachePath(_moreTarget), ec);
                if (ec || !std::filesystem::is_regular_file(icon, ec))
                    icon.clear();
                Error err = menu ? desktop::createMenuEntry(_moreTarget, description, viewer, icon, &written)
                                 : desktop::createShortcut(_moreTarget, description, viewer, icon, &written);
                if (!err) {
                    const auto before = _config;
                    _config.set(_moreTarget, key, written.string());
                    err = _config.save();
                    if (err) {
                        // Unrecorded, it could never be removed with the game.
                        _config = before;
                        desktop::removeShortcut(written, desktop::shortcutFolders());
                    }
                }
                _maintenanceMessage = err ? err.message : "Created " + written.string() + ".";
                _maintenanceResultOpen = true;
            };
            if (ImGui::Button("Create Desktop Shortcut", ImVec2(-1, 0)))
                makeShortcut("desktop_shortcut", false);
#ifdef _WIN32
            const char *menuLabel = "Add to Start Menu";
#else
            const char *menuLabel = "Add to Applications Menu";
#endif
            if (ImGui::Button(menuLabel, ImVec2(-1, 0)))
                makeShortcut("menu_entry", true);
            if (_purpose == LauncherPurpose::kPlay && ImGui::Button("Screenshots...", ImVec2(-1, 0))) {
                _screenshotsTarget = _moreTarget;
                _screenshotSelected.clear();
                _screenshotDelete = false;
                _screenshotsOpen = true;
            }
            if (ImGui::Button("Reset Settings...", ImVec2(-1, 0)))
                _resetTarget = _moreTarget;
            if (ImGui::Button("Save Diagnostic Report", ImVec2(-1, 0)))
                saveDiagnosticReport(_moreTarget);
            if (_purpose == LauncherPurpose::kPlay && ImGui::Button("View Logs...", ImVec2(-1, 0))) {
                _logsTarget = _moreTarget;
                _logChosen.clear();
                _logLoaded.clear();
                _logsOpen = true;
            }
            ImGui::SeparatorText("Backup and restore");
            if (ImGui::Button("Backup Game...", ImVec2(-1, 0)))
                pickMaintenance(Pick::kBackupGame);
            if (ImGui::Button("Restore Backup...", ImVec2(-1, 0)))
                pickMaintenance(Pick::kRestoreGame);
            ImGui::TextWrapped("Backups include Reluva-managed saves and per-game settings, not original game files.");
            ImGui::EndDisabled();
        }
        ImGui::End();
    }
    if (_maintenanceRunning) {
        ImGui::OpenPopup("Maintenance in progress");
        if (ImGui::BeginPopupModal("Maintenance in progress", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted(_maintenanceIsScan ? "Scanning folders for games..." : "Verifying game files...");
            if (_maintenanceIsScan) {
                ImGui::BeginDisabled(_maintenanceCancel);
                if (ImGui::Button("Cancel"))
                    _maintenanceCancel = true;
                ImGui::EndDisabled();
            }
            ImGui::EndPopup();
        }
    } else if (ImGui::IsPopupOpen("Maintenance in progress") && ImGui::BeginPopupModal("Maintenance in progress")) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (_scanOpen) {
        ImGui::OpenPopup("Scan results");
        ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(660, ImGui::GetMainViewport()->WorkSize.x),
                                        layout::dialogExtent(440, ImGui::GetMainViewport()->WorkSize.y)),
                                 ImGuiCond_FirstUseEver);
        if (ImGui::BeginPopupModal("Scan results", nullptr)) {
            ImGui::Text("%zu new game installations found", _scanResults.size());
            if (!_maintenanceResult.empty())
                ImGui::TextWrapped("%s", _maintenanceResult.c_str());
            if (ImGui::Button("Select all"))
                _scanSelected.assign(_scanResults.size(), true);
            ImGui::SameLine();
            if (ImGui::Button("Select none"))
                _scanSelected.assign(_scanResults.size(), false);
            ImGui::BeginChild("scan_results", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()), ImGuiChildFlags_Borders);
            for (size_t i = 0; i < _scanResults.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                bool selected = _scanSelected[i];
                if (ImGui::Checkbox(_scanResults[i].first.description.c_str(), &selected))
                    _scanSelected[i] = selected;
                ImGui::TextDisabled("%s", _scanResults[i].second.c_str());
                ImGui::PopID();
            }
            ImGui::EndChild();
            ImGui::BeginDisabled(std::none_of(_scanSelected.begin(), _scanSelected.end(), [](bool v) { return v; }));
            if (ImGui::Button("Add selected")) {
                for (size_t i = 0; i < _scanResults.size(); ++i)
                    if (_scanSelected[i] && duplicateTarget(_scanResults[i].first, _scanResults[i].second).empty())
                        addGame(_scanResults[i].first, _scanResults[i].second);
                _scanOpen = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Close")) {
                _scanOpen = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
    if (!_duplicateTarget.empty()) {
        ImGui::OpenPopup("Game already added");
        if (ImGui::BeginPopupModal("Game already added", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("This game installation is already in your library.");
            ImGui::TextUnformatted(_config.get(_duplicateTarget, "description", _duplicateTarget).c_str());
            if (ImGui::Button("Select existing game")) {
                _selected = _duplicateTarget;
                _duplicateTarget.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Close")) {
                _duplicateTarget.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
    if (!_restoreSource.empty()) {
        ImGui::OpenPopup("Restore game backup?");
        if (ImGui::BeginPopupModal("Restore game backup?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("Restore saved data and game-specific settings for %s? "
                               "The existing save directory will be retained beside the restored one.",
                               _config.get(_restoreTarget, "description", _restoreTarget).c_str());
            if (ImGui::Button("Restore")) {
                stopResumeScan();
                _resumeContext.reset();
                const Error err = maintenance::restoreGame(_config, _restoreTarget,
                                                           _libraryDir.empty() ? std::filesystem::path{}
                                                                               : _libraryDir.parent_path() / "games",
                                                           _restoreSource);
                _maintenanceMessage = err ? err.message : "Backup restored. Previous saves retained if present.";
                _maintenanceResultOpen = true;
                _optionsFor.clear();
                _listOptions.erase(_restoreTarget);
                _restoreSource.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) {
                _restoreSource.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
    if (_maintenanceResultOpen) {
        ImGui::OpenPopup("Maintenance result");
        // Auto-resizing alone wraps the text at its narrowest; a fixed width,
        // and a list of problems scrolled once it's longer than the screen allows.
        const float scale = ImGui::GetStyle().FontScaleDpi;
        const auto work = ImGui::GetMainViewport()->WorkSize;
        const float width = layout::dialogExtent(560 * scale, work.x);
        ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0), ImVec2(width, layout::dialogExtent(work.y, work.y)));
        if (ImGui::BeginPopupModal("Maintenance result", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            const float wrap = width - 2 * ImGui::GetStyle().WindowPadding.x;
            const float textHeight = ImGui::CalcTextSize(_maintenanceMessage.c_str(), nullptr, false, wrap).y;
            const float most = work.y * .6f;
            ImGui::BeginChild("##message", ImVec2(0, std::min(textHeight + ImGui::GetStyle().ItemSpacing.y, most)));
            ImGui::TextWrapped("%s", _maintenanceMessage.c_str());
            ImGui::EndChild();
            if (ImGui::Button("OK")) {
                _maintenanceResultOpen = false;
                _maintenanceFolder.clear();
                ImGui::CloseCurrentPopup();
            }
            if (!_maintenanceFolder.empty()) {
                ImGui::SameLine();
                if (ImGui::Button("Open Folder"))
                    if (Error err = maintenance::openFolder(_maintenanceFolder))
                        _status = err.message;
            }
            ImGui::EndPopup();
        }
    }
}

void Launcher::addGame(const DetectedGame &game, const std::string &path) {
    if (const auto existing = duplicateTarget(game, path); !existing.empty()) {
        _duplicateTarget = existing;
        return;
    }
    const auto before = _config;
    const auto removed = Config::engineSection("removed-targets");
    std::string name;
    for (const auto &[candidate, record] : _config.values(removed)) {
        const auto parts = decodeCollections(record);
        if (maintenance::safeTarget(candidate) && !maintenance::targetTaken(_config, candidate, false) &&
            parts.size() == 3 && parts[0] == game.engineId && parts[1] == game.gameId &&
            maintenance::sameFolder(parts[2], path)) {
            name = candidate;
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
    maintenance::restorePlayHistory(_config, name);
    if (Error err = _config.save()) {
        _config = before;
        _status = err.message;
        return;
    }
    _status = "Added " + game.description;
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
    auto candidates = gameIconCandidates(engine, game);
    if (const auto *meta = findEngine(engine)) {
        auto preferred = meta->iconCandidates(game);
        candidates.insert(candidates.begin(), preferred.begin(), preferred.end());
    }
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
    _columnTitles.clear();
    _columnLanguages.clear();
    for (const auto &name : _config.targets()) {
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
        if (found && meta) {
            _addons[name] = meta->addons(_config.get(name, "gameid"), path);
            _columnTitles[name] = meta->titleInfo(_config.get(name, "gameid"), path);
        }
        if (found) {
            auto it = _gameIcons.find(name);
            if (it != _gameIcons.end() && !it->second)
                _gameIcons.erase(it);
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
                _options =
                    meta->options(_config.get(_gameSettingsTarget, "gameid"), _config.get(_gameSettingsTarget, "path"));
    }
    const bool haveGame = _config.hasSection(_gameSettingsTarget) && _gameSettingsTarget != Config::kGlobalSection &&
                          !Config::isEngineSection(_gameSettingsTarget);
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
                        saveSetting(_gameSettingsTarget, o.key, v);
                        _listOptions.erase(_gameSettingsTarget);
                    }
                ImGui::EndCombo();
            }
            continue;
        }
        bool on = _config.get(_gameSettingsTarget, o.key, o.defaultOn ? "1" : "0") != "0";
        if (ImGui::Checkbox(o.label.c_str(), &on)) {
            saveSetting(_gameSettingsTarget, o.key, on ? "1" : "0");
            _listOptions.erase(_gameSettingsTarget);
        }
        if (!o.tooltip.empty() && ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", o.tooltip.c_str());
    }
}

void Launcher::drawControllerProfiles() {
    if (!_controllerProfilesOpen) {
        _sys.stopForceTest();
        _profilePreview = {};
        return;
    }
    ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(520, ImGui::GetMainViewport()->WorkSize.x),
                                    layout::dialogExtent(630, ImGui::GetMainViewport()->WorkSize.y)),
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Controller profiles", &_controllerProfilesOpen)) {
        auto names = decodeCollections(_config.get(Config::kGlobalSection, "controller_profiles"));
        ImGui::InputText("New profile", _newProfileName, sizeof(_newProfileName));
        if (ImGui::Button("Create profile")) {
            const std::string name = _newProfileName;
            const bool valid =
                !name.empty() && name != "default" &&
                name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-") ==
                    std::string::npos;
            if (!valid || std::find(names.begin(), names.end(), name) != names.end())
                _status = "Choose a unique profile name using letters, numbers, spaces, hyphens or underscores.";
            else {
                names.push_back(name);
                _editingProfile = name;
                _config.set(Config::kGlobalSection, "controller_profiles", encodeCollections(names));
                _config.set(Config::engineSection("controller-profile:" + name), "dead_zone", "0");
                if (Error err = _config.save())
                    _status = err.message;
                _newProfileName[0] = 0;
            }
        }
        if (ImGui::BeginCombo("Edit profile", _editingProfile.empty() ? "Select a profile" : _editingProfile.c_str())) {
            for (const auto &name : names)
                if (ImGui::Selectable(name.c_str(), _editingProfile == name))
                    _editingProfile = name;
            ImGui::EndCombo();
        }
        if (std::find(names.begin(), names.end(), _editingProfile) != names.end()) {
            const auto section = Config::engineSection("controller-profile:" + _editingProfile);
            auto p = settings::controllerProfile(_config.values(section));
            bool changed = false;
            auto percent = [&](const char *label, const char *key, float &value, int low, int high) {
                int v = static_cast<int>(value * 100 + .5f);
                if (ImGui::SliderInt(label, &v, low, high, "%d%%")) {
                    value = v / 100.0f;
                    _config.set(section, key, std::to_string(value));
                    changed = true;
                }
            };
            auto toggle = [&](const char *label, const char *key, bool &value) {
                if (ImGui::Checkbox(label, &value)) {
                    _config.set(section, key, value ? "1" : "0");
                    changed = true;
                }
            };
            ImGui::SeparatorText("Gamepad");
            percent("Stick dead zone", "dead_zone", p.deadZone, 0, 45);
            percent("Sensitivity", "sensitivity", p.sensitivity, 25, 200);
            percent("Stick response curve", "stick_curve", p.stickCurve, 25, 400);
            percent("Trigger dead zone", "trigger_dead_zone", p.triggerDeadZone, 0, 45);
            percent("Analogue smoothing band", "analogue_smoothing", p.analogueSmoothing, 0, 10);
            ImGui::TextWrapped(
                "Optional small-change smoothing for normalized axes. Zero disables it; raw bindings and clutch are unchanged.");
            percent("Vibration", "vibration", p.vibration, 0, 100);
            toggle("Invert left Y", "invert_left_y", p.invertLeftY);
            toggle("Invert right Y", "invert_right_y", p.invertRightY);
            ImGui::SeparatorText("Racing wheel");
            percent("Steering dead zone", "wheel_dead_zone", p.wheelDeadZone, 0, 45);
            percent("Steering sensitivity", "wheel_sensitivity", p.wheelSensitivity, 25, 200);
            percent("Pedal dead zone", "pedal_dead_zone", p.pedalDeadZone, 0, 45);
            percent("Force feedback", "wheel_force", p.wheelForce, 0, 100);
            if (ImGui::TreeNode("Individual force effects")) {
                percent("Constant force", "wheel_constant_gain", p.wheelConstantGain, 0, 100);
                percent("Spring", "wheel_spring_gain", p.wheelSpringGain, 0, 100);
                percent("Damper", "wheel_damper_gain", p.wheelDamperGain, 0, 100);
                percent("Periodic vibration", "wheel_vibration_gain", p.wheelVibrationGain, 0, 100);
                toggle("Reverse constant force direction", "invert_force_feedback", p.invertForceFeedback);
                ImGui::TextDisabled("Individual gains multiply the overall wheel strength.");
                ImGui::TreePop();
            }
            percent("Automatic centring strength", "wheel_auto_centre", p.wheelAutoCentre, 0, 100);
            ImGui::TextWrapped(
                "Physical rotation range is configured in the wheel driver. The calibration wizard maps its measured endpoints to full steering.");
            percent("Steering response curve", "steering_curve", p.steeringCurve, 25, 400);
            percent("Pedal response curve", "pedal_curve", p.pedalCurve, 25, 400);
            toggle("Combined pedals", "combined_pedals", p.combinedPedals);
            toggle("Invert steering", "invert_steering", p.invertSteering);
            auto axis = [&](const char *label, const char *key, int value, std::initializer_list<int> excluded,
                            bool automatic, const char *calibrated) {
                const std::string current = value < 0 ? "Automatic" : std::to_string(value);
                if (ImGui::BeginCombo(label, current.c_str())) {
                    for (int i = automatic ? -1 : 0; i <= 31; ++i) {
                        if (i >= 0 && std::find(excluded.begin(), excluded.end(), i) != excluded.end())
                            continue;
                        const std::string text = i < 0 ? "Automatic" : std::to_string(i);
                        if (ImGui::Selectable(text.c_str(), value == i)) {
                            _config.set(section, key, std::to_string(i));
                            if (i != value) {
                                if (calibrated)
                                    _config.set(section, calibrated, "0");
                                else {
                                    _config.set(section, "steering_left", "-1");
                                    _config.set(section, "steering_centre", "0");
                                    _config.set(section, "steering_right", "1");
                                }
                            }
                            changed = true;
                        }
                    }
                    ImGui::EndCombo();
                }
            };
            axis("Steering axis", "steering_axis", p.steeringAxis, {p.acceleratorAxis, p.brakeAxis, p.clutchAxis},
                 false, nullptr);
            axis("Accelerator axis", "accelerator_axis", p.acceleratorAxis,
                 {p.steeringAxis, p.clutchAxis, p.combinedPedals ? -1 : p.brakeAxis}, true, "accelerator_calibrated");
            axis("Brake axis", "brake_axis", p.brakeAxis,
                 {p.steeringAxis, p.clutchAxis, p.combinedPedals ? -1 : p.acceleratorAxis}, true, "brake_calibrated");
            axis("Clutch axis", "clutch_axis", p.clutchAxis, {p.steeringAxis, p.acceleratorAxis, p.brakeAxis}, true,
                 "clutch_calibrated");
            ImGui::SeparatorText("Live hardware input");
            const auto devices = SdlSystem::controllerDevices(true);
            std::string monitorLabel = "Select device";
            for (const auto &[id, label] : devices)
                if (id == _monitorDevice)
                    monitorLabel = label;
            if (ImGui::BeginCombo("Monitor device", monitorLabel.c_str())) {
                for (const auto &[id, label] : devices)
                    if (ImGui::Selectable((label + "##" + id).c_str(), id == _monitorDevice))
                        _monitorDevice = id;
                ImGui::EndCombo();
            }
            std::vector<float> raw;
            uint32_t buttons = 0;
            const bool connected =
                !_monitorDevice.empty() && SdlSystem::inspectController(_monitorDevice, raw, buttons);
            if (connected) {
                for (size_t i = 0; i < raw.size(); ++i) {
                    char label[64];
                    std::snprintf(label, sizeof(label), "Axis %zu: %.3f", i, double(raw[i]));
                    ImGui::ProgressBar((raw[i] + 1) / 2, ImVec2(-1, 0), label);
                }
                ImGui::Text("Pressed buttons: 0x%08x", unsigned(buttons));
            }
            const auto primaryDevices = SdlSystem::controllerDevices();
            const bool primary = std::any_of(primaryDevices.begin(), primaryDevices.end(),
                                             [&](const auto &device) { return device.first == _monitorDevice; });
            if (!connected || !primary)
                _profilePreview = {};
            if (!connected && !_monitorDevice.empty())
                ImGui::TextDisabled("Selected device disconnected; waiting for reconnection.");
            if (connected) {
                ImGui::SeparatorText("Calibrated gameplay preview");
                const auto current = settings::controllerProfile(_config.values(section));
                GamepadState preview;
                bool available = false;
                bool calibrated[3] = {};
                if (primary) {
                    available = SdlSystem::previewController(_monitorDevice, current, preview, _profilePreview);
                    if (available && preview.wheel)
                        ImGui::TextDisabled(
                            "Release pedals initially for automatic discovery; explicit calibration is more reliable.");
                } else {
                    const auto pedals =
                        settings::pedalProfile(_config.values(Config::engineSection("pedal-device:" + _monitorDevice)));
                    preview.pedals.connected = true;
                    preview.pedals.axisCount = static_cast<int>(std::min(raw.size(), size_t(32)));
                    for (int i = 0; i < preview.pedals.axisCount; ++i)
                        preview.pedals.axes[i] = raw[i];
                    preview.pedals.buttons = buttons;
                    for (int i = 0; i < 3; ++i)
                        calibrated[i] = pedals.axis[i] >= 0 && pedals.axis[i] < preview.pedals.axisCount;
                    available = calibrated[0] || calibrated[1] || calibrated[2];
                    settings::calibrateAuxiliaryPedals(preview, pedals, current);
                }
                auto meter = [](const char *name, float value, bool bipolar) {
                    char label[96];
                    std::snprintf(label, sizeof(label), "%s: %.3f", name, double(value));
                    ImGui::ProgressBar(std::clamp(bipolar ? (value + 1) / 2 : value, 0.0f, 1.0f), ImVec2(-1, 0), label);
                };
                if (available && primary) {
                    meter(preview.wheel ? "Steering" : "Left X", preview.axes[0], true);
                    meter("Left Y", preview.axes[1], true);
                    meter("Right X", preview.axes[2], true);
                    meter("Right Y", preview.axes[3], true);
                    meter(preview.wheel ? "Brake" : "Left trigger", preview.axes[4], false);
                    meter(preview.wheel ? "Accelerator" : "Right trigger", preview.axes[5], false);
                    if (preview.wheel)
                        meter("Clutch", preview.clutch, false);
                    ImGui::Text("Standardized buttons: 0x%08x", unsigned(preview.buttons));
                    if (ImGui::TreeNode("Before response curves and dead zones")) {
                        const auto &before = _profilePreview.uncalibrated;
                        for (int i = 0; i < 6; ++i)
                            ImGui::Text("Axis %d: %.3f -> %.3f", i, double(before.axes[i]), double(preview.axes[i]));
                        ImGui::Text("Clutch: %.3f -> %.3f", double(before.clutch), double(preview.clutch));
                        ImGui::TreePop();
                    }
                } else if (available) {
                    if (calibrated[0])
                        meter("Accelerator", preview.axes[5], false);
                    if (calibrated[1])
                        meter("Brake", preview.axes[4], false);
                    if (calibrated[2])
                        meter("Clutch", preview.clutch, false);
                } else {
                    ImGui::TextDisabled(primary ? "Preview unavailable." : "No calibrated pedal axes available.");
                }
                ImGui::TextDisabled(
                    "Preview uses the edited profile; gameplay arming and assignments are not applied.");
            }
            if (connected && primary && ImGui::TreeNode("Force feedback capabilities")) {
                // Explicit query only: do not repeatedly open haptic handles
                // every frame while the input monitor is visible.
                if (ImGui::Button("Inspect force feedback")) {
                    const auto caps = SdlSystem::inspectForceCapabilities(_monitorDevice);
                    // The result is displayed below via the persistent snapshot.
                    _forceCapabilityDevice = _monitorDevice;
                    _forceCapabilities = caps;
                }
                if (_forceCapabilityDevice == _monitorDevice) {
                    const auto &caps = _forceCapabilities;
                    auto report = [](const char *name, bool supported) {
                        ImGui::Text("%s: %s", name, supported ? "Supported" : "Not reported");
                    };
                    report("Rumble", caps.rumble);
                    report("Haptic device", caps.haptic);
                    report("Constant force", caps.constant);
                    report("Spring", caps.spring);
                    report("Damper", caps.damper);
                    report("Sine", caps.sine);
                    report("Square", caps.square);
                    report("Automatic centring", caps.autoCentre);
                    report("Hardware gain", caps.gain);
                    ImGui::Text("Effect slots: %d", caps.effectSlots);
                    if (!caps.connected)
                        ImGui::TextDisabled("Device unavailable during inspection.");
                    if (!caps.inspectionError.empty())
                        ImGui::TextWrapped("Inspection error: %s", caps.inspectionError.c_str());
                    ImGui::TextWrapped(
                        "Diagnostic pulse: keep hands clear of moving wheel parts. Release controls before testing.");
                    ImGui::BeginDisabled(_sys.forceTestActive() || (!caps.sine && !caps.rumble));
                    if (ImGui::Button("Test vibration (250 ms, max 10%)")) {
                        _forceTestMessage =
                            _sys.startForceTest(_monitorDevice, settings::controllerProfile(_config.values(section)));
                        _forceTestMessageDevice = _monitorDevice;
                    }
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    if (ImGui::Button("Stop test"))
                        _sys.stopForceTest();
                    if (_forceTestMessageDevice == _monitorDevice && !_forceTestMessage.empty())
                        ImGui::TextWrapped("%s", _forceTestMessage.c_str());
                    const auto history = _sys.forceReport(_monitorDevice);
                    if (!history.testStatus.empty())
                        ImGui::TextWrapped("%s", history.testStatus.c_str());
                    ImGui::SeparatorText("Live force-feedback recovery");
                    const char *channels[] = {"Constant force",     "Spring", "Damper",
                                              "Periodic vibration", "Rumble", "Automatic centring"};
                    if (!history.liveHandle) {
                        ImGui::TextDisabled("No active force handle. Session warnings below are historical.");
                    } else {
                        ImGui::Text("Haptic handle: %s", history.hapticOpen      ? "Open"
                                                         : history.hapticPending ? "Recovery pending"
                                                                                 : "Not open");
                        if (history.hapticPending) {
                            if (history.retrySuspended)
                                ImGui::TextWrapped(
                                    "Automatic reopening waits for armed gameplay input; diagnostic pulses do not reopen.");
                            if (history.hapticRetryMs)
                                ImGui::Text("Retry cooldown: %llu ms",
                                            static_cast<unsigned long long>(history.hapticRetryMs));
                            else
                                ImGui::TextDisabled("Cooldown elapsed; waiting for eligible gameplay polling.");
                        }
                        if (history.rumbleStopPending)
                            ImGui::TextWrapped("Rumble stop pending; new active motor commands are blocked.");
                        for (int i = 0; i < 6; ++i)
                            if (history.channelRetryMs[i])
                                ImGui::Text("%s retry cooldown: %llu ms", channels[i],
                                            static_cast<unsigned long long>(history.channelRetryMs[i]));
                        if (history.diagnosticHandle)
                            ImGui::TextDisabled("Diagnostic handle: bounded pulse only.");
                    }
                    ImGui::SeparatorText("Session force-feedback history");
                    ImGui::TextWrapped(
                        "Historical driver failures, not current effect state. Active force retries use 100–1600 ms backoff; stop requests bypass it.");
                    const char *warnings[] = {"Constant force",   "Spring",
                                              "Damper",           "Periodic vibration",
                                              "Rumble",           "Automatic centring",
                                              "Haptic open",      "Hardware gain",
                                              "Stop all haptics", "Stop automatic centring",
                                              "Stop rumble",      "Haptic handle recovery scheduled"};
                    if (!history.warnings)
                        ImGui::TextDisabled("No recorded driver warnings for this device.");
                    for (unsigned i = 0; i < 12; ++i)
                        if (history.warnings & (1u << i))
                            ImGui::TextWrapped("%s%s", warnings[i], i == 11 ? "" : ": failure reported");
                    ImGui::BeginDisabled(_sys.forceTestActive());
                    if (ImGui::Button("Clear diagnostic history")) {
                        _sys.clearForceReport(_monitorDevice);
                        if (_forceTestMessageDevice == _monitorDevice)
                            _forceTestMessage.clear();
                    }
                    ImGui::EndDisabled();
                }
                ImGui::TreePop();
            }
            if (connected && !primary)
                ImGui::TextDisabled("Auxiliary device: use standalone pedal calibration for a pedal set.");
            ImGui::BeginDisabled(!connected || raw.empty() || primary);
            if (ImGui::Button("Calibrate standalone pedals...")) {
                _calibrationStep = 0;
                _calibrationDevice = _monitorDevice;
                _calibrationValues.clear();
                _calibrationRest.clear();
                _calibrationError.clear();
                _calibrationSamples.reset();
                _calibrationSampleFrame = -1;
                ImGui::OpenPopup("Standalone pedal calibration");
            }
            ImGui::EndDisabled();
            if (ImGui::BeginPopupModal("Standalone pedal calibration", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                const char *steps[] = {"Release every pedal", "Press accelerator fully",
                                       "Release accelerator and press brake fully",
                                       "Release brake and press clutch fully (optional)", "Release every pedal again"};
                std::vector<float> sample;
                uint32_t held = 0;
                const bool ready = SdlSystem::inspectController(_calibrationDevice, sample, held) && !sample.empty();
                if (!ready || (_calibrationStep > 0 && sample.size() != _calibrationRest.size())) {
                    _calibrationStep = 0;
                    _calibrationRest.clear();
                    _calibrationValues.clear();
                    _calibrationError = "Device disconnected or axis layout changed. Restart with all pedals released.";
                }
                if (_calibrationStep < 5)
                    ImGui::TextWrapped("Step %d of 5: %s", _calibrationStep + 1, steps[_calibrationStep]);
                if (!_calibrationError.empty())
                    ImGui::TextWrapped("%s", _calibrationError.c_str());
                const int frame = ImGui::GetFrameCount();
                const bool sampling = ready && held == 0;
                if (!sampling || _calibrationSampleFrame != frame - 1 || _calibrationSampleStep != _calibrationStep)
                    _calibrationSamples.reset();
                _calibrationSampleFrame = frame;
                _calibrationSampleStep = _calibrationStep;
                if (sampling)
                    _calibrationSamples.sample(sample);
                const bool stable = sampling && _calibrationSamples.average(.04f, sample);
                if (_calibrationStep < 5 && sampling && !stable)
                    ImGui::TextDisabled("Hold controls steady for eight samples.");
                ImGui::BeginDisabled(!stable || _calibrationStep >= 5);
                if (ImGui::Button("Capture")) {
                    _calibrationError.clear();
                    if (_calibrationStep == 0) {
                        _calibrationRest = sample;
                        ++_calibrationStep;
                    } else if (_calibrationStep == 4) {
                        bool rested = true;
                        for (size_t i = 0; i < sample.size(); ++i)
                            rested &= std::abs(sample[i] - _calibrationRest[i]) < .10f;
                        if (rested)
                            ++_calibrationStep;
                        else
                            _calibrationError = "Release every pedal before finishing.";
                    } else {
                        int axis = -1;
                        int moved = 0;
                        for (size_t i = 0; i < sample.size(); ++i)
                            if (std::abs(sample[i] - _calibrationRest[i]) >= .20f) {
                                axis = static_cast<int>(i);
                                ++moved;
                            }
                        if (moved != 1)
                            _calibrationError = "Move only the requested pedal through its full travel.";
                        else {
                            const std::string name = _calibrationStep == 1   ? "accelerator"
                                                     : _calibrationStep == 2 ? "brake"
                                                                             : "clutch";
                            auto candidate = _calibrationValues;
                            candidate[name + "_axis"] = std::to_string(axis);
                            candidate[name + "_rest"] = std::to_string(_calibrationRest[axis]);
                            candidate[name + "_full"] = std::to_string(sample[axis]);
                            const auto parsed = settings::pedalProfile(candidate);
                            if (parsed.axis[_calibrationStep - 1] < 0 || parsed.axis[0] < 0 ||
                                (_calibrationStep >= 2 && parsed.axis[1] < 0))
                                _calibrationError =
                                    "Conflicting pedal axes. Combined pedals need opposite travel; clutch needs its own axis.";
                            else {
                                _calibrationValues = std::move(candidate);
                                ++_calibrationStep;
                            }
                        }
                    }
                }
                ImGui::EndDisabled();
                if (_calibrationStep == 3 && ImGui::Button("Skip clutch")) {
                    _calibrationValues["clutch_axis"] = "-1";
                    ++_calibrationStep;
                }
                if (_calibrationStep == 5) {
                    const auto parsed = settings::pedalProfile(_calibrationValues);
                    ImGui::Text("Accelerator axis: %d; brake: %d; clutch: %d", parsed.axis[0], parsed.axis[1],
                                parsed.axis[2]);
                    ImGui::BeginDisabled(!ready || held != 0 || parsed.axis[0] < 0 || parsed.axis[1] < 0);
                    if (ImGui::Button("Save pedal calibration")) {
                        const auto before = _config;
                        const auto destination = Config::engineSection("pedal-device:" + _calibrationDevice);
                        _config.removeSection(destination);
                        for (const auto &[key, value] : _calibrationValues)
                            _config.set(destination, key, value);
                        if (Error err = _config.save()) {
                            _config = before;
                            _calibrationError = err.message;
                        } else {
                            _calibrationStep = -1;
                            ImGui::CloseCurrentPopup();
                        }
                    }
                    ImGui::EndDisabled();
                }
                if (ImGui::Button("Restart")) {
                    _calibrationSamples.reset();
                    _calibrationStep = 0;
                    _calibrationRest.clear();
                    _calibrationValues.clear();
                    _calibrationError.clear();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) {
                    _calibrationStep = -1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
            ImGui::BeginDisabled(!connected || raw.empty() || !primary);
            if (ImGui::Button("Calibrate wheel...")) {
                _calibrationStep = 0;
                _calibrationSteeringAxis = -1;
                _calibrationDevice = _monitorDevice;
                _calibrationProfile = _editingProfile;
                _calibrationValues.clear();
                _calibrationRest.clear();
                _calibrationError.clear();
                _calibrationSamples.reset();
                _calibrationSampleFrame = -1;
                ImGui::OpenPopup("Wheel calibration");
            }
            ImGui::EndDisabled();
            if (ImGui::BeginPopupModal("Wheel calibration", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                const char *steps[] = {"Centre wheel and release every pedal",
                                       "Turn fully left",
                                       "Turn fully right",
                                       "Centre wheel and release every pedal again",
                                       "Press accelerator fully",
                                       "Release accelerator and press brake fully",
                                       "Release brake and press clutch fully (optional)"};
                std::vector<float> sample;
                uint32_t ignored = 0;
                const bool ready = SdlSystem::inspectController(_calibrationDevice, sample, ignored) && !sample.empty();
                if (_calibrationStep < 7) {
                    ImGui::Text("Step %d of 7", _calibrationStep + 1);
                    ImGui::TextWrapped("%s", steps[std::clamp(_calibrationStep, 0, 6)]);
                } else {
                    ImGui::TextWrapped("Review measured ranges before saving.");
                }
                if (!ready) {
                    ImGui::TextDisabled("Device disconnected. Restart calibration after reconnecting.");
                    _calibrationStep = 0;
                    _calibrationSteeringAxis = -1;
                    _calibrationRest.clear();
                    _calibrationValues.clear();
                    _calibrationSamples.reset();
                    _calibrationError = "Device disconnected. Restart with controls at rest.";
                }
                if (!_calibrationError.empty())
                    ImGui::TextWrapped("%s", _calibrationError.c_str());
                const bool sameAxes = _calibrationStep == 0 || sample.size() == _calibrationRest.size();
                if (ready && !sameAxes) {
                    _calibrationStep = 0;
                    _calibrationSteeringAxis = -1;
                    _calibrationRest.clear();
                    _calibrationValues.clear();
                    _calibrationSamples.reset();
                    _calibrationError = "Axis layout changed. Restart with controls at rest.";
                }
                const int frame = ImGui::GetFrameCount();
                const bool sampling = ready && sameAxes && ignored == 0;
                if (!sampling || _calibrationSampleFrame != frame - 1 || _calibrationSampleStep != _calibrationStep)
                    _calibrationSamples.reset();
                _calibrationSampleFrame = frame;
                _calibrationSampleStep = _calibrationStep;
                if (sampling)
                    _calibrationSamples.sample(sample);
                const bool stable = sampling && _calibrationSamples.average(.04f, sample);
                if (_calibrationStep < 7 && sampling && !stable)
                    ImGui::TextDisabled("Hold controls steady for eight samples.");
                ImGui::BeginDisabled(!stable || _calibrationStep >= 7);
                if (ImGui::Button("Capture")) {
                    _calibrationError.clear();
                    auto moved = [&](int except) {
                        std::vector<int> axes;
                        for (size_t i = 0; i < sample.size() && i < _calibrationRest.size(); ++i)
                            if (int(i) != except && std::abs(sample[i] - _calibrationRest[i]) >= .20f)
                                axes.push_back(int(i));
                        return axes;
                    };
                    if (_calibrationStep == 0) {
                        _calibrationRest = sample;
                        ++_calibrationStep;
                    } else if (_calibrationStep == 1) {
                        const auto axes = moved(-1);
                        if (axes.size() != 1)
                            _calibrationError = "Move only the steering wheel through a sufficient range.";
                        else {
                            _calibrationSteeringAxis = axes.front();
                            _calibrationValues["steering_axis"] = std::to_string(_calibrationSteeringAxis);
                            _calibrationValues["steering_centre"] =
                                std::to_string(_calibrationRest[_calibrationSteeringAxis]);
                            _calibrationValues["steering_left"] = std::to_string(sample[_calibrationSteeringAxis]);
                            ++_calibrationStep;
                        }
                    } else if (_calibrationStep == 2) {
                        const auto axes = moved(-1);
                        const float centre = _calibrationRest[_calibrationSteeringAxis];
                        const float left = std::stof(_calibrationValues.at("steering_left"));
                        const float right = sample[_calibrationSteeringAxis];
                        if (axes.size() != 1 || axes.front() != _calibrationSteeringAxis ||
                            (left - centre) * (right - centre) >= 0 || std::abs(right - centre) < .20f)
                            _calibrationError =
                                "Turn the same wheel axis to the opposite endpoint; keep pedals released.";
                        else {
                            _calibrationValues["steering_right"] = std::to_string(right);
                            ++_calibrationStep;
                        }
                    } else if (_calibrationStep == 3) {
                        bool rested = true;
                        for (size_t i = 0; i < sample.size(); ++i)
                            rested &= std::abs(sample[i] - _calibrationRest[i]) < .10f;
                        if (!rested)
                            _calibrationError = "Return the wheel and all pedals to their initial resting positions.";
                        else {
                            _calibrationRest = sample;
                            _calibrationValues["steering_centre"] = std::to_string(sample[_calibrationSteeringAxis]);
                            ++_calibrationStep;
                        }
                    } else {
                        const auto axes = moved(_calibrationSteeringAxis);
                        if (axes.size() != 1 || std::abs(sample[_calibrationSteeringAxis] -
                                                         _calibrationRest[_calibrationSteeringAxis]) >= .10f)
                            _calibrationError =
                                "Move only the requested pedal; centre steering and release the other pedals.";
                        else {
                            const int best = axes.front();
                            const std::string pedal = _calibrationStep == 4   ? "accelerator"
                                                      : _calibrationStep == 5 ? "brake"
                                                                              : "clutch";
                            const bool sharesAccelerator =
                                _calibrationStep > 4 &&
                                _calibrationValues.at("accelerator_axis") == std::to_string(best);
                            const bool sharesBrake =
                                _calibrationStep == 6 && _calibrationValues.at("brake_axis") == std::to_string(best);
                            if (_calibrationStep == 6 && (sharesAccelerator || sharesBrake))
                                _calibrationError = "The clutch needs its own independent axis.";
                            else if (_calibrationStep == 5 && sharesAccelerator &&
                                     (sample[best] - _calibrationRest[best]) *
                                             (std::stof(_calibrationValues.at("accelerator_full")) -
                                              _calibrationRest[best]) >=
                                         0)
                                _calibrationError =
                                    "Combined pedals must travel in opposite directions from their shared rest.";
                            else {
                                _calibrationValues[pedal + "_axis"] = std::to_string(best);
                                _calibrationValues[pedal + "_rest"] = std::to_string(_calibrationRest[best]);
                                _calibrationValues[pedal + "_full"] = std::to_string(sample[best]);
                                _calibrationValues[pedal + "_calibrated"] = "1";
                                ++_calibrationStep;
                            }
                        }
                    }
                }
                ImGui::EndDisabled();
                if (_calibrationStep == 6 && ImGui::Button("Skip clutch")) {
                    _calibrationValues["clutch_calibrated"] = "0";
                    _calibrationValues["clutch_axis"] = "-1";
                    ++_calibrationStep;
                }
                if (_calibrationStep >= 7) {
                    const float left = std::stof(_calibrationValues.at("steering_left"));
                    const float centre = std::stof(_calibrationValues.at("steering_centre"));
                    const float right = std::stof(_calibrationValues.at("steering_right"));
                    const bool valid = std::abs(centre - left) >= .05f && std::abs(right - centre) >= .05f &&
                                       (centre - left) * (right - centre) > 0;
                    if (!valid)
                        _calibrationError = "Steering endpoints are invalid. Restart calibration.";
                    ImGui::Text("Steering axis: %d", _calibrationSteeringAxis);
                    ImGui::Text("Accelerator axis: %s", _calibrationValues.at("accelerator_axis").c_str());
                    ImGui::Text("Brake axis: %s", _calibrationValues.at("brake_axis").c_str());
                    ImGui::Text("Clutch axis: %s", _calibrationValues.at("clutch_axis").c_str());
                    ImGui::BeginDisabled(!valid || !ready || !sameAxes);
                    if (ImGui::Button("Save calibration")) {
                        if (left > right) {
                            std::swap(_calibrationValues["steering_left"], _calibrationValues["steering_right"]);
                            _calibrationValues["invert_steering"] = "1";
                        } else
                            _calibrationValues["invert_steering"] = "0";
                        _calibrationValues["combined_pedals"] =
                            _calibrationValues["accelerator_axis"] == _calibrationValues["brake_axis"] ? "1" : "0";
                        const auto before = _config;
                        const auto destination = Config::engineSection("controller-profile:" + _calibrationProfile);
                        for (const auto &[key, value] : _calibrationValues)
                            _config.set(destination, key, value);
                        if (Error err = _config.save()) {
                            _config = before;
                            _calibrationError = err.message;
                        } else {
                            _calibrationStep = -1;
                            ImGui::CloseCurrentPopup();
                        }
                    }
                    ImGui::EndDisabled();
                }
                ImGui::SameLine();
                if (ImGui::Button("Restart")) {
                    _calibrationSamples.reset();
                    _calibrationStep = 0;
                    _calibrationSteeringAxis = -1;
                    _calibrationRest.clear();
                    _calibrationValues.clear();
                    _calibrationError.clear();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) {
                    _calibrationStep = -1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
            if (ImGui::Button("Reset calibration")) {
                _config.removeSection(section);
                _config.set(section, "dead_zone", "0");
                changed = true;
            }
            if (changed)
                if (Error err = _config.save())
                    _status = err.message;
            if (ImGui::Button("Delete profile..."))
                ImGui::OpenPopup("Delete controller profile?");
            if (ImGui::BeginPopupModal("Delete controller profile?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::TextWrapped("Assignments to this profile will use neutral defaults.");
                if (ImGui::Button("Delete")) {
                    names.erase(std::remove(names.begin(), names.end(), _editingProfile), names.end());
                    _config.removeSection(section);
                    _config.set(Config::kGlobalSection, "controller_profiles", encodeCollections(names));
                    _editingProfile.clear();
                    if (Error err = _config.save())
                        _status = err.message;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
        }
    }
    ImGui::End();
}

void Launcher::drawAssignedInputMonitor() {
    if (!_assignedMonitorOpen) {
        _assignedPreview[0] = {};
        _assignedPreview[1] = {};
        return;
    }
    if (!_config.hasSection(_assignedMonitorTarget)) {
        _assignedMonitorOpen = false;
        return;
    }
    const auto effective = _config.settingsFor(_assignedMonitorTarget);
    auto setting = [&](const char *key) {
        const auto it = effective.find(key);
        return it == effective.end() ? std::string{} : it->second;
    };
    const auto primary = SdlSystem::controllerDevices();
    const auto all = SdlSystem::controllerDevices(true);
    std::string keys[2] = {setting(settings::kControllerDevice), setting(settings::kSecondControllerDevice)};
    const bool automatic[2] = {keys[0].empty() || keys[0] == "auto", keys[1].empty() || keys[1] == "auto"};
    auto available = [&](const std::string &key) {
        return std::any_of(primary.begin(), primary.end(), [&](const auto &d) { return d.first == key; });
    };
    // Resolve explicit assignments first; automatic choices are only a preview
    // of startup selection and never modify the saved preferences.
    for (int player = 0; player < 2; ++player) {
        if (!automatic[player])
            continue;
        const auto preferred =
            _config.get(_assignedMonitorTarget, player ? "last_auto_controller_2" : "last_auto_controller", "");
        const auto other = keys[1 - player];
        keys[player].clear();
        if (preferred != other && available(preferred))
            keys[player] = preferred;
        if (keys[player].empty())
            for (const auto &d : primary)
                if (d.first != other) {
                    keys[player] = d.first;
                    break;
                }
    }
    if (!keys[0].empty() && keys[0] == keys[1] && keys[0] != "disabled")
        keys[1].clear();
    ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(560, ImGui::GetMainViewport()->WorkSize.x),
                                    layout::dialogExtent(650, ImGui::GetMainViewport()->WorkSize.y)),
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Assigned controller monitor", &_assignedMonitorOpen)) {
        ImGui::TextWrapped(
            "Saved game settings. Automatic selections are estimates. Reconnect readiness shows whether the current sample could arm; it is not live gameplay arming state. Force effects are not applied.");
        GamepadState samples[2];
        input::BindingAliases aliases;
        for (int player = 0; player < 2; ++player) {
            ImGui::PushID(player);
            ImGui::SeparatorText(player ? "Player 2" : "Player 1");
            const auto profileName =
                setting(player ? settings::kSecondControllerProfile : settings::kControllerProfile);
            const auto profile = profileName.empty() || profileName == "default"
                                     ? settings::ControllerProfile{}
                                     : settings::controllerProfile(
                                           _config.values(Config::engineSection("controller-profile:" + profileName)));
            ImGui::Text("Profile: %s", profileName.empty() ? "Game defaults" : profileName.c_str());
            auto &sample = samples[player];
            const bool primaryConnected =
                SdlSystem::previewController(keys[player], profile, sample, _assignedPreview[player]);
            auto label = [&](const std::string &key) {
                for (const auto &d : all)
                    if (d.first == key)
                        return d.second;
                return key.empty() ? std::string("Unavailable") : key;
            };
            ImGui::TextWrapped("Primary: %s%s", label(keys[player]).c_str(),
                               automatic[player] ? " (automatic preview)" : "");
            if (!primaryConnected)
                ImGui::TextDisabled("Primary input unavailable or disabled.");
            else
                ImGui::TextDisabled("Reconnect readiness: %s", settings::controllerNeutralForArming(sample)
                                                                   ? "Neutral; ready to arm"
                                                                   : "Release buttons and calibrated controls");
            const auto pedalKey = setting(settings::kPedalDevice[player]);
            settings::PedalProfile pedalProfile;
            for (int role = 0; role < 2; ++role) {
                const auto key = role ? setting(settings::kShifterDevice[player]) : pedalKey;
                auto &aux = role ? sample.shifter : sample.pedals;
                int assignments = 0;
                for (int other = 0; other < 2; ++other)
                    for (const auto *k : {settings::kPedalDevice[other], settings::kShifterDevice[other]})
                        if (setting(k) == key)
                            ++assignments;
                const bool enabled = !key.empty() && key != "auto" && key != "disabled";
                if (!role && enabled)
                    pedalProfile = settings::pedalProfile(_config.values(Config::engineSection("pedal-device:" + key)));
                std::vector<float> raw;
                uint32_t buttons = 0;
                aux.connected = enabled && assignments == 1 && !available(key) &&
                                SdlSystem::inspectController(key, raw, buttons, &aux.deviceInstance);
                aux.inputReady = aux.connected; // Preview, not the gameplay arming latch.
                ImGui::TextWrapped("%s: %s", role ? "Shifter" : "Pedals", label(key).c_str());
                if (aux.connected) {
                    aux.axisCount = static_cast<int>(std::min(raw.size(), size_t(32)));
                    for (int i = 0; i < aux.axisCount; ++i)
                        aux.axes[i] = raw[i];
                    aux.buttons = buttons;
                    ImGui::Text("Physical buttons: 0x%08x", unsigned(buttons));
                    ImGui::TextDisabled("Reconnect readiness: %s",
                                        settings::auxiliaryNeutralForArming(aux, role ? nullptr : &pedalProfile)
                                            ? "Neutral; ready to arm"
                                            : "Release buttons and calibrated pedals");
                    if (role)
                        ImGui::TextDisabled("Shifter readiness checks buttons only.");
                    if (role)
                        for (int i = 0; i < aux.axisCount; ++i)
                            ImGui::Text("Axis %d: %.3f", i, double(aux.axes[i]));
                } else if (enabled) {
                    ImGui::TextDisabled(assignments != 1 ? "Duplicate assignment; inactive."
                                                         : "Device unavailable or ineligible.");
                }
            }
            settings::calibrateAuxiliaryPedals(sample, pedalProfile, profile);
            const GamepadState calibrated = sample;
            // Match the runtime filter, but never mutate the backend's gameplay history.
            auto filterSettings = effective;
            if (!profileName.empty() && profileName != "default")
                for (const auto &[key, value] :
                     _config.values(Config::engineSection("controller-profile:" + profileName)))
                    filterSettings["profile." + key] = value;
            if (!pedalKey.empty() && pedalKey != "disabled" && pedalKey != "auto")
                for (const auto &[key, value] : _config.values(Config::engineSection("pedal-device:" + pedalKey)))
                    filterSettings["pedal." + key] = value;
            const int frame = ImGui::GetFrameCount();
            auto &filter = _assignedFilter[player];
            if (_assignedFilterFrame[player] != frame - 1 || _assignedFilterSettings[player] != filterSettings)
                filter.reset();
            _assignedFilterFrame[player] = frame;
            _assignedFilterSettings[player] = std::move(filterSettings);
            filter.update(sample, profile.analogueSmoothing, SDL_GetTicks(), true);
            ImGui::TextDisabled("Analogue smoothing: %.0f%% (preview)", double(profile.analogueSmoothing * 100));
            if (primaryConnected) {
                const auto mapped = SdlSystem::primaryBindingAliases(keys[player], player, profile, pedalProfile);
                aliases.insert(aliases.end(), mapped.begin(), mapped.end());
            }
            const std::string suffix = player ? "2:" : ":";
            const std::string standard[] = {"axis" + suffix + "5+", "axis" + suffix + "4+",
                                            player ? "clutch:2" : "clutch:1"};
            for (int i = 0; i < 3; ++i)
                if (sample.pedals.connected && pedalProfile.axis[i] >= 0 &&
                    pedalProfile.axis[i] < sample.pedals.axisCount)
                    input::addPedalAliases(aliases, standard[i],
                                           "pedalaxis" + suffix + std::to_string(pedalProfile.axis[i]),
                                           pedalProfile.rest[i], pedalProfile.full[i]);
            auto meter = [](const char *name, float value, bool bipolar) {
                char text[80];
                std::snprintf(text, sizeof(text), "%s: %.3f", name, double(value));
                ImGui::ProgressBar(std::clamp(bipolar ? (value + 1) / 2 : value, 0.0f, 1.0f), ImVec2(-1, 0), text);
            };
            meter(sample.wheel ? "Steering" : "Left X", sample.axes[0], true);
            if (!sample.wheel) {
                meter("Left Y", sample.axes[1], true);
                meter("Right X", sample.axes[2], true);
                meter("Right Y", sample.axes[3], true);
            }
            meter("Brake / left trigger", sample.axes[4], false);
            meter("Accelerator / right trigger", sample.axes[5], false);
            meter("Clutch", sample.clutch, false);
            const auto transmission = settings::transmissionProfile(effective, player);
            if (transmission.mode == settings::TransmissionMode::kHPattern) {
                const auto selection = settings::selectedGear(transmission, sample.shifter, 8);
                ImGui::Text("Transmission: H-pattern");
                if (!selection.valid)
                    ImGui::TextDisabled("Gear request: invalid or unavailable");
                else if (selection.gear == 0)
                    ImGui::Text("Gear request: Neutral");
                else if (selection.gear < 0)
                    ImGui::Text("Gear request: Reverse");
                else
                    ImGui::Text("Gear request: %d", selection.gear);
                if (transmission.clutchRequired)
                    ImGui::Text("Clutch gate: %s (%.0f%% required)",
                                sample.clutch >= transmission.clutchThreshold ? "Threshold met" : "Below threshold",
                                double(transmission.clutchThreshold * 100));
                ImGui::TextDisabled(
                    "Selector preview only; vehicle gear limits, speed and runtime arming are not simulated.");
            } else
                ImGui::Text("Transmission: %s", transmission.mode == settings::TransmissionMode::kSequential
                                                    ? "Sequential"
                                                    : "Game defaults");
            ImGui::Text("Standardized buttons: 0x%08x", unsigned(sample.buttons));
            if ((primaryConnected || sample.pedals.connected) && ImGui::TreeNode("Calibrated versus filtered output")) {
                ImGui::TextDisabled("Primary raw / calibrated incl. pedals / filtered");
                const auto &before = _assignedPreview[player].uncalibrated;
                for (int i = 0; i < 6; ++i) {
                    if (primaryConnected)
                        ImGui::Text("Axis %d: %.3f / %.3f / %.3f", i, double(before.axes[i]),
                                    double(calibrated.axes[i]), double(sample.axes[i]));
                    else
                        ImGui::Text("Axis %d: -- / %.3f / %.3f", i, double(calibrated.axes[i]), double(sample.axes[i]));
                }
                ImGui::Text("Clutch: %.3f (unfiltered)", double(sample.clutch));
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        const auto *meta = findEngine(_config.get(_assignedMonitorTarget, "engine"));
        const auto gameId = _config.get(_assignedMonitorTarget, "gameid");
        if (meta && meta->gameplayCapabilities(gameId).actionBindings &&
            ImGui::CollapsingHeader("Live action preview", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextWrapped(
                "Polled controller bindings use the filtered preview values. Keyboard, mouse, legacy joystick events and native game controls are not simulated. Each context is previewed separately.");
            const auto actions = meta->inputActions(gameId);
            const auto caps = meta->gameplayCapabilities(gameId);
            if (caps.joystickEventMode == JoystickEventMode::kNormalized)
                for (int player = 0; player < std::clamp(caps.joystickEventPlayers, 1, 2); ++player)
                    input::addNormalizedEventAliases(aliases, player);
            auto tokensFor = [&](const InputAction &action) {
                const auto it = effective.find("binding." + action.context + "." + action.id);
                return it == effective.end() ? action.defaultBindings : input::bindings(it->second);
            };
            auto polled = [](const std::string &token) {
                return token.starts_with("pad:") || token.starts_with("pad2:") || token.starts_with("axis:") ||
                       token.starts_with("axis2:") || token.starts_with("physical:") ||
                       token.starts_with("physical2:") || token.starts_with("physicalaxis:") ||
                       token.starts_with("physicalaxis2:") || token.starts_with("pedal") ||
                       token.starts_with("shifter") || token.starts_with("clutch:");
            };
            input::Resolver resolver;
            resolver.configure(actions, effective);
            resolver.setBindingAliases(aliases);
            std::set<std::string> contexts;
            for (const auto &action : actions)
                contexts.insert(action.context);
            for (const auto &context : contexts) {
                ImGui::PushID(context.c_str());
                ImGui::SeparatorText(context.c_str());
                resolver.setContext(context);
                for (int player = 0; player < 2; ++player)
                    resolver.controller(player, &samples[player]);
                for (const auto &action : actions) {
                    if (action.context != context)
                        continue;
                    const auto tokens = tokensFor(action);
                    const bool observable = std::any_of(tokens.begin(), tokens.end(), polled);
                    const float value = resolver.value(action.id);
                    ImGui::PushID(action.id.c_str());
                    if (observable) {
                        char caption[128];
                        std::snprintf(caption, sizeof(caption), "%s: %.3f", action.label.c_str(), double(value));
                        ImGui::ProgressBar(std::clamp(std::abs(value), 0.0f, 1.0f), ImVec2(-1, 0), caption);
                    } else {
                        ImGui::TextDisabled("%s: %s", action.label.c_str(),
                                            tokens.empty() ? "No declared bindings" : "Event input not previewed");
                    }
                    for (const auto &other : actions) {
                        if (&other == &action || !input::actionsConflict(action, other))
                            continue;
                        const auto otherTokens = tokensFor(other);
                        if (std::any_of(tokens.begin(), tokens.end(), [&](const auto &token) {
                                return std::any_of(otherTokens.begin(), otherTokens.end(), [&](const auto &candidate) {
                                    return input::bindingsConflict(token, candidate, aliases);
                                });
                            }))
                            ImGui::TextWrapped("Binding overlap: %s", other.label.c_str());
                    }
                    ImGui::PopID();
                }
                ImGui::PopID();
            }
        }
    }
    ImGui::End();
}

void Launcher::drawInputBindings() {
    auto disarm = [&] {
        _bindingPhysicalArmed = false;
        _bindingBaseline.clear();
        _bindingBaselineButtons = 0;
        _bindingModifierCandidate = 0;
    };
    auto cancelCapture = [&] {
        disarm();
        _bindingCapture.clear();
        _bindingPhysicalCapture = false;
    };
    if (!_inputBindingsOpen) {
        cancelCapture();
        return;
    }
    const auto *meta = findEngine(_config.get(_bindingsTarget, "engine"));
    const auto gameId = _config.get(_bindingsTarget, "gameid");
    if (!_config.hasSection(_bindingsTarget) || !meta || !meta->gameplayCapabilities(gameId).actionBindings) {
        _inputBindingsOpen = false;
        cancelCapture();
        return;
    }
    const auto actions = meta->inputActions(gameId);
    const auto effective = _config.settingsFor(_bindingsTarget);
    auto setting = [&](const char *key) {
        const auto it = effective.find(key);
        return it == effective.end() ? std::string{} : it->second;
    };
    input::BindingAliases aliases;
    for (int player = 0; player < 2; ++player) {
        const auto device = setting(settings::kPedalDevice[player]);
        settings::PedalProfile profile;
        const auto primary = setting(player ? settings::kSecondControllerDevice : settings::kControllerDevice);
        const auto profileName = setting(player ? settings::kSecondControllerProfile : settings::kControllerProfile);
        const auto primaryProfile = profileName.empty() || profileName == "default"
                                        ? settings::ControllerProfile{}
                                        : settings::controllerProfile(_config.values(
                                              Config::engineSection("controller-profile:" + profileName)));
        int assignments = 0;
        for (int other = 0; other < 2; ++other)
            for (const auto *key : {settings::kPedalDevice[other], settings::kShifterDevice[other]})
                if (setting(key) == device)
                    ++assignments;
        if (!device.empty() && device != "disabled" && device != "auto" && assignments == 1)
            profile = settings::pedalProfile(_config.values(Config::engineSection("pedal-device:" + device)));
        const auto primaryAliases = SdlSystem::primaryBindingAliases(primary, player, primaryProfile, profile);
        aliases.insert(aliases.end(), primaryAliases.begin(), primaryAliases.end());
        const std::string axis = player ? "axis2:" : "axis:";
        const std::string raw = player ? "pedalaxis2:" : "pedalaxis:";
        const std::string standard[] = {axis + "5+", axis + "4+", player ? "clutch:2" : "clutch:1"};
        for (int pedal = 0; pedal < 3; ++pedal)
            if (profile.axis[pedal] >= 0)
                input::addPedalAliases(aliases, standard[pedal], raw + std::to_string(profile.axis[pedal]),
                                       profile.rest[pedal], profile.full[pedal]);
    }
    const auto capabilities = meta->gameplayCapabilities(gameId);
    const bool normalizedEvents = capabilities.joystickEventMode == JoystickEventMode::kNormalized;
    const bool unknownEvents = capabilities.joystickEventMode == JoystickEventMode::kUnspecified;
    if (normalizedEvents)
        for (int player = 0; player < std::clamp(capabilities.joystickEventPlayers, 1, 2); ++player)
            input::addNormalizedEventAliases(aliases, player);
    input::BindingAliases eventAliases = aliases;
    if (unknownEvents)
        for (int player = 0; player < 2; ++player)
            input::addNormalizedEventAliases(eventAliases, player);
    const auto transmission = settings::transmissionProfile(effective, 0);
    auto reserved = [&](const InputAction &action) {
        return _config.get(_bindingsTarget, "engine") == "nfs" &&
               settings::transmissionReservesButton(transmission, action.id);
    };
    auto keyFor = [](const InputAction &action) { return "binding." + action.context + "." + action.id; };
    auto binding = [&](const InputAction &action) {
        const auto it = _pendingBindings.find(keyFor(action));
        if (it != _pendingBindings.end())
            return it->second;
        return input::encodeBindings(action.defaultBindings);
    };
    auto assign = [&](const std::string &value) {
        const auto selected =
            std::find_if(actions.begin(), actions.end(), [&](const auto &a) { return keyFor(a) == _bindingCapture; });
        if (selected == actions.end())
            return;
        _bindingErrorFor = _bindingCapture;
        if (reserved(*selected)) {
            cancelCapture();
            _bindingError = "This virtual button is reserved by H-pattern transmission mode.";
            return;
        }
        if (!input::validBinding(value)) {
            _bindingError = "Unsupported input.";
            return;
        }
        // With the inputs the game takes as the same one.
        const auto group = input::boundWith(*selected, value);
        auto name = [](const std::string &token) { return token.starts_with("key:") ? token.substr(4) : token; };
        for (const auto &other : actions) {
            const auto tokens = input::bindings(binding(other));
            if (reserved(other) || keyFor(other) == _bindingCapture || !input::actionsConflict(other, *selected))
                continue;
            for (const auto &member : group)
                if (std::any_of(tokens.begin(), tokens.end(),
                                [&](const auto &token) { return input::bindingsConflict(token, member, aliases); })) {
                    _bindingError = name(member) + (member == value ? "" : " (bound with " + name(value) + ")") +
                                    " is already assigned to " + other.label +
                                    ". Remove it there first, or choose another input.";
                    return;
                }
        }
        auto tokens = input::bindings(binding(*selected));
        if (selected->oneBinding)
            tokens.clear();
        for (const auto &member : group)
            if (std::none_of(tokens.begin(), tokens.end(),
                             [&](const auto &token) { return input::bindingsConflict(token, member, aliases); }) &&
                tokens.size() < 32)
                tokens.push_back(member);
        _pendingBindings[_bindingCapture] = input::encodeBindings(tokens);
        cancelCapture();
        _bindingError.clear();
    };
    ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(560, ImGui::GetMainViewport()->WorkSize.x),
                                    layout::dialogExtent(500, ImGui::GetMainViewport()->WorkSize.y)),
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Game controls", &_inputBindingsOpen)) {
        ImGui::TextWrapped(
            "Add alternative bindings with a key or controller button, or choose an input from the list. Escape cancels capture.");
        if (capabilities.nativeControls == NativeControls::kLauncherOnly)
            ImGui::TextWrapped("The game has no key settings of its own: its controls are the ones set here.");
        else if (capabilities.nativeControls == NativeControls::kLimited)
            ImGui::TextWrapped("The game's own key settings can't follow these. %s",
                               capabilities.nativeControlsNotice.c_str());
        const bool captureFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        if (!_bindingCapture.empty() && (!captureFocused || ImGui::IsKeyPressed(ImGuiKey_Escape, false))) {
            cancelCapture();
            _bindingError.clear();
        }
        if (_bindingPhysicalCapture && !_bindingCapture.empty()) {
            ImGui::TextWrapped(
                "Choose a player and its assigned device. Release all buttons, rest the axes, then arm capture.");
            const int previousPlayer = _bindingPlayer;
            const int previousRole = _bindingRole;
            ImGui::RadioButton("Player 1", &_bindingPlayer, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Player 2", &_bindingPlayer, 1);
            ImGui::RadioButton("Primary", &_bindingRole, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Pedals", &_bindingRole, 1);
            ImGui::SameLine();
            ImGui::RadioButton("Shifter", &_bindingRole, 2);
            if (previousPlayer != _bindingPlayer || previousRole != _bindingRole) {
                disarm();
                _bindingDevice.clear();
                _bindingError.clear();
            }
            const auto merged = _config.settingsFor(_bindingsTarget);
            auto assigned = [&](const char *key) {
                const auto it = merged.find(key);
                return it == merged.end() ? std::string{} : it->second;
            };
            const auto primary = SdlSystem::controllerDevices();
            auto devices = _bindingRole ? SdlSystem::controllerDevices(true) : primary;
            if (_bindingRole)
                devices.erase(std::remove_if(devices.begin(), devices.end(),
                                             [&](const auto &device) {
                                                 return std::any_of(primary.begin(), primary.end(), [&](const auto &p) {
                                                     return p.first == device.first;
                                                 });
                                             }),
                              devices.end());
            const std::string assignment = assigned(_bindingRole == 1   ? settings::kPedalDevice[_bindingPlayer]
                                                    : _bindingRole == 2 ? settings::kShifterDevice[_bindingPlayer]
                                                    : _bindingPlayer    ? settings::kSecondControllerDevice
                                                                        : settings::kControllerDevice);
            const bool automatic = !_bindingRole && (assignment.empty() || assignment == "auto");
            const bool disabled =
                assignment == "disabled" || (_bindingRole && (assignment.empty() || assignment == "auto"));
            int duplicates = 0;
            if (_bindingRole && !disabled)
                for (int player = 0; player < 2; ++player)
                    for (const auto *key : {settings::kPedalDevice[player], settings::kShifterDevice[player]})
                        if (assigned(key) == assignment)
                            ++duplicates;
            if (!automatic && _bindingDevice != assignment) {
                _bindingDevice = assignment;
                disarm();
            }
            std::string label = "Choose device";
            for (const auto &[id, name] : devices)
                if (id == _bindingDevice)
                    label = name;
            ImGui::BeginDisabled(!automatic);
            if (ImGui::BeginCombo("Capture device", label.c_str())) {
                for (const auto &[id, name] : devices)
                    if (ImGui::Selectable((name + "##" + id).c_str(), id == _bindingDevice)) {
                        _bindingDevice = id;
                        disarm();
                        _bindingError.clear();
                    }
                ImGui::EndCombo();
            }
            ImGui::EndDisabled();
            if (automatic)
                ImGui::TextDisabled(
                    "Automatic assignment may select another device. Assign this device explicitly for reliable raw bindings.");
            else if (disabled)
                ImGui::TextDisabled("This device role is disabled in controller assignments.");
            else if (duplicates > 1)
                ImGui::TextDisabled("This auxiliary device is assigned more than once. Resolve the duplicate first.");
            std::vector<float> axes;
            uint32_t buttons = 0;
            const bool eligible = std::any_of(devices.begin(), devices.end(),
                                              [&](const auto &device) { return device.first == _bindingDevice; });
            const bool connected =
                !disabled && duplicates <= 1 && eligible && SdlSystem::inspectController(_bindingDevice, axes, buttons);
            const std::string suffix = _bindingPlayer ? "2:" : ":";
            const std::string buttonPrefix = (_bindingRole == 1   ? "pedalbutton"
                                              : _bindingRole == 2 ? "shifterbutton"
                                                                  : "physical") +
                                             suffix;
            const std::string axisPrefix = (_bindingRole == 1   ? "pedalaxis"
                                            : _bindingRole == 2 ? "shifteraxis"
                                                                : "physicalaxis") +
                                           suffix;
            if (_bindingPhysicalArmed && (!connected || axes.size() != _bindingBaseline.size())) {
                disarm();
                _bindingError = "Device disconnected or changed. Re-arm after reconnecting.";
            }
            ImGui::BeginDisabled(!connected || buttons != 0);
            if (ImGui::Button(_bindingPhysicalArmed ? "Re-arm physical capture" : "Arm physical capture")) {
                _bindingBaseline = axes;
                _bindingBaselineButtons = buttons;
                _bindingPhysicalArmed = true;
                _bindingError.clear();
            }
            ImGui::EndDisabled();
            if (_bindingPhysicalArmed && connected) {
                ImGui::TextDisabled("Armed: move one axis or press one button.");
                const uint32_t pressed = buttons & ~_bindingBaselineButtons;
                int button = -1;
                int axis = -1;
                int buttonCount = 0;
                int axisCount = 0;
                for (int i = 0; i < 32; ++i)
                    if (pressed & (1u << i)) {
                        button = i;
                        ++buttonCount;
                    }
                for (size_t i = 0; i < axes.size(); ++i)
                    if (std::abs(axes[i] - _bindingBaseline[i]) > .35f) {
                        axis = static_cast<int>(i);
                        ++axisCount;
                    }
                if (buttonCount + axisCount > 1) {
                    disarm();
                    _bindingError = "Multiple inputs moved. Release them and re-arm to capture one input.";
                } else if (buttonCount == 1) {
                    assign(buttonPrefix + std::to_string(button));
                    if (!_bindingCapture.empty())
                        disarm();
                } else if (axisCount == 1) {
                    // Raw axis tokens are relative to zero, not a pedal's resting
                    // endpoint. Reject movements which cannot represent an
                    // inactive-at-rest direction with the current token format.
                    const bool positive = axes[axis] > _bindingBaseline[axis];
                    const float rest = positive ? _bindingBaseline[axis] : -_bindingBaseline[axis];
                    const float active = positive ? axes[axis] : -axes[axis];
                    if (rest > .1f || active < .5f) {
                        disarm();
                        _bindingError =
                            "This axis does not reach an inactive-at-rest raw direction. Use its calibrated pedal or clutch binding.";
                    } else {
                        assign(axisPrefix + std::to_string(axis) + (positive ? "+" : "-"));
                        if (!_bindingCapture.empty())
                            disarm();
                    }
                }
            }
            if (ImGui::Button("Cancel physical capture")) {
                cancelCapture();
                _bindingError.clear();
            }
        }
        if (!_bindingPhysicalCapture && !_bindingCapture.empty() &&
            ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
            {
                // A modifier by itself is captured on release, allowing
                // Ctrl/Shift/Alt to be pressed before the chord's main key.
                auto modifier = [](ImGuiKey k) {
                    return k == ImGuiKey_LeftShift || k == ImGuiKey_RightShift || k == ImGuiKey_LeftCtrl ||
                           k == ImGuiKey_RightCtrl || k == ImGuiKey_LeftAlt || k == ImGuiKey_RightAlt;
                };
                if (_bindingModifierCandidate &&
                    ImGui::IsKeyReleased(static_cast<ImGuiKey>(_bindingModifierCandidate))) {
                    const auto candidate = static_cast<ImGuiKey>(_bindingModifierCandidate);
                    _bindingModifierCandidate = 0;
                    assign(std::string("key:") + ImGui::GetKeyName(candidate));
                }
                if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                    assign("mouse:right");
                else if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
                    assign("mouse:middle");
                else if (ImGui::GetIO().MouseWheel != 0)
                    assign(ImGui::GetIO().MouseWheel > 0 ? "wheel:up" : "wheel:down");
                for (int i = ImGuiKey_NamedKey_BEGIN; i < ImGuiKey_NamedKey_END; ++i) {
                    const auto k = static_cast<ImGuiKey>(i);
                    if (_bindingCapture.empty() || !ImGui::IsKeyPressed(k, false))
                        continue;
                    if (modifier(k)) {
                        _bindingModifierCandidate = i;
                        continue;
                    }
                    if ((k >= ImGuiKey_A && k <= ImGuiKey_Z) || (k >= ImGuiKey_0 && k <= ImGuiKey_9) ||
                        (k >= ImGuiKey_F1 && k <= ImGuiKey_F12) || (k >= ImGuiKey_Keypad0 && k <= ImGuiKey_Keypad9) ||
                        k == ImGuiKey_Space || k == ImGuiKey_Enter || k == ImGuiKey_Tab || k == ImGuiKey_Backspace ||
                        k == ImGuiKey_UpArrow || k == ImGuiKey_DownArrow || k == ImGuiKey_LeftArrow ||
                        k == ImGuiKey_RightArrow || k == ImGuiKey_LeftShift || k == ImGuiKey_RightShift ||
                        k == ImGuiKey_LeftCtrl || k == ImGuiKey_RightCtrl || k == ImGuiKey_LeftAlt ||
                        k == ImGuiKey_RightAlt || k == ImGuiKey_Comma || k == ImGuiKey_Period || k == ImGuiKey_Minus ||
                        k == ImGuiKey_Equal || k == ImGuiKey_Slash || k == ImGuiKey_LeftBracket ||
                        k == ImGuiKey_RightBracket || k == ImGuiKey_Home || k == ImGuiKey_End || k == ImGuiKey_PageUp ||
                        k == ImGuiKey_PageDown || k == ImGuiKey_Insert || k == ImGuiKey_Delete ||
                        (k >= ImGuiKey_GamepadFaceLeft && k <= ImGuiKey_GamepadR3)) {
                        if (k == ImGuiKey_F11 || k == ImGuiKey_F12 || (k == ImGuiKey_F5 && ImGui::GetIO().KeyCtrl) ||
                            (k == ImGuiKey_Enter && ImGui::GetIO().KeyAlt)) {
                            _bindingError = "Reserved frontend shortcut.";
                            break;
                        }
                        _bindingModifierCandidate = 0;
                        const bool pad = k >= ImGuiKey_GamepadFaceLeft && k <= ImGuiKey_GamepadR3;
                        std::string value = pad ? "pad:" : "key:";
                        if (!pad) {
                            if (ImGui::GetIO().KeyCtrl && k != ImGuiKey_LeftCtrl && k != ImGuiKey_RightCtrl)
                                value += "Ctrl+";
                            if (ImGui::GetIO().KeyShift && k != ImGuiKey_LeftShift && k != ImGuiKey_RightShift)
                                value += "Shift+";
                            if (ImGui::GetIO().KeyAlt && k != ImGuiKey_LeftAlt && k != ImGuiKey_RightAlt)
                                value += "Alt+";
                        }
                        assign(value + ImGui::GetKeyName(k));
                        break;
                    }
                }
            }
        }
        if (!_bindingError.empty())
            ImGui::TextWrapped("%s", _bindingError.c_str());
        for (const auto &action : actions) {
            const auto key = keyFor(action);
            ImGui::PushID(key.c_str());
            ImGui::Text("%s / %s", action.context.c_str(), action.label.c_str());
            if (reserved(action)) {
                ImGui::TextDisabled("Reserved by H-pattern; saved mappings retained but inactive.");
                if (_bindingCapture == key)
                    cancelCapture();
                ImGui::PopID();
                continue;
            }
            auto tokens = input::bindings(binding(action));
            for (const auto &other : actions) {
                if (reserved(other) || keyFor(other) == key || !input::actionsConflict(other, action))
                    continue;
                const auto others = input::bindings(binding(other));
                if (std::any_of(tokens.begin(), tokens.end(), [&](const auto &token) {
                        return std::any_of(others.begin(), others.end(), [&](const auto &candidate) {
                            return input::bindingsConflict(token, candidate, aliases);
                        });
                    }))
                    ImGui::TextDisabled("Overlaps with %s", other.label.c_str());
                else if (unknownEvents && std::any_of(tokens.begin(), tokens.end(), [&](const auto &token) {
                             return std::any_of(others.begin(), others.end(), [&](const auto &candidate) {
                                 return input::bindingsConflict(token, candidate, eventAliases);
                             });
                         }))
                    ImGui::TextDisabled("Possible overlap with %s (normalized joystick events)", other.label.c_str());
            }
            if (tokens.empty() && action.defaultBindings.empty() && !_pendingBindings.count(key))
                ImGui::TextDisabled("Native game controls");
            else if (tokens.empty())
                ImGui::TextDisabled("Unbound");
            for (size_t i = 0; i < tokens.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                ImGui::TextUnformatted(tokens[i].c_str());
                ImGui::SameLine();
                if (ImGui::SmallButton("Remove")) {
                    const auto group = input::boundWith(action, tokens[i]);
                    std::erase_if(tokens, [&](const std::string &token) {
                        return std::find(group.begin(), group.end(), token) != group.end();
                    });
                    _pendingBindings[key] = input::encodeBindings(tokens);
                    ImGui::PopID();
                    break;
                }
                ImGui::PopID();
            }
            // Beside the action too: the message at the top may be scrolled away.
            if (!_bindingError.empty() && _bindingErrorFor == key) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.55f, 0.35f, 1.0f));
                ImGui::TextWrapped("%s", _bindingError.c_str());
                ImGui::PopStyleColor();
            }
            if (ImGui::Button(_bindingCapture == key ? "Press input..."
                              : action.oneBinding    ? "Replace binding"
                                                     : "Add binding",
                              ImVec2(160, 0))) {
                disarm();
                _bindingCapture = key;
                _bindingPhysicalCapture = false;
                _bindingError.clear();
                _bindingErrorFor = key;
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Capture axis / shifter")) {
                disarm();
                _bindingCapture = key;
                _bindingPhysicalCapture = true;
                _bindingDevice.clear();
                _bindingError.clear();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Choose input..."))
                ImGui::OpenPopup("input_choices");
            if (ImGui::BeginPopup("input_choices")) {
                auto option = [&](const std::string &token) {
                    if (ImGui::MenuItem(token.c_str())) {
                        cancelCapture();
                        _bindingCapture = key;
                        assign(token);
                    }
                };
                for (const auto *token : {"mouse:left", "mouse:right", "mouse:middle", "wheel:up", "wheel:down",
                                          "motion:x", "motion:y", "clutch:1", "clutch:2", "hat2:up", "hat2:down",
                                          "hat2:left", "hat2:right", "hat:up", "hat:down", "hat:left", "hat:right"})
                    option(token);
                for (const auto *prefix :
                     {"axis:", "axis2:", "joyaxis:", "joyaxis2:", "physicalaxis:", "physicalaxis2:", "pedalaxis:",
                      "pedalaxis2:", "shifteraxis:", "shifteraxis2:"}) {
                    if (ImGui::BeginMenu(prefix)) {
                        const int count = std::string(prefix).starts_with("axis") ? 6 : 32;
                        for (int axis = 0; axis < count; ++axis)
                            for (const auto *direction : {"", "+", "-"})
                                option(std::string(prefix) + std::to_string(axis) + direction);
                        ImGui::EndMenu();
                    }
                }
                if (ImGui::BeginMenu("Raw buttons / shifter")) {
                    for (int i = 0; i < 32; ++i) {
                        option("physical:" + std::to_string(i));
                        option("physical2:" + std::to_string(i));
                        option("joybutton:" + std::to_string(i));
                        option("joybutton2:" + std::to_string(i));
                        option("pedalbutton:" + std::to_string(i));
                        option("pedalbutton2:" + std::to_string(i));
                        option("shifterbutton:" + std::to_string(i));
                        option("shifterbutton2:" + std::to_string(i));
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("Player 2 buttons")) {
                    for (const auto *name :
                         {"GamepadFaceDown", "GamepadFaceRight", "GamepadFaceLeft", "GamepadFaceUp", "GamepadBack",
                          "GamepadStart", "GamepadL1", "GamepadR1", "GamepadL3", "GamepadR3", "GamepadDpadUp",
                          "GamepadDpadDown", "GamepadDpadLeft", "GamepadDpadRight"})
                        option(std::string("pad2:") + name);
                    ImGui::EndMenu();
                }
                ImGui::EndPopup();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Clear")) {
                _pendingBindings[key] = "";
                cancelCapture();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Default")) {
                _pendingBindings.erase(key);
                cancelCapture();
            }
            ImGui::PopID();
        }
        if (capabilities.nativeControls == NativeControls::kSynced) {
            ImGui::SeparatorText("Native controls (experimental)");
            const auto engine = _config.get(_bindingsTarget, "engine");
            const char *scope =
                engine == "unreal"
                    ? "Synchronize keyboard controls with the game's own Controls page on launch and return. The "
                      "mouse, joystick and keypad keep the game's bindings, and keys bound to anything else stay "
                      "taken."
                : engine == "stgenerations"
                    ? "Synchronize the away team and starship keys with the game's own Controls screen on launch "
                      "and return. Keypad keys keep the game's bindings; Mouse Look takes only the left or right "
                      "button."
                : engine == "nfs"
                    ? "Synchronize NFS III's 13 keyboard keys with its own Controls menu on launch and return. Each "
                      "takes one key; an arrow and its keypad digit are one key to the game. Digits, F keys and Shift, "
                      "which its menu refuses, can't be synced. The game's controller settings stay its own."
                : engine == "sith"
                    ? "Synchronize keyboard controls with the Controls page of the game's Setup on launch and return, for "
                      "the player the game last used. Keys the launcher can't name, the mouse and the joystick "
                      "keep the game's bindings, and keys bound to anything else stay taken."
                : engine == "age"
                    ? "Synchronize keyboard controls with the game's own Controls options on launch, when its "
                      "options are saved, and on return. Each control holds at most two keys; controller choice, "
                      "calibration and replay keys stay the game's."
                    : "Synchronize supported base-game controls on launch and return. Mods and opaque native "
                      "commands are excluded.";
            ImGui::TextWrapped("%s Save pending binding edits before choosing an authority.", scope);
            const bool enabled = _config.get(_bindingsTarget, "native_binding_sync") == "1";
            const auto request = _config.bindingAuthority(_bindingsTarget);
            if (!request.empty())
                ImGui::TextWrapped("Pending next launch: %s", request.c_str());
            const auto outcome = _config.bindingSyncOutcome(_bindingsTarget);
            if (!outcome.empty())
                ImGui::TextWrapped("Last session result: %s", outcome.c_str());
            if (enabled && request.empty()) {
                auto &reviews = _config.bindingConflictReviews;
                if (const auto it = reviews.find(_bindingsTarget); it != reviews.end()) {
                    auto &review = it->second;
                    std::vector<input::Action> enrolled;
                    for (const auto &action : actions)
                        if (review.baseline.count(input::bindingKey(action)))
                            enrolled.push_back(action);
                    const auto conflicts =
                        input::reconcileBindings(enrolled, review.baseline, review.launcher, review.native).conflicts;
                    ImGui::TextWrapped(
                        "Choose authority for each divergent action. Choices apply on the next base-game "
                        "session and are discarded if the reviewed values change.");
                    for (const auto &action : actions) {
                        const auto key = input::bindingKey(action);
                        if (!conflicts.count(key))
                            continue;
                        ImGui::PushID(key.c_str());
                        ImGui::TextUnformatted(action.label.c_str());
                        const auto l = input::encodeBindings(review.launcher.at(key));
                        const auto n = input::encodeBindings(review.native.at(key));
                        ImGui::TextWrapped("Launcher: %s | Native: %s", l.empty() ? "Unbound" : l.c_str(),
                                           n.empty() ? "Unbound" : n.c_str());
                        if (ImGui::Button("Keep launcher")) {
                            review.choices[key] = input::BindingSyncAuthority::kLauncher;
                            review.confirmed = false;
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Keep native")) {
                            review.choices[key] = input::BindingSyncAuthority::kNative;
                            review.confirmed = false;
                        }
                        if (const auto choice = review.choices.find(key); choice != review.choices.end())
                            ImGui::TextUnformatted(choice->second == input::BindingSyncAuthority::kLauncher
                                                       ? "Selected: launcher"
                                                       : "Selected: native");
                        ImGui::PopID();
                    }
                    if (ImGui::Button("Clear conflict choices")) {
                        review.choices.clear();
                        review.confirmed = false;
                    }
                    if (!conflicts.empty() && review.choices.size() == conflicts.size() &&
                        ImGui::Button("Confirm resolution for next launch"))
                        review.confirmed = true;
                    if (review.confirmed)
                        ImGui::TextUnformatted("Resolution queued for next base-game launch.");
                    ImGui::TextWrapped("Selections are temporary; save binding edits before selecting authority.");
                }
            }
            auto requestSync = [&](const std::string &authority) {
                const auto previous = _config;
                _config.set(_bindingsTarget, "native_binding_sync", "1");
                _config.unset(_bindingsTarget, "native_binding_sync_request");
                if (Error err = _config.save()) {
                    _config = previous;
                    _bindingError = err.message;
                } else {
                    _config.bindingConflictReviews.erase(_bindingsTarget);
                    _config.queueBindingAuthority(_bindingsTarget, authority);
                    _inputBindingsOpen = false;
                    cancelCapture();
                }
            };
            if (ImGui::Button("Import native controls..."))
                ImGui::OpenPopup("Confirm native controls");
            if (ImGui::BeginPopupModal("Confirm native controls", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::TextWrapped("On next launch, prefer supported native bindings over saved launcher bindings. "
                                   "Unsupported actions are preserved. Unsaved editor changes are discarded.");
                if (ImGui::Button("Confirm import")) {
                    requestSync("native");
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Export launcher controls..."))
                ImGui::OpenPopup("Confirm launcher controls");
            if (ImGui::BeginPopupModal("Confirm launcher controls", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::TextWrapped("On next launch, prefer explicitly saved target bindings for supported actions. "
                                   "Occupied or unsupported native keys cause rejection. Unsaved edits are discarded.");
                if (ImGui::Button("Confirm export")) {
                    requestSync("launcher");
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            if (enabled && ImGui::Button("Disable native synchronization")) {
                const auto previous = _config;
                _config.bindingConflictReviews.erase(_bindingsTarget);
                _config.takeBindingAuthority(_bindingsTarget);
                _config.unset(_bindingsTarget, "native_binding_sync");
                _config.unset(_bindingsTarget, "native_binding_sync_request");
                if (Error err = _config.save()) {
                    _config = previous;
                    _bindingError = err.message;
                }
            }
        }
        const auto ownControls = _config.get(_bindingsTarget, "engine");
        if ((ownControls == "unreal" || ownControls == "stgenerations" || ownControls == "nfs" ||
             ownControls == "sith") &&
            capabilities.nativeControls == NativeControls::kSynced &&
            _config.get(_bindingsTarget, "native_binding_sync") != "1") {
            ImGui::SeparatorText("The game's own controls");
            ImGui::TextWrapped(
                "%s The rest keep the keys the game's own settings give them.",
                ownControls == "unreal"
                    ? "Actions set here can't be changed on the game's Controls page, which lists them while it's open."
                    : "Actions set here take over from the game's own controls menu, which still shows its own keys "
                      "for them.");
        }
        if (ImGui::Button("Reset all defaults")) {
            _pendingBindings.clear();
            cancelCapture();
        }
        ImGui::SameLine();
        if (ImGui::Button("Save")) {
            const auto previous = _config;
            for (const auto &action : actions) {
                const auto key = keyFor(action);
                if (const auto it = _pendingBindings.find(key); it != _pendingBindings.end())
                    _config.set(_bindingsTarget, key, it->second);
                else
                    _config.unset(_bindingsTarget, key);
            }
            if (Error err = _config.save()) {
                _config = previous;
                _bindingError = err.message;
            } else {
                _inputBindingsOpen = false;
                cancelCapture();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            _inputBindingsOpen = false;
            cancelCapture();
        }
    } else {
        cancelCapture();
    }
    ImGui::End();
    if (!_inputBindingsOpen)
        cancelCapture();
}

void Launcher::drawGameplaySettings(const std::string &section, const std::string &engineId,
                                    const GameplayCapabilities *capabilities) {
    ImGui::SeparatorText("Controller assignments");
    const auto profiles = decodeCollections(_config.get(Config::kGlobalSection, "controller_profiles"));
    for (int player = 0; player < 2; ++player) {
        GameOption profile{player == 0 ? settings::kControllerProfile : settings::kSecondControllerProfile,
                           "Player " + std::to_string(player + 1) + " profile",
                           "Reusable calibration; native defaults preserve existing controls.",
                           true,
                           {{"default", "Game defaults"}}};
        for (const auto &name : profiles)
            profile.choices.emplace_back(name, name);
        drawSetting(section, engineId, profile);
        GameOption device{player == 0 ? settings::kControllerDevice : settings::kSecondControllerDevice,
                          "Player " + std::to_string(player + 1) + " device",
                          "Explicit devices remain inactive when disconnected.",
                          true,
                          {{"auto", "Automatic"}, {"disabled", "Disabled"}}};
        const auto connected = SdlSystem::controllerDevices();
        device.choices.insert(device.choices.end(), connected.begin(), connected.end());
        const auto saved = _config.get(section, device.key);
        if (!saved.empty() && std::none_of(device.choices.begin(), device.choices.end(),
                                           [&](const auto &choice) { return choice.first == saved; }))
            device.choices.emplace_back(saved, saved + " (disconnected)");
        drawSetting(section, engineId, device);
        for (const bool pedals : {true, false}) {
            GameOption auxiliary{pedals ? settings::kPedalDevice[player] : settings::kShifterDevice[player],
                                 "Player " + std::to_string(player + 1) + (pedals ? " pedals" : " shifter"),
                                 "Explicit raw joystick assignment. Duplicate auxiliary assignments remain inactive.",
                                 true,
                                 {{"disabled", "Disabled"}}};
            for (const auto &choice : SdlSystem::controllerDevices(true))
                if (std::none_of(connected.begin(), connected.end(),
                                 [&](const auto &primary) { return primary.first == choice.first; }))
                    auxiliary.choices.push_back(choice);
            const auto selected = _config.get(section, auxiliary.key);
            if (!selected.empty() && std::none_of(auxiliary.choices.begin(), auxiliary.choices.end(),
                                                  [&](const auto &choice) { return choice.first == selected; }))
                auxiliary.choices.emplace_back(selected, selected + " (unavailable)");
            drawSetting(section, engineId, auxiliary);
        }
        ImGui::PushID(player);
        if (ImGui::TreeNode("Transmission setup")) {
            if (player != 0 || (engineId != "age" && engineId != "nfs"))
                ImGui::TextWrapped(
                    "Shared profile only: this player/engine does not yet consume transmission settings.");
            GameOption mode{settings::kTransmissionMode[player],
                            "Transmission mode",
                            "Shared transmission configuration; engine support is being integrated.",
                            true,
                            {{"native", "Game defaults"}, {"sequential", "Sequential"}, {"hpattern", "H-pattern"}}};
            drawSetting(section, engineId, mode);
            const auto transmission = settings::transmissionProfile(_config.settingsFor(section), player);
            if (engineId == "nfs" && player == 0) {
                ImGui::TextWrapped(
                    "The guest game must support and bind direct gear controls. Sequential/manual mode is selected in the game.");
                if (transmission.mode == settings::TransmissionMode::kHPattern)
                    ImGui::TextWrapped(
                        "H-pattern reserves virtual button 1 (reverse), 2–9 (gears 1–8), and 12 (clutch switch). Existing bindings are retained but inactive. Buttons 10–11 and POV remain available. No new guest clutch physics are provided.");
            }
            if (transmission.mode == settings::TransmissionMode::kHPattern) {
                GameOption clutch{settings::kClutchRequired[player],
                                  "Require clutch",
                                  "Require calibrated clutch travel for a gear change in supporting engines.",
                                  true,
                                  {{"0", "No"}, {"1", "Yes"}}};
                drawSetting(section, engineId, clutch);
                GameOption threshold{settings::kClutchThreshold[player],
                                     "Clutch threshold",
                                     "Minimum clutch depression for gear changes.",
                                     true,
                                     {{"0.25", "25%"}, {"0.5", "50%"}, {"0.75", "75%"}, {"1", "100%"}}};
                drawSetting(section, engineId, threshold);
                GameOption selectorMode{settings::shifterAxisModeKey(player),
                                        "Selector type",
                                        "Buttons or calibrated analogue positions.",
                                        true,
                                        {{"0", "Buttons"}, {"1", "Axes"}}};
                drawSetting(section, engineId, selectorMode);
                if (transmission.axisMode) {
                    for (int a = 0; a < 2; ++a) {
                        GameOption axis{settings::shifterAxisKey(player, a),
                                        a ? "Second selector axis" : "First selector axis",
                                        "Choose the physical shifter axis.",
                                        true,
                                        {{"-1", "Unassigned"}}};
                        for (int i = 0; i < 32; ++i)
                            axis.choices.emplace_back(std::to_string(i), "Axis " + std::to_string(i));
                        drawSetting(section, engineId, axis);
                    }
                    drawSetting(
                        section, engineId,
                        {settings::shifterToleranceKey(player),
                         "Position tolerance",
                         "Maximum distance from calibrated position on each axis.",
                         true,
                         {{"0.05", "0.05"}, {"0.1", "0.10"}, {"0.15", "0.15"}, {"0.2", "0.20"}, {"0.3", "0.30"}}});
                    const auto effective = _config.settingsFor(section);
                    const auto current = settings::transmissionProfile(effective, player);
                    const auto it = effective.find(settings::kShifterDevice[player]);
                    const auto shifter = it == effective.end() ? std::string{} : it->second;
                    int uses = 0;
                    for (int other = 0; other < 2; ++other)
                        for (const auto *role : {settings::kPedalDevice[other], settings::kShifterDevice[other]}) {
                            const auto found = effective.find(role);
                            if (found != effective.end() && found->second == shifter)
                                ++uses;
                        }
                    std::vector<float> axes;
                    uint32_t buttons = 0;
                    const int x = current.positionAxis[0];
                    const int y = current.positionAxis[1];
                    const bool ready = !shifter.empty() && shifter != "disabled" && shifter != "auto" && uses == 1 &&
                                       std::none_of(connected.begin(), connected.end(),
                                                    [&](const auto &d) { return d.first == shifter; }) &&
                                       SdlSystem::inspectController(shifter, axes, buttons) && x >= 0 &&
                                       x < int(axes.size()) && y < int(axes.size()) && x != y &&
                                       std::isfinite(axes[x]) && (y < 0 || std::isfinite(axes[y]));
                    const auto captureIdentity =
                        section + "\n" + settings::shifterCalibrationIdentity(effective, player);
                    const int frame = ImGui::GetFrameCount();
                    auto &capture = _shifterCapture[player];
                    if (!ready || _shifterCaptureIdentity[player] != captureIdentity ||
                        _shifterCaptureFrame[player] != frame - 1)
                        capture.reset();
                    _shifterCaptureIdentity[player] = captureIdentity;
                    _shifterCaptureFrame[player] = frame;
                    if (ready)
                        capture.sample(axes[x], y < 0 ? 0.0f : axes[y]);
                    float captureX = 0;
                    float captureY = 0;
                    const bool stable = ready && capture.average(current.tolerance * .5f, captureX, captureY);
                    ImGui::TextWrapped(
                        "Hold each gear or neutral steady for eight samples before capturing. Recalibrate all positions after changing axes.");
                    if (ready && !stable)
                        ImGui::TextDisabled("Waiting for stable position...");
                    for (int selector = 0; selector < 10; ++selector) {
                        ImGui::PushID(selector);
                        const auto key = settings::shifterPositionKey(player, selector);
                        const auto label = selector == 9   ? std::string("Neutral")
                                           : selector == 0 ? std::string("Reverse")
                                                           : "Gear " + std::to_string(selector);
                        ImGui::Text("%s: %s", label.c_str(),
                                    current.positionSet[selector] ? "Calibrated" : "Unassigned");
                        ImGui::SameLine();
                        ImGui::BeginDisabled(!stable);
                        if (ImGui::SmallButton("Capture position")) {
                            const auto before = _config;
                            _config.set(section, key, std::to_string(captureX) + "," + std::to_string(captureY));
                            _config.set(section, settings::shifterCalibrationKey(player, selector),
                                        settings::shifterCalibrationIdentity(effective, player));
                            if (Error err = _config.save()) {
                                _config = before;
                                _status = err.message;
                            }
                        }
                        ImGui::EndDisabled();
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Clear position")) {
                            const auto before = _config;
                            _config.set(section, key, "");
                            _config.set(section, settings::shifterCalibrationKey(player, selector), "");
                            if (Error err = _config.save()) {
                                _config = before;
                                _status = err.message;
                            }
                        }
                        ImGui::PopID();
                    }
                    if (!current.valid)
                        ImGui::TextWrapped(
                            "Incomplete, stale or overlapping positions: recapture or clear invalid positions.");
                } else
                    for (int selector = 0; selector < 9; ++selector) {
                        const auto key = settings::gearButtonKey(player, selector);
                        GameOption gear{
                            key,
                            selector ? "Gear " + std::to_string(selector) : "Reverse gear",
                            "Physical button on the assigned standalone shifter; duplicate buttons are invalid.",
                            true,
                            {{"-1", "Unassigned"}}};
                        for (int button = 0; button < 32; ++button)
                            gear.choices.emplace_back(std::to_string(button), "Button " + std::to_string(button));
                        drawSetting(section, engineId, gear);
                        ImGui::PushID(selector);
                        const auto effective = _config.settingsFor(section);
                        const auto assigned = effective.find(settings::kShifterDevice[player]);
                        const std::string shifter = assigned == effective.end() ? "" : assigned->second;
                        int uses = 0;
                        for (int other = 0; other < 2; ++other)
                            for (const auto *role : {settings::kPedalDevice[other], settings::kShifterDevice[other]}) {
                                const auto it = effective.find(role);
                                if (it != effective.end() && it->second == shifter)
                                    ++uses;
                            }
                        const bool eligible = !shifter.empty() && shifter != "disabled" && shifter != "auto" &&
                                              uses == 1 &&
                                              std::none_of(connected.begin(), connected.end(),
                                                           [&](const auto &d) { return d.first == shifter; });
                        ImGui::BeginDisabled(!eligible);
                        if (ImGui::SmallButton("Capture gear button...")) {
                            _gearCaptureSection = section;
                            _gearCaptureDevice = shifter;
                            _gearCaptureSelector = selector;
                            _gearCaptureArmed = false;
                            _gearCaptureMessage.clear();
                            ImGui::OpenPopup("Capture gear");
                        }
                        ImGui::EndDisabled();
                        if (ImGui::BeginPopupModal("Capture gear", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                            ImGui::TextWrapped("Return the assigned shifter to neutral, then engage the desired gear.");
                            std::vector<float> axes;
                            uint32_t buttons = 0;
                            const bool ready = eligible && _gearCaptureSection == section &&
                                               _gearCaptureDevice == shifter && _gearCaptureSelector == selector &&
                                               SdlSystem::inspectController(shifter, axes, buttons);
                            const int captured = settings::captureGearButton(ready, buttons, _gearCaptureArmed);
                            if (!ready)
                                ImGui::TextDisabled("Assigned shifter unavailable or changed.");
                            else if (!_gearCaptureArmed)
                                ImGui::TextDisabled("Waiting for neutral.");
                            else
                                ImGui::TextDisabled("Ready; engage a single gear.");
                            if (captured >= 0) {
                                bool duplicate = false;
                                for (int other = 0; other < 9; ++other)
                                    if (other != selector && transmission.gearButton[other] == captured)
                                        duplicate = true;
                                if (duplicate)
                                    _gearCaptureMessage = "Button is assigned to another gear. Release and retry.";
                                else {
                                    const auto before = _config;
                                    _config.set(section, key, std::to_string(captured));
                                    if (Error err = _config.save()) {
                                        _config = before;
                                        _gearCaptureMessage = err.message;
                                    } else
                                        ImGui::CloseCurrentPopup();
                                }
                            }
                            if (!_gearCaptureMessage.empty())
                                ImGui::TextWrapped("%s", _gearCaptureMessage.c_str());
                            if (ImGui::Button("Cancel"))
                                ImGui::CloseCurrentPopup();
                            ImGui::EndPopup();
                        }
                        ImGui::PopID();
                    }
                if (!transmission.axisMode) {
                    if (!transmission.valid)
                        ImGui::TextWrapped("Duplicate gear buttons: selection disabled until corrected.");
                    ImGui::TextDisabled("Release all assigned gear selectors for neutral.");
                }
            }
            ImGui::TreePop();
        }
        if (ImGui::SmallButton("Identify controller...")) {
            _identifySection = section;
            _identifyKey = device.key;
            _identifyArmed = false;
            ImGui::OpenPopup("Identify controller");
        }
        if (ImGui::BeginPopupModal("Identify controller", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("Release all controller buttons, then press a button on the desired controller.");
            const auto detected = SdlSystem::identifyController();
            if (detected.empty())
                _identifyArmed = true;
            if (_identifyArmed && !detected.empty()) {
                const auto before = _config;
                _config.set(_identifySection, _identifyKey, detected);
                if (Error err = _config.save()) {
                    _config = before;
                    _status = err.message;
                }
                ImGui::CloseCurrentPopup();
            }
            if (ImGui::Button("Cancel"))
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (ImGui::Button("Manage controller profiles..."))
        _controllerProfilesOpen = true;
    if (ImGui::Button("Monitor assigned controllers...")) {
        _assignedMonitorTarget = section;
        for (auto &filter : _assignedFilter)
            filter.reset();
        _assignedPreview[0] = {};
        _assignedPreview[1] = {};
        _assignedMonitorOpen = true;
    }
    if (capabilities && capabilities->actionBindings && ImGui::Button("Configure game actions...")) {
        _bindingsTarget = section;
        _pendingBindings.clear();
        _bindingCapture.clear();
        _bindingError.clear();
        if (const auto *meta = findEngine(engineId))
            for (const auto &action : meta->inputActions(_config.get(section, "gameid"))) {
                const auto key = "binding." + action.context + "." + action.id;
                if (_config.has(section, key))
                    _pendingBindings[key] = _config.get(section, key);
            }
        _inputBindingsOpen = true;
    }
    ImGui::SeparatorText("Gameplay and audio output");
    drawSetting(section, engineId,
                {settings::kScreenshotKey,
                 "Screenshot shortcut",
                 "Capture the displayed game frame as a PNG. The chosen shortcut is reserved by Reluva.",
                 true,
                 {{"F12", "F12"}, {"F11", "F11"}, {"PrintScreen", "Print Screen"}, {"off", "Disabled"}}});
    GameOption output{settings::kAudioDevice,
                      "Playback device",
                      "Applied at game startup. Missing or unavailable devices fall back to the system default.",
                      true,
                      {{"", "System default"}}};
    int count = 0;
    if (auto *devices = SDL_GetAudioPlaybackDevices(&count)) {
        for (int i = 0; i < count; ++i) {
            const char *name = SDL_GetAudioDeviceName(devices[i]);
            if (name && *name && std::none_of(output.choices.begin(), output.choices.end(), [&](const auto &choice) {
                    return choice.first == name;
                }))
                output.choices.emplace_back(name, name);
        }
        SDL_free(devices);
    }
    const auto configured = _config.get(section, settings::kAudioDevice);
    if (!configured.empty() && std::none_of(output.choices.begin(), output.choices.end(),
                                            [&](const auto &choice) { return choice.first == configured; }))
        output.choices.emplace_back(configured, configured + " (unavailable)");
    drawSetting(section, engineId, output);
    if (!capabilities) {
        ImGui::TextWrapped(
            "Manual pause and custom frame rate limits are available in Game Settings only for verified games.");
        return;
    }
    if (capabilities->manualPause)
        drawSetting(section, engineId,
                    {settings::kManualPause,
                     "Manual pause (Pause/Break)",
                     "Suspend gameplay only when the engine permits it.",
                     false,
                     {}});
    if (capabilities->maximumSafeFps >= 15) {
        GameOption fps{settings::kFpsLimit,
                       "Maximum FPS",
                       "Presentation cap within the supported range; VSync and native pacing may run slower.",
                       true,
                       {{"0", "Engine default"}}};
        for (int rate : {15, 30, 45, 50, 60, 75, 85, 90, 100, 120, 144, 165, 240, 360})
            if (rate >= capabilities->minimumSafeFps && rate <= capabilities->maximumSafeFps)
                fps.choices.emplace_back(std::to_string(rate), std::to_string(rate) + " FPS");
        drawSetting(section, engineId, fps);
    } else if (!capabilities->fpsRestriction.empty()) {
        ImGui::TextWrapped("%s", capabilities->fpsRestriction.c_str());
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
    const auto work = ImGui::GetMainViewport()->WorkSize;
    ImGui::SetNextWindowSize(
        ImVec2(layout::dialogExtent(460 * scale, work.x), layout::dialogExtent(560 * scale, work.y)),
        ImGuiCond_FirstUseEver);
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
        const auto *meta = findEngine(engineId);
        const auto capabilities =
            meta ? meta->gameplayCapabilities(_config.get(_gameSettingsTarget, "gameid")) : GameplayCapabilities{};
        drawGameplaySettings(_gameSettingsTarget, engineId, &capabilities);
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
            saveSetting(section, o.key, std::nullopt);
        }
        for (const auto &[v, text] : o.choices)
            if (ImGui::Selectable((text + "##" + v).c_str(), set && _config.get(section, o.key) == v)) {
                saveSetting(section, o.key, v);
            }
        ImGui::EndCombo();
    }
}

bool Launcher::matchesLibraryFilter(const std::string &target) const {
    if (_librarySearch[0] &&
        fs::toLower(_config.get(target, "description", target)).find(fs::toLower(_librarySearch)) == std::string::npos)
        return false;
    if (_favouritesOnly && !isFavourite(_config, target))
        return false;
    if (!_activeCollection.empty()) {
        const auto memberships = decodeCollections(_config.get(target, "collections"));
        if (std::find(memberships.begin(), memberships.end(), _activeCollection) == memberships.end())
            return false;
    }
    const auto details = gameDetails(_config.get(target, "engine"), _config.get(target, "gameid"));
    for (const auto &[key, value] : _libraryFilters) {
        if (value.empty())
            continue;
        std::string actual;
        if (key == "engine")
            actual = _config.get(target, "engine");
        else if (key == "status")
            actual = gameAvailable(target) ? "Available" : "Missing";
        else if (auto it = details.find(key); it != details.end())
            actual = it->second;
        if (actual.empty())
            actual = "Unknown";
        if (actual != value)
            return false;
    }
    return true;
}

void Launcher::drawLibraryToolbar(const std::vector<std::string> &targets) {
    const float scale = ImGui::GetStyle().FontScaleDpi;
    const bool wrapToolbar = ImGui::GetContentRegionAvail().x < 310 * scale;
    ImGui::SetNextItemWidth(wrapToolbar ? -1.0f
                                        : std::max(70.0f * scale, ImGui::GetContentRegionAvail().x - 155 * scale));
    if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) &&
        ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_F))
        ImGui::SetKeyboardFocusHere();
    ImGui::InputTextWithHint("##library_search", "Search games... (Ctrl+F)", _librarySearch, sizeof(_librarySearch));
    if (ImGui::IsItemDeactivatedAfterEdit())
        saveLibraryFilters();
    if (!wrapToolbar)
        ImGui::SameLine();
    const bool filtered = _favouritesOnly || !_activeCollection.empty() ||
                          std::any_of(_libraryFilters.begin(), _libraryFilters.end(),
                                      [](const auto &entry) { return !entry.second.empty(); });
    if (ImGui::Button(filtered ? "Filters *" : "Filters"))
        ImGui::OpenPopup("library_filters");
    if (ImGui::BeginPopup("library_filters")) {
        bool changed = ImGui::Checkbox("Favourites only", &_favouritesOnly);
        if (ImGui::BeginCombo("Collection", _activeCollection.empty() ? "All games" : _activeCollection.c_str())) {
            if (ImGui::Selectable("All games", _activeCollection.empty())) {
                _activeCollection.clear();
                changed = true;
            }
            for (const auto &collection : _collections)
                if (ImGui::Selectable(collection.c_str(), _activeCollection == collection)) {
                    _activeCollection = collection;
                    changed = true;
                }
            ImGui::EndCombo();
        }
        const std::pair<const char *, const char *> filters[] = {
            {"Genre", "genre"},         {"Developer", "developer"},
            {"Publisher", "publisher"}, {"Release year", "release_year"},
            {"Theme", "theme"},         {"Engine", "engine"},
            {"Installation", "status"}};
        for (const auto &[label, key] : filters) {
            std::set<std::string> values;
            for (const auto &target : targets) {
                std::string value;
                if (std::string_view(key) == "engine")
                    value = _config.get(target, "engine");
                else if (std::string_view(key) == "status")
                    value = gameAvailable(target) ? "Available" : "Missing";
                else {
                    const auto details = gameDetails(_config.get(target, "engine"), _config.get(target, "gameid"));
                    if (auto it = details.find(key); it != details.end())
                        value = it->second;
                }
                values.insert(value.empty() ? "Unknown" : value);
            }
            auto &selected = _libraryFilters[key];
            if (ImGui::BeginCombo(label, selected.empty() ? "All" : selected.c_str())) {
                if (ImGui::Selectable("All", selected.empty())) {
                    selected.clear();
                    changed = true;
                }
                for (const auto &value : values)
                    if (ImGui::Selectable(value.c_str(), selected == value)) {
                        selected = value;
                        changed = true;
                    }
                ImGui::EndCombo();
            }
        }
        if (ImGui::Button("Clear filters")) {
            _libraryFilters.clear();
            _favouritesOnly = false;
            _activeCollection.clear();
            changed = true;
        }
        if (changed)
            saveLibraryFilters();
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("View"))
        ImGui::OpenPopup("library_view");
    if (ImGui::BeginPopup("library_view")) {
        for (const auto &[label, value] :
             {std::pair{"Details", "details"}, {"Compact list", "compact"}, {"Large icons", "icons"}}) {
            if (ImGui::MenuItem(label, nullptr, _libraryView == value)) {
                _libraryView = value;
                ++_tableRevision;
                _config.set(Config::kGlobalSection, "library_view", value);
                _config.save();
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Favourites first", nullptr, &_favouritesFirst)) {
            _config.set(Config::kGlobalSection, "favourites_first", _favouritesFirst ? "1" : "0");
            _config.save();
        }
        if (ImGui::BeginMenu("Sort by")) {
            for (int i = 0; i < kColumnCount; ++i) {
                if (i == kVersion || !_columnVisible[kColumns[i].key])
                    continue;
                if (ImGui::MenuItem(kColumns[i].label, nullptr, _sortColumn == i)) {
                    _sortColumn = i;
                    ++_tableRevision;
                    _config.set(Config::kGlobalSection, "library_sort", kColumns[i].key);
                    _config.save();
                }
            }
            if (ImGui::MenuItem("Ascending", nullptr, _sortAscending)) {
                _sortAscending = true;
                ++_tableRevision;
                _config.set(Config::kGlobalSection, "library_sort_ascending", "1");
                _config.save();
            }
            if (ImGui::MenuItem("Descending", nullptr, !_sortAscending)) {
                _sortAscending = false;
                ++_tableRevision;
                _config.set(Config::kGlobalSection, "library_sort_ascending", "0");
                _config.save();
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Customize columns..."))
            _columnsOpen = true;
        if (ImGui::MenuItem("Manage collections..."))
            _collectionsOpen = true;
        ImGui::EndPopup();
    }
}

void Launcher::saveLibraryFilters() {
    const auto section = Config::kGlobalSection;
    bool changed = false;
    auto store = [&](const std::string &key, const std::string &value) {
        if (_config.get(section, key) != value) {
            _config.set(section, key, value);
            changed = true;
        }
    };
    store("remember_filters", _rememberFilters ? "1" : "0");
    store("library_search",
          _rememberFilters && _librarySearch[0] ? encodeCollections({std::string(_librarySearch) + "\x01"}) : "");
    store("filter_favourites", _rememberFilters && _favouritesOnly ? "1" : "0");
    store("filter_collection", _rememberFilters ? _activeCollection : "");
    for (const char *key : {"genre", "developer", "publisher", "release_year", "theme", "engine", "status"}) {
        const auto it = _libraryFilters.find(key);
        store(std::string("filter_") + key, _rememberFilters && it != _libraryFilters.end() ? it->second : "");
    }
    if (changed)
        if (Error err = _config.save())
            _status = err.message;
}

void Launcher::saveCollections() {
    _config.set(Config::kGlobalSection, "library_collections", encodeCollections(_collections));
    if (Error err = _config.save())
        _status = err.message;
}

void Launcher::drawGameContext(const std::string &target) {
    if (!ImGui::BeginPopupContextItem("game_context"))
        return;
    _selected = target;
    const bool busy = _importRunning || _maintenanceRunning || _moveRunning || _portableMigrationRunning ||
                      _pickState->pending || _importPlan.has_value();
    ImGui::BeginDisabled(busy);
    if (ImGui::MenuItem("Game Settings...")) {
        _gameSettingsTarget = target;
        _gameSettingsOpen = true;
    }
    if (ImGui::MenuItem("More...")) {
        _moreTarget = target;
        _moreOpen = true;
    }
    if (ImGui::MenuItem("Remove..."))
        _removeTarget = target;
    ImGui::EndDisabled();
    ImGui::Separator();
    if (ImGui::MenuItem(isFavourite(_config, target) ? "Remove from favourites" : "Add to favourites")) {
        saveSetting(target, "favourite", isFavourite(_config, target) ? "0" : "1");
    }
    if (ImGui::BeginMenu("Collections")) {
        auto memberships = decodeCollections(_config.get(target, "collections"));
        for (const auto &collection : _collections) {
            const auto it = std::find(memberships.begin(), memberships.end(), collection);
            if (ImGui::MenuItem(collection.c_str(), nullptr, it != memberships.end())) {
                if (it != memberships.end())
                    memberships.erase(it);
                else
                    memberships.push_back(collection);
                saveSetting(target, "collections", encodeCollections(memberships));
            }
        }
        if (ImGui::MenuItem("Manage collections..."))
            _collectionsOpen = true;
        ImGui::EndMenu();
    }
    ImGui::EndPopup();
}

void Launcher::drawCollectionsWindow() {
    if (!_collectionsOpen)
        return;
    const auto work = ImGui::GetMainViewport()->WorkSize;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(
        ImVec2(layout::dialogExtent(400 * scale, work.x), layout::dialogExtent(340 * scale, work.y)),
        ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Collections", &_collectionsOpen)) {
        ImGui::TextWrapped("Create collections, then right-click games to add or remove them. "
                           "Deleting a collection never removes games.");
        ImGui::InputTextWithHint("##collection_name", "Collection name", _collectionName, sizeof(_collectionName));
        ImGui::SameLine();
        if (ImGui::Button("Add")) {
            std::string name = _collectionName;
            const auto first = name.find_first_not_of(" \t");
            if (first != std::string::npos)
                name = name.substr(first, name.find_last_not_of(" \t") - first + 1);
            else
                name.clear();
            if (name.empty() || name.find_first_of("\r\n") != std::string::npos ||
                std::find(_collections.begin(), _collections.end(), name) != _collections.end()) {
                _collectionError = "Enter a unique, non-empty collection name.";
            } else {
                _collections.push_back(name);
                saveCollections();
                _collectionName[0] = 0;
                _collectionError.clear();
            }
        }
        if (!_collectionError.empty())
            ImGui::TextWrapped("%s", _collectionError.c_str());
        for (const auto &collection : _collections) {
            ImGui::PushID(collection.c_str());
            if (ImGui::Selectable(collection.c_str(), _collectionEdit == collection))
                _collectionEdit = collection;
            ImGui::PopID();
        }
        ImGui::BeginDisabled(_collectionEdit.empty());
        if (ImGui::Button("Rename selected collection")) {
            _renameFrom = _collectionEdit;
            SDL_strlcpy(_renameCollection, _renameFrom.c_str(), sizeof(_renameCollection));
            _collectionError.clear();
        }
        if (ImGui::Button("Delete selected collection")) {
            const auto old = _collectionEdit;
            for (const auto &target : _config.targets()) {
                auto memberships = decodeCollections(_config.get(target, "collections"));
                std::erase(memberships, old);
                _config.set(target, "collections", encodeCollections(memberships));
            }
            std::erase(_collections, old);
            if (_activeCollection == old)
                _activeCollection.clear();
            _collectionEdit.clear();
            if (_renameFrom == old)
                _renameFrom.clear();
            saveCollections();
            saveLibraryFilters();
        }
        ImGui::EndDisabled();
        if (!_renameFrom.empty()) {
            ImGui::SeparatorText("Rename collection");
            ImGui::TextWrapped("Renaming %s", _renameFrom.c_str());
            ImGui::InputText("New name", _renameCollection, sizeof(_renameCollection));
            if (ImGui::Button("Save name")) {
                std::string name = _renameCollection;
                const auto first = name.find_first_not_of(" \t");
                name = first == std::string::npos ? "" : name.substr(first, name.find_last_not_of(" \t") - first + 1);
                if (name.empty() || name.find_first_of("\r\n") != std::string::npos ||
                    (name != _renameFrom &&
                     std::find(_collections.begin(), _collections.end(), name) != _collections.end())) {
                    _collectionError = "Enter a unique, non-empty collection name.";
                } else {
                    const auto old = _renameFrom;
                    const auto before = _config;
                    const auto oldCollections = _collections;
                    const auto oldActive = _activeCollection;
                    for (const auto &target : _config.targets()) {
                        auto memberships = decodeCollections(_config.get(target, "collections"));
                        std::replace(memberships.begin(), memberships.end(), old, name);
                        _config.set(target, "collections", encodeCollections(memberships));
                    }
                    std::replace(_collections.begin(), _collections.end(), old, name);
                    if (_activeCollection == old)
                        _activeCollection = name;
                    _config.set(Config::kGlobalSection, "library_collections", encodeCollections(_collections));
                    if (_rememberFilters)
                        _config.set(Config::kGlobalSection, "filter_collection", _activeCollection);
                    if (Error err = _config.save()) {
                        _config = before;
                        _collections = oldCollections;
                        _activeCollection = oldActive;
                        _collectionError = err.message;
                    } else {
                        _collectionEdit = name;
                        _renameFrom.clear();
                        _collectionError.clear();
                    }
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel rename")) {
                _renameFrom.clear();
                _collectionError.clear();
            }
        }
    }
    ImGui::End();
}

void Launcher::drawLibraryIcon(const std::string &target, const std::string &label, float size, bool available) {
    const auto pos = ImGui::GetCursorScreenPos();
    auto *draw = ImGui::GetWindowDrawList();
    const ImVec2 end(pos.x + size, pos.y + size);
    if (auto *texture = gameIcon(target)) {
        draw->AddImage((ImTextureID)(intptr_t)texture, pos, end, ImVec2(0, 0), ImVec2(1, 1),
                       available ? IM_COL32_WHITE : IM_COL32(150, 150, 150, 130));
    } else {
        unsigned hash = 2166136261u;
        for (unsigned char c : _config.get(target, "gameid", target))
            hash = (hash ^ c) * 16777619u;
        const auto color = available
                               ? IM_COL32(70 + (hash & 63), 70 + ((hash >> 8) & 63), 90 + ((hash >> 16) & 63), 255)
                               : IM_COL32(75, 75, 75, 255);
        draw->AddRectFilled(pos, end, color, 3);
        const char initial[] = {label.empty() || static_cast<unsigned char>(label[0]) >= 128
                                    ? '?'
                                    : static_cast<char>(SDL_toupper(static_cast<unsigned char>(label[0]))),
                                0};
        const auto text = ImGui::CalcTextSize(initial);
        draw->AddText(ImVec2(pos.x + (size - text.x) / 2, pos.y + (size - text.y) / 2), IM_COL32_WHITE, initial);
    }
}

void Launcher::drawColumnSettings() {
    if (!_columnsOpen)
        return;
    const auto work = ImGui::GetMainViewport()->WorkSize;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(
        ImVec2(layout::dialogExtent(340 * scale, work.x), layout::dialogExtent(420 * scale, work.y)),
        ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Library columns", &_columnsOpen)) {
        ImGui::TextWrapped("Choose the columns shown in the game list. Name is always visible.");
        for (int i = 0; i < kColumnCount; ++i) {
            const auto &column = kColumns[i];
            ImGui::BeginDisabled(i == kName);
            bool &visible = _columnVisible[column.key];
            if (ImGui::Checkbox(column.label, &visible)) {
                ++_tableRevision;
                _config.set(Config::kGlobalSection, std::string("column_") + column.key, visible ? "1" : "0");
                if (!visible && _sortColumn == i) {
                    _sortColumn = kName;
                    _sortAscending = true;
                    _config.set(Config::kGlobalSection, "library_sort", "name");
                    _config.set(Config::kGlobalSection, "library_sort_ascending", "1");
                }
                _config.save();
                _nextAvailabilityCheck = {};
                _nextSizeScan = {};
            }
            ImGui::EndDisabled();
        }
        ImGui::TextDisabled("Version is display only.");
        if (ImGui::Button("Reset column widths")) {
            for (const auto &column : kColumns) {
                _columnWidths[column.key] = column.width;
                _config.set(Config::kGlobalSection, std::string("column_width_") + column.key,
                            std::to_string(column.width));
            }
            ++_tableRevision;
            if (Error err = _config.save()) {
                _status = err.message;
                _widthsDirty = true;
            } else {
                _widthsDirty = false;
            }
        }
        if (ImGui::Button("Close"))
            _columnsOpen = false;
    }
    ImGui::End();
}

void Launcher::startSizeScan() {
    std::map<std::string, std::filesystem::path> paths;
    for (const auto &name : _config.targets())
        if (gameAvailable(name))
            paths.emplace(name, _config.get(name, "path"));
    _sizeCancel = false;
    _sizeDone = false;
    _sizeResults.clear();
    try {
        _sizeThread = std::thread([this, paths = std::move(paths)] {
            try {
                for (const auto &[name, path] : paths) {
                    if (_sizeCancel)
                        break;
                    std::error_code ec;
                    uint64_t total = 0;
                    std::filesystem::recursive_directory_iterator it(path, ec);
                    std::filesystem::recursive_directory_iterator end;
                    for (; !ec && it != end && !_sizeCancel; it.increment(ec)) {
                        const auto status = it->symlink_status(ec);
                        if (ec)
                            break;
                        if (std::filesystem::is_regular_file(status)) {
                            const auto bytes = it->file_size(ec);
                            if (ec || bytes > std::numeric_limits<uint64_t>::max() - total) {
                                ec = std::make_error_code(std::errc::value_too_large);
                                break;
                            }
                            total += bytes;
                        }
                    }
                    if (!ec && !_sizeCancel)
                        _sizeResults[name] = total;
                }
            } catch (...) {
                _sizeResults.clear();
            }
            _sizeDone = true;
        });
    } catch (const std::exception &) {
        _sizeDone = true;
    }
}

void Launcher::finishSizeScan() {
    if (!_sizeDone)
        return;
    if (_sizeThread.joinable())
        _sizeThread.join();
    _sizeDone = false;
    _installSizes = std::move(_sizeResults);
    _nextSizeScan = std::chrono::steady_clock::now() + std::chrono::minutes(1);
}

void Launcher::drawSettingsWindow() {
    if (!_settingsOpen)
        return;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(460 * scale, ImGui::GetMainViewport()->WorkSize.x),
                                    layout::dialogExtent(560 * scale, ImGui::GetMainViewport()->WorkSize.y)),
                             ImGuiCond_FirstUseEver);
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
    ImGui::SeparatorText("Library preferences");
    if (ImGui::Checkbox("Remember active filters", &_rememberFilters))
        saveLibraryFilters();
    if (ImGui::Button("Customize library columns..."))
        _columnsOpen = true;
    if (ImGui::Button("Manage collections..."))
        _collectionsOpen = true;
    if (ImGui::Button("Manage library folders..."))
        _libraryFoldersOpen = true;
    ImGui::SeparatorText("Launcher preferences");
    drawAppearanceSettings();
    drawDesktopSettings();
    ImGui::SeparatorText("Library transfer");
    ImGui::BeginDisabled(_pickState->pending || _importRunning || _maintenanceRunning || _moveRunning ||
                         _portableMigrationRunning || _importPlan.has_value());
    if (ImGui::Button("Export Library..."))
        pickMaintenance(Pick::kExportLibrary);
    if (ImGui::GetContentRegionAvail().x > 150 * scale)
        ImGui::SameLine();
    if (ImGui::Button("Import Library..."))
        pickMaintenance(Pick::kImportLibrary);
    ImGui::EndDisabled();
    ImGui::TextWrapped(
        "For individual games, select a game and open Game Settings. Use Tab or controller navigation to move between controls; activate Start to launch.");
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
    drawGameplaySettings(section, engine ? engine->id() : "", nullptr);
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
    if (purpose == Pick::kPatchForGame)
        _pickedGameTarget = _selected;
    static const SDL_DialogFileFilter kFilters[] = {{"Patch installers", "exe"}, {"All files", "*"}};
    _pickState->pending = true;
    _pickFor = purpose;
    SDL_ShowOpenFileDialog(pickFolderCallback, new std::shared_ptr<PickState>(_pickState), _sys.window(), kFilters, 2,
                           nullptr, false);
}

void Launcher::pickExpansion(Pick purpose) {
    if (purpose == Pick::kExpansionForGame)
        _pickedGameTarget = _selected;
    _pickState->pending = true;
    _pickFor = purpose;
    SDL_ShowOpenFolderDialog(pickFolderCallback, new std::shared_ptr<PickState>(_pickState), _sys.window(), nullptr,
                             false);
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

void Launcher::saveLibraryFolders(const std::vector<std::string> &previous, const std::string &previousDefault) {
    const auto before = _config;
    auto stored = [&](const std::string &folder) {
        std::error_code ec;
        const auto relative = std::filesystem::relative(folder, _libraryDir.parent_path(), ec);
        if (!ec && !relative.empty() && !relative.is_absolute() && *relative.begin() != "..")
            return std::string("@data/") + relative.generic_string();
        return folder;
    };
    std::vector<std::string> folders;
    for (const auto &folder : _libraryFolders)
        folders.push_back(stored(folder));
    _config.set(Config::kGlobalSection, "library_folders", encodeCollections(folders));
    _config.set(Config::kGlobalSection, "default_library", stored(_defaultLibrary));
    if (Error err = _config.save()) {
        // A folder left off the list no longer guards its games from
        // uninstall, so the list goes back too.
        _config = before;
        _libraryFolders = previous;
        _defaultLibrary = previousDefault;
        _status = err.message;
    }
}

void Launcher::drawLibraryFolders() {
    if (!_libraryFoldersOpen)
        return;
    const auto work = ImGui::GetMainViewport()->WorkSize;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(
        ImVec2(layout::dialogExtent(540 * scale, work.x), layout::dialogExtent(360 * scale, work.y)),
        ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Library folders", &_libraryFoldersOpen)) {
        ImGui::TextWrapped("All registered games appear together. Choose the default for new imports.");
        const bool busy =
            _pickState->pending || _importRunning || _maintenanceRunning || _moveRunning || _importPlan.has_value();
        ImGui::BeginDisabled(busy);
        int remove = -1;
        for (size_t i = 0; i < _libraryFolders.size(); ++i) {
            const auto &folder = _libraryFolders[i];
            ImGui::PushID(static_cast<int>(i));
            const bool selected = maintenance::sameFolder(folder, _defaultLibrary);
            if (ImGui::RadioButton("Default", selected)) {
                const auto previousDefault = _defaultLibrary;
                _defaultLibrary = folder;
                saveLibraryFolders(_libraryFolders, previousDefault);
            }
            ImGui::SameLine();
            std::error_code ec;
            ImGui::TextWrapped("%s%s", folder.c_str(), std::filesystem::is_directory(folder, ec) ? "" : " (offline)");
            ImGui::BeginDisabled(maintenance::sameFolder(folder, _libraryDir));
            if (ImGui::SmallButton("Remove from list"))
                remove = static_cast<int>(i);
            ImGui::EndDisabled();
            ImGui::Separator();
            ImGui::PopID();
        }
        if (remove >= 0) {
            const auto previous = _libraryFolders;
            const auto previousDefault = _defaultLibrary;
            if (maintenance::sameFolder(_libraryFolders[remove], _defaultLibrary))
                _defaultLibrary = _libraryDir.string();
            _libraryFolders.erase(_libraryFolders.begin() + remove);
            saveLibraryFolders(previous, previousDefault);
        }
        if (ImGui::Button("Add library folder..."))
            pickMaintenance(Pick::kAddLibraryFolder);
        ImGui::TextDisabled("Removing a folder never deletes games or their files.");
        ImGui::EndDisabled();
    }
    ImGui::End();
}

static bool canDeleteInstallation(const Config &config, const std::string &target, const std::filesystem::path &path,
                                  const std::filesystem::path &libraryDir, const auto &libraryFolders) {
    namespace fs = std::filesystem;
    std::error_code ec;
    bool owned = !libraryDir.empty() && config.get(target, "import_owned") == "1" && maintenance::safeTarget(target) &&
                 !path.empty() && fs::is_directory(fs::symlink_status(path, ec)) && !ec;
    if (owned) {
        const auto marker = path / ".reluva-install-owner";
        std::string recorded;
        if (fs::is_regular_file(fs::symlink_status(marker, ec)) && !ec) {
            std::ifstream in(marker);
            std::getline(in, recorded);
        }
        owned = recorded == target;
    }
    if (owned) {
        const auto canonical = fs::weakly_canonical(path, ec);
        owned = !ec && canonical != canonical.root_path() &&
                !maintenance::overlaps(path, libraryDir.parent_path() / "games") &&
                !maintenance::overlaps(path, libraryDir.parent_path() / "icons") &&
                !maintenance::overlaps(path, libraryDir.parent_path() / "reluva.ini") &&
                !maintenance::sameFolder(path, libraryDir);
        for (const auto &folder : libraryFolders) {
            auto root = fs::weakly_canonical(folder, ec);
            if (ec) {
                owned = false;
                break;
            }
            while (!root.empty()) {
                if (maintenance::sameFolder(path, root)) {
                    owned = false;
                    break;
                }
                if (root == root.root_path())
                    break;
                root = root.parent_path();
            }
        }
        for (const auto &other : config.targets())
            if (other != target && maintenance::overlaps(path, config.get(other, "path")))
                owned = false;
        // Reject links and special files rather than risk deleting outside the installation.
        if (owned) {
            for (fs::recursive_directory_iterator it(path, ec), end; !ec && it != end; it.increment(ec)) {
                const auto st = it->symlink_status(ec);
                if (ec || (!fs::is_regular_file(st) && !fs::is_directory(st))) {
                    owned = false;
                    break;
                }
            }
            if (ec)
                owned = false;
        }
    }
    return owned;
}

void Launcher::startMoveGame() {
    stopResumeScan();
    _resumeContext.reset();
    if (_moveRunning || _moveLibrary.empty() || !gameAvailable(_moveTarget) || !maintenance::safeTarget(_moveTarget))
        return;
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path configuredSource = _config.get(_moveTarget, "path");
    if (!fs::is_directory(fs::symlink_status(configuredSource, ec)) || ec) {
        _status = "Source must be an ordinary directory.";
        return;
    }
    _moveSource = fs::weakly_canonical(configuredSource, ec);
    if (ec || _moveSource.empty() || _moveSource == _moveSource.root_path()) {
        _status = "Invalid source directory.";
        return;
    }
    const fs::path root = _moveLibrary;
    if (!fs::is_directory(root, ec)) {
        if (!maintenance::sameFolder(root, _libraryDir)) {
            _status = "Destination library is offline.";
            return;
        }
        fs::create_directories(root, ec);
        if (ec) {
            _status = ec.message();
            return;
        }
    }
    _moveDestination = root / _moveSource.filename();
    if (maintenance::overlaps(_moveSource, _moveDestination) ||
        maintenance::overlaps(_moveSource, _libraryDir.parent_path() / "games") ||
        maintenance::overlaps(_moveSource, _libraryDir.parent_path() / "icons") ||
        maintenance::overlaps(_moveSource, _libraryDir.parent_path() / "reluva.ini") ||
        maintenance::overlaps(_moveDestination, _libraryDir.parent_path() / "games") ||
        maintenance::overlaps(_moveDestination, _libraryDir.parent_path() / "icons") ||
        maintenance::overlaps(_moveDestination, _libraryDir.parent_path() / "reluva.ini")) {
        _status = "Source and destination or personal data overlap.";
        return;
    }
    for (const auto &folder : _libraryFolders)
        if (maintenance::sameFolder(_moveSource, folder)) {
            _status = "Cannot move an entire library root.";
            return;
        }
    for (const auto &target : _config.targets())
        if (target != _moveTarget && (maintenance::overlaps(_moveSource, _config.get(target, "path")) ||
                                      maintenance::overlaps(_moveDestination, _config.get(target, "path")))) {
            _status = "Another game shares the source or destination directory.";
            return;
        }
    if (fs::exists(_moveDestination, ec) || ec) {
        _status = "Destination already exists or cannot be checked.";
        return;
    }
    _moveError.clear();
    _moveCancel = false;
    _moveDone = false;
    _moveRunning = true;
    _moveOpen = false;
    const auto engine = _config.get(_moveTarget, "engine");
    const auto game = _config.get(_moveTarget, "gameid");
    try {
        _moveThread = std::thread([this, engine, game] {
            namespace fs = std::filesystem;
            try {
                const auto stage =
                    _moveDestination.parent_path() /
                    (".reluva-move-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
                if (Error err = maintenance::copyVerifiedInstall(_moveSource, stage, _moveCancel)) {
                    _moveError = err.message;
                } else {
                    const auto *meta = findEngine(engine);
                    if (!meta)
                        _moveError = "Engine unavailable.";
                    else if (Error err = meta->verifyGameFiles(game, stage))
                        _moveError = err.message;
                    if (_moveCancel)
                        _moveError = "Move cancelled.";
                    if (_moveError.empty()) {
                        std::error_code ec;
                        const auto status = fs::symlink_status(_moveDestination, ec);
                        if ((ec && ec != std::errc::no_such_file_or_directory) || fs::exists(status)) {
                            _moveError = "Destination appeared during copying.";
                        } else {
                            ec.clear();
                            fs::rename(stage, _moveDestination, ec);
                            if (ec)
                                _moveError = "Cannot publish verified installation: " + ec.message();
                        }
                    }
                    if (!_moveError.empty()) {
                        // Keep a verified copy available for recovery instead of deleting it.
                        _moveError += " Copy retained at " + stage.string();
                    }
                }
            } catch (const std::exception &e) {
                _moveError = e.what();
            } catch (...) {
                _moveError = "Move failed unexpectedly.";
            }
            _moveDone = true;
        });
    } catch (const std::exception &e) {
        _moveRunning = false;
        _moveOpen = true;
        _status = e.what();
    }
}

void Launcher::finishMoveGame() {
    if (!_moveDone)
        return;
    if (_moveThread.joinable())
        _moveThread.join();
    _moveDone = false;
    _moveRunning = false;
    // A cancel that came after the copy was published is too late to
    // stop it: the move worked, and the new place has to be recorded.
    if (!_moveError.empty()) {
        _maintenanceMessage = _moveError + " Original installation retained.";
    } else if (!_config.hasSection(_moveTarget) ||
               !maintenance::sameFolder(_config.get(_moveTarget, "path"), _moveSource)) {
        _maintenanceMessage = "Game location changed during copying. Both installations retained.";
    } else {
        const auto old = _config.values(_moveTarget);
        const bool owned = canDeleteInstallation(_config, _moveTarget, _moveSource, _libraryDir, _libraryFolders);
        if (!owned)
            _config.unset(_moveTarget, "import_owned");
        desktop::setInstallPath(_config, _moveTarget, _moveDestination, _libraryDir.parent_path());
        if (Error err = _config.save()) {
            _config.removeSection(_moveTarget);
            for (const auto &[key, value] : old)
                _config.set(_moveTarget, key, value);
            _maintenanceMessage = "Could not save new location: " + err.message + ". Both copies retained.";
        } else {
            // A source can change while copying; never delete files based on a stale verification.
            _maintenanceMessage = "Game location updated. Original files retained at " + _moveSource.string();
            _listOptions.erase(_moveTarget);
            _optionsFor.clear();
            _installSizes.erase(_moveTarget);
            _nextSizeScan = {};
            _nextAvailabilityCheck = {};
        }
    }
    _maintenanceResultOpen = true;
}

void Launcher::drawMoveGame() {
    if (_moveOpen) {
        ImGui::OpenPopup("Move game");
        if (ImGui::BeginPopupModal("Move game", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("Move %s to another library?",
                               _config.get(_moveTarget, "description", _moveTarget).c_str());
            ImGui::TextWrapped("The destination will be copied and verified. Original files will be retained.");
            if (ImGui::BeginCombo("Destination", _moveLibrary.empty() ? "Choose library" : _moveLibrary.c_str())) {
                for (const auto &folder : _libraryFolders)
                    if (ImGui::Selectable(folder.c_str(), folder == _moveLibrary))
                        _moveLibrary = folder;
                ImGui::EndCombo();
            }
            ImGui::BeginDisabled(_moveLibrary.empty());
            if (ImGui::Button("Move")) {
                startMoveGame();
                if (!_moveOpen)
                    ImGui::CloseCurrentPopup();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) {
                _moveOpen = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
    if (_moveRunning) {
        ImGui::OpenPopup("Moving game");
        if (ImGui::BeginPopupModal("Moving game", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Copying and verifying files...");
            ImGui::BeginDisabled(_moveCancel);
            if (ImGui::Button("Cancel"))
                _moveCancel = true;
            ImGui::EndDisabled();
            ImGui::EndPopup();
        }
    } else if (ImGui::IsPopupOpen("Moving game") && ImGui::BeginPopupModal("Moving game")) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void Launcher::startUpdateCheck(bool manual) {
    if (_updateRunning)
        return;
    _updateRunning = true;
    _updateSuccess = false;
    _updateManual = manual;
    _updateCancel = false;
    _updateDone = false;
    try {
        _updateThread = std::thread([this] {
            try {
                _updateResult = desktop::checkUpdates(_updateAvailable, _updateSuccess, &_updateCancel);
            } catch (const std::exception &e) {
                _updateAvailable = false;
                _updateSuccess = false;
                _updateResult = e.what();
            } catch (...) {
                _updateAvailable = false;
                _updateSuccess = false;
                _updateResult = "Update check failed unexpectedly.";
            }
            _updateDone = true;
        });
    } catch (const std::exception &e) {
        _updateResult = e.what();
        _updateAvailable = false;
        _updateDone = true;
        finishUpdateCheck();
    }
}

void Launcher::finishUpdateCheck() {
    if (!_updateDone)
        return;
    if (_updateThread.joinable())
        _updateThread.join();
    _updateDone = false;
    _updateRunning = false;
    _updateMessage = _updateResult;
    _updateNotice = _updateManual || _updateAvailable;
    const auto now =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    desktop::recordUpdateCheck(_config, now, _updateMessage, _updateSuccess);
    if (Error err = _config.save())
        _status = "Could not save update history: " + err.message;
}

void Launcher::saveDiagnosticReport(const std::string &target) {
    const auto data = _libraryDir.parent_path();
    std::vector<sysinfo::ReportPart> parts;
    if (!target.empty() && _config.hasSection(target)) {
        std::string settings;
        // The launcher's own state (searches, collections, window places)
        // says nothing about a game's problem, and can be personal.
        const auto launcherState = [](const std::string &key) {
            for (const char *prefix :
                 {"library_", "filter_", "launcher_", "last_selected", "sidebar_", "update_", "column_", "discord_"})
                if (key.rfind(prefix, 0) == 0)
                    return true;
            return false;
        };
        for (const auto &[key, value] : _config.settingsFor(target))
            if (!launcherState(key))
                settings += "  " + key + " = " + value + "\n";
        parts.push_back({"Game settings (" + target + ")", settings});
        std::string detection;
        const auto engine = _config.get(target, "engine");
        const auto *meta = findEngine(engine);
        if (!meta)
            detection = "  No engine " + engine + " in this build.\n";
        else
            for (const auto &found : meta->detect(_config.get(target, "path")))
                detection += "  " + found.gameId + ": " + found.description +
                             (found.language.empty() ? "" : ", " + found.language) + "\n";
        parts.push_back({"What detection finds in its folder now", detection});
        // Its newest run, and the launcher's messages around it.
        constexpr size_t kLogBytes = 512 * 1024;
        if (maintenance::safeTarget(target)) {
            const auto logs = runLogs(data / "logs" / target);
            if (!logs.empty())
                parts.push_back({"Its latest run (" + logs.front().filename().string() + ")",
                                 readLogTail(logs.front(), kLogBytes)});
        }
    }
    constexpr size_t kMainLogBytes = 256 * 1024;
    parts.push_back({"reluva.log, this start", readLogTail(data / "reluva.log", kMainLogBytes)});
    parts.push_back(
        {"reluva-previous.log, the start before", readLogTail(data / "reluva-previous.log", kMainLogBytes)});
    const char *home = SDL_GetUserFolder(SDL_FOLDER_HOME);
    const auto text = sysinfo::report(sysinfo::gather(_sys.renderer(), data), parts, home ? home : "");
    std::filesystem::path written;
    if (Error err = sysinfo::saveReport(data / "reports", text, std::time(nullptr), &written)) {
        _maintenanceMessage = err.message;
        _maintenanceFolder.clear();
    } else {
        _maintenanceMessage = "Saved " + written.string() +
                              ". Your home folder and account name are hidden in it, and nothing was sent anywhere: "
                              "read it, then attach it to a bug report yourself.";
        _maintenanceFolder = written.parent_path();
    }
    _maintenanceResultOpen = true;
}

bool Launcher::saveSetting(const std::string &section, const std::string &key,
                           const std::optional<std::string> &value) {
    const bool had = _config.has(section, key);
    const auto old = _config.get(section, key);
    if (value)
        _config.set(section, key, *value);
    else
        _config.unset(section, key);
    if (Error err = _config.save()) {
        if (had)
            _config.set(section, key, old);
        else
            _config.unset(section, key);
        _status = "Not saved: " + err.message;
        return false;
    }
    return true;
}

void Launcher::drawSystemInformation() {
    if (!_systemInfoOpen)
        return;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(620 * scale, ImGui::GetMainViewport()->WorkSize.x),
                                    layout::dialogExtent(520 * scale, ImGui::GetMainViewport()->WorkSize.y)),
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("System Information", &_systemInfoOpen)) {
        if (ImGui::Button("Copy"))
            SDL_SetClipboardText(sysinfo::text(_systemInfo).c_str());
        ImGui::SameLine();
        // Controllers and displays come and go while the launcher is open.
        if (ImGui::Button("Refresh"))
            _systemInfo = sysinfo::gather(_sys.renderer(), _libraryDir.parent_path());
        ImGui::SameLine();
        if (ImGui::Button("Save Diagnostic Report"))
            saveDiagnosticReport({});
        if (ImGui::BeginChild("system_info", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
            for (const auto &section : _systemInfo) {
                ImGui::SeparatorText(section.title.c_str());
                if (ImGui::BeginTable(section.title.c_str(), 2, ImGuiTableFlags_SizingStretchProp)) {
                    ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 150 * scale);
                    ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
                    for (const auto &[label, value] : section.fields) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextDisabled("%s", label.c_str());
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextWrapped("%s", value.c_str());
                    }
                    ImGui::EndTable();
                }
            }
        }
        ImGui::EndChild();
    }
    ImGui::End();
}

void Launcher::drawLogViewer() {
    if (!_logsOpen || !maintenance::safeTarget(_logsTarget))
        return;
    namespace fs = std::filesystem;
    const auto folder = _libraryDir.parent_path() / "logs" / _logsTarget;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(760 * scale, ImGui::GetMainViewport()->WorkSize.x),
                                    layout::dialogExtent(500 * scale, ImGui::GetMainViewport()->WorkSize.y)),
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Logs", &_logsOpen)) {
        ImGui::TextWrapped("%s", _config.get(_logsTarget, "description", _logsTarget).c_str());
        const auto logs = runLogs(folder);
        if (logs.empty()) {
            ImGui::TextDisabled("No logs yet. Each time the game is played it writes one; the newest five are kept.");
            ImGui::End();
            return;
        }
        if (std::find(logs.begin(), logs.end(), _logChosen) == logs.end())
            _logChosen = logs.front();
        // 2026-12-13_20-05-09-2 reads as "2026-12-13 20:05:09 (2)".
        const auto label = [&](const fs::path &log) {
            auto stem = log.stem().string();
            std::string text = stem.substr(0, 10) + " " + stem.substr(11, 8);
            std::replace(text.begin() + 11, text.end(), '-', ':');
            if (stem.size() > 19)
                text += " (" + stem.substr(20) + ")";
            return log == logs.front() ? text + ", the latest" : text;
        };
        ImGui::SetNextItemWidth(260 * scale);
        if (ImGui::BeginCombo("Run", label(_logChosen).c_str())) {
            for (const auto &log : logs)
                if (ImGui::Selectable(label(log).c_str(), log == _logChosen))
                    _logChosen = log;
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("Refresh"))
            _logLoaded.clear();
        if (_logChosen != _logLoaded) {
            // Enough for any ordinary run; Open Folder has the rest of a huge one.
            constexpr size_t kShownBytes = 4 * 1024 * 1024;
            const auto text = readLogTail(_logChosen, kShownBytes, &_logCut);
            _logLines.clear();
            for (size_t start = 0; start < text.size();) {
                auto end = text.find('\n', start);
                if (end == std::string::npos)
                    end = text.size();
                auto line = text.substr(start, end - start);
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                _logLines.push_back(std::move(line));
                start = end + 1;
            }
            _logLoaded = _logChosen;
            _logFilterApplied = "\n"; // no filter is this, so it's made again
        }
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##log_filter", "Show only lines with...", _logFilter, sizeof(_logFilter));
        if (_logFilterApplied != _logFilter) {
            _logFilterApplied = _logFilter;
            _logVisible.clear();
            for (size_t i = 0; i < _logLines.size(); ++i)
                if (!_logFilter[0] || SDL_strcasestr(_logLines[i].c_str(), _logFilter))
                    _logVisible.push_back(i);
        }
        if (ImGui::Button("Copy")) {
            std::string copied;
            for (const auto i : _logVisible)
                copied += _logLines[i] + "\n";
            SDL_SetClipboardText(copied.c_str());
        }
        ImGui::SameLine();
        if (ImGui::Button("Open Folder"))
            if (Error err = maintenance::openFolder(folder))
                _status = err.message;
        ImGui::SameLine();
        if (_logCut)
            ImGui::TextDisabled("A long log: only its end is shown here.");
        else
            ImGui::TextDisabled("%zu of %zu lines", _logVisible.size(), _logLines.size());
        if (ImGui::BeginChild("log_text", ImVec2(0, 0), ImGuiChildFlags_Borders,
                              ImGuiWindowFlags_HorizontalScrollbar)) {
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(_logVisible.size()));
            while (clipper.Step())
                for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
                    ImGui::TextUnformatted(_logLines[_logVisible[static_cast<size_t>(row)]].c_str());
        }
        ImGui::EndChild();
    }
    ImGui::End();
}

void Launcher::drawScreenshotGallery() {
    if (!_screenshotsOpen || !maintenance::safeTarget(_screenshotsTarget))
        return;
    namespace fs = std::filesystem;
    const auto folder = _libraryDir.parent_path() / "games" / _screenshotsTarget / "screenshots";
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(720 * scale, ImGui::GetMainViewport()->WorkSize.x),
                                    layout::dialogExtent(480 * scale, ImGui::GetMainViewport()->WorkSize.y)),
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Screenshots", &_screenshotsOpen)) {
        ImGui::TextWrapped("%s", _config.get(_screenshotsTarget, "description", _screenshotsTarget).c_str());
        std::error_code ec;
        std::vector<fs::path> files;
        if (fs::is_directory(fs::symlink_status(folder, ec)) && !ec) {
            for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
                const auto &entry = *it;
                std::error_code statusError;
                if (fs::is_regular_file(entry.symlink_status(statusError)) && !statusError &&
                    entry.path().extension() == ".png")
                    files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end(), std::greater<fs::path>{});
        if (files.empty())
            ImGui::TextDisabled("No screenshots yet.");
        if (std::find(files.begin(), files.end(), _screenshotSelected) == files.end()) {
            _screenshotSelected = files.empty() ? fs::path{} : files.front();
            _screenshotDelete = false;
        }
        if (ImGui::Button("Open folder")) {
            if (Error err = maintenance::openFolder(folder))
                _status = err.message;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(_screenshotSelected.empty());
        if (ImGui::Button("Delete selected..."))
            _screenshotDelete = true;
        ImGui::EndDisabled();
        const float footer = 2 * ImGui::GetFrameHeightWithSpacing();
        ImGui::BeginChild("screenshot_list", ImVec2(220 * scale, -footer), ImGuiChildFlags_Borders);
        for (const auto &file : files)
            if (ImGui::Selectable(file.filename().string().c_str(), file == _screenshotSelected)) {
                _screenshotSelected = file;
                _screenshotDelete = false;
            }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("screenshot_image", ImVec2(0, -footer), ImGuiChildFlags_Borders);
        if (_screenshotSelected != _screenshotLoaded) {
            if (_screenshotPreview)
                SDL_DestroyTexture(_screenshotPreview);
            _screenshotPreview = nullptr;
            _screenshotLoaded = _screenshotSelected;
            if (!_screenshotLoaded.empty()) {
                const auto size = fs::file_size(_screenshotLoaded, ec);
                if (!ec && size >= 24 && size <= 128ULL * 1024 * 1024) {
                    std::ifstream in(_screenshotLoaded, std::ios::binary);
                    std::vector<uint8_t> bytes(static_cast<size_t>(size));
                    if (in.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(size))) {
                        auto be32 = [&](size_t offset) {
                            return (uint32_t(bytes[offset]) << 24) | (uint32_t(bytes[offset + 1]) << 16) |
                                   (uint32_t(bytes[offset + 2]) << 8) | bytes[offset + 3];
                        };
                        const uint32_t w = be32(16);
                        const uint32_t h = be32(20);
                        if (bytes[0] == 137 && bytes[1] == 80 && bytes[2] == 78 && bytes[3] == 71 && w && h &&
                            uint64_t(w) * h <= 32ULL * 1024 * 1024) {
                            image::Image decoded;
                            if (!image::decode(bytes, decoded)) {
                                _screenshotPreview = SDL_CreateTexture(_sys.renderer(), SDL_PIXELFORMAT_RGBA32,
                                                                       SDL_TEXTUREACCESS_STATIC, decoded.w, decoded.h);
                                if (_screenshotPreview && !SDL_UpdateTexture(_screenshotPreview, nullptr,
                                                                             decoded.rgba.data(), decoded.w * 4)) {
                                    SDL_DestroyTexture(_screenshotPreview);
                                    _screenshotPreview = nullptr;
                                }
                            }
                        }
                    }
                }
            }
        }
        if (_screenshotPreview) {
            float w = 0;
            float h = 0;
            if (SDL_GetTextureSize(_screenshotPreview, &w, &h) && w > 0 && h > 0) {
                const auto avail = ImGui::GetContentRegionAvail();
                const float fit = std::max(0.01f, std::min(avail.x / w, avail.y / h));
                ImGui::Image((ImTextureID)(intptr_t)_screenshotPreview, ImVec2(w * fit, h * fit));
            }
        } else if (!_screenshotSelected.empty()) {
            ImGui::TextWrapped("Preview unavailable. Open the screenshot folder to view the file.");
        }
        ImGui::EndChild();
        if (_screenshotDelete) {
            ImGui::TextUnformatted("Permanently delete this screenshot?");
            if (ImGui::Button("Confirm deletion")) {
                ec.clear();
                if (std::find(files.begin(), files.end(), _screenshotSelected) != files.end() &&
                    fs::is_regular_file(fs::symlink_status(_screenshotSelected, ec)) && !ec &&
                    fs::remove(_screenshotSelected, ec) && !ec)
                    _screenshotSelected.clear();
                else
                    _status = "Could not delete screenshot.";
                _screenshotDelete = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel deletion"))
                _screenshotDelete = false;
        }
    }
    ImGui::End();
}

void Launcher::drawResetConfirmation() {
    if (_resetTarget.empty())
        return;
    if (!_config.hasSection(_resetTarget)) {
        _resetTarget.clear();
        return;
    }
    ImGui::OpenPopup("Reset settings?");
    const float width =
        layout::dialogExtent(480 * ImGui::GetStyle().FontScaleDpi, ImGui::GetMainViewport()->WorkSize.x);
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0), ImVec2(width, FLT_MAX));
    if (!ImGui::BeginPopupModal("Reset settings?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::TextWrapped("%s", _config.get(_resetTarget, "description", _resetTarget).c_str());
    ImGui::TextWrapped("Its settings, controls, window size and controller choices go back to the defaults: the "
                       "engine's and Reluva's own.");
    ImGui::TextWrapped("Kept: where it's installed, its play time and when it was added, favourite and collections, "
                       "and the shortcuts made for it. Its saved games and its own settings files aren't touched.");
    if (ImGui::Button("Reset")) {
        const auto before = _config;
        const auto removed = maintenance::resetGameSettings(_config, _resetTarget);
        if (Error err = _config.save()) {
            _config = before;
            _status = "Settings were not reset: " + err.message;
        } else {
            _status = removed.empty()
                          ? "Nothing to reset: " + _resetTarget + " already uses the defaults."
                          : "Reset " + std::to_string(removed.size()) + " settings of " + _resetTarget + ".";
            _listOptions.erase(_resetTarget);
            if (_bindingsTarget == _resetTarget)
                _pendingBindings.clear();
        }
        _resetTarget.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        _resetTarget.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Launcher::drawRemoveConfirmation() {
    if (_removeTarget.empty())
        return;
    if (!_config.hasSection(_removeTarget)) {
        _removeTarget.clear();
        return;
    }
    namespace fs = std::filesystem;
    const auto target = _removeTarget;
    const fs::path path = _config.get(target, "path");
    std::error_code ec;
    const bool owned = canDeleteInstallation(_config, target, path, _libraryDir, _libraryFolders);
    ImGui::OpenPopup("Remove game?");
    if (!ImGui::BeginPopupModal("Remove game?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::TextWrapped("%s", _config.get(target, "description", target).c_str());
    ImGui::TextWrapped("Saved games will not be deleted, and its play time comes back if it's added again.");
    if (owned)
        ImGui::TextWrapped("Reluva imported this installation. You may also delete its installed files.");
    std::vector<fs::path> shortcuts;
    for (const char *key : {"desktop_shortcut", "menu_entry"})
        if (const auto recorded = _config.get(target, key); !recorded.empty() && fs::exists(fs::path(recorded), ec))
            shortcuts.push_back(fs::path(recorded));
    if (!shortcuts.empty()) {
        ImGui::Checkbox("Also delete the shortcuts Reluva made for it:", &_removeShortcuts);
        ImGui::Indent();
        for (const auto &shortcut : shortcuts)
            ImGui::TextWrapped("%s", shortcut.string().c_str());
        ImGui::Unindent();
    }
    const bool busy = _importRunning || _maintenanceRunning || _moveRunning || _portableMigrationRunning ||
                      _pickState->pending || _importPlan.has_value();
    ImGui::BeginDisabled(busy);
    const bool entryOnly = ImGui::Button("Remove from library only");
    bool uninstall = false;
    if (owned)
        uninstall = ImGui::Button("Uninstall game and remove from library");
    ImGui::EndDisabled();
    if (entryOnly || uninstall) {
        stopResumeScan();
        _resumeContext.reset();
        if (uninstall && !canDeleteInstallation(_config, target, path, _libraryDir, _libraryFolders)) {
            _status = "Installation ownership or directory safety changed. No files deleted.";
            ImGui::EndPopup();
            return;
        }
        fs::path recovery;
        auto cleanRecovery = [&] {
            std::error_code cleanup;
            fs::remove(recovery / "original-path.txt", cleanup);
            if (!cleanup)
                fs::remove(recovery, cleanup);
            return cleanup;
        };
        if (uninstall) {
            // Reserve a sibling directory, then detach the installation before
            // changing the library. No installed files have been deleted yet.
            const auto absolute = fs::absolute(path, ec);
            if (!ec) {
                recovery = absolute.parent_path() /
                           (".reluva-uninstall-" +
                            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
                if (!fs::create_directory(recovery, ec)) {
                    _status = "Cannot reserve uninstall recovery directory.";
                    ImGui::EndPopup();
                    return;
                }
                // Leave a human-readable recovery record before detaching files.
                std::ofstream record(recovery / "original-path.txt");
                record << absolute.string() << '\n';
                record.close();
                if (!record) {
                    cleanRecovery();
                    _status = "Cannot write uninstall recovery record.";
                    ImGui::EndPopup();
                    return;
                }
                fs::rename(absolute, recovery / "installation", ec);
                if (ec)
                    cleanRecovery();
            }
            if (ec) {
                _status = "Cannot stage installation for removal: " + ec.message();
                ImGui::EndPopup();
                return;
            }
        }
        const auto before = _config;
        // Retain a non-library record for reattaching the saved target ID later.
        const auto section = Config::engineSection("removed-targets");
        _config.set(section, target,
                    encodeCollections({_config.get(target, "engine"), _config.get(target, "gameid"), path.string()}));
        maintenance::keepPlayHistory(_config, target);
        _config.removeSection(target);
        if (Error err = _config.save()) {
            _config = before;
            _status = err.message;
            if (uninstall) {
                fs::rename(recovery / "installation", path, ec);
                if (ec)
                    _status += "; recover installation from " + recovery.string();
                else if (cleanRecovery())
                    _status += "; recovery directory retained at " + recovery.string();
            }
        } else {
            std::string cleanupWarning;
            // Only once the game is gone from the settings, so a failed save
            // leaves its shortcuts as well as its entry.
            if (_removeShortcuts)
                for (const auto &shortcut : shortcuts)
                    if (Error err = desktop::removeShortcut(shortcut, desktop::shortcutFolders())) {
                        SDL_Log("%s", err.message.c_str());
                        cleanupWarning += " " + err.message + ".";
                    }
            if (uninstall) {
                ec.clear();
                fs::remove_all(recovery / "installation", ec);
                if (!ec)
                    ec = cleanRecovery();
                if (ec)
                    cleanupWarning += " Uninstall cleanup incomplete; remaining files at " + recovery.string();
            }
            // Keep textures alive until the frame has finished; the target ID can be reused.
            _available.erase(target);
            _installSizes.erase(target);
            _addons.erase(target);
            _listOptions.erase(target);
            _optionsFor.clear();
            _nextSizeScan = {};
            _nextAvailabilityCheck = {};
            if (_selected == target)
                _selected.clear();
            if (_lastSelected == target)
                _lastSelected.clear();
            _status = uninstall ? "Game uninstalled. Saved games retained."
                                : "Removed from library. Files and saves retained.";
            _status += cleanupWarning;
            _removeTarget.clear();
            ImGui::CloseCurrentPopup();
        }
    }
    if (ImGui::Button("Cancel")) {
        _removeTarget.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Launcher::drawPortableMigration(bool &quit) {
    if (_portableChoiceOpen) {
        ImGui::OpenPopup("Enable portable mode");
        if (ImGui::BeginPopupModal("Enable portable mode", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped(
                "Copy the current profile, saves, cached icons and internally stored games to portable data? External games stay linked. Original data is retained.");
            if (ImGui::Button("Migrate existing data")) {
                saveLibraryFilters();
                saveLibraryFolders(_libraryFolders, _defaultLibrary);
                for (const auto &[key, width] : _columnWidths)
                    _config.set(Config::kGlobalSection, "column_width_" + key, std::to_string(width));
                if (Error err = _config.save()) {
                    _status = err.message;
                } else {
                    _portableChoiceOpen = false;
                    _portableMigrationRunning = true;
                    // A save during the copy would be missing from it, or fail its check.
                    _config.freeze("Settings can't be changed while they're copied to portable data.");
                    _portableCancel = false;
                    _portableDone = false;
                    _portableError.clear();
                    const auto source = _libraryDir.parent_path();
                    try {
                        _portableThread = std::thread([this, source] {
                            try {
                                if (Error err = desktop::migrateToPortable(source, _portableCancel))
                                    _portableError = err.message;
                            } catch (const std::exception &e) {
                                _portableError = e.what();
                            } catch (...) {
                                _portableError = "Portable migration failed unexpectedly.";
                            }
                            _portableDone = true;
                        });
                        ImGui::CloseCurrentPopup();
                    } catch (const std::exception &e) {
                        _portableMigrationRunning = false;
                        _config.thaw();
                        _portableChoiceOpen = true;
                        _status = e.what();
                    }
                }
            }
            if (ImGui::Button("Use portable data without migration")) {
                if (Error err = desktop::setPortableMode(true))
                    _status = err.message;
                else {
                    _portableChoiceOpen = false;
                    _portableRestartRequired = true;
                    ImGui::CloseCurrentPopup();
                }
            }
            if (ImGui::Button("Cancel")) {
                _portableChoiceOpen = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
    if (_portableMigrationRunning) {
        ImGui::OpenPopup("Migrating portable data");
        if (ImGui::BeginPopupModal("Migrating portable data", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Copying and verifying data. Original files are retained.");
            if (_portableDone) {
                if (_portableThread.joinable())
                    _portableThread.join();
                _portableMigrationRunning = false;
                _portableDone = false;
                if (_portableError.empty()) {
                    _portableRestartRequired = true;
                    // The portable copy is the one the next start reads.
                    _config.freeze("Restart Reluva to change settings: they now live in the portable data.");
                } else {
                    _config.thaw();
                    _maintenanceMessage = _portableError;
                    _maintenanceResultOpen = true;
                }
                ImGui::CloseCurrentPopup();
            } else {
                ImGui::BeginDisabled(_portableCancel);
                if (ImGui::Button("Cancel"))
                    _portableCancel = true;
                ImGui::EndDisabled();
            }
            ImGui::EndPopup();
        }
    }
    if (_portableRestartRequired) {
        ImGui::OpenPopup("Restart required");
        if (ImGui::BeginPopupModal("Restart required", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped(
                "The data directory has been changed for the next startup. Close and reopen Reluva to continue.");
            if (ImGui::Button("Exit Reluva"))
                quit = true;
            ImGui::EndPopup();
        }
    }
}

void Launcher::applyAppearance() {
    auto &style = ImGui::GetStyle();
    style = ImGuiStyle{};
    _systemTheme = SDL_GetSystemTheme();
    const bool light = _theme == "light" || (_theme == "system" && _systemTheme == SDL_SYSTEM_THEME_LIGHT);
    if (light)
        ImGui::StyleColorsLight(&style);
    else
        ImGui::StyleColorsDark(&style);
    if (_theme == "custom") {
        auto color = [](const float *rgb, float alpha = 1.0f) { return ImVec4(rgb[0], rgb[1], rgb[2], alpha); };
        auto &c = style.Colors;
        c[ImGuiCol_WindowBg] = color(_customBackground);
        c[ImGuiCol_ChildBg] = c[ImGuiCol_PopupBg] = color(_customPanel);
        c[ImGuiCol_Text] = color(_customText);
        c[ImGuiCol_TextDisabled] = color(_customText, 0.5f);
        c[ImGuiCol_Button] = color(_customButton);
        c[ImGuiCol_ButtonHovered] = color(_customAccent, 0.85f);
        c[ImGuiCol_ButtonActive] = color(_customAccent);
        c[ImGuiCol_Header] = color(_customSelection);
        c[ImGuiCol_HeaderHovered] = color(_customSelection, 0.8f);
        c[ImGuiCol_HeaderActive] = color(_customAccent);
        c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = color(_customAccent);
        c[ImGuiCol_FrameBg] = color(_customPanel);
        c[ImGuiCol_FrameBgHovered] = color(_customSelection, 0.7f);
        c[ImGuiCol_FrameBgActive] = color(_customSelection);
        c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = color(_customPanel);
        c[ImGuiCol_SeparatorHovered] = c[ImGuiCol_SeparatorActive] = color(_customAccent);
    }
    style.WindowRounding = 6;
    style.ChildRounding = 4;
    style.FrameRounding = 4;
    style.PopupRounding = 5;
    style.GrabRounding = 3;
    style.ScrollbarRounding = 5;
    style.ItemSpacing = ImVec2(8, 6);
    style.FramePadding = ImVec2(8, 5);
    const float scale = _dpiScale * _interfaceScale;
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
}

void Launcher::drawAppearanceSettings() {
    if (!ImGui::CollapsingHeader("Appearance"))
        return;
    bool changed = false;
    if (ImGui::BeginCombo("Theme", _theme.c_str())) {
        for (const auto &[label, value] :
             {std::pair{"Dark", "dark"}, {"Light", "light"}, {"System", "system"}, {"Custom", "custom"}})
            if (ImGui::Selectable(label, _theme == value)) {
                _theme = value;
                changed = true;
            }
        ImGui::EndCombo();
    }
    const std::pair<const char *, float *> palette[] = {
        {"accent", _customAccent}, {"background", _customBackground}, {"text", _customText},
        {"panel", _customPanel},   {"selection", _customSelection},   {"button", _customButton}};
    if (_theme == "custom") {
        for (const auto &[key, rgb] : palette)
            changed |= ImGui::ColorEdit3(key, rgb);
        const float ratio =
            std::min({layout::contrast(_customText, _customBackground), layout::contrast(_customText, _customPanel),
                      layout::contrast(_customText, _customButton), layout::contrast(_customText, _customSelection)});
        ImGui::Text("Minimum text contrast: %.2f:1", ratio);
        if (ratio < 4.5f)
            ImGui::TextWrapped("Some custom colours may be difficult to read. Aim for at least 4.5:1 contrast.");
        if (ImGui::Button("Reset custom colours")) {
            const float defaults[][3] = {{.26f, .52f, .85f}, {.08f, .09f, .11f}, {.94f, .94f, .94f},
                                         {.12f, .13f, .16f}, {.19f, .36f, .62f}, {.20f, .30f, .45f}};
            for (size_t i = 0; i < 6; ++i)
                std::copy_n(defaults[i], 3, palette[i].second);
            changed = true;
        }
    }
    int percent = static_cast<int>(_interfaceScale * 100 + 0.5f);
    if (ImGui::SliderInt("Interface scale", &percent, 75, 200, "%d%%")) {
        _interfaceScale = percent / 100.0f;
        changed = true;
    }
    ImGui::TextWrapped("Interface scale is relative to display DPI and does not change game resolution.");
    if (ImGui::Button("Reset interface scale")) {
        _interfaceScale = 1.0f;
        changed = true;
    }
    if (ImGui::Button("Reset sidebar width")) {
        _sidebarWidth = 240.0f;
        changed = true;
    }
    if (changed) {
        _appearanceDirty = true;
        const auto section = Config::kGlobalSection;
        _config.set(section, "launcher_theme", _theme);
        _config.set(section, "interface_scale", std::to_string(_interfaceScale));
        _config.set(section, "sidebar_width", std::to_string(_sidebarWidth));
        for (const auto &[key, rgb] : palette)
            for (int i = 0; i < 3; ++i)
                _config.set(section, std::string("theme_") + key + "_" + std::to_string(i), std::to_string(rgb[i]));
        if (Error err = _config.save())
            _status = err.message;
    }
    if (ImGui::Checkbox("Minimise launcher to system tray", &_minimizeToTray)) {
        _config.set(Config::kGlobalSection, "minimize_to_tray", _minimizeToTray ? "1" : "0");
        if (Error err = _config.save())
            _status = err.message;
    }
}

void Launcher::rememberLauncherWindow() {
    const auto flags = SDL_GetWindowFlags(_sys.window());
    if (_trayHidden || (flags & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIDDEN)))
        return;
    _windowMaximized = (flags & SDL_WINDOW_MAXIMIZED) != 0;
    if (_windowMaximized)
        return;
    int w = 0;
    int h = 0;
    int x = 0;
    int y = 0;
    if (SDL_GetWindowSize(_sys.window(), &w, &h) && w > 0 && h > 0) {
        _windowW = w;
        _windowH = h;
    }
    if (SDL_GetWindowPosition(_sys.window(), &x, &y)) {
        _windowX = x;
        _windowY = y;
        _windowPositionValid = true;
    }
}

void Launcher::restoreLauncherWindow() {
    SDL_RestoreWindow(_sys.window());
    SDL_Rect bounds{};
    SDL_DisplayID display = SDL_GetPrimaryDisplay();
    if (_windowPositionValid) {
        SDL_Point point{_windowX + std::max(0, _windowW / 2), _windowY + std::max(0, _windowH / 2)};
        const auto candidate = SDL_GetDisplayForPoint(&point);
        if (candidate)
            display = candidate;
    }
    if (_windowW > 0 && _windowH > 0 && SDL_GetDisplayUsableBounds(display, &bounds)) {
        const int w = std::min(std::max(320, _windowW), bounds.w);
        const int h = std::min(std::max(240, _windowH), bounds.h);
        SDL_SetWindowSize(_sys.window(), w, h);
        if (_windowPositionValid)
            SDL_SetWindowPosition(_sys.window(), std::clamp(_windowX, bounds.x, bounds.x + bounds.w - w),
                                  std::clamp(_windowY, bounds.y, bounds.y + bounds.h - h));
    }
    if (_windowMaximized)
        SDL_MaximizeWindow(_sys.window());
    SDL_SyncWindow(_sys.window());
}

void Launcher::saveLauncherSession() {
    const auto section = Config::kGlobalSection;
    _config.set(section, "last_selected", _lastSelected);
    _config.set(section, "launcher_w", std::to_string(_windowW));
    _config.set(section, "launcher_h", std::to_string(_windowH));
    _config.set(section, "launcher_x", std::to_string(_windowX));
    _config.set(section, "launcher_y", std::to_string(_windowY));
    _config.set(section, "launcher_position_valid", _windowPositionValid ? "1" : "0");
    _config.set(section, "launcher_maximized", _windowMaximized ? "1" : "0");
    _config.set(section, "sidebar_width", std::to_string(_sidebarWidth));
    if (Error err = _config.save())
        _status = err.message;
}

bool Launcher::hideToTray() {
    if (_trayHidden)
        return true;
    // Do not hide the only way to cancel an ongoing file operation.
    if (_pickState->pending || _importRunning || _maintenanceRunning || _moveRunning || _portableMigrationRunning ||
        _portableRestartRequired || _importPlan)
        return false;
    SDL_Surface *icon = SDL_CreateSurface(24, 24, SDL_PIXELFORMAT_RGBA32);
    if (icon) {
        SDL_FillSurfaceRect(icon, nullptr, SDL_MapSurfaceRGBA(icon, 35, 79, 140, 255));
        SDL_Rect stem{6, 5, 3, 14};
        SDL_Rect arm{9, 5, 8, 3};
        SDL_Rect leg{9, 11, 8, 3};
        const auto white = SDL_MapSurfaceRGBA(icon, 255, 255, 255, 255);
        SDL_FillSurfaceRect(icon, &stem, white);
        SDL_FillSurfaceRect(icon, &arm, white);
        SDL_FillSurfaceRect(icon, &leg, white);
    }
    _tray = SDL_CreateTray(icon, "Reluva");
    if (icon)
        SDL_DestroySurface(icon);
    if (!_tray) {
        _status = "System tray unavailable; using normal minimisation.";
        return false;
    }
    auto *menu = SDL_CreateTrayMenu(_tray);
    auto *restore = menu ? SDL_InsertTrayEntryAt(menu, -1, "Restore Reluva", SDL_TRAYENTRY_BUTTON) : nullptr;
    auto *quit = menu ? SDL_InsertTrayEntryAt(menu, -1, "Quit", SDL_TRAYENTRY_BUTTON) : nullptr;
    if (!restore || !quit) {
        destroyTray();
        _status = "System tray menu unavailable; using normal minimisation.";
        return false;
    }
    SDL_SetTrayEntryCallback(
        restore, [](void *data, SDL_TrayEntry *) { static_cast<Launcher *>(data)->_trayRestore = true; }, this);
    SDL_SetTrayEntryCallback(
        quit, [](void *data, SDL_TrayEntry *) { static_cast<Launcher *>(data)->_trayQuit = true; }, this);
    if (!SDL_HideWindow(_sys.window())) {
        destroyTray();
        return false;
    }
    _trayHidden = true;
    saveLauncherSession();
    return true;
}

void Launcher::destroyTray() {
    if (_tray) {
        SDL_DestroyTray(_tray);
        _tray = nullptr;
    }
    _trayHidden = false;
}

void Launcher::drawDesktopSettings() {
    if (!ImGui::CollapsingHeader("Desktop and updates"))
        return;
    bool portable = desktop::portableMode();
    ImGui::BeginDisabled(_portableMigrationRunning || _portableRestartRequired || _pickState->pending ||
                         _importRunning || _maintenanceRunning || _moveRunning || _importPlan.has_value());
    if (ImGui::Checkbox("Portable mode (restart required)", &portable)) {
        if (portable && !_portableAtStartup)
            _portableChoiceOpen = true;
        else {
            const auto err = desktop::setPortableMode(portable);
            _status = err ? err.message : "Restart Reluva to switch data directories. Existing data was not moved.";
            if (!err)
                _portableRestartRequired = true;
        }
    }
    ImGui::EndDisabled();
    if (portable != _portableAtStartup)
        ImGui::TextWrapped("Restart required. Current session continues using its original data directory.");
    if (kDeveloperKeys) {
        bool developer = developerMode();
        if (ImGui::Checkbox("Developer mode", &developer)) {
            if (saveSetting(Config::kGlobalSection, "developer_mode", developer ? "1" : "0"))
                setDeveloperMode(developer);
            // Engines list their Developer: settings only in developer mode.
            _listOptions.clear();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("The games' debug keys and each game's Developer: settings. In builds for developers "
                              "only.");
    }
    ImGui::Text("Version: %s", desktop::version());
    ImGui::SameLine();
    if (ImGui::SmallButton("System Information...")) {
        _systemInfo = sysinfo::gather(_sys.renderer(), _libraryDir.parent_path());
        _systemInfoOpen = true;
    }
    bool updates = _config.get(Config::kGlobalSection, "check_updates", "1") == "1";
    ImGui::BeginDisabled(!desktop::updateCheckAvailable());
    if (ImGui::Checkbox("Automatically check for updates", &updates)) {
        saveSetting(Config::kGlobalSection, "check_updates", updates ? "1" : "0");
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(_updateRunning || !desktop::updateCheckAvailable());
    if (ImGui::Button("Check for updates"))
        startUpdateCheck(true);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("View releases"))
        SDL_OpenURL("https://github.com/Eldricos/Reluva3D/releases");
    if (_updateRunning)
        ImGui::TextDisabled("Checking...");
    else if (!desktop::updateCheckAvailable())
        ImGui::TextWrapped("%s", desktop::updateCheckMissing());
    else {
        const auto last =
            _updateMessage.empty() ? _config.get(Config::kGlobalSection, "update_check_result") : _updateMessage;
        if (!last.empty())
            ImGui::TextWrapped("Last check: %s", last.c_str());
        ImGui::TextDisabled("Automatic checks: daily; retry after one hour on failure.");
    }
    bool presence = _config.get(Config::kGlobalSection, "discord_presence", "0") == "1" && discord::available();
    ImGui::BeginDisabled(!discord::available());
    if (ImGui::Checkbox("Discord Rich Presence", &presence)) {
        saveSetting(Config::kGlobalSection, "discord_presence", presence ? "1" : "0");
    }
    ImGui::EndDisabled();
    if (!discord::available())
        ImGui::TextWrapped("%s", discord::missing());
    else {
        ImGui::TextWrapped("Shares the game title with the local Discord client while playing.");
        if (presence)
            ImGui::TextWrapped("%s", discord::statusText());
        ImGui::BeginDisabled(!presence);
        bool showTitle = _config.get(Config::kGlobalSection, "discord_title", "1") == "1";
        if (ImGui::Checkbox("Show game title", &showTitle)) {
            saveSetting(Config::kGlobalSection, "discord_title", showTitle ? "1" : "0");
        }
        bool elapsed = _config.get(Config::kGlobalSection, "discord_elapsed", "1") == "1";
        if (ImGui::Checkbox("Show elapsed play time", &elapsed)) {
            saveSetting(Config::kGlobalSection, "discord_elapsed", elapsed ? "1" : "0");
        }
        ImGui::EndDisabled();
    }
}

void Launcher::offerImport(std::vector<ImportPlan> plans, const std::string &source) {
    _patchTarget.clear();
    _importPlan = std::move(plans.front());
    _importSource = source;
    // A new folder in the library, named after the game.
    const std::filesystem::path root = _defaultLibrary.empty() ? _libraryDir : std::filesystem::path(_defaultLibrary);
    std::filesystem::path dest = root / _importPlan->game.gameId;
    std::error_code ec;
    for (int n = 2; std::filesystem::exists(dest, ec); ++n)
        dest = root / (_importPlan->game.gameId + "-" + std::to_string(n));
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
    if (!patching && !_importRunning &&
        ImGui::BeginCombo("Library folder", _importDest.parent_path().string().c_str())) {
        for (const auto &folder : _libraryFolders) {
            if (ImGui::Selectable(folder.c_str(), maintenance::sameFolder(folder, _importDest.parent_path()))) {
                std::error_code ec;
                auto dest = std::filesystem::path(folder) / plan.game.gameId;
                for (int n = 2; std::filesystem::exists(dest, ec) && !ec; ++n)
                    dest = std::filesystem::path(folder) / (plan.game.gameId + "-" + std::to_string(n));
                _importDest = dest;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Spacing();
    if (_importRunning) {
        const uint64_t total = std::max<uint64_t>(_importTotal, 1);
        ImGui::ProgressBar(float(double(_importBytes) / double(total)), ImVec2(-1, 0));
        ImGui::BeginDisabled(_importCancel);
        if (ImGui::Button("Cancel"))
            _importCancel = true;
        ImGui::EndDisabled();
    } else {
        ImGui::BeginDisabled(plan.files.empty() || _pickState->pending);
        if (ImGui::Button(patching ? "Apply" : "Import"))
            startImport();
        ImGui::EndDisabled();
        ImGui::BeginDisabled(_pickState->pending);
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
                _pickState->pending = true;
                _pickFor = Pick::kImportDestination;
                SDL_ShowOpenFolderDialog(pickFolderCallback, new std::shared_ptr<PickState>(_pickState), _sys.window(),
                                         nullptr, false);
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
    if (_importThread.joinable() || !_importPlan)
        return;
    stopResumeScan();
    _resumeContext.reset();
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
    try {
        _importThread = std::thread([this, plan = *_importPlan, dest = _importDest] {
            try {
                Error err = runImport(plan, dest, [this](uint64_t done, uint64_t total) {
                    _importBytes = done;
                    _importTotal = total;
                    return !_importCancel;
                });
                {
                    std::lock_guard lock(_importMutex);
                    _importError = err ? err.message : std::string();
                }
            } catch (const std::exception &e) {
                std::lock_guard lock(_importMutex);
                _importError = e.what();
            } catch (...) {
                std::lock_guard lock(_importMutex);
                _importError = "Import failed unexpectedly.";
            }
            _importDone = true;
        });
    } catch (const std::exception &e) {
        _importRunning = false;
        _status = e.what();
    }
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
        // runImport took back every file it added. The folder was empty or
        // missing at the start, so what's left of it is only the folders
        // made on the way, unless something else wrote there meanwhile.
        if (patched.empty()) {
            std::error_code ec;
            bool onlyFolders = true;
            for (auto it = std::filesystem::recursive_directory_iterator(_importDest, ec);
                 !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
                onlyFolders = onlyFolders && it->is_directory(ec) && !it->is_symlink(ec);
            if (!ec && onlyFolders)
                std::filesystem::remove_all(_importDest, ec);
        }
        if (patched.empty())
            _status = error + "; nothing was added";
        else if (error.find("the replaced files are kept") == std::string::npos)
            _status = error + "; the game is as it was before the patch";
        else
            _status = error;
        return;
    }
    _nextSizeScan = {};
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
            const auto existing = duplicateTarget(g, _importDest.string());
            addGame(g, _importDest.string());
            if (existing.empty() && maintenance::sameFolder(_config.get(_selected, "path"), _importDest)) {
                // Ownership belongs to this target and installation, not to the library root.
                const auto marker = _importDest / ".reluva-install-owner";
                std::error_code ec;
                if (!std::filesystem::exists(marker, ec) && !ec) {
                    std::ofstream out(marker);
                    out << _selected << '\n';
                    out.close();
                    if (out) {
                        _config.set(_selected, "import_owned", "1");
                        if (Error err = _config.save()) {
                            _config.unset(_selected, "import_owned");
                            _status = err.message;
                        }
                    }
                }
            }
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
