// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Mods window, and starting a game with its mod profile
// (docs/common/content-system.md).

#include "gui/launcher.h"

#include "common/archive.h"
#include "common/content_names.h"
#include "common/content_read.h"
#include "common/fs.h"
#include "common/text.h"
#include "engines/registry.h"

#include <imgui.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <utility>

namespace reluva {

namespace {

const char *contentKindLabel(ContentKind kind) {
    switch (kind) {
    case ContentKind::kNativeMod:
        return "Native mod";
    case ContentKind::kCompatibilityPatch:
        return "Patch";
    case ContentKind::kEnhancement:
        return "Enhancement";
    case ContentKind::kTranslation:
        return "Translation";
    default:
        return "Overlay";
    }
}

// A mod as the list shows it: its own name where its metadata could be read.
std::string modLabel(const RegisteredModObservation &mod) {
    if (mod.metadataUsable && !mod.observed.name.empty())
        return mod.observed.name;
    if (!mod.record.metadata.displayName.empty())
        return mod.record.metadata.displayName;
    return mod.record.folder.filename().string();
}

const char *folderStateLabel(LocalModFolderState state) {
    switch (state) {
    case LocalModFolderState::kAvailable:
        return "Ready";
    case LocalModFolderState::kMissing:
        return "Folder missing";
    case LocalModFolderState::kUnsafe:
        return "Unsafe folder";
    default:
        return "Unknown";
    }
}

const char *versionOperatorLabel(ModVersionOperator op) {
    switch (op) {
    case ModVersionOperator::kAtLeast:
        return ">=";
    case ModVersionOperator::kAtMost:
        return "<=";
    case ModVersionOperator::kGreater:
        return ">";
    case ModVersionOperator::kLess:
        return "<";
    default:
        return "";
    }
}

const char *scriptLevelLabel(ContentScriptLevel level) {
    switch (level) {
    case ContentScriptLevel::kContent:
        return "Files only";
    case ContentScriptLevel::kSettings:
        return "Files, settings and checks";
    default:
        return "Don't run it";
    }
}

bool contains(const std::vector<std::string> &list, const std::string &value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}

} // namespace

void Launcher::setStartSavePaths(GameTarget &target) const {
    const MetaEngine *meta = findEngine(target.engineId);
    const ContentSupport support = meta ? meta->contentSupport() : ContentSupport{};
    if (_purpose == LauncherPurpose::kView || _contentMainIni.empty() || (!support.overlays && !support.nativeMods)) {
        target.gameSavePath = savesRoot() / target.target;
        target.savePath = target.gameSavePath;
        return;
    }
    target.gameSavePath = _contentRoots.data / "games" / target.target;
    target.savePath = target.gameSavePath;
    ContentManagementPaths paths;
    if (contentManagementPaths(_contentRoots, paths))
        return;
    const ContentSelection selection = inspectContentSelection(_config, target.target, paths.profiles);
    if (selection.state == ContentSelectionState::kSelected)
        target.savePath = target.gameSavePath / "profiles" / selection.profile.profileId;
}

std::filesystem::path Launcher::profilesRoot() const {
    ContentManagementPaths paths;
    if (_contentMainIni.empty() || contentManagementPaths(_contentRoots, paths))
        return {};
    return paths.profiles;
}

Error Launcher::setPlayedContent(GameTarget &target) const {
    const MetaEngine *meta = findEngine(target.engineId);
    const ContentSupport support = meta ? meta->contentSupport() : ContentSupport{};
    if (!meta || _purpose == LauncherPurpose::kView || _contentMainIni.empty() ||
        (!support.overlays && !support.nativeMods))
        return Error::success();
    ContentManager manager;
    if (Error err = manager.open(_contentRoots, _contentMainIni, target.target, target.gameId, target.path))
        return err;
    return manager.playedContent(meta->contentGame(target), target.official, target.nativeMod);
}

void Launcher::requestStart(const std::string &name, std::optional<GameTarget> &launch, bool safe) {
    requestStart(launchTarget(name), launch, safe);
}

bool Launcher::handleModsPick(const std::string &path) {
    if (_pickFor == Pick::kExportProfile) {
        modsChanged(_mods.exportProfile(_modsExporting, path, _exportLinks), "Exported to " + path);
        return true;
    }
    if (_pickFor == Pick::kImportProfile) {
        ContentProfileImport import;
        if (Error err = _mods.readProfileImport(path, import)) {
            _status = std::filesystem::path(path).filename().string() + ": " + err.message;
            return true;
        }
        openImport(std::move(import), {});
        return true;
    }
    if (_pickFor == Pick::kLocateImportMod || _pickFor == Pick::kImportModPackage) {
        if (!_profileImport || _importLocating >= _importChoice.size())
            return true;
        if (_pickFor == Pick::kImportModPackage) {
            addPackage(path, true);
            return true;
        }
        std::string id;
        const std::string from = std::filesystem::path(path).filename().string();
        modsChanged(_mods.addModFolder(path, id), "Added " + from);
        takeForImport(id, from);
        return true;
    }
    if (_pickFor == Pick::kMovedModFolder) {
        const RegisteredModObservation *mod = _mods.findMod(_modsRelocating);
        const std::string label = mod ? modLabel(*mod) : _modsRelocating;
        modsChanged(_mods.relocateMod(_modsRelocating, path), "Found " + label);
        return true;
    }
    if (_pickFor == Pick::kModFolder) {
        std::string id;
        modsChanged(_mods.addModFolder(path, id), "Added " + std::filesystem::path(path).filename().string());
        return true;
    }
    if (_pickFor == Pick::kModPackage) {
        addPackage(path, false);
        return true;
    }
    if (_pickFor == Pick::kCaptureInstall) {
        surveyCapture(path);
        return true;
    }
    return false;
}

void Launcher::requestStart(GameTarget target, std::optional<GameTarget> &launch, bool safe) {
    const MetaEngine *meta = findEngine(target.engineId);
    // An engine that applies no mods starts exactly as it would without RMS.
    const ContentSupport support = meta ? meta->contentSupport() : ContentSupport{};
    if (_purpose == LauncherPurpose::kView || _contentMainIni.empty() || (!support.overlays && !support.nativeMods)) {
        launch = std::move(target);
        return;
    }
    if (Error err = _starter.open(_contentRoots, _contentMainIni, target.target, target.gameId, target.path)) {
        _status = "Can't read " + target.description + "'s mods: " + err.message;
        return;
    }
    // The same save folders main gives the target once it's launched.
    if (safe)
        _start.beginSafe(_starter, *meta, std::move(target), _contentRoots.data / "games");
    else
        _start.begin(_starter, *meta, std::move(target), _contentRoots.data / "games");
    afterStart(launch);
}

// Where _start has got to: launched, failed, or waiting on a question
// drawStartWarnings or drawStartCode asks.
void Launcher::afterStart(std::optional<GameTarget> &launch) {
    if (_start.step() == ContentStart::Step::kLaunch) {
        // The start may have written reluva.ini (the target's content ID):
        // the launcher's own save, as it starts the game, keeps that.
        _starter.syncTo(_config);
        launch = _start.take();
    } else if (_start.step() == ContentStart::Step::kFailed) {
        _status = "Can't start " + _start.target()->description + " with its mods: " + _start.error();
        _start.cancel();
    }
}

void Launcher::drawStartRecover(std::optional<GameTarget> &launch) {
    if (_start.step() != ContentStart::Step::kRecover)
        return;
    const char *title = "Start in safe mode?";
    ImGui::OpenPopup(title);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::PushTextWrapPos(460 * ImGui::GetStyle().FontScaleDpi);
    const ContentLaunchRecord *last = _start.lastLaunch();
    const char *profile = _start.review()->profile.name.c_str();
    if (last && last->ended)
        ImGui::TextWrapped("The last start with \"%s\" stopped with an error: %s", profile, last->error.c_str());
    else
        ImGui::TextWrapped("The last start with \"%s\" didn't end: the game may have crashed or been stopped.",
                           profile);
    ImGui::TextWrapped("Safe mode starts the game as it is without a mod profile, with its own saves, to see "
                       "whether the mods are the cause. The profile is left as it is.");
    ImGui::PopTextWrapPos();
    bool close = false;
    if (ImGui::Button("Safe Mode")) {
        _start.safe();
        close = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Start with the Mods")) {
        _start.retry();
        close = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        _status = "Not started";
        _start.cancel();
        close = true;
    }
    if (close)
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    if (close)
        afterStart(launch);
}

void Launcher::drawStartWarnings(std::optional<GameTarget> &launch) {
    if (_start.step() != ContentStart::Step::kWarnings)
        return;
    const char *title = "Start with these mods?";
    ImGui::OpenPopup(title);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::PushTextWrapPos(460 * ImGui::GetStyle().FontScaleDpi);
    const char *profile = _start.review()->profile.name.c_str();
    if (_start.review()->hasWarnings()) {
        ImGui::TextWrapped("\"%s\" has mods that may not work as intended:", profile);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.4f, 1.0f));
        for (const std::string &warning : _start.review()->warnings())
            ImGui::BulletText("%s", warning.c_str());
        ImGui::PopStyleColor();
    }
    if (!_start.addOns().empty()) {
        ImGui::TextWrapped("\"%s\" leaves out the add-ons in the game's folder until they're taken as mods in the "
                           "Mods window:",
                           profile);
        for (const std::string &addOn : _start.addOns())
            ImGui::BulletText("%s", addOn.c_str());
    }
    ImGui::TextWrapped("Agreeing covers this start only; you'll be asked again next time.");
    ImGui::PopTextWrapPos();
    bool close = false;
    if (ImGui::Button("Start Anyway")) {
        _start.acceptWarnings();
        close = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        _status = "Not started";
        _start.cancel();
        close = true;
    }
    if (close)
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    if (close)
        afterStart(launch);
}

