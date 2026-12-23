// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"
#include "gui/launcher_parts.h"

#include "engines/achievement_run.h"
#include "engines/achievement_sets.h"
#include "engines/registry.h"

#include "imgui.h"

namespace reluva {

namespace launcher_parts {

GameTarget testbedTarget(const Config &config) {
    GameTarget target;
    target.target = target.engineId = target.gameId = "testbed";
    target.description = "Testbed";
    target.settings = config.settingsFor("testbed");
    for (const auto &[key, value] : config.values(Config::engineSection("testbed")))
        target.settings[key] = value;
    return target;
}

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

void Launcher::openAchievements(const GameTarget &target, const std::string &settings) {
    _achievementsTarget = target;
    _achievementsSettings = settings;
    _achievementsMissing.clear();
    _achievementRows.clear();
    _fairPlayProblems.clear();
    _achievementsOpen = true;
    const MetaEngine *engine = findEngine(target.engineId);
    if (!engine) {
        _achievementsMissing = "This build of Reluva doesn't have the game's engine.";
        return;
    }
    _achievementsMissing = engine->gameplayCapabilities(target.gameId).achievementsRestriction;
    if (!_achievementsMissing.empty())
        return;
    achievements::AchievementSet set;
    if (Error err = builtInAchievements(target.engineId, target.gameId, set)) {
        _achievementsMissing = err.message + ".";
        return;
    }
    achievements::UnlockStore store;
    if (Error err = store.load(achievementsPath(_libraryDir.parent_path())))
        _status = "Achievements: " + err.message;
    _achievementRows = launcher_parts::achievementRows(set, store, achievementsName(target.engineId, target.gameId));
    _fairPlayProblems = fairPlayProblems(target, thisProgram());
}

void Launcher::drawFairPlayChoice() {
    bool fair = _config.get(_achievementsSettings, kFairPlaySetting) == "1";
    // Refused rather than started casually, so it can always be turned off.
    ImGui::BeginDisabled(!fair && !_fairPlayProblems.empty());
    if (ImGui::Checkbox("Fair Play", &fair)) {
        const Config before = _config;
        _config.set(_achievementsSettings, kFairPlaySetting, fair ? "1" : "0");
        if (std::string message; !saveOrRestore(before, message))
            _status = "Fair play wasn't changed: " + message;
    }
    ImGui::EndDisabled();
    ImGui::TextWrapped("Fair play has saved games of its own, starting with none, and cheating ends it. Without it, "
                       "achievements are earned as casual ones.");
    if (!_fairPlayProblems.empty())
        ImGui::TextUnformatted("The game can't be played fairly now:");
    for (const std::string &problem : _fairPlayProblems) {
        ImGui::Bullet();
        ImGui::TextWrapped("%s", problem.c_str());
    }
}

void Launcher::drawAchievements() {
    if (!_achievementsOpen)
        return;
    if (beginWindow("Achievements", &_achievementsOpen, WindowSize::kLarge)) {
        ImGui::TextWrapped("%s", _achievementsTarget.description.c_str());
        if (!_achievementsMissing.empty()) {
            ImGui::TextWrapped("%s", _achievementsMissing.c_str());
        } else {
            drawFairPlayChoice();
            ImGui::TextUnformatted(launcher_parts::achievementTotals(_achievementRows).c_str());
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
