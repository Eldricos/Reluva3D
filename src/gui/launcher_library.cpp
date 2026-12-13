// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"
#include "gui/launcher_parts.h"
#include "common/fs.h"
#include "gui/library_layout.h"
#include "gui/library_maintenance.h"

#include <algorithm>
#include <exception>
#include <imgui.h>
#include <limits>
#include <set>
#include <string_view>
#include <utility>

namespace reluva {

using namespace launcher_parts;

namespace launcher_parts {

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

} // namespace launcher_parts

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

} // namespace reluva
