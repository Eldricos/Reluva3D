// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"
#include "gui/launcher_parts.h"
#include "common/fs.h"
#include "engines/registry.h"
#include "gui/desktop_integration.h"
#include "gui/game_metadata.h"
#include "gui/library_maintenance.h"

#include <ctime>
#include <imgui.h>
#include <utility>

namespace reluva {

using namespace launcher_parts;

namespace {

std::string titleOf(const Config &config, const std::string &target, const GameDocument &document) {
    return config.get(target, "description", target) + ": " + document.label;
}

// The documents the game's install holds: each opened by the platform, or
// named with where Reluva shows it. Looked for once per target and folder,
// not every frame.
void drawGameDocuments(const Config &config, const std::string &target,
                       const std::function<Error(const std::string &url)> &open) {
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
    heading("Manual and Documents");
    if (cached.empty()) {
        ImGui::TextWrapped("None found in the install");
        return;
    }
    bool buttons = false;
    for (const auto &found : cached) {
        if (!found.document.reader.empty())
            continue;
        ImGui::PushID(found.document.file.c_str());
        if (ImGui::SmallButton(found.document.label.c_str())) {
            const auto pages = desktop::dataDir() / "documents" / (maintenance::safeTarget(target) ? target : "other");
            std::filesystem::path file;
            std::string url;
            Error err = maintenance::documentToOpen(found.file, titleOf(config, target, found.document), pages, file);
            if (!err)
                err = maintenance::fileUrl(file, url);
            if (!err)
                err = open(url);
            if (err)
                SDL_Log("Opening %s: %s", found.file.string().c_str(), err.message.c_str());
        }
        ImGui::PopID();
        ImGui::SameLine();
        buttons = true;
    }
    if (buttons)
        ImGui::NewLine();
    for (const auto &found : cached)
        if (!found.document.reader.empty())
            ImGui::TextWrapped("%s: read it from %s", found.document.label.c_str(), found.document.reader.c_str());
}

} // namespace

namespace launcher_parts {

void heading(const char *label) {
    ImGui::TextDisabled("%s", label);
}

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

void drawGameDetails(const Config &config, const std::string &target, bool available, const GameAddons &addons,
                     const GameTitleInfo &release, const std::string &missing,
                     const std::function<Error(const std::string &url)> &open) {
    ImGui::SeparatorText("Game Details");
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
        heading(label);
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
    ImGui::TextColored(colour, "%s", status);
    if (!value("compatibility_notes").empty())
        ImGui::TextWrapped("%s", value("compatibility_notes").c_str());
    // Docs aren't installed with Reluva, so the page is the project site's.
    if (const auto page = value("known_issues"); !page.empty()) {
        if (ImGui::SmallButton("Known Issues"))
            if (Error err = open("https://github.com/Eldricos/Reluva3D/blob/main/" + page))
                SDL_Log("Opening %s: %s", page.c_str(), err.message.c_str());
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("How Reluva differs from the original game, on the project's site");
    }
    if (details.empty())
        ImGui::TextDisabled("No validated metadata record is available.");
    const bool diagnostic = compatibility == "diagnostic";
    if (!diagnostic && ImGui::CollapsingHeader("Game Information", ImGuiTreeNodeFlags_DefaultOpen)) {
        const std::pair<const char *, const char *> fields[] = {{"Developer", "developer"},
                                                                {"Publisher", "publisher"},
                                                                {"Release Year", "release_year"},
                                                                {"Genre", "genre"},
                                                                {"Theme", "theme"},
                                                                {"ESRB", "esrb"},
                                                                {"Series / Franchise", "series"}};
        for (const auto &[label, key] : fields)
            field(label, value(key));
    }
    for (const auto &[label, key] : std::initializer_list<std::pair<const char *, const char *>>{
             {"Alternative Title", "alternative_title"}, {"Edition", "edition"}, {"Base Game", "base_game"}})
        if (!value(key).empty())
            field(label, value(key));
    if (ImGui::CollapsingHeader("Gameplay and Platforms")) {
        const std::pair<const char *, const char *> fields[] = {{"Game Modes", "game_modes"},
                                                                {"Maximum Players", "max_players"},
                                                                {"Input Devices", "input_devices"},
                                                                {"Available Languages", "languages"},
                                                                {"Original Platforms", "original_platforms"}};
        for (const auto &[label, key] : fields)
            field(label, value(key));
        if (!diagnostic)
            ImGui::TextDisabled("Original game features; Reluva support may differ.");
        if (!value("feature_notes").empty())
            ImGui::TextWrapped("%s", value("feature_notes").c_str());
    }
    if (ImGui::CollapsingHeader("Reluva Capabilities", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (const auto *meta = findEngine(config.get(target, "engine"))) {
            const auto caps = meta->gameplayCapabilities(config.get(target, "gameid"));
            const auto because = [](bool offered, const std::string &reason) {
                if (!offered && !reason.empty())
                    ImGui::TextWrapped("%s", reason.c_str());
            };
            field("Launcher Continue Game", caps.resume ? "Integrated; save availability varies" : "Not integrated");
            because(caps.resume, caps.resumeRestriction);
            field("Manual Pause", caps.manualPause ? "Available in eligible modes" : "Not available");
            // Offered, a reason says where it isn't.
            if (!caps.pauseRestriction.empty())
                ImGui::TextWrapped("%s", caps.pauseRestriction.c_str());
            field("Action Remapping", caps.actionBindings ? "Integrated" : "Not integrated");
            // Without Reluva's bindings either, the game's controls are as it made them.
            const char *none = caps.actionBindings ? "None: set controls in Reluva" : "None: its controls are fixed";
            const char *own = caps.nativeControls == NativeControls::kSynced         ? "Kept in step when sync is on"
                              : caps.nativeControls == NativeControls::kLauncherOnly ? none
                              : caps.nativeControls == NativeControls::kLimited      ? "Limited"
                                                                                     : "Not reviewed";
            field("Game's Own Controls Menu", own);
            if (caps.nativeControls == NativeControls::kLimited)
                ImGui::TextWrapped("%s", caps.nativeControlsNotice.c_str());
            if (!caps.fpsRestriction.empty())
                ImGui::TextWrapped("%s", caps.fpsRestriction.c_str());
            field("Shared FPS Cap", caps.maximumSafeFps > 0
                                        ? std::to_string(caps.minimumSafeFps) + "–" +
                                              std::to_string(caps.maximumSafeFps) + " FPS (eligible modes)"
                                        : "Native pacing");
        }
    }
    if (ImGui::CollapsingHeader("Game Description")) {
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
            field("Detected Version", release.version);
            field("Latest Supported Patch", addonLabel(addons.patch));
            field("Expansion",
                  release.expansion.empty() ? addonLabel(addons.expansion) : release.expansion + " (installed)");
        }
        if (available && !missing.empty()) {
            heading("Missing Content");
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.78f, 0.30f, 1));
            ImGui::TextWrapped("%s", missing.c_str());
            ImGui::PopStyleColor();
        }
        field("Installed Language", config.get(target, "language"));
        drawGameDocuments(config, target, open);
    }
    if (ImGui::CollapsingHeader("Play Statistics", ImGuiTreeNodeFlags_DefaultOpen)) {
        field("Total Play Time", playDuration(statValue(config, target, "play_seconds")));
        field("Times Launched", std::to_string(statValue(config, target, "launch_count")));
        if (const auto added = addedDate(statValue(config, target, "date_added")); !added.empty())
            field("Added to the Library", added);
        if (!config.has(target, "launch_count"))
            ImGui::TextDisabled("Launch counting begins with this update.");
    }
}

} // namespace launcher_parts

} // namespace reluva
