// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/achievements.h"
#include "engines/engine.h"
#include "engines/fair_saves.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva {

/** The game's setting for its sessions to be fair ones: "1" when they are. */
inline constexpr const char *kFairPlaySetting = "fair_play";

/** What about the running program decides whether it can hold a fair session. */
struct FairPlayProgram {
    bool developerFeatures = false;     ///< kDeveloperKeys
    std::vector<std::string> variables; ///< The names of the environment's RELUVA_ variables.
};
/** The program running now. */
FairPlayProgram thisProgram();

/** Whether the player asked for `target` to be played fairly, and it has achievements to earn so. */
bool wantsFairPlay(const GameTarget &target);
/** Every reason `target` can't be played fairly, each a sentence for the player; none when it can. */
std::vector<std::string> fairPlayProblems(const GameTarget &target, const FairPlayProgram &program);
/** The GameTarget::savePath for `target`, by whether it's played fairly; `savesRoot` has a folder for each target. */
std::filesystem::path gameSavePath(const std::filesystem::path &savesRoot, const GameTarget &target);

/**
 * What a game's achievements need for as long as it runs: its session, the
 * unlocks' file, and in fair play its saves kept apart. Made before the
 * engine and gone after it.
 */
class AchievementRun {
public:
    /**
     * Sets `target`'s savePath and achievements (null for a game without
     * any). Fails when it is to be played fairly and can't be, with every
     * reason why.
     * @param dataDir Reluva's data folder.
     */
    static Error start(System &system, GameTarget &target, const std::filesystem::path &dataDir,
                       const FairPlayProgram &program, std::unique_ptr<AchievementRun> &out);
    ~AchievementRun();
    AchievementRun(const AchievementRun &) = delete;
    AchievementRun &operator=(const AchievementRun &) = delete;

    /**
     * Once the engine is gone. The destructor does it otherwise.
     * @return What the player should know of their saves, or "".
     */
    std::string finish();

private:
    AchievementRun(System &system, const std::filesystem::path &gameFolder) : _system(system), _saves(gameFolder) {}
    void tell(const achievements::Event &event);

    System &_system;
    FairSaves _saves;
    bool _savesOpen = false; // a fair session's
    achievements::UnlockStore _unlocks;
    std::optional<achievements::Session> _session;
};

} // namespace reluva