void Launcher::drawStartCode(std::optional<GameTarget> &launch) {
    if (_start.step() != ContentStart::Step::kCode)
        return;
    const char *title = "Run these mods' game code?";
    ImGui::OpenPopup(title);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::PushTextWrapPos(460 * ImGui::GetStyle().FontScaleDpi);
    const auto &items = _start.code()->items();
    if (!items.empty()) {
        ImGui::TextWrapped("This game code didn't come with the game: the mods' own, downloaded from a "
                           "server, patches to the game's program, or mods' scripts. It changes how the game "
                           "plays:");
        for (size_t i = 0; i < items.size(); ++i) {
            const ContentCodeItem &item = items[i];
            const std::string from = item.version.empty() ? item.mod : item.mod + " " + item.version;
            if (item.wants != ContentScriptLevel::kNone) {
                ImGui::BulletText("%s: a script that asks to %s (SHA-256 %.12s...)", from.c_str(),
                                  contentScriptLevelDescription(item.wants), item.digest.c_str());
                // The player may let it do less than it asks, or nothing.
                ImGui::PushID(static_cast<int>(i));
                ImGui::Indent();
                const ContentScriptLevel allowed = _start.code()->allowed(i);
                ImGui::SetNextItemWidth(260 * ImGui::GetStyle().FontScaleDpi);
                if (ImGui::BeginCombo("Allow", scriptLevelLabel(allowed))) {
                    for (int level = 0; level <= static_cast<int>(item.wants); ++level) {
                        const auto choice = static_cast<ContentScriptLevel>(level);
                        if (ImGui::Selectable(scriptLevelLabel(choice), choice == allowed))
                            _start.allowScript(i, choice);
                    }
                    ImGui::EndCombo();
                }
                ImGui::Unindent();
                ImGui::PopID();
                continue;
            }
            if (item.target.empty())
                ImGui::BulletText("%s: %s (%llu bytes, SHA-256 %.12s...)", from.c_str(), item.name.c_str(),
                                  static_cast<unsigned long long>(item.size), item.digest.c_str());
            else
                ImGui::BulletText("%s: %s, a patch to %s (SHA-256 %.12s...)", from.c_str(), item.name.c_str(),
                                  item.target.c_str(), item.digest.c_str());
        }
    }
    if (!_start.code()->refused().empty()) {
        ImGui::TextWrapped("This code can't run, and is left out:");
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.4f, 1.0f));
        for (const std::string &reason : _start.code()->refused())
            ImGui::BulletText("%s", reason.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::TextWrapped("Without it the game uses its own code, and the mods may not work as intended. Agreeing "
                       "covers this start only; you'll be asked again next time.");
    ImGui::PopTextWrapPos();
    // Answering drops the review, and `items` with it.
    const bool hasCode = !items.empty();
    bool close = false;
    if (hasCode && ImGui::Button("Run Their Code")) {
        _start.runCode(true);
        close = true;
    }
    if (hasCode)
        ImGui::SameLine();
    if (!close && ImGui::Button(hasCode ? "Start Without It" : "Start")) {
        _start.runCode(false);
        close = true;
    }
    ImGui::SameLine();
    if (!close && ImGui::Button("Cancel")) {
        _status = "Not started";
        _start.cancel();
        close = true;
    }
    if (close)
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    if (close)
        afterStart(launch);
}

void Launcher::openMods() {
    _modsOpen = true;
    _modsConflicts.clear();
    _modsError.clear();
    _namePrompt = NamePrompt::kNone;
    if (Error err = _mods.open(_contentRoots, _contentMainIni, _selected, _config.get(_selected, "gameid"),
                               _config.get(_selected, "path"))) {
        _modsError = err.message;
        return;
    }
    reviewMods();
}

void Launcher::reviewMods() {
    _modScript = {};
    _modSource = {};
    _modsConflicts.clear();
    _modsReview = {};
    _modsReleases.clear();
    _modsOfficialProblems.clear();
    _modsOfficialError.clear();
    _modsSplitLayers.clear();
    _modsAddOns.clear();
    _modsCanCapture = false;
    _modsTranslations = false;
    _languageFor.clear();
    if (const MetaEngine *meta = findEngine(_config.get(_selected, "engine"))) {
        const GameTarget target = targetFromConfig(_config, _selected);
        _modsCanCapture = importedFolder(target.path);
        if (importedFolder(target.path)) {
            std::vector<std::string> played;
            for (const OfficialLayerSplit &split : meta->officialLayersIn(target, played))
                _modsSplitLayers.push_back(split.plan.id);
        }
        _modsAddOns = _mods.untakenAddOns(meta->addOnsIn(target));
        const ContentGame base = meta->contentGame(target);
        _modsTranslations = base.support.translations;
        _modsSubtitles = base.support.subtitles;
        ContentGame game;
        if (Error err = _mods.officialGame(base, game, _modsOfficialProblems))
            _modsOfficialError = err.message;
        else if (Error err = officialReleaseChoices(game, _modsReleases))
            _modsOfficialError = err.message;
    }
    const ContentSelection &selection = _mods.selection();
    if (selection.state != ContentSelectionState::kSelected)
        return;
    (void)_mods.conflicts(selection.profile.profileId, _modsConflicts);
    _modsReview = _mods.review(selection.profile.profileId);
}

void Launcher::modsChanged(const Error &error, const std::string &done) {
    if (error) {
        _status = error.message;
        return;
    }
    _status = done;
    _mods.syncTo(_config);
    reviewMods();
}

void Launcher::drawModsWindow() {
    if (!_modsOpen)
        return;
    // The game may have been removed or another one selected meanwhile.
    if (_mods.target() != _selected && _modsError.empty()) {
        _modsOpen = false;
        return;
    }
    const std::string title = "Mods: " + _config.get(_selected, "description") + "###mods";
    if (!beginWindow(title.c_str(), &_modsOpen, WindowSize::kLarge)) {
        ImGui::End();
        return;
    }
    if (!_modsError.empty()) {
        ImGui::TextWrapped("This game's mods can't be shown: %s", _modsError.c_str());
        ImGui::End();
        return;
    }
    const MetaEngine *meta = findEngine(_config.get(_selected, "engine"));
    const ContentSupport support = meta ? meta->contentSupport() : ContentSupport{};
    if (!support.overlays && !support.nativeMods) {
        const std::string notYet = meta ? meta->contentNotYet() : std::string();
        ImGui::TextWrapped("This game's engine doesn't load mods yet%s%s; choices are saved for when it does, "
                           "and every start plays the game as it is.",
                           notYet.empty() ? "" : ": ", notYet.c_str());
    }

    drawModsProfiles();
    const ContentSelection &selection = _mods.selection();
    const StoredContentProfile *editing =
        selection.state == ContentSelectionState::kSelected ? _mods.findProfile(selection.profile.profileId) : nullptr;

    ImGui::SeparatorText("Official Content");
    drawModsOfficial(editing);

    ImGui::SeparatorText("Community Mods");
    drawModsAddOns();
    drawModsList(editing);
    if (editing && !editing->choices.enabledMods.empty())
        drawModsOrder(*editing);

    ImGui::SeparatorText("Language");
    drawModsLanguage(editing);

    ImGui::SeparatorText("Enhancements");
    ImGui::TextDisabled("None for this game.");
    ImGui::End();
    drawNamePrompt();
    drawProfileImport();
    drawSelectConfirm();
    drawImportWarnings();
    drawPackageLayout();
    drawCapture();
    drawScriptSettings();
    if (_modsAction) {
        const auto action = std::exchange(_modsAction, nullptr);
        modsChanged(action(), _modsActionDone);
    }
}

void Launcher::modsLater(std::function<Error()> action, std::string done) {
    _modsAction = std::move(action);
    _modsActionDone = std::move(done);
}

