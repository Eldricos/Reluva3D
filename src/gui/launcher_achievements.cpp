// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"
#include "gui/launcher_parts.h"

#include "engines/achievement_sets.h"
#include "engines/registry.h"

#include "imgui.h"

namespace reluva {

namespace launcher_parts {

std::vector<AchievementRow> achievementRows(const achievements::AchievementSet &set,
                                            const achievements::UnlockStore &store, const std::string &game) {
    std::vector<AchievementRow> rows;
    for (const achievements::Achievement &achievement : set.achievements) {
        const auto fair = store.earned(game, achievement.id, achievements::Play::kFair);
        const auto casual = store.earned(game, achievement.id, achievements::Play::kCasual);
        AchievementRow row;
        row.title = achievement.title;
        row.points = achievement.points;
        row.earned = fair || casual;
        row.description = achievement.hidden && !row.earned ? "Hidden until it's unlocked." : achievement.description;
        row.status = "Locked";
        if (row.earned) {
            const int64_t when = fair ? *fair : *casual;
            row.status = "Unlocked" + (when ? " " + playedDate(when) : std::string()) +
                         (fair ? " in fair play" : " in casual play");
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

std::string achievementTotals(const std::vector<AchievementRow> &rows) {
    int earned = 0;
    int earnedPoints = 0;
    int points = 0;
    for (const AchievementRow &row : rows) {
        points += row.points;
        if (row.earned) {
            ++earned;
            earnedPoints += row.points;
        }
    }
    return std::to_string(earned) + " of " + std::to_string(rows.size()) + " unlocked, " +
           std::to_string(earnedPoints) + " of " + std::to_string(points) + " points";
}

} // namespace launcher_parts

void Launcher::openAchievements(const std::string &engineId, const std::string &gameId, const std::string &title) {
    _achievementsTitle = title;
    _achievementsMissing.clear();
    _achievementRows.clear();
    _achievementsOpen = true;
    const MetaEngine *engine = findEngine(engineId);
    if (!engine) {
        _achievementsMissing = "This build of Reluva doesn't have the game's engine.";
        return;
    }
    _achievementsMissing = engine->gameplayCapabilities(gameId).achievementsRestriction;
    if (!_achievementsMissing.empty())
        return;
    achievements::AchievementSet set;
    if (Error err = builtInAchievements(engineId, gameId, set)) {
        _achievementsMissing = err.message + ".";
        return;
    }
    achievements::UnlockStore store;
    if (Error err = store.load(achievementsPath(_libraryDir.parent_path())))
        _status = "Achievements: " + err.message;
    _achievementRows = launcher_parts::achievementRows(set, store, achievementsName(engineId, gameId));
}

void Launcher::drawAchievements() {
    if (!_achievementsOpen)
        return;
    if (beginWindow("Achievements", &_achievementsOpen, WindowSize::kLarge)) {
        ImGui::TextWrapped("%s", _achievementsTitle.c_str());
        if (!_achievementsMissing.empty()) {
            ImGui::TextWrapped("%s", _achievementsMissing.c_str());
        } else {
            ImGui::TextUnformatted(launcher_parts::achievementTotals(_achievementRows).c_str());
            ImGui::TextDisabled("Reluva can't check for fair play yet, so everything is earned in casual play.");
            ImGui::BeginChild("achievement_list", ImVec2(0, 0), ImGuiChildFlags_Borders);
            for (const auto &row : _achievementRows) {
                ImGui::SeparatorText(row.title.c_str());
                ImGui::TextWrapped("%s", row.description.c_str());
                const std::string points = std::to_string(row.points) + (row.points == 1 ? " point" : " points");
                if (row.earned)
                    ImGui::TextWrapped("%s, %s", row.status.c_str(), points.c_str());
                else
                    ImGui::TextDisabled("%s, %s", row.status.c_str(), points.c_str());
            }
            ImGui::EndChild();
        }
    }
    ImGui::End();
}

} // namespace reluva
