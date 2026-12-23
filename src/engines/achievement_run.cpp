// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/achievement_run.h"

#include "common/developer.h"
#include "common/system.h"
#include "engines/achievement_sets.h"
#include "engines/registry.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string_view>
#include <utility>

#ifndef _WIN32
#include <unistd.h>
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): POSIX's own, which has no header on macOS
extern char **environ;
#endif

namespace reluva {

using achievements::Play;

namespace {

void note(const Error &err) {
    std::fprintf(stderr, "Achievements: %s\n", err.message.c_str());
}

// Those that change nothing in a game: how fast it is emulated, what is
// measured, who draws the cursor.
bool harmless(const std::string &variable) {
    return variable == "RELUVA_NO_JIT" || variable == "RELUVA_PERF" || variable == "RELUVA_SOFTWARE_CURSOR";
}

} // namespace

FairPlayProgram thisProgram() {
    FairPlayProgram program;
    program.developerFeatures = kDeveloperKeys;
#ifdef _WIN32
    char **variables = _environ;
#else
    char **variables = environ;
#endif
    for (; variables && *variables; ++variables) {
        const std::string_view entry(*variables);
        if (entry.starts_with("RELUVA_"))
            program.variables.emplace_back(entry.substr(0, entry.find('=')));
    }
    std::sort(program.variables.begin(), program.variables.end());
    return program;
}

bool wantsFairPlay(const GameTarget &target) {
    const auto setting = target.settings.find(kFairPlaySetting);
    if (setting == target.settings.end() || setting->second != "1")
        return false;
    const MetaEngine *engine = findEngine(target.engineId);
    return engine && !engine->gameplayCapabilities(target.gameId).achievementFacts.empty();
}

std::vector<std::string> fairPlayProblems(const GameTarget &target, const FairPlayProgram &program) {
    std::vector<std::string> problems;
    if (program.developerFeatures)
        problems.emplace_back("This build of Reluva has developer features in it.");
    for (const std::string &variable : program.variables)
        if (!harmless(variable))
            problems.push_back("The environment variable " + variable + " is set.");
    if (const MetaEngine *engine = findEngine(target.engineId)) {
        auto own = engine->fairPlayProblems(target);
        problems.insert(problems.end(), std::make_move_iterator(own.begin()), std::make_move_iterator(own.end()));
    }
    return problems;
}

std::filesystem::path gameSavePath(const std::filesystem::path &savesRoot, const GameTarget &target) {
    const auto folder = savesRoot / target.target;
    return wantsFairPlay(target) ? FairSaves(folder).saves() : folder;
}

Error AchievementRun::start(System &system, GameTarget &target, const std::filesystem::path &dataDir,
                            const FairPlayProgram &program, std::unique_ptr<AchievementRun> &out) {
    const auto savesRoot = dataDir / "games";
    target.savePath = gameSavePath(savesRoot, target);
    target.achievements = nullptr;
    std::unique_ptr<AchievementRun> run(new AchievementRun(system, savesRoot / target.target));
    const Error recovered = run->_saves.recover();
    const bool fair = wantsFairPlay(target);
    if (fair) {
        const auto problems = fairPlayProblems(target, program);
        if (!problems.empty()) {
            std::string message = "It can't be played fairly:";
            for (const std::string &problem : problems)
                message += "\n- " + problem;
            return Error::fail(message + "\nTurn off Fair Play in its Achievements to play it casually.");
        }
        if (recovered)
            return recovered;
        if (Error err = run->_saves.open())
            return err;
        run->_savesOpen = true;
    } else if (recovered) {
        note(recovered); // the casual saves are whole
    }

    const MetaEngine *engine = findEngine(target.engineId);
    achievements::AchievementSet set;
    if (engine && !engine->gameplayCapabilities(target.gameId).achievementFacts.empty() &&
        !builtInAchievements(target.engineId, target.gameId, set)) {
        if (Error err = run->_unlocks.load(achievementsPath(dataDir)))
            note(err);
        run->_session.emplace(
            achievementsName(target.engineId, target.gameId), std::move(set), fair ? Play::kFair : Play::kCasual,
            run->_unlocks, [self = run.get()](const achievements::Event &event) { self->tell(event); },
            [] { return int64_t(std::time(nullptr)); });
        target.achievements = &*run->_session;
        if (fair)
            system.showMessage("Fair Play", "Cheating ends it. Its saves are kept apart.");
        else
            system.showMessage("Casual Play", "Achievements are earned as casual ones.");
    }
    out = std::move(run);
    return Error::success();
}

AchievementRun::~AchievementRun() {
    finish();
}

std::string AchievementRun::finish() {
    if (!std::exchange(_savesOpen, false))
        return {};
    std::filesystem::path moved;
    if (Error err = _saves.close(moved)) {
        note(err);
        return err.message + ". It's tried again when the game next starts.";
    }
    return moved.empty() ? std::string() : "What was saved after fair play ended is in " + moved.string() + ".";
}

void AchievementRun::tell(const achievements::Event &event) {
    if (event.kind == achievements::Event::Kind::kBecameCasual) {
        std::string text = event.reason + "\nFair play has ended. ";
        if (Error err = _saves.drop()) {
            note(err);
            text += "The fair saves couldn't be kept apart, so they are casual now.";
        } else
            text += "What you save from now on is kept apart from your fair saves.";
        _system.showMessage("Casual Play", text);
        return;
    }
    const achievements::Achievement &earned = *event.achievement;
    std::string text = earned.title + " (" + std::to_string(earned.points) +
                       (earned.points == 1 ? " point)\n" : " points)\n") + earned.description +
                       (event.play == Play::kFair ? "\nEarned in fair play" : "\nEarned in casual play");
    if (event.saved) {
        note(event.saved);
        text += "\nIt couldn't be saved yet";
    }
    _system.showMessage("Achievement Unlocked", text);
}

} // namespace reluva