void Launcher::drawModsProfiles() {
    const ContentSelection &selection = _mods.selection();
    const bool selected = selection.state == ContentSelectionState::kSelected;
    const std::string current = selected ? selection.profile.name : "Vanilla (No Mods)";
    ImGui::TextUnformatted("Profile");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##profile", current.c_str())) {
        if (ImGui::Selectable("Vanilla (No Mods)", !selected))
            modsLater([this] { return _mods.select(""); }, "Playing without mods");
        for (const ContentProfileInventoryEntry &entry : _mods.profiles()) {
            if (!_mods.findProfile(entry.profile.profileId))
                continue;
            const std::string label = entry.profile.name + "##" + entry.profile.profileId;
            const bool current = selected && selection.profile.profileId == entry.profile.profileId;
            if (ImGui::Selectable(label.c_str(), current) && !current) {
                if (_mods.missingMods(entry.profile.profileId).empty())
                    modsLater([this, id = entry.profile.profileId] { return _mods.select(id); },
                              "Selected " + entry.profile.name);
                else
                    _confirmSelect = entry.profile.profileId;
            }
        }
        ImGui::EndCombo();
    }
    if (selection.state == ContentSelectionState::kUnavailable && !selection.diagnostic.empty())
        ImGui::TextWrapped("The saved choice can't be used: %s", selection.diagnostic.c_str());
    if (selected) {
        const std::vector<std::string> missing = _mods.missingMods(selection.profile.profileId);
        if (!missing.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.4f, 1.0f));
            ImGui::TextWrapped("Missing from this profile: %s. They can't be loaded until they're found "
                               "(Find... in the list below).",
                               modNames(missing).c_str());
            ImGui::PopStyleColor();
        }
    }

    const auto prompt = [this](NamePrompt kind, const std::string &initial) {
        _namePrompt = kind;
        _nameBuffer.fill('\0');
        initial.copy(_nameBuffer.data(), _nameBuffer.size() - 1);
    };
    if (ImGui::Button("New..."))
        prompt(NamePrompt::kCreate, "");
    ImGui::BeginDisabled(!selected);
    ImGui::SameLine();
    if (ImGui::Button("Rename..."))
        prompt(NamePrompt::kRename, selection.profile.name);
    ImGui::SameLine();
    if (ImGui::Button("Duplicate..."))
        prompt(NamePrompt::kDuplicate, selection.profile.name + " copy");
    ImGui::SameLine();
    ImGui::BeginDisabled(_pickState->pending);
    if (ImGui::Button("Export...")) {
        static const SDL_DialogFileFilter kFilters[] = {{"Reluva profiles", "ini"}};
        _modsExporting = selection.profile.profileId;
        choose(Pick::kExportProfile, LauncherDialog::kSaveFile, kFilters, 1);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Save this profile's mods and order to share; it names mods, not folders, and each "
                          "mod's package and signer where known");
    ImGui::SameLine();
    ImGui::Checkbox("With Links", &_exportLinks);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Also name the web page your browser said each mod's package came from,\n"
                          "without any part of its address that could be private");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(_pickState->pending);
    if (ImGui::Button("Import...")) {
        static const SDL_DialogFileFilter kFilters[] = {{"Reluva profiles", "ini"}, {"All files", "*"}};
        choose(Pick::kImportProfile, LauncherDialog::kOpenFile, kFilters, 2);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Make a new profile from one someone exported, using your copies of its mods");
    ImGui::EndDisabled();

    // Only a profile not in use can be retired; its file and saves are kept.
    std::vector<const ContentProfileInventoryEntry *> inactive;
    for (const ContentProfileInventoryEntry &entry : _mods.profiles())
        if (entry.state == ContentProfileLifecycle::kInactive && entry.primaryUsable)
            inactive.push_back(&entry);
    if (!inactive.empty()) {
        ImGui::SameLine();
        if (ImGui::Button("Retire..."))
            ImGui::OpenPopup("retire");
        if (ImGui::BeginPopup("retire")) {
            ImGui::TextDisabled("Hide a profile not in use (its saves are kept)");
            for (const ContentProfileInventoryEntry *entry : inactive) {
                const std::string label = entry->profile.name + "##" + entry->profile.profileId;
                if (ImGui::Selectable(label.c_str()))
                    modsLater([this, id = entry->profile.profileId] { return _mods.retireProfile(id); },
                              "Retired " + entry->profile.name);
            }
            ImGui::EndPopup();
        }
    }
    if (!_mods.drafts().empty()) {
        ImGui::TextDisabled("Unfinished imports:");
        for (const ContentImportDraft &draft : _mods.drafts()) {
            ImGui::PushID(draft.draftId.c_str());
            const auto waiting = std::count(draft.selected.begin(), draft.selected.end(), std::string());
            ImGui::BulletText("%s (%d of %d mods not chosen yet)", draft.portable.name.c_str(),
                              static_cast<int>(waiting), static_cast<int>(draft.selected.size()));
            ImGui::SameLine();
            if (ImGui::SmallButton("Continue")) {
                ContentProfileImport import;
                std::vector<std::string> selected;
                if (Error err = _mods.openImportDraft(draft.draftId, import, selected))
                    _status = err.message;
                else
                    openImport(std::move(import), std::move(selected));
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Discard"))
                modsLater([this, id = draft.draftId] { return _mods.discardImportDraft(id); },
                          "Discarded the import of " + draft.portable.name);
            ImGui::PopID();
        }
    }
}

namespace {

std::string releaseLabel(const OfficialReleaseChoice &choice) {
    if (choice.layers.empty())
        return choice.release + " (as added)";
    std::string layers;
    for (const std::string &layer : choice.layers)
        layers += (layers.empty() ? "" : ", ") + layer;
    return choice.release + " (" + layers + ")";
}

} // namespace

bool Launcher::importedFolder(const std::filesystem::path &path) const {
    if (_libraryDir.empty() || path.empty())
        return false;
    const auto relative = path.lexically_normal().lexically_relative(_libraryDir.lexically_normal());
    return !relative.empty() && *relative.begin() != "..";
}

// Moves the layers out of the folder Reluva imported, which keeps
// playing what it played (keepOfficialLayers).
Error Launcher::keepSelectedLayers() {
    const MetaEngine *meta = findEngine(_config.get(_selected, "engine"));
    const GameTarget target = targetFromConfig(_config, _selected);
    if (!meta || !importedFolder(target.path))
        return Error::fail("Only a game Reluva imported has its layers kept apart");
    std::vector<std::string> played;
    auto splits = meta->officialLayersIn(target, played);
    return _mods.keepOfficialLayers(std::move(splits), played);
}

void Launcher::drawModsOfficial(const StoredContentProfile *editing) {
    if (!_modsOfficialError.empty()) {
        ImGui::TextWrapped("The game's patches and expansions can't be read: %s", _modsOfficialError.c_str());
    } else if (!_modsSplitLayers.empty()) {
        std::string layers;
        for (const std::string &layer : _modsSplitLayers)
            layers += (layers.empty() ? "" : ", ") + layer;
        ImGui::TextWrapped("This game's folder holds %s. Kept apart, each profile can choose the release it plays; "
                           "it plays as now until one does.",
                           layers.c_str());
        if (ImGui::Button("Keep Them as Releases"))
            modsLater([this] { return keepSelectedLayers(); }, "Kept " + layers + " as releases");
    } else if (_modsReleases.size() <= 1) {
        ImGui::TextDisabled("The game as added; no patches or expansions have been added for it.");
    } else {
        // Without a profile, the game's own choice, which plays then.
        if (!editing)
            ImGui::TextDisabled("Without a mod profile:");
        const std::vector<std::string> &chosen = editing ? editing->choices.officialContent : _mods.targetOfficial();
        const auto current = std::find_if(_modsReleases.begin(), _modsReleases.end(),
                                          [&](const OfficialReleaseChoice &choice) { return choice.layers == chosen; });
        // A choice whose layers are gone or changed is kept until another is
        // made, and fails the start meanwhile.
        std::string preview = current != _modsReleases.end() ? releaseLabel(*current) : "Unavailable:";
        if (current == _modsReleases.end())
            for (const std::string &layer : chosen)
                preview += " " + layer;
        if (ImGui::BeginCombo("Release", preview.c_str())) {
            for (const OfficialReleaseChoice &choice : _modsReleases) {
                const std::string label = releaseLabel(choice);
                if (!ImGui::Selectable(label.c_str(), current != _modsReleases.end() && &*current == &choice))
                    continue;
                if (editing)
                    modsLater([this, profile = editing->profileId,
                               layers = choice.layers] { return _mods.setOfficial(profile, layers); },
                              "Plays " + label);
                else
                    modsLater([this, layers = choice.layers] { return _mods.setTargetOfficial(layers); },
                              "Plays " + label + " without a profile");
            }
            ImGui::EndCombo();
        }
    }
    for (const OfficialLayerProblem &problem : _modsOfficialProblems)
        ImGui::TextWrapped("%s can't be used: %s", problem.id.c_str(), problem.reason.c_str());
}

// Copies, so the game's folder stays as the player left it; every profile
// then plays them as before (takeAddOns).
void Launcher::drawModsAddOns() {
    if (_modsAddOns.empty())
        return;
    std::string names;
    for (const ContentAddOn &addOn : _modsAddOns)
        names += (names.empty() ? "" : ", ") + addOn.name;
    ImGui::TextWrapped("The game's folder holds add-ons: %s. A mod profile leaves them out until they're taken as "
                       "mods; taking them copies them, enabled in every profile, and leaves the folder as it is.",
                       names.c_str());
    if (ImGui::Button("Take Them as Mods"))
        modsLater([this, addOns = _modsAddOns] { return _mods.takeAddOns(addOns); }, "Took " + names + " as mods");
}

void Launcher::drawModsList(const StoredContentProfile *editing) {
    if (!editing)
        ImGui::TextDisabled("Select or create a profile to choose mods.");
    const ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY;
    // Rows for every mod up to eight, then it scrolls; one more for the header.
    const float rows = static_cast<float>(std::min<size_t>(_mods.mods().size(), 8) + 1);
    const float tableHeight = rows * ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().CellPadding.y * 2;
    if (_mods.mods().empty()) {
        ImGui::TextDisabled("No mods added for this game yet.");
    } else if (ImGui::BeginTable("mods", 5, flags, ImVec2(0, tableHeight))) {
        ImGui::TableSetupColumn("On", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Version", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        for (const RegisteredModObservation &mod : _mods.mods()) {
            const std::string &id = mod.record.id;
            const std::string label = modLabel(mod);
            ImGui::PushID(id.c_str());
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            bool on = editing && contains(editing->choices.enabledMods, id);
            if (mod.metadataUsable && mod.observed.kind == ContentKind::kTranslation) {
                // A language, not a mod: chosen under Language.
                ImGui::TextDisabled("-");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("A translation: chosen under Language, not turned on here");
            } else {
                ImGui::BeginDisabled(!editing);
                if (ImGui::Checkbox("##on", &on) && editing)
                    modsLater(
                        [this, profile = editing->profileId, id, on] { return _mods.setEnabled(profile, id, on); },
                        (on ? "Enabled " : "Disabled ") + label);
                ImGui::EndDisabled();
            }
            ImGui::TableNextColumn();
            if (ImGui::Selectable(label.c_str(), _modsDetail == id))
                _modsDetail = _modsDetail == id ? std::string() : id;
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", mod.record.folder.string().c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(mod.metadataUsable ? mod.observed.version.c_str()
                                                      : mod.record.metadata.version.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(mod.metadataUsable ? contentKindLabel(mod.observed.kind) : "");
            ImGui::TableNextColumn();
            if (mod.folderState == LocalModFolderState::kMissing) {
                ImGui::BeginDisabled(_pickState->pending);
                if (ImGui::SmallButton("Find...")) {
                    _modsRelocating = id;
                    choose(Pick::kMovedModFolder, LauncherDialog::kOpenFolder);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("The folder isn't where it was: show where the mod is now");
                ImGui::EndDisabled();
                ImGui::PopID();
                continue;
            }
            const bool ready = mod.folderState == LocalModFolderState::kAvailable && mod.metadataUsable;
            ImGui::TextUnformatted(ready || mod.folderState != LocalModFolderState::kAvailable
                                       ? folderStateLabel(mod.folderState)
                                       : "Unreadable");
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (const RegisteredModObservation *detail = _modsDetail.empty() ? nullptr : _mods.findMod(_modsDetail))
        drawModDetails(*detail);
    ImGui::BeginDisabled(_pickState->pending);
    if (ImGui::Button("Add Mod Folder...")) {
        choose(Pick::kModFolder, LauncherDialog::kOpenFolder);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Use a mod from the folder it's in; nothing is copied or changed");
    ImGui::SameLine();
    if (ImGui::Button("Add Mod Package...")) {
        static const SDL_DialogFileFilter kFilters[] = {{"Mod packages", "zip;7z;rar;exe"}, {"All files", "*"}};
        choose(Pick::kModPackage, LauncherDialog::kOpenFile, kFilters, 2);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip(
            "Unpack a mod's .zip, .7z or .rar, or one that unpacks itself, into Reluva's own mod folder; the "
            "package is left as it was, and never run");
    ImGui::SameLine();
    ImGui::BeginDisabled(!_modsCanCapture);
    if (ImGui::Button("Keep a Patched Copy's Changes...")) {
        choose(Pick::kCaptureInstall, LauncherDialog::kOpenFolder);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip(_modsCanCapture
                              ? "Compare a copy of the game that was patched outside Reluva with the game's own "
                                "files; what differs is kept as a mod, and the copy is left as it was"
                              : "Only for a game Reluva imported, whose files are the originals a patched copy is "
                                "compared with");
    ImGui::EndDisabled();
    // On a line of their own: beside the others they'd be past the window's edge.
    if (ImGui::Button("Refresh"))
        modsLater([this] { return _mods.refresh(); }, "Mods checked again");
    ImGui::SameLine();
    // Reading every file of the stores can take a while: away from the window.
    if (_sharing.valid() && _sharing.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const ContentDedupReport report = _sharing.get();
        _status = report.shared ? std::to_string(report.shared) +
                                      " files now share their disk space with an identical "
                                      "one (" +
                                      std::to_string(report.bytes / (1024 * 1024)) + " MiB)"
                                : "No files shared";
        if (report.unsupported)
            _status += "; " + std::to_string(report.unsupported) + " identical files left, as their disk can't";
        if (!report.problems.empty())
            _status += "; " + report.problems.front();
    }
    ImGui::BeginDisabled(_sharing.valid());
    if (ImGui::Button(_sharing.valid() ? "Sharing..." : "Share Identical Files")) {
        _sharing = std::async(std::launch::async, [stores = _mods.managedStores()] {
            ContentDedupReport report;
            if (Error err = dedupContentStores(stores, report))
                report.problems.push_back(err.message);
            return report;
        });
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Let identical files in Reluva's own mod and layer folders share disk space, where the disk "
                          "can (Btrfs, XFS, APFS); your own mod folders aren't touched");
}

void Launcher::drawModsLanguage(const StoredContentProfile *editing) {
    _languageText.clear();
    std::vector<const RegisteredModObservation *> packs;
    for (const RegisteredModObservation &mod : _mods.mods())
        if (mod.metadataUsable && mod.observed.kind == ContentKind::kTranslation)
            packs.push_back(&mod);
    const std::string chosen = editing ? editing->choices.translation : std::string();
    const RegisteredModObservation *current = chosen.empty() ? nullptr : _mods.findMod(chosen);
    if (!_modsTranslations && chosen.empty()) {
        ImGui::TextDisabled(packs.empty() ? "This game can't show a translation yet."
                                          : "This game can't show a translation yet; its translations are kept for "
                                            "when it can.");
        return;
    }
    if (!_modsTranslations)
        ImGui::TextWrapped("This game can't show a translation yet: a profile that plays in one doesn't start.");
    constexpr const char *kOwn = "The Game's Own Text";
    ImGui::BeginDisabled(!editing);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 18);
    if (ImGui::BeginCombo("##language", current          ? modLabel(*current).c_str()
                                        : chosen.empty() ? kOwn
                                                         : chosen.c_str())) {
        if (ImGui::Selectable(kOwn, chosen.empty()) && editing && !chosen.empty())
            modsLater([this, profile = editing->profileId] { return _mods.setTranslation(profile, ""); },
                      "Playing in the game's own text");
        for (const RegisteredModObservation *pack : packs) {
            const std::string label = modLabel(*pack);
            const std::string item = label + " (" + pack->observed.translationLanguage + ")##" + pack->record.id;
            if (ImGui::Selectable(item.c_str(), chosen == pack->record.id) && editing && chosen != pack->record.id)
                modsLater([this, profile = editing->profileId,
                           id = pack->record.id] { return _mods.setTranslation(profile, id); },
                          "Playing in " + label);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", pack->record.folder.string().c_str());
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    if (_modsSubtitles)
        drawModsSubtitles(editing);
    if (!editing)
        ImGui::TextDisabled("Select or create a profile to choose its language.");
    if (packs.empty())
        ImGui::TextDisabled("No translations added: add one as a mod is, with Add Mod Folder... or Add Mod "
                            "Package....");
    if (!current || !_modsTranslations || current->folderState != LocalModFolderState::kAvailable)
        return;
    // Worked out again for another pack, or after Refresh.
    const std::string key = current->record.id + "\n" + current->record.folder.string();
    if (_languageFor != key && !_languageWork.valid()) {
        _languageFor = key;
        _language.reset();
        const MetaEngine *meta = findEngine(_config.get(_selected, "engine"));
        _languageWork = std::async(
            std::launch::async, [meta, target = targetFromConfig(_config, _selected), folder = current->record.folder] {
                LanguageProgress out;
                if (!meta)
                    out.error = "This game's engine isn't in this build";
                else if (Error err = meta->translationProgress(target, folder, out.progress))
                    out.error = err.message;
                return out;
            });
    }
    if (_languageWork.valid() && _languageWork.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        _language = _languageWork.get();
    if (!_language || _languageFor != key) {
        _languageText = "Reading the game's text...";
        ImGui::TextDisabled("%s", _languageText.c_str());
        return;
    }
    if (!_language->error.empty()) {
        _languageText = "Its lines can't be counted: " + _language->error;
        ImGui::TextWrapped("%s", _languageText.c_str());
        return;
    }
    const TranslationProgress &p = _language->progress;
    std::string text = std::to_string(p.translated) + " of the game's " + std::to_string(p.lines) + " lines translated";
    if (p.outOfDate)
        text += "; " + std::to_string(p.outOfDate) + " out of date, shown in English";
    if (p.unknown)
        text += "; " + std::to_string(p.unknown) + " for text the game hasn't got";
    if (p.missingLetters)
        text += "; " + std::to_string(p.missingLetters) + " with letters its font can't draw";
    if (p.spoken)
        text += "; " + std::to_string(p.subtitled) + " of the game's " + std::to_string(p.spoken) +
                " spoken lines subtitled";
    else if (p.subtitles)
        text += "; " + std::to_string(p.subtitles) + " subtitles, the game's spoken lines not known";
    _languageText = text;
    ImGui::TextWrapped("%s", text.c_str());
    if (p.outOfDate || p.unknown || p.missingLetters)
        ImGui::TextDisabled("reluva-tool's translation-check names each line.");
}

void Launcher::drawModsSubtitles(const StoredContentProfile *editing) {
    struct Choice {
        const char *value;
        const char *label;
    };
    static constexpr Choice kChoices[] = {
        {"", "The Game's Way"},
        {"off", "Off"},
        {"on", "On"},
        {"speaker", "On, With Who Speaks"},
    };
    const std::string chosen = editing ? editing->choices.subtitles : std::string();
    const char *shown = chosen.c_str();
    for (const Choice &choice : kChoices)
        if (chosen == choice.value)
            shown = choice.label;
    ImGui::BeginDisabled(!editing);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 18);
    if (ImGui::BeginCombo("Subtitles##subtitles", shown)) {
        for (const Choice &choice : kChoices)
            if (ImGui::Selectable(choice.label, chosen == choice.value) && editing && chosen != choice.value)
                modsLater([this, profile = editing->profileId,
                           value = std::string(choice.value)] { return _mods.setSubtitles(profile, value); },
                          std::string("Subtitles: ") + choice.label);
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Spoken lines Reluva shows over the game. The game's way: on when the language holds "
                          "them, else off; never over a line the game shows itself.");
}

void Launcher::drawModDetails(const RegisteredModObservation &mod) {
    const ModInfo &info = mod.observed;
    const auto name = [this](const std::string &package) {
        for (const RegisteredModObservation &other : _mods.mods())
            if (other.packageId == package)
                return modLabel(other);
        return package;
    };
    const auto list = [&](const std::vector<std::string> &packages) {
        std::string text;
        for (const std::string &package : packages)
            text += (text.empty() ? "" : ", ") + name(package);
        return text;
    };
    ImGui::BeginChild("details", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
    const std::string version = mod.metadataUsable ? info.version : mod.record.metadata.version;
    ImGui::Text("%s%s%s", modLabel(mod).c_str(), version.empty() ? "" : " ", version.c_str());
    if (mod.metadataUsable) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", contentKindLabel(info.kind));
    }
    if (!info.author.empty())
        ImGui::Text("By %s", info.author.c_str());
    if (!info.description.empty())
        ImGui::TextWrapped("%s", info.description.c_str());
    if (!info.required.empty())
        ImGui::TextWrapped("Needs: %s", list(info.required).c_str());
    if (!info.conflicts.empty())
        ImGui::TextWrapped("Can't be used with: %s", list(info.conflicts).c_str());
    if (!info.softConflicts.empty())
        ImGui::TextWrapped("May not work well with: %s", list(info.softConflicts).c_str());
    if (!mod.packageId.empty())
        ImGui::TextDisabled("Package %s", mod.packageId.c_str());
    if (!mod.manifestPresent && mod.metadataUsable)
        ImGui::TextDisabled("No reluva.mod.ini: named after its folder, with no requirements known.");
    if (!mod.diagnostic.empty())
        ImGui::TextWrapped("%s", mod.diagnostic.c_str());
    drawModScript(mod);
    drawModSource(mod);
    ImGui::TextDisabled("%s", mod.record.folder.string().c_str());

    ImGui::BeginDisabled(mod.folderState != LocalModFolderState::kAvailable);
    if (ImGui::SmallButton("Open Folder")) {
        if (Error err = openFolder(mod.record.folder))
            _status = "Can't open the folder: " + err.message;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::SmallButton("Remove from List")) {
        modsLater([this, id = mod.record.id] { return _mods.removeMod(id); }, "Removed " + modLabel(mod));
        _modsDetail.clear();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Forget this mod; its folder isn't touched. Only once no profile uses it,\n"
                          "including the copy each profile keeps of its last version.");
    ImGui::EndChild();
}

namespace {

// A time kept as seconds since 1970, in UTC, as the day and minute.
std::string utcTime(int64_t seconds) {
    const std::chrono::sys_seconds at{std::chrono::seconds(seconds)};
    const auto day = std::chrono::floor<std::chrono::days>(at);
    const std::chrono::year_month_day date{day};
    const std::chrono::hh_mm_ss time{at - day};
    char text[48];
    std::snprintf(text, sizeof text, "%04d-%02u-%02u %02d:%02d UTC", static_cast<int>(date.year()),
                  static_cast<unsigned>(date.month()), static_cast<unsigned>(date.day()),
                  static_cast<int>(time.hours().count()), static_cast<int>(time.minutes().count()));
    return text;
}

} // namespace

void Launcher::drawModSource(const RegisteredModObservation &mod) {
    if (_modSource.localId != mod.record.id) {
        _modSource = {mod.record.id, {}, {}, {}};
        if (Error e = _mods.provenance(mod.record.id, _modSource.provenance))
            _modSource.problem = e.message;
        _modSource.note.assign(kMaxContentProvenanceText + 1, '\0');
        std::copy(_modSource.provenance.note.begin(), _modSource.provenance.note.end(), _modSource.note.begin());
    }
    if (!ImGui::TreeNode("Where It Came From"))
        return;
    if (!_modSource.problem.empty())
        ImGui::TextWrapped("Its record can't be read: %s", _modSource.problem.c_str());
    if (const auto &capture = _modSource.provenance.capture)
        ImGui::TextWrapped("Kept from %s on %s: the %llu files there that differ from the game's own. Reluva "
                           "doesn't know what changed them.",
                           capture->folder.c_str(), utcTime(capture->capturedAt).c_str(),
                           static_cast<unsigned long long>(capture->files));
    else if (_modSource.provenance.packages.empty())
        ImGui::TextWrapped("Added from a folder: Reluva doesn't know where it came from.");
    for (auto it = _modSource.provenance.packages.rbegin(); it != _modSource.provenance.packages.rend(); ++it) {
        ImGui::PushID(&*it);
        ImGui::TextWrapped("Unpacked from %s on %s", it->fileName.c_str(), utcTime(it->importedAt).c_str());
        ImGui::TextDisabled("SHA-256 %s", it->sha256.c_str());
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Certain: a package with this SHA-256 holds exactly these bytes");
        if (const auto &check = it->signature) {
            if (check->unchecked.empty())
                ImGui::TextWrapped("Signed by %s key %s", check->signer.format.c_str(), check->signer.id.c_str());
            else
                ImGui::TextWrapped("Signed by %s key %s, but not checked: %s", check->signer.format.c_str(),
                                   check->signer.id.c_str(), check->unchecked.c_str());
            if (!check->signer.key.empty()) {
                ImGui::TextDisabled("Key %s", check->signer.key.c_str());
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Compare it with the key the author posts: a signature proves who holds the "
                                      "key, not who they are");
            }
            if (!check->comment.empty())
                ImGui::TextWrapped("Signed comment: %s", check->comment.c_str());
        } else {
            ImGui::TextDisabled("Unsigned");
        }
        if (it->signerChanged) {
            ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.4f, 1.0f), "Not signed by the key this mod was signed by before");
            if (ImGui::SmallButton("Accept New Signer")) {
                if (Error e = _mods.acceptSigner(mod.record.id)) {
                    _status = "Can't accept it: " + e.message;
                } else {
                    _status = "Accepted the new signer of " + modLabel(mod);
                    // Read again next frame: this loop is still drawing its packages.
                    _modSource.localId.clear();
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Once you're sure this package comes from the mod's author: later packages are then "
                                  "checked against its key");
        }
        if (it->mark) {
            if (!it->mark->url.empty())
                ImGui::TextWrapped("Your browser says it was downloaded from %s", it->mark->url.c_str());
            if (!it->mark->referrer.empty())
                ImGui::TextWrapped("Your browser says it was linked from %s", it->mark->referrer.c_str());
            ImGui::TextDisabled("Not checked: %s keeps what the browser wrote, which can be wrong",
                                it->mark->system.c_str());
        } else {
            ImGui::TextDisabled("No download mark: the system kept none for this package");
        }
        ImGui::Separator();
        ImGui::PopID();
    }
    ImGui::TextUnformatted("Your note");
    ImGui::InputTextMultiline("##note", _modSource.note.data(), _modSource.note.size(),
                              ImVec2(-1, ImGui::GetTextLineHeight() * 3));
    if (ImGui::SmallButton("Save Note")) {
        const std::string note(_modSource.note.data());
        if (Error e = _mods.setProvenanceNote(mod.record.id, note)) {
            _status = "Can't keep the note: " + e.message;
        } else {
            _modSource.provenance.note = note;
            _status = "Note kept for " + modLabel(mod);
        }
    }
    ImGui::TreePop();
}

void Launcher::drawModScript(const RegisteredModObservation &mod) {
    if (_modScript.localId != mod.record.id) {
        _modScript = {mod.record.id, ContentScriptLevel::kNone, {}, false};
        if (const auto file = fs::findFile(mod.record.folder, kContentScriptName)) {
            _modScript.present = true;
            std::vector<uint8_t> bytes;
            // The header is all that's needed: the first two lines.
            std::error_code ec;
            const uint64_t size = std::filesystem::file_size(*file, ec);
            const uint64_t head = std::min<uint64_t>(ec ? 0 : size, 256);
            if (Error e = readContentFileRange(*file, 0, head, head, bytes);
                e || (e = parseContentScriptHeader(bytes, _modScript.wants)))
                _modScript.problem = e.message;
        }
    }
    if (!_modScript.present)
        return;
    if (!_modScript.problem.empty()) {
        ImGui::TextWrapped("Its script can't run: %s", _modScript.problem.c_str());
        return;
    }
    ImGui::TextWrapped("Its script asks to %s. You'll be asked whether to let it, and how far, when the game starts.",
                       contentScriptLevelDescription(_modScript.wants));
    const MetaEngine *meta = findEngine(_config.get(_selected, "engine"));
    const bool settings = _modScript.wants >= ContentScriptLevel::kSettings && meta && meta->contentScriptLimits() &&
                          _mods.selection().state == ContentSelectionState::kSelected;
    if (!settings)
        return;
    if (ImGui::SmallButton("Settings..."))
        openScriptSettings(mod);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The script's settings for the selected profile. Showing them runs only the part of\n"
                          "the script that describes them, which can't read or change any file.");
}

void Launcher::openScriptSettings(const RegisteredModObservation &mod) {
    ScriptSettings next{modLabel(mod), {}, {}, {}, {}};
    const auto limits = findEngine(_config.get(_selected, "engine"))->contentScriptLimits();
    // Where setSavePaths puts the profile's folder for a start.
    next.file = contentScriptDataPath(
        _contentRoots.data / "games" / _selected / "profiles" / _mods.selection().profile.profileId, mod.record.id);
    std::vector<uint8_t> script;
    ContentScriptRun run{ContentScriptLevel::kSettings, *limits, nullptr, {}};
    ContentScriptResult result;
    const auto file = fs::findFile(mod.record.folder, kContentScriptName);
    Error e = file ? readContentFile(*file, limits->scriptBytes, script) : Error::fail("Its script is gone");
    if (!e)
        e = loadContentScriptData(next.file, 4 * limits->storedBytes + 64 * 1024, run.data);
    if (!e)
        e = runContentScript(script, std::string(kContentScriptName), run, result);
    if (e)
        next.error = e.message;
    else if (result.options.empty())
        next.error = "Its script has no settings.";
    next.options = std::move(result.options);
    next.data = std::move(run.data);
    // A value that isn't one an option can have (the script changed) is the default.
    for (const ContentScriptOption &option : next.options) {
        auto &value = next.data.settings[option.id];
        if (!validContentScriptValue(option, value))
            value = option.defaultValue;
    }
    _scriptSettings = std::move(next);
}

void Launcher::drawScriptSettings() {
    if (!_scriptSettings)
        return;
    const char *title = "Mod settings";
    ImGui::OpenPopup(title);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ScriptSettings &edit = *_scriptSettings;
    ImGui::PushTextWrapPos(420 * ImGui::GetStyle().FontScaleDpi);
    ImGui::TextWrapped("%s, for this profile. They apply where the script is allowed its settings when the game "
                       "starts; otherwise it uses its own defaults.",
                       edit.label.c_str());
    if (!edit.error.empty())
        ImGui::TextWrapped("%s", edit.error.c_str());
    ImGui::PopTextWrapPos();
    for (size_t i = 0; i < edit.options.size(); ++i) {
        const ContentScriptOption &option = edit.options[i];
        std::string &value = edit.data.settings[option.id];
        ImGui::PushID(static_cast<int>(i));
        switch (option.kind) {
        case ContentScriptOption::Kind::kToggle: {
            bool on = value == "1";
            if (ImGui::Checkbox(option.label.c_str(), &on))
                value = on ? "1" : "0";
            break;
        }
        case ContentScriptOption::Kind::kNumber: {
            double number = std::strtod(value.c_str(), nullptr);
            if (ImGui::SliderScalar(option.label.c_str(), ImGuiDataType_Double, &number, &option.min, &option.max)) {
                char text[32];
                const auto end =
                    std::to_chars(text, text + sizeof text, std::clamp(number, option.min, option.max)).ptr;
                value.assign(text, end);
            }
            break;
        }
        case ContentScriptOption::Kind::kChoice:
            if (ImGui::BeginCombo(option.label.c_str(), value.c_str())) {
                for (const std::string &choice : option.choices)
                    if (ImGui::Selectable(choice.c_str(), choice == value))
                        value = choice;
                ImGui::EndCombo();
            }
            break;
        }
        ImGui::PopID();
    }
    bool close = false;
    if (!edit.options.empty() && ImGui::Button("Save")) {
        if (Error err = saveContentScriptData(edit.file, edit.data))
            _status = "Can't keep the settings: " + err.message;
        else
            _status = "Kept " + edit.label + "'s settings";
        close = true;
    }
    if (!edit.options.empty())
        ImGui::SameLine();
    if (ImGui::Button("Cancel"))
        close = true;
    if (close) {
        _scriptSettings.reset();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Launcher::drawModsOrder(const StoredContentProfile &editing) {
    ImGui::TextUnformatted("Load order (a mod's files replace those of the mods below it)");
    const std::vector<std::string> &order = editing.choices.enabledMods;
    bool anyNative = false;
    // Highest priority first, as players read a load order.
    for (size_t i = order.size(); i-- > 0;) {
        const std::string &id = order[i];
        const RegisteredModObservation *mod = _mods.findMod(id);
        const std::string label = mod ? modLabel(*mod) : id;
        ImGui::PushID(id.c_str());
        ImGui::BeginDisabled(i + 1 == order.size());
        if (ImGui::ArrowButton("##up", ImGuiDir_Up))
            modsLater([this, profile = editing.profileId, id] { return _mods.move(profile, id, 1); },
                      "Moved " + label + " up");
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(i == 0);
        if (ImGui::ArrowButton("##down", ImGuiDir_Down))
            modsLater([this, profile = editing.profileId, id] { return _mods.move(profile, id, -1); },
                      "Moved " + label + " down");
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextUnformatted(label.c_str());
        if (mod && mod->metadataUsable && mod->observed.kind == ContentKind::kNativeMod) {
            anyNative = true;
            ImGui::SameLine();
            if (ImGui::RadioButton("Runs as the Game", editing.choices.nativeMod == id))
                modsLater([this, profile = editing.profileId, id] { return _mods.setNative(profile, id); },
                          label + " runs as the game");
        }
        ImGui::PopID();
    }
    if (anyNative && !editing.choices.nativeMod.empty() && ImGui::SmallButton("Run the Base Game Instead"))
        modsLater([this, profile = editing.profileId] { return _mods.setNative(profile, ""); }, "The base game runs");

    drawModsAdvice(editing);

    const auto &chosen = editing.choices.resourceChoices;
    const std::string header = "Conflicts (" + std::to_string(_modsConflicts.size()) + ")###conflicts";
    if ((_modsConflicts.empty() && chosen.empty()) || !ImGui::CollapsingHeader(header.c_str()))
        return;
    const auto name = [this](const std::string &layer) {
        const std::string id = layer.rfind("mod:", 0) == 0 ? layer.substr(4) : layer;
        const RegisteredModObservation *mod = _mods.findMod(id);
        return mod ? modLabel(*mod) : id;
    };
    ImGui::TextWrapped("Each file goes to the mod highest in the order, unless you choose which one supplies it. "
                       "A choice is used while the chosen mod, or the game, has the file.");
    // Which one supplies `file`: the order, one of `layers`, or the game's own.
    const auto choose = [&](const std::string &file, const std::vector<std::string> &layers, const std::string &order) {
        const std::string key = normalizeArchiveName(file);
        const auto it = chosen.find(key);
        const std::string current = it == chosen.end()   ? "The Order (" + order + ")"
                                    : it->second.empty() ? std::string("The Game's Own")
                                                         : name("mod:" + it->second);
        ImGui::PushID(key.c_str());
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14);
        if (ImGui::BeginCombo("##from", current.c_str())) {
            if (ImGui::Selectable(("The Order (" + order + ")").c_str(), it == chosen.end()))
                modsLater([this, profile = editing.profileId, key] { return _mods.unchooseResource(profile, key); },
                          file + " goes by the order");
            for (const std::string &layer : layers) {
                const std::string id = layer.rfind("mod:", 0) == 0 ? layer.substr(4) : std::string();
                if (id.empty())
                    continue;
                if (ImGui::Selectable(name(layer).c_str(), it != chosen.end() && it->second == id))
                    modsLater(
                        [this, profile = editing.profileId, key, id] { return _mods.chooseResource(profile, key, id); },
                        file + " comes from " + name(layer));
            }
            if (ImGui::Selectable("The Game's Own", it != chosen.end() && it->second.empty()))
                modsLater([this, profile = editing.profileId, key] { return _mods.chooseResource(profile, key, ""); },
                          file + " comes from the game");
            ImGui::EndCombo();
        }
        ImGui::PopID();
        ImGui::SameLine();
        ImGui::TextUnformatted(file.c_str());
    };
    std::set<std::string> shown;
    for (const ContentConflict &conflict : _modsConflicts) {
        if (conflict.layers.empty())
            continue;
        const ContentContribution &winner = conflict.layers.back();
        std::vector<std::string> layers;
        for (const ContentContribution &contribution : conflict.layers)
            if (!contribution.deleted)
                layers.push_back(contribution.id);
        choose(conflict.name, layers, winner.deleted ? name(winner.id) + " removes it" : name(winner.id));
        shown.insert(normalizeArchiveName(conflict.name));
    }
    // Choices for files no longer in conflict: kept, and can be dropped.
    for (const auto &[file, id] : chosen) {
        if (shown.count(file))
            continue;
        std::vector<std::string> layers;
        if (!id.empty())
            layers.push_back("mod:" + id);
        choose(file, layers, "no other mod has it");
    }
}

void Launcher::drawModsAdvice(const StoredContentProfile &editing) {
    const RegisteredModResolution &review = _modsReview;
    const auto name = [this](const std::string &id) {
        const RegisteredModObservation *mod = _mods.findMod(id);
        return mod ? modLabel(*mod) : id;
    };
    if (review.state == RegisteredResolutionState::kBlocked) {
        const RegisteredFailure &failure = review.failure;
        std::string why;
        switch (failure.code) {
        case RegisteredFailureCode::kMissingCopy:
        case RegisteredFailureCode::kUnusableCopy:
            why = name(failure.localId) + "'s folder is missing, can't be read, or now holds another mod.";
            break;
        case RegisteredFailureCode::kMissingRequiredPackage:
            why = name(failure.localId) + " needs " + failure.packageId + ", which isn't enabled.";
            break;
        case RegisteredFailureCode::kHardConflict:
            why = name(failure.localId) + " can't be used with " +
                  (failure.relatedLocalId.empty() ? failure.packageId : name(failure.relatedLocalId)) + ".";
            break;
        case RegisteredFailureCode::kDependencyCycle:
            why = "The mods' requirements go round in a loop.";
            break;
        case RegisteredFailureCode::kAmbiguousPackage:
            why = "Two enabled copies are the same mod (" + failure.packageId + "); enable only one.";
            break;
        default:
            why = review.diagnostic;
        }
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.4f, 1.0f));
        ImGui::TextWrapped("These mods can't be used together. %s", why.c_str());
        ImGui::PopStyleColor();
        return;
    }
    for (const ModVersionDiagnostic &version : review.advice.versions) {
        if (version.match == ModVersionMatch::kMatch)
            continue;
        ImGui::BulletText("%s needs %s %s%s (%s installed)", name(version.requirement.dependentId).c_str(),
                          name(version.installedId).c_str(), versionOperatorLabel(version.requirement.op),
                          version.requirement.version.c_str(),
                          version.installedVersion.empty() ? "unknown" : version.installedVersion.c_str());
    }
    for (const ModSoftConflict &conflict : review.advice.softConflicts)
        ImGui::BulletText("%s may not work well with %s", name(conflict.dependentId).c_str(),
                          name(conflict.installedId).c_str());
    if (!review.orderChanged)
        return;
    // Shown highest priority first, like the load order above.
    std::string suggested;
    for (auto it = review.order.rbegin(); it != review.order.rend(); ++it)
        suggested += (suggested.empty() ? "" : ", ") + name(*it);
    ImGui::TextWrapped("The mods' own requirements suggest this order: %s", suggested.c_str());
    if (ImGui::SmallButton("Use This Order"))
        modsLater(
            [this, profile = editing.profileId, order = review.order] { return _mods.applyOrder(profile, order); },
            "Reordered the mods");
}

std::string Launcher::modNames(const std::vector<std::string> &ids) const {
    std::string names;
    for (const std::string &id : ids) {
        const RegisteredModObservation *mod = _mods.findMod(id);
        names += (names.empty() ? "" : ", ") + (mod ? modLabel(*mod) : id);
    }
    return names;
}

void Launcher::takeForImport(const std::string &id, const std::string &from) {
    if (id.empty() || _mods.rematchImport(*_profileImport))
        return;
    const PortableMatchProposal &match = _profileImport->matches[_importLocating];
    const PortableModReference &wanted = _profileImport->portable.mods[_importLocating];
    if (contains(match.candidates, id) || match.state == PortableMatchState::kManifestless) {
        _importChoice[_importLocating] = id;
    } else {
        const RegisteredModObservation *found = _mods.findMod(id);
        _status = from + " holds " + (found ? modLabel(*found) : id) + ", not " +
                  (wanted.name.empty() ? wanted.packageId : wanted.name) +
                  (wanted.version.empty() ? "" : " " + wanted.version);
    }
}

void Launcher::drawImportSource(size_t i) {
    const PortableModSource &source = _profileImport->portable.mods[i].source;
    const PortableMatchProposal &match = _profileImport->matches[i];
    ImGui::Indent();
    if (!source.sha256.empty()) {
        ImGui::TextDisabled("Package %s, SHA-256 %.16s...", source.fileName.c_str(), source.sha256.c_str());
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("SHA-256 %s\nA package with it holds exactly the bytes the sharer imported",
                              source.sha256.c_str());
    }
    if (!source.signer.format.empty())
        ImGui::TextDisabled("Signed by %s key %s", source.signer.format.c_str(), source.signer.id.c_str());
    if (!source.link.empty()) {
        ImGui::TextDisabled("The sharer's browser says it came from %s", source.link.c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("Open"))
            if (Error err = openUrl(source.link))
                _status = err.message;
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Open the page in your browser. It isn't checked: it's what the sharer's\n"
                              "browser recorded, and the page may have changed or gone since.");
    }
    const std::string &chosen = _importChoice[i];
    const auto it = std::find(match.candidates.begin(), match.candidates.end(), chosen);
    if (!chosen.empty() && it != match.candidates.end()) {
        const PortableCandidateSource &compared = match.sources[static_cast<size_t>(it - match.candidates.begin())];
        const ImVec4 warn(1.0f, 0.6f, 0.4f, 1.0f);
        if (compared.package == PortableSourceMatch::kSame)
            ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.5f, 1.0f), "Your copy is from this very package");
        else if (compared.package == PortableSourceMatch::kDifferent)
            ImGui::TextColored(warn, "Your copy is from another package: it may be another build of the mod");
        if (compared.otherSigner)
            ImGui::TextColored(warn, "Your copy isn't signed by this key");
    }
    ImGui::Unindent();
}

void Launcher::openImport(ContentProfileImport import, std::vector<std::string> selected) {
    // A single match is filled in, unless it's known to be from another
    // package; the player still confirms it. For a mod without a package
    // ID that is the one mod of the player's by its name or from its
    // package: their own profile, shared and taken back, needs no choices.
    selected.resize(import.matches.size());
    for (size_t i = 0; i < import.matches.size(); ++i)
        if (const PortableMatchProposal &match = import.matches[i];
            selected[i].empty() &&
            (match.state == PortableMatchState::kUnique ||
             (match.state == PortableMatchState::kManifestless && match.candidates.size() == 1)) &&
            match.sources.front().package != PortableSourceMatch::kDifferent)
            selected[i] = import.matches[i].candidates.front();
    _importChoice = std::move(selected);
    _profileImport = std::move(import);
}

void Launcher::drawProfileImport() {
    if (!_profileImport)
        return;
    const char *title = "Import profile";
    ImGui::OpenPopup(title);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ContentProfileImport &import = *_profileImport;
    ImGui::Text("\"%s\": choose your copy of each mod, highest priority first.", import.portable.name.c_str());
    const auto slotName = [&import](size_t i) {
        const PortableModReference &wanted = import.portable.mods[i];
        std::string label = wanted.name.empty() ? wanted.packageId : wanted.name;
        if (!wanted.version.empty())
            label += " " + wanted.version;
        return label;
    };
    std::vector<std::string> missing;
    std::vector<std::string> leftOut;
    const float width = 260 * ImGui::GetStyle().FontScaleDpi;
    for (size_t i = import.portable.mods.size(); i-- > 0;) {
        const PortableMatchProposal &match = import.matches[i];
        ImGui::PushID(static_cast<int>(i));
        const std::string label = slotName(i);
        // Without a package ID, any of this game's mods may be the one meant.
        std::vector<std::string> choices = match.candidates;
        if (match.state == PortableMatchState::kManifestless)
            for (const RegisteredModObservation &mod : _mods.mods())
                if (mod.folderState == LocalModFolderState::kAvailable && !contains(choices, mod.record.id))
                    choices.push_back(mod.record.id);
        std::string &chosen = _importChoice[i];
        if (chosen.empty())
            leftOut.push_back(label);
        const RegisteredModObservation *current = chosen.empty() ? nullptr : _mods.findMod(chosen);
        ImGui::SetNextItemWidth(width);
        if (choices.empty()) {
            missing.push_back(label);
            ImGui::BeginDisabled();
            ImGui::Button("Not Installed", ImVec2(width, 0));
            ImGui::SameLine();
            ImGui::TextUnformatted(label.c_str());
            ImGui::EndDisabled();
        } else {
            if (ImGui::BeginCombo("##copy", current ? modLabel(*current).c_str() : "Choose...")) {
                for (const std::string &id : choices) {
                    const RegisteredModObservation *mod = _mods.findMod(id);
                    const std::string name = (mod ? modLabel(*mod) : id) + "##" + id;
                    if (ImGui::Selectable(name.c_str(), chosen == id))
                        chosen = id;
                    if (mod && ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", mod->record.folder.string().c_str());
                }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(label.c_str());
        }
        if (import.portable.nativeIndex == i) {
            ImGui::SameLine();
            ImGui::TextDisabled("(runs as the game)");
        }
        if (import.portable.translationIndex == i) {
            ImGui::SameLine();
            ImGui::TextDisabled("(its language)");
        }
        if (choices.empty()) {
            ImGui::SameLine();
            ImGui::BeginDisabled(_pickState->pending);
            if (ImGui::SmallButton("Locate...")) {
                _importLocating = i;
                choose(Pick::kLocateImportMod, LauncherDialog::kOpenFolder);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Show where this mod is, if you have it");
            ImGui::SameLine();
            if (ImGui::SmallButton("Add Package...")) {
                static const SDL_DialogFileFilter kFilters[] = {{"Mod packages", "zip;7z;rar;exe"}, {"All files", "*"}};
                _importLocating = i;
                choose(Pick::kImportModPackage, LauncherDialog::kOpenFile, kFilters, 2);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Unpack this mod's package, once you have it, and use it here");
            ImGui::EndDisabled();
        }
        drawImportSource(i);
        ImGui::PopID();
    }
    if (import.portable.mods.empty())
        ImGui::TextDisabled("It uses no mods.");
    if (!missing.empty()) {
        std::string names;
        for (const std::string &name : missing)
            names += (names.empty() ? "" : ", ") + name;
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.4f, 1.0f));
        ImGui::TextWrapped("Not installed: %s. Locate them, add them with Add Mod Folder..., or save this import "
                           "to finish later.",
                           names.c_str());
        ImGui::PopStyleColor();
    }

    bool close = false;
    ImGui::BeginDisabled(!leftOut.empty());
    if (ImGui::Button("Import")) {
        const std::string name = import.portable.name;
        std::string id;
        modsChanged(_mods.importProfile(import, _importChoice, id), "Imported " + name);
        if (!id.empty())
            modsChanged(_mods.select(id), "Imported and selected " + name);
        close = true;
    }
    ImGui::EndDisabled();
    if (!import.portable.mods.empty()) {
        ImGui::SameLine();
        if (ImGui::Button("Save for Later")) {
            modsChanged(_mods.saveImportDraft(import, _importChoice),
                        "Saved the import of " + import.portable.name + " to finish later");
            close = true;
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Keep this import under Unfinished imports, to finish once its mods are added");
    }
    if (!leftOut.empty()) {
        ImGui::SameLine();
        if (ImGui::Button("Import Without Them..."))
            ImGui::OpenPopup("Leave Mods Out?");
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
        close = true;

    if (ImGui::BeginPopupModal("Leave Mods Out?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        std::string names;
        for (const std::string &name : leftOut)
            names += (names.empty() ? "" : ", ") + name;
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.4f, 1.0f));
        ImGui::PushTextWrapPos(420 * ImGui::GetStyle().FontScaleDpi);
        ImGui::TextWrapped("\"%s\" will be made without: %s.", import.portable.name.c_str(), names.c_str());
        ImGui::TextWrapped("It won't be the profile that was shared. Mods that need the missing ones may not "
                           "work, and the game may not play as intended. They can be enabled later, once "
                           "they're added.");
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        if (ImGui::Button("Import Without Them")) {
            const std::string name = import.portable.name;
            std::string id;
            modsChanged(_mods.importProfile(import, _importChoice, id, true), "Imported " + name + ", incomplete");
            if (!id.empty())
                modsChanged(_mods.select(id), "Imported and selected " + name + ", incomplete");
            close = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Go Back"))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (close) {
        _profileImport.reset();
        _importChoice.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Launcher::addPackage(const std::string &path, bool forImport) {
    const std::string from = std::filesystem::path(path).filename().string();
    const MetaEngine *meta = findEngine(_config.get(_selected, "engine"));
    std::optional<ContentLayout> layout =
        meta ? meta->contentLayout(targetFromConfig(_config, _selected)) : std::nullopt;
    if (!layout) {
        unpackPackage(path, nullptr, forImport);
        return;
    }
    ContentPackageInfo info;
    if (Error err = inspectContentPackage(path, {}, info)) {
        // Unpacked by hand (with 7-Zip, say) it may still go in.
        ContentLayoutCheck refused;
        refused.verdict = ContentLayoutVerdict::kManual;
        refused.reasons = {err.message};
        _packageLayout = PackageLayout{path, std::move(*layout), std::move(refused), {}, {}, forImport, {}};
        return;
    }
    // Its author laid it out for Reluva.
    if (info.manifest) {
        unpackPackage(path, nullptr, forImport);
        return;
    }
    PackageLayout pending{path, std::move(*layout), {}, {}, {}, forImport, {}};
    pending.check = checkContentLayout(pending.layout, info.names);
    if (pending.check.verdict == ContentLayoutVerdict::kAsIs) {
        std::map<std::string, std::string> placed;
        if (Error err = placeContentPackage(pending.layout, pending.check, {}, placed)) {
            _status = from + ": " + err.message;
            return;
        }
        unpackPackage(path, &placed, forImport);
        return;
    }
    // A car or track goes in under its own folder's name unless the player says otherwise.
    for (const ContentLayoutGroup &group : pending.check.groups) {
        pending.choices.push_back({group.slots >= 0, group.named});
        std::vector<char> name(64, '\0');
        std::copy_n(group.named.begin(), std::min(group.named.size(), name.size() - 1), name.begin());
        pending.names.push_back(std::move(name));
    }
    _packageLayout = std::move(pending);
}

void Launcher::unpackPackage(const std::string &path, const std::map<std::string, std::string> *placement,
                             bool forImport) {
    std::string id;
    std::vector<std::string> warnings;
    const std::string from = std::filesystem::path(path).filename().string();
    modsChanged(_mods.importPackage(path, id, warnings, {}, placement), "Unpacked " + from);
    _importWarnings = std::move(warnings);
    if (forImport)
        takeForImport(id, from);
}

void Launcher::surveyCapture(const std::string &folder) {
    const MetaEngine *meta = findEngine(_config.get(_selected, "engine"));
    const GameTarget target = targetFromConfig(_config, _selected);
    ContentCaptureSurvey survey;
    ContentCaptureRules rules;
    if (meta) {
        rules.official = meta->officialFiles(target.gameId);
        rules.secret = meta->secretFiles(target.gameId);
    }
    if (Error err = _mods.surveyInstall(folder, rules, survey)) {
        _status = std::filesystem::path(folder).filename().string() + ": " + err.message;
        return;
    }
    const std::string name = std::filesystem::path(folder).filename().string() + " (captured)";
    _captureName.assign(128, '\0');
    std::copy_n(name.begin(), (std::min)(name.size(), _captureName.size() - 1), _captureName.begin());
    _capture = std::move(survey);
}

void Launcher::drawCapture() {
    if (!_capture)
        return;
    const ContentCaptureSurvey &survey = *_capture;
    constexpr const char *kTitle = "Keep a patched copy's changes";
    ImGui::OpenPopup(kTitle);
    if (!ImGui::BeginPopupModal(kTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::PushTextWrapPos(520 * scale);
    ImGui::TextWrapped("%s", survey.install.string().c_str());
    const auto names = [](const std::vector<std::string> &list) {
        constexpr size_t kShown = 8;
        for (size_t i = 0; i < list.size() && i < kShown; ++i)
            ImGui::BulletText("%s", list[i].c_str());
        if (list.size() > kShown)
            ImGui::BulletText("and %zu more", list.size() - kShown);
    };
    ImGui::TextWrapped("%zu of its files are the same as the game's own, or its official layers', and are left "
                       "to them.",
                       survey.same);
    if (!survey.kept.empty()) {
        std::vector<std::string> kept;
        size_t replacing = 0;
        for (const auto &file : survey.kept) {
            kept.push_back(file.name + (file.replaces ? " (in place of the game's)" : ""));
            replacing += file.replaces ? 1 : 0;
        }
        ImGui::TextWrapped(
            "%zu differ, %zu of them in place of the game's own, and would be kept as a mod:", kept.size(), replacing);
        names(kept);
    } else {
        ImGui::TextWrapped("None of its files differ from the game's own in a way that can be kept as a mod.");
    }
    if (!survey.missing.empty()) {
        ImGui::TextWrapped("Official files Reluva knows (by their size and first 5,000 bytes) but has no copy of; "
                           "import their release or patch to have them. They aren't kept:");
        names(survey.missing);
    }
    if (!survey.programs.empty()) {
        ImGui::TextWrapped("The game's own programs, changed: never kept, as such a change can take out the game's "
                           "disc check:");
        names(survey.programs);
    }
    if (!survey.secret.empty()) {
        ImGui::TextWrapped("Your own files, such as a CD key: never kept in a mod:");
        names(survey.secret);
    }
    if (!survey.system.empty()) {
        ImGui::TextWrapped("Files Windows or macOS writes in any folder, which no game owns: never kept:");
        names(survey.system);
    }
    if (!survey.absent.empty()) {
        ImGui::TextWrapped("The game's own files that the copy doesn't have; a mod can't take them away:");
        names(survey.absent);
    }
    ImGui::PopTextWrapPos();
    bool close = false;
    if (!survey.kept.empty()) {
        ImGui::InputText("Mod Name", _captureName.data(), _captureName.size());
        if (ImGui::Button("Keep as a Mod")) {
            const std::string name(_captureName.data());
            modsLater(
                [this, survey, name] {
                    std::string id;
                    return _mods.captureInstall(survey, name, id);
                },
                "Kept " + name + " as a mod");
            close = true;
        }
        ImGui::SameLine();
    }
    if (ImGui::Button(survey.kept.empty() ? "Close" : "Cancel"))
        close = true;
    if (close) {
        _capture.reset();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Launcher::drawPackageLayout() {
    if (!_packageLayout)
        return;
    PackageLayout &pending = *_packageLayout;
    const bool manual = pending.check.verdict == ContentLayoutVerdict::kManual;
    const char *title = manual ? "This package can't be added as it is" : "Where this package's files go";
    ImGui::OpenPopup(title);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::PushTextWrapPos(460 * scale);
    ImGui::TextWrapped("%s", std::filesystem::path(pending.package).filename().string().c_str());
    if (manual) {
        for (const std::string &reason : pending.check.reasons)
            ImGui::BulletText("%s", reason.c_str());
        ImGui::TextWrapped("If you know where its files go, unpack it yourself, put them where %s's own are, and "
                           "add that folder with Add Mod Folder...",
                           pending.layout.game.c_str());
        ImGui::PopTextWrapPos();
        if (ImGui::Button("OK")) {
            _packageLayout.reset();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
        return;
    }
    if (pending.check.alternatives)
        ImGui::TextWrapped("It has more than one way to lay out %s's files. Its readme may say which to use; "
                           "choose one.",
                           pending.layout.game.c_str());
    else
        ImGui::TextWrapped("Say what each one is: one of the game's to replace, or a new one where the game takes "
                           "them. Untick any you don't want.");
    for (size_t i = 0; i < pending.check.groups.size(); ++i) {
        const ContentLayoutGroup &group = pending.check.groups[i];
        ContentLayoutChoice &choice = pending.choices[i];
        ImGui::PushID(static_cast<int>(i));
        const std::string where = group.root.empty() ? "its top" : group.root;
        const std::string files = std::to_string(group.files.size()) + (group.files.size() == 1 ? " file" : " files");
        if (group.slots < 0) {
            if (ImGui::RadioButton((where + " (" + files + ")").c_str(), choice.take))
                for (size_t j = 0; j < pending.choices.size(); ++j)
                    pending.choices[j].take = j == i;
            ImGui::PopID();
            continue;
        }
        const ContentLayoutSlots &slots = pending.layout.slots[static_cast<size_t>(group.slots)];
        // What was found, said as a sentence: not a label to be in Title Case.
        const std::string found = "A " + slots.kind + " from " + where + " (" + files + ")";
        ImGui::Checkbox(found.c_str(), &choice.take);
        ImGui::BeginDisabled(!choice.take);
        ImGui::Indent();
        ImGui::SetNextItemWidth(160 * scale);
        auto &name = pending.names[i];
        if (ImGui::InputTextWithHint("##slot", slots.added ? "a new name" : "which one", name.data(), name.size()))
            choice.slot = name.data();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(160 * scale);
        if (ImGui::BeginCombo("##existing", ("Replace one of the game's " + slots.kind + "s").c_str(),
                              ImGuiComboFlags_NoArrowButton)) {
            for (const std::string &existing : slots.existing)
                if (ImGui::Selectable(existing.c_str(), text::equalsIgnoreCase(existing, choice.slot))) {
                    choice.slot = existing;
                    std::fill(name.begin(), name.end(), '\0');
                    std::copy_n(existing.begin(), std::min(existing.size(), name.size() - 1), name.begin());
                }
            ImGui::EndCombo();
        }
        ImGui::TextDisabled("Goes in %s/%s", slots.folder.c_str(), choice.slot.empty() ? "..." : choice.slot.c_str());
        ImGui::Unindent();
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    if (!pending.check.readmes.empty())
        ImGui::TextDisabled("Its readmes and pictures are kept in the mod's %s folder.",
                            std::string(kContentReadmeFolder).c_str());
    if (!pending.error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.4f, 1.0f));
        ImGui::TextWrapped("%s", pending.error.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::PopTextWrapPos();
    if (ImGui::Button("Add")) {
        std::map<std::string, std::string> placed;
        if (Error err = placeContentPackage(pending.layout, pending.check, pending.choices, placed)) {
            pending.error = err.message;
        } else {
            const PackageLayout done = std::move(pending);
            _packageLayout.reset();
            ImGui::CloseCurrentPopup();
            unpackPackage(done.package, &placed, done.forImport);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        _packageLayout.reset();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Launcher::drawImportWarnings() {
    if (_importWarnings.empty())
        return;
    const char *title = "Check this mod's signer";
    ImGui::OpenPopup(title);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.4f, 1.0f));
    ImGui::PushTextWrapPos(420 * ImGui::GetStyle().FontScaleDpi);
    for (const std::string &warning : _importWarnings)
        ImGui::TextWrapped("%s", warning.c_str());
    ImGui::TextWrapped("It was added, but no profile uses it. Its details show the key; once you're sure, accept "
                       "the new signer there.");
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    if (ImGui::Button("OK")) {
        _importWarnings.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Launcher::drawSelectConfirm() {
    if (_confirmSelect.empty())
        return;
    const StoredContentProfile *profile = _mods.findProfile(_confirmSelect);
    if (!profile) {
        _confirmSelect.clear();
        return;
    }
    const char *title = "Use a profile with missing mods?";
    ImGui::OpenPopup(title);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.4f, 1.0f));
    ImGui::PushTextWrapPos(420 * ImGui::GetStyle().FontScaleDpi);
    ImGui::TextWrapped("\"%s\" uses mods that can't be found: %s.", profile->name.c_str(),
                       modNames(_mods.missingMods(_confirmSelect)).c_str());
    ImGui::TextWrapped("They will be left out of every start until they're found. Mods that need them may not "
                       "work, and the game may not play as intended.");
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    bool close = false;
    if (ImGui::Button("Use Anyway")) {
        modsLater([this, id = _confirmSelect] { return _mods.select(id); },
                  "Selected " + profile->name + ", incomplete");
        close = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
        close = true;
    if (close) {
        _confirmSelect.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Launcher::drawNamePrompt() {
    if (_namePrompt == NamePrompt::kNone)
        return;
    const char *title = _namePrompt == NamePrompt::kCreate   ? "New profile"
                        : _namePrompt == NamePrompt::kRename ? "Rename profile"
                                                             : "Duplicate profile";
    ImGui::OpenPopup(title);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::TextUnformatted("Name");
    if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
    const bool entered =
        ImGui::InputText("##name", _nameBuffer.data(), _nameBuffer.size(), ImGuiInputTextFlags_EnterReturnsTrue);
    const std::string name = _nameBuffer.data();
    ImGui::BeginDisabled(name.empty());
    const bool ok = ImGui::Button("OK") || (entered && !name.empty());
    ImGui::EndDisabled();
    ImGui::SameLine();
    const bool cancel = ImGui::Button("Cancel");
    if (ok) {
        const std::string current = _mods.selection().profile.profileId;
        std::string id;
        if (_namePrompt == NamePrompt::kCreate)
            modsChanged(_mods.createProfile(name, id), "Created " + name);
        else if (_namePrompt == NamePrompt::kRename)
            modsChanged(_mods.renameProfile(current, name), "Renamed to " + name);
        else
            modsChanged(_mods.duplicateProfile(current, name, id), "Created " + name);
        // A new profile is what the player meant to edit next.
        if (!id.empty())
            modsChanged(_mods.select(id), "Selected " + name);
    }
    if (ok || cancel) {
        _namePrompt = NamePrompt::kNone;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace reluva
