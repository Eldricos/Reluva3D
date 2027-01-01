// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"
#include "gui/launcher_parts.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "common/developer.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/text.h"
#include "engines/registry.h"
#include "gui/desktop_integration.h"
#include "gui/library_layout.h"
#include "gui/library_maintenance.h"
#include "image/image.h"

#include <algorithm>
#include <ctime>
#include <exception>
#include <functional>
#include <fstream>
#include <imgui.h>
#include <utility>
#include <vector>

namespace reluva {

using namespace launcher_parts;

void Launcher::pickMaintenance(Pick purpose) {
    if (libraryBusy())
        return;
    if (purpose == Pick::kBackupGame || purpose == Pick::kRestoreGame)
        _pickedGameTarget = _moreTarget;
    openFolderDialog(purpose);
}

void Launcher::openGameFolder(bool saves) {
    if (!_config.hasSection(_moreTarget) || !maintenance::safeTarget(_moreTarget))
        return;
    std::filesystem::path path = _config.get(_moreTarget, "path");
    if (saves) {
        if (_libraryDir.empty())
            return;
        path = savesRoot() / _moreTarget;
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
    _scanMissing.clear();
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
                _scanResults = maintenance::scanForGames(root, _maintenanceCancel, _maintenanceResult);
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
        std::erase_if(_scanResults, [&](const auto &entry) {
            return !maintenance::duplicateTarget(_config, entry.first, entry.second).empty();
        });
        _scanMissing.clear();
        _scanSelected.clear();
        for (const auto &[game, path] : _scanResults) {
            const MetaEngine *meta = findEngine(game.engineId);
            _scanMissing.push_back(meta ? meta->missingParts(game.gameId, path, {}) : std::string());
            _scanSelected.push_back(_scanMissing.back().empty());
        }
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
        locateTo(_pickedGameTarget, path, true);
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
            err = maintenance::backupGame(_config, _pickedGameTarget, savesRoot(), path);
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
    const bool busy = libraryBusy();
    if (_moreOpen && !_config.hasSection(_moreTarget))
        _moreOpen = false;
    if (_moreOpen) {
        if (beginWindow("More", &_moreOpen, WindowSize::kFit, 600)) {
            ImGui::TextWrapped("%s", _config.get(_moreTarget, "description", _moreTarget).c_str());
            ImGui::BeginDisabled(busy);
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
                        if (Error left = desktop::removeShortcut(written, desktop::shortcutFolders()))
                            err.message += "; the shortcut is still there: " + left.message;
                    }
                }
                _maintenanceMessage = err ? err.message : "Created " + written.string() + ".";
                _maintenanceResultOpen = true;
            };
            auto heading = [](const char *text) { return [text] { ImGui::SeparatorText(text); }; };
            auto button = [](const char *label, std::function<void()> act) {
                return [label, act = std::move(act)] {
                    if (ImGui::Button(label, ImVec2(-1, 0)))
                        act();
                };
            };
            std::error_code ec;
            const bool installed = std::filesystem::is_directory(_config.get(_moreTarget, "path"), ec);
            auto needsInstall = [installed](std::function<void()> draw) {
                return [installed, draw = std::move(draw)] {
                    ImGui::BeginDisabled(!installed);
                    draw();
                    ImGui::EndDisabled();
                };
            };
            std::vector<std::function<void()>> left;
            left.push_back(heading("Game Files"));
            left.push_back(needsInstall(button("Open Game Folder", [&] { openGameFolder(false); })));
            left.push_back(needsInstall(button("Move Game...", [&] {
                _moveTarget = _moreTarget;
                _moveLibrary.clear();
                _moveOwned = maintenance::ownedInstall(_config, _moveTarget, _config.get(_moveTarget, "path"),
                                                       _libraryDir, _libraryFolders);
                _moveOpen = true;
            })));
            left.push_back(button("Open Save Folder", [&] { openGameFolder(true); }));
            left.push_back(button("Verify Game Files", [&] { startVerification(); }));
            if (_purpose == LauncherPurpose::kPlay)
                left.push_back(button("Screenshots...", [&] {
                    _screenshotsTarget = _moreTarget;
                    _screenshotSelected.clear();
                    _screenshotDelete = false;
                    _screenshotsOpen = true;
                }));
            left.push_back(heading("Diagnostics"));
            if (_purpose == LauncherPurpose::kPlay)
                left.push_back(button("View Logs...", [&] {
                    _logsTarget = _moreTarget;
                    _logChosen.clear();
                    _logLoaded.clear();
                    _logsOpen = true;
                }));
            left.push_back(button("Save Diagnostic Report", [&] { saveDiagnosticReport(_moreTarget); }));
#ifdef _WIN32
            const char *menuLabel = "Add to Start Menu";
#else
            const char *menuLabel = "Add to Applications Menu";
#endif
            std::vector<std::function<void()>> right;
            right.push_back(heading("Shortcuts"));
            right.push_back(button("Create Desktop Shortcut", [&] { makeShortcut("desktop_shortcut", false); }));
            right.push_back(button(menuLabel, [&] { makeShortcut("menu_entry", true); }));
            right.push_back(heading("Backup and Restore"));
            right.push_back(button("Backup Game...", [&] { pickMaintenance(Pick::kBackupGame); }));
            right.push_back(button("Restore Backup...", [&] { pickMaintenance(Pick::kRestoreGame); }));
            right.push_back(button("Reset Settings...", [&] { _resetTarget = _moreTarget; }));
            // Side by side while the window is wide enough, else one under the
            // other. Side by side, the columns share rows, so buttons line up.
            const bool beside = layout::labelsBeside(ImGui::GetContentRegionAvail().x, ImGui::GetStyle().FontScaleDpi);
            // A window sized to its content gives a table no width of its own to stretch to.
            if (ImGui::BeginTable("more", beside ? 2 : 1, ImGuiTableFlags_SizingStretchSame,
                                  ImVec2(ImGui::GetContentRegionAvail().x, 0))) {
                if (beside)
                    for (size_t row = 0; row < std::max(left.size(), right.size()); ++row) {
                        ImGui::TableNextRow();
                        ImGui::PushID(static_cast<int>(row));
                        if (ImGui::TableNextColumn() && row < left.size())
                            left[row]();
                        if (ImGui::TableNextColumn() && row < right.size())
                            right[row]();
                        ImGui::PopID();
                    }
                else {
                    ImGui::TableNextColumn();
                    for (const auto &draw : left)
                        draw();
                    for (const auto &draw : right)
                        draw();
                }
                ImGui::EndTable();
            }
            ImGui::TextWrapped("Backups include Reluva-managed saves and per-game settings, not original game files.");
            ImGui::EndDisabled();
        }
        ImGui::End();
    }
    if (_maintenanceRunning) {
        ImGui::OpenPopup("Maintenance in Progress");
        if (ImGui::BeginPopupModal("Maintenance in Progress", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted(_maintenanceIsScan ? "Scanning folders for games..." : "Verifying game files...");
            if (_maintenanceIsScan) {
                ImGui::BeginDisabled(_maintenanceCancel);
                if (ImGui::Button("Cancel"))
                    _maintenanceCancel = true;
                ImGui::EndDisabled();
            }
            ImGui::EndPopup();
        }
    } else if (ImGui::IsPopupOpen("Maintenance in Progress") && ImGui::BeginPopupModal("Maintenance in Progress")) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (_scanOpen) {
        ImGui::OpenPopup("Scan Results");
        ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(660, ImGui::GetMainViewport()->WorkSize.x),
                                        layout::dialogExtent(440, ImGui::GetMainViewport()->WorkSize.y)),
                                 ImGuiCond_FirstUseEver);
        if (ImGui::BeginPopupModal("Scan Results", nullptr)) {
            ImGui::Text("%zu new game installations found", _scanResults.size());
            if (!_maintenanceResult.empty())
                ImGui::TextWrapped("%s", _maintenanceResult.c_str());
            if (ImGui::Button("Select All"))
                for (size_t i = 0; i < _scanResults.size(); ++i)
                    _scanSelected[i] = _scanMissing[i].empty();
            ImGui::SameLine();
            if (ImGui::Button("Select None"))
                _scanSelected.assign(_scanResults.size(), false);
            ImGui::BeginChild("scan_results", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()), ImGuiChildFlags_Borders);
            for (size_t i = 0; i < _scanResults.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                bool selected = _scanSelected[i];
                const bool needsDiscs = !_scanMissing[i].empty();
                ImGui::BeginDisabled(needsDiscs);
                if (ImGui::Checkbox(_scanResults[i].first.description.c_str(), &selected))
                    _scanSelected[i] = selected;
                ImGui::EndDisabled();
                if (needsDiscs) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Add Discs...")) {
                        _discsNeeded =
                            DiscsNeeded{_scanResults[i].first, _scanResults[i].second, _scanMissing[i], {}, {}};
                        _scanOpen = false;
                        ImGui::CloseCurrentPopup();
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", _scanMissing[i].c_str());
                }
                ImGui::TextDisabled("%s", _scanResults[i].second.c_str());
                ImGui::PopID();
            }
            ImGui::EndChild();
            ImGui::BeginDisabled(std::none_of(_scanSelected.begin(), _scanSelected.end(), [](bool v) { return v; }));
            if (ImGui::Button("Add Selected")) {
                for (size_t i = 0; i < _scanResults.size(); ++i)
                    if (_scanSelected[i] && _scanMissing[i].empty() &&
                        maintenance::duplicateTarget(_config, _scanResults[i].first, _scanResults[i].second).empty())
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
        ImGui::OpenPopup("Game Already Added");
        if (ImGui::BeginPopupModal("Game Already Added", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("This game installation is already in your library.");
            ImGui::TextUnformatted(_config.get(_duplicateTarget, "description", _duplicateTarget).c_str());
            if (ImGui::Button("Select Existing Game")) {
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
        ImGui::OpenPopup("Restore Game Backup?");
        if (ImGui::BeginPopupModal("Restore Game Backup?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("Restore saved data and game-specific settings for %s? "
                               "The existing save directory will be retained beside the restored one.",
                               _config.get(_restoreTarget, "description", _restoreTarget).c_str());
            if (ImGui::Button("Restore")) {
                stopResumeScan();
                _resumeContext.reset();
                const Error err = maintenance::restoreGame(_config, _restoreTarget,
                                                           _libraryDir.empty() ? std::filesystem::path{} : savesRoot(),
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
        ImGui::OpenPopup("Maintenance Result");
        // Auto-resizing alone wraps the text at its narrowest; a fixed width,
        // and a list of problems scrolled once it's longer than the screen allows.
        const float scale = ImGui::GetStyle().FontScaleDpi;
        const auto work = ImGui::GetMainViewport()->WorkSize;
        const float width = layout::dialogExtent(560 * scale, work.x);
        ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0), ImVec2(width, layout::dialogExtent(work.y, work.y)));
        if (ImGui::BeginPopupModal("Maintenance Result", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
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

namespace launcher_parts {

std::filesystem::path freeGameFolder(const std::filesystem::path &root, const std::string &gameId) {
    std::filesystem::path dest = root / gameId;
    std::error_code ec;
    for (int n = 2; std::filesystem::exists(dest, ec); ++n)
        dest = root / (gameId + "-" + std::to_string(n));
    return dest;
}

bool canCreateGames() {
    const auto &engines = allEngines();
    return std::any_of(engines.begin(), engines.end(),
                       [](const MetaEngine *engine) { return !engine->newGameNote().empty(); });
}

std::string gameFileTypes() {
    std::string types;
    for (const MetaEngine *engine : allEngines())
        if (const std::string type = engine->gameFileType(); !type.empty())
            types += type + ";";
    return types.empty() ? types : types + "zip";
}

std::vector<std::string> includedGameTitles() {
    std::vector<std::string> titles;
    for (const MetaEngine *engine : allEngines())
        if (!engine->newGameNote().empty())
            for (const IncludedGame &game : engine->includedGames())
                titles.push_back(game.title);
    return titles;
}

} // namespace launcher_parts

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
        maintenance::overlapsPersonalData(_moveSource, _libraryDir.parent_path()) ||
        maintenance::overlapsPersonalData(_moveDestination, _libraryDir.parent_path())) {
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
                _moveSourceState = _moveOwned ? maintenance::folderState(_moveSource) : std::nullopt;
                _moveMarked = false;
                const auto stage = maintenance::uniqueChild(_moveDestination.parent_path(), ".reluva-move-");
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
                    // Reluva made this copy, whoever made the original, so
                    // Remove may uninstall it.
                    if (_moveError.empty())
                        _moveMarked = !maintenance::markInstallOwner(stage, _moveTarget);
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
        // Checked again: the settings or the folder may have changed while copying.
        const bool owned =
            _moveOwned && maintenance::ownedInstall(_config, _moveTarget, _moveSource, _libraryDir, _libraryFolders);
        if (_moveMarked)
            _config.set(_moveTarget, "import_owned", "1");
        else
            _config.unset(_moveTarget, "import_owned");
        desktop::setInstallPath(_config, _moveTarget, _moveDestination, _libraryDir.parent_path());
        if (Error err = _config.save()) {
            _config.removeSection(_moveTarget);
            for (const auto &[key, value] : old)
                _config.set(_moveTarget, key, value);
            _maintenanceMessage = "Could not save new location: " + err.message + ". Both copies retained.";
        } else {
            forgetFolderFacts(_moveTarget);
            const std::string moved = "Game moved to " + _moveDestination.string() + ".";
            const std::string from = _moveSource.string();
            if (!owned) {
                _maintenanceMessage = "Game copied to " + _moveDestination.string() + ". The original at " + from +
                                      " was kept, as Reluva didn't install it.";
            } else if (!_moveSourceState) {
                _maintenanceMessage =
                    moved + " The original couldn't be checked for changes, so it was kept at " + from + ".";
            } else {
                const auto removed = maintenance::removeUnchangedFolder(_moveSource, *_moveSourceState);
                using Outcome = maintenance::RemovedFolder::Outcome;
                if (removed.outcome == Outcome::kRemoved)
                    _maintenanceMessage = moved + " The original was deleted.";
                else if (removed.outcome == Outcome::kPartly)
                    _maintenanceMessage = moved + " The original couldn't all be deleted: " + removed.detail + ".";
                else
                    _maintenanceMessage = moved + " The original at " + from + " was kept: " + removed.detail + ".";
            }
        }
    }
    _maintenanceResultOpen = true;
}

void Launcher::drawMoveGame() {
    if (_moveOpen) {
        ImGui::OpenPopup("Move Game");
        if (ImGui::BeginPopupModal("Move Game", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("Move %s to another library?",
                               _config.get(_moveTarget, "description", _moveTarget).c_str());
            ImGui::TextWrapped(
                "%s", _moveOwned ? "The game is copied and checked, then the original is deleted, unless it changed "
                                   "while it was copied."
                                 : "The game is copied and checked. Reluva didn't install the original, so it is kept: "
                                   "delete it yourself if you no longer want it.");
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
        ImGui::OpenPopup("Moving Game");
        if (ImGui::BeginPopupModal("Moving Game", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Copying and verifying files...");
            ImGui::BeginDisabled(_moveCancel);
            if (ImGui::Button("Cancel"))
                _moveCancel = true;
            ImGui::EndDisabled();
            ImGui::EndPopup();
        }
    } else if (ImGui::IsPopupOpen("Moving Game") && ImGui::BeginPopupModal("Moving Game")) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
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

void Launcher::drawLogViewer() {
    if (!_logsOpen || !maintenance::safeTarget(_logsTarget))
        return;
    namespace fs = std::filesystem;
    const auto folder = _libraryDir.parent_path() / "logs" / _logsTarget;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    if (beginWindow("Logs", &_logsOpen, WindowSize::kLarge)) {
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
    const auto folder = savesRoot() / _screenshotsTarget / "screenshots";
    const float scale = ImGui::GetStyle().FontScaleDpi;
    if (beginWindow("Screenshots", &_screenshotsOpen, WindowSize::kLarge)) {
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
        if (ImGui::Button("Open Folder")) {
            if (Error err = maintenance::openFolder(folder))
                _status = err.message;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(_screenshotSelected.empty());
        if (ImGui::Button("Delete Selected..."))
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
            if (ImGui::Button("Confirm Deletion")) {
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
            if (ImGui::Button("Cancel Deletion"))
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
    ImGui::OpenPopup("Reset Settings?");
    const float width =
        layout::dialogExtent(480 * ImGui::GetStyle().FontScaleDpi, ImGui::GetMainViewport()->WorkSize.x);
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0), ImVec2(width, FLT_MAX));
    if (!ImGui::BeginPopupModal("Reset Settings?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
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
    ImGui::OpenPopup("Remove Game?");
    if (!ImGui::BeginPopupModal("Remove Game?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    // It looks at every file of the game: once here, and again before any's deleted.
    if (ImGui::IsWindowAppearing())
        _removeOwned = maintenance::ownedInstall(_config, target, path, _libraryDir, _libraryFolders);
    const bool owned = _removeOwned;
    ImGui::TextWrapped("%s", _config.get(target, "description", target).c_str());
    ImGui::TextWrapped("Saved games will not be deleted, and its play time comes back if it's added again.");
    if (owned)
        ImGui::TextWrapped("Reluva imported this installation. You may also delete its installed files.");
    std::vector<fs::path> shortcuts;
    for (const char *key : {"desktop_shortcut", "menu_entry"})
        if (const auto recorded = _config.get(target, key); !recorded.empty() && fs::exists(fs::path(recorded), ec))
            shortcuts.push_back(fs::path(recorded));
    if (!shortcuts.empty()) {
        ImGui::Checkbox("Also Delete Reluva's Shortcuts:", &_removeShortcuts);
        ImGui::Indent();
        for (const auto &shortcut : shortcuts)
            ImGui::TextWrapped("%s", shortcut.string().c_str());
        ImGui::Unindent();
    }
    const bool busy = libraryBusy();
    ImGui::BeginDisabled(busy);
    const bool entryOnly = ImGui::Button("Remove from Library Only");
    bool uninstall = false;
    if (owned)
        uninstall = ImGui::Button("Uninstall Game and Remove from Library");
    ImGui::EndDisabled();
    if (entryOnly || uninstall) {
        stopResumeScan();
        _resumeContext.reset();
        if (uninstall && !maintenance::ownedInstall(_config, target, path, _libraryDir, _libraryFolders)) {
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
                recovery = maintenance::uniqueChild(absolute.parent_path(), ".reluva-uninstall-");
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
            _missingContent.erase(target);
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
        ImGui::OpenPopup("Enable Portable Mode");
        if (ImGui::BeginPopupModal("Enable Portable Mode", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped(
                "Copy the current profile, saves, cached icons and internally stored games to portable data? External games stay linked. Original data is retained.");
            if (ImGui::Button("Migrate Existing Data")) {
                saveLibraryFilters();
                saveLibraryFolders(_libraryFolders, _defaultLibrary);
                storeColumnWidths();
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
            if (ImGui::Button("Use Portable Data Without Migration")) {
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
        ImGui::OpenPopup("Migrating Portable Data");
        if (ImGui::BeginPopupModal("Migrating Portable Data", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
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
        ImGui::OpenPopup("Restart Required");
        if (ImGui::BeginPopupModal("Restart Required", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped(
                "The data directory has been changed for the next startup. Close and reopen Reluva to continue.");
            if (ImGui::Button("Exit Reluva"))
                quit = true;
            ImGui::EndPopup();
        }
    }
}

void Launcher::offerImport(std::vector<ImportPlan> plans, const std::string &source) {
    _patchTarget.clear();
    _importLocateTarget.clear();
    _importLanguages.clear();
    _importLanguage = 0;
    for (size_t index : importLanguageChoices(plans))
        _importLanguages.push_back(std::move(plans[index]));
    _importPlan = _importLanguages.empty() ? std::move(plans.front()) : _importLanguages.front();
    _importSource = source;
    // A new folder in the library, named after the game.
    const std::filesystem::path root = _defaultLibrary.empty() ? _libraryDir : std::filesystem::path(_defaultLibrary);
    _importDest = freeGameFolder(root, _importPlan->game.gameId);
}

void Launcher::locateTo(const std::string &target, const std::string &path, bool requireParts) {
    if (!_config.hasSection(target))
        return;
    // All of it: setInstallPath can add a portable_path the game didn't have.
    const auto before = _config;
    const auto found = maintenance::locateGame(_config, target, path, _libraryDir.parent_path(), requireParts);
    if (found.outcome == maintenance::LocateResult::Outcome::kOtherTarget) {
        _duplicateTarget = found.otherTarget;
        return;
    }
    if (found.outcome == maintenance::LocateResult::Outcome::kPartsMissing) {
        _discsNeeded = DiscsNeeded{found.game, path, found.missing, {}, target};
        return;
    }
    if (found.outcome == maintenance::LocateResult::Outcome::kLocated) {
        if (saveOrRestore(before, _maintenanceMessage)) {
            _selected = target;
            forgetFolderFacts(target);
            cacheGameIcon(target, path);
            _status = "Game location updated; settings and play history retained.";
            return;
        }
        _maintenanceResultOpen = true;
        return;
    }
    _maintenanceMessage = "That folder does not contain the selected game.";
    _maintenanceResultOpen = true;
}

void Launcher::addFoundGame(const DetectedGame &game, const std::string &path) {
    const MetaEngine *meta = findEngine(game.engineId);
    // One already in the library is for addGame to point out.
    const std::string reason = meta && maintenance::duplicateTarget(_config, game, path).empty()
                                   ? meta->missingParts(game.gameId, path, {})
                                   : std::string();
    if (reason.empty())
        addGame(game, path);
    else
        _discsNeeded = DiscsNeeded{game, path, reason, {}, {}};
}

void Launcher::addDiscForImport(const std::string &disc) {
    if (!_discsNeeded)
        return;
    DiscsNeeded &request = *_discsNeeded;
    const MetaEngine *meta = findEngine(request.game.engineId);
    std::vector<ImportPlan> plans = meta ? meta->planImport(request.path) : std::vector<ImportPlan>{};
    std::erase_if(plans, [&](const ImportPlan &plan) { return plan.game.gameId != request.game.gameId; });
    if (plans.empty()) {
        request.problem = "Reluva can't import the game from " + request.path + ".";
        return;
    }
    std::string message;
    if (!meta->addToImport(plans.front(), disc, message)) {
        request.problem = std::filesystem::path(disc).filename().string() + ": " + message;
        return;
    }
    // The Import Game window takes it from here, for the other disc.
    const std::string source = request.path;
    const std::string locateTarget = request.locateTarget;
    _discsNeeded.reset();
    offerImport(std::move(plans), source);
    _importLocateTarget = locateTarget;
}

void Launcher::drawDiscsNeeded() {
    if (!_discsNeeded) {
        // Cancelled, or gone on to the Import Game window: the popup goes.
        if (ImGui::IsPopupOpen("Discs Needed") && ImGui::BeginPopupModal("Discs Needed")) {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        return;
    }
    if (!ImGui::IsPopupOpen("Discs Needed"))
        ImGui::OpenPopup("Discs Needed");
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetMainViewport()->WorkSize.x * 0.6f, 0));
    if (!ImGui::BeginPopupModal("Discs Needed", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::TextWrapped("%s", _discsNeeded->reason.c_str());
    ImGui::TextDisabled("%s", _discsNeeded->path.c_str());
    ImGui::Spacing();
    if (_discsNeeded->locateTarget.empty())
        ImGui::TextWrapped("Reluva won't add the folder as it is. Add one of the game's discs (or a copy of it) and "
                           "Reluva will import the game into a folder of its own, with the discs' files.");
    else
        ImGui::TextWrapped("Reluva won't point the game at the folder as it is. Add one of the game's discs (or a copy "
                           "of it) and Reluva will import the game into a folder of its own, with the discs' files, "
                           "and point it there: its settings and play history stay.");
    if (!_discsNeeded->problem.empty())
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1), "%s", _discsNeeded->problem.c_str());
    ImGui::Spacing();
    ImGui::BeginDisabled(_pickState->pending);
    if (ImGui::Button("Add Disc..."))
        openFolderDialog(Pick::kDiscForAdd);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The disc's folder: the disc itself, a copy of it or a mounted image");
    // For studying the game from its install with the CDs elsewhere, named
    // by the entry's cd1=/cd2= in reluva.ini: not playable as it stands.
    if (developerMode()) {
        ImGui::SameLine();
        const bool locating = !_discsNeeded->locateTarget.empty();
        if (ImGui::Button(locating ? "Use Folder as It Is" : "Add Folder as It Is")) {
            const DiscsNeeded request = std::move(*_discsNeeded);
            _discsNeeded.reset();
            if (locating)
                locateTo(request.locateTarget, request.path, false);
            else
                addGame(request.game, request.path);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Developer mode: %s the folder without the discs; the game won't play until\n"
                              "cd1= and cd2= in its reluva.ini section name them",
                              locating ? "use" : "add");
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        _discsNeeded.reset();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::EndPopup();
}

void Launcher::drawImport() {
    if (!_importPlan) {
        // Done or given up: the window goes.
        if (ImGui::IsPopupOpen("Import Game") && ImGui::BeginPopupModal("Import Game")) {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        return;
    }
    if (!ImGui::IsPopupOpen("Import Game"))
        ImGui::OpenPopup("Import Game");
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetMainViewport()->WorkSize.x * 0.8f, 0));
    if (!ImGui::BeginPopupModal("Import Game", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    const bool patching = !_patchTarget.empty();
    if (!_importLanguages.empty()) {
        ImGui::BeginDisabled(_importRunning || _pickState->pending);
        const float rows = float(std::min<size_t>(4, _importLanguages.size()));
        const float height = rows * ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().FramePadding.y * 2;
        if (ImGui::BeginListBox("Language", ImVec2(0, height))) {
            for (size_t index = 0; index < _importLanguages.size(); ++index) {
                const bool selected = index == _importLanguage;
                ImGui::PushID(int(index));
                if (ImGui::Selectable(languageName(_importLanguages[index].game.language).c_str(), selected) &&
                    !selected) {
                    _importLanguages[_importLanguage] = std::move(*_importPlan);
                    _importPlan = _importLanguages[index];
                    _importLanguage = index;
                    // A group's games have IDs of their own, and the folder is named after it.
                    _importDest = freeGameFolder(_importDest.parent_path(), _importPlan->game.gameId);
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
                ImGui::PopID();
            }
            ImGui::EndListBox();
        }
        ImGui::EndDisabled();
    }
    const ImportPlan &plan = *_importPlan;
    ImGui::TextUnformatted(plan.game.description.c_str());
    ImGui::TextDisabled("%s %s", patching ? "adding from" : "from", _importSource.c_str());
    ImGui::Spacing();
    for (const std::string &note : plan.notes) {
        ImGui::Bullet();
        ImGui::TextWrapped("%s", note.c_str());
    }
    if (!plan.incomplete.empty())
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1), "%s", plan.incomplete.c_str());
    ImGui::Spacing();
    ImGui::Text("%zu files, %.0f MB, %s:", plan.files.size(), double(plan.totalBytes()) / (1024 * 1024),
                patching ? "written into the game's folder" : "copied to");
    ImGui::TextWrapped("%s", _importDest.string().c_str());
    if (!patching && !_importRunning &&
        ImGui::BeginCombo("Library Folder", _importDest.parent_path().string().c_str())) {
        for (const auto &folder : _libraryFolders) {
            if (ImGui::Selectable(folder.c_str(), maintenance::sameFolder(folder, _importDest.parent_path()))) {
                _importDest = freeGameFolder(folder, plan.game.gameId);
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
        ImGui::BeginDisabled(plan.files.empty() || !plan.incomplete.empty() || _pickState->pending);
        if (ImGui::Button(patching ? "Apply" : "Import"))
            startImport();
        ImGui::EndDisabled();
        if (!plan.incomplete.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", plan.incomplete.c_str());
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
            if (ImGui::Button("Change Folder...")) {
                openFolderDialog(Pick::kImportDestination);
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            _importPlan.reset();
            _importLanguages.clear();
            _patchTarget.clear();
            _importLocateTarget.clear();
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndPopup();
}

void Launcher::offerNewGame() {
    NewGame game;
    game.library = _defaultLibrary.empty() ? _libraryDir : std::filesystem::path(_defaultLibrary);
    for (const MetaEngine *engine : allEngines())
        if (!game.engine && !engine->newGameNote().empty())
            game.engine = engine;
    _newGame = std::move(game);
}

void Launcher::drawNewGameStart() {
    NewGame &game = *_newGame;
    const std::vector<IncludedGame> games = game.engine->includedGames();
    if (games.empty())
        return;
    const std::string before = game.included ? games[*game.included].title : std::string();
    const auto pick = [&](std::optional<size_t> included) {
        // A title that's been typed stays.
        if (text::trim(game.title.data()) == before) {
            const std::string title = included ? games[*included].title : std::string();
            game.title = {};
            title.copy(game.title.data(), game.title.size() - 1);
        }
        game.included = included;
    };
    const char *kEmpty = "An empty game";
    if (!ImGui::BeginCombo("Start From", game.included ? before.c_str() : kEmpty))
        return;
    if (ImGui::Selectable(kEmpty, !game.included))
        pick(std::nullopt);
    for (size_t i = 0; i < games.size(); ++i)
        if (ImGui::Selectable(games[i].title.c_str(), game.included == i))
            pick(i);
    ImGui::EndCombo();
}

void Launcher::drawNewGame() {
    if (!_newGame)
        return;
    if (!ImGui::IsPopupOpen("Create Game"))
        ImGui::OpenPopup("Create Game");
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetMainViewport()->WorkSize.x * 0.6f, 0));
    if (!ImGui::BeginPopupModal("Create Game", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    NewGame &game = *_newGame;
    ImGui::BeginDisabled(_pickState->pending);
    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.8f);
    if (ImGui::BeginCombo("Kind of Game", game.engine->name())) {
        for (const MetaEngine *engine : allEngines())
            if (!engine->newGameNote().empty() && ImGui::Selectable(engine->name(), engine == game.engine) &&
                engine != game.engine) {
                game.engine = engine;
                game.included.reset();
            }
        ImGui::EndCombo();
    }
    drawNewGameStart();
    if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
    bool create = ImGui::InputTextWithHint("Title", "What the game is called", game.title.data(), game.title.size(),
                                           ImGuiInputTextFlags_EnterReturnsTrue);
    if (ImGui::BeginCombo("Library Folder", game.library.string().c_str())) {
        for (const auto &folder : _libraryFolders)
            if (ImGui::Selectable(folder.c_str(), maintenance::sameFolder(folder, game.library)))
                game.library = folder;
        ImGui::EndCombo();
    }
    ImGui::PopItemWidth();
    ImGui::Spacing();
    const std::string title = text::trim(game.title.data());
    ImGui::TextDisabled("Its folder:");
    ImGui::TextWrapped("%s", freeGameFolder(game.library, maintenance::folderNameFor(title)).string().c_str());
    ImGui::Spacing();
    const std::string note =
        game.included ? game.engine->includedGames()[*game.included].note : game.engine->newGameNote();
    ImGui::TextWrapped("%s", note.c_str());
    if (!game.problem.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.5f, 0.4f, 1));
        ImGui::TextWrapped("%s", game.problem.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::Spacing();
    ImGui::BeginDisabled(title.empty());
    create |= ImGui::Button("Create");
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Change Folder..."))
        openFolderDialog(Pick::kNewGameFolder);
    ImGui::EndDisabled();
    ImGui::SameLine();
    const bool cancel = ImGui::Button("Cancel");
    if (create && !title.empty())
        createNewGame();
    if (cancel)
        _newGame.reset();
    if (!_newGame)
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void Launcher::createNewGame() {
    const MetaEngine &engine = *_newGame->engine;
    const std::string title = text::trim(_newGame->title.data());
    const std::filesystem::path dir = freeGameFolder(_newGame->library, maintenance::folderNameFor(title));
    DetectedGame made;
    if (Error err = maintenance::createGame(engine, dir, title, made, _newGame->included)) {
        _newGame->problem = err.message;
        return;
    }
    // It isn't marked as Reluva's own folder: what's in it will be the
    // player's work, which removing the game must never delete.
    addGame(made, dir.string());
    if (maintenance::sameFolder(_config.get(_selected, "path"), dir))
        _status = "Created " + title + ". " +
                  (_newGame->included ? std::string("It's ready to play.") : engine.newGameNote());
    else
        _status += ". The new game is in " + dir.string() + ": add it with Add Game.";
    _newGame.reset();
}

void Launcher::pickGameFile() {
    _pickState->filterName = "Games";
    _pickState->filterPattern = gameFileTypes();
    _pickState->filters = {{{_pickState->filterName.c_str(), _pickState->filterPattern.c_str()}, {"All Files", "*"}}};
    _pickState->pending = true;
    _pickFor = Pick::kGameFile;
    SDL_ShowOpenFileDialog(pickFolderCallback, new std::shared_ptr<PickState>(_pickState), _sys.window(),
                           _pickState->filters.data(), int(_pickState->filters.size()), nullptr, false);
}

void Launcher::openGameFile(const std::filesystem::path &file) {
    const std::filesystem::path library =
        _defaultLibrary.empty() ? _libraryDir : std::filesystem::path(_defaultLibrary);
    const std::filesystem::path dir = freeGameFolder(library, maintenance::folderNameFor(fs::toUtf8(file.stem())));
    DetectedGame made;
    if (Error err = maintenance::openGameFile(file, dir, made)) {
        _status = fs::toUtf8(file.filename()) + " can't be added: " + err.message;
        return;
    }
    // Not marked as Reluva's own, as a game made with Create Game isn't.
    addGame(made, dir.string());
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

// Locate Game's import done: the entry is pointed at the folder made for
// it, which is Reluva's to remove with it, as a new import's would be.
void Launcher::relocateToImport(const std::string &target) {
    const std::string dest = _importDest.string();
    if (!_config.hasSection(target)) {
        _status = "Imported to " + dest + ", but the game it was for is no longer in the library";
        return;
    }
    const auto before = _config;
    if (maintenance::locateGame(_config, target, _importDest, _libraryDir.parent_path()).outcome !=
        maintenance::LocateResult::Outcome::kLocated) {
        _status = "Imported to " + dest + ", but the game isn't found there";
        return;
    }
    const auto marker = _importDest / maintenance::kOwnerMarker;
    std::error_code ec;
    bool wroteMarker = false;
    if (!std::filesystem::exists(marker, ec) && !ec) {
        std::ofstream out(marker);
        out << target << '\n';
        out.close();
        wroteMarker = bool(out);
        if (wroteMarker)
            _config.set(target, "import_owned", "1");
    }
    if (!saveOrRestore(before, _maintenanceMessage)) {
        if (wroteMarker)
            std::filesystem::remove(marker, ec);
        _maintenanceResultOpen = true;
        return;
    }
    _selected = target;
    forgetFolderFacts(target);
    cacheGameIcon(target, _importSource);
    _status =
        "Imported " + _config.get(target, "description") + " to " + dest + "; settings and play history retained.";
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
    const bool multilingual = !_importLanguages.empty();
    _importLanguages.clear();
    const std::string patched = std::exchange(_patchTarget, std::string());
    const std::string locateTarget = std::exchange(_importLocateTarget, std::string());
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
    if (!locateTarget.empty()) {
        relocateToImport(locateTarget);
        return;
    }
    // Added as the folder it went to, as detected there.
    for (const DetectedGame &g : detectGames(_importDest))
        if (g.engineId == plan.game.engineId && g.gameId == plan.game.gameId &&
            (!multilingual || (g.language == plan.game.language && g.platform == plan.game.platform))) {
            const auto existing = maintenance::duplicateTarget(_config, g, _importDest.string());
            addGame(g, _importDest.string());
            if (existing.empty() && maintenance::sameFolder(_config.get(_selected, "path"), _importDest)) {
                // Ownership belongs to this target and installation, not to the library root.
                const auto marker = _importDest / maintenance::kOwnerMarker;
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

} // namespace reluva
