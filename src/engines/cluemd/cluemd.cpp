// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective's MetaEngine. What it can't do yet:
// docs/engines/cluemd/PLAN.md.

#include "common/adventure_pointer.h"
#include "engines/cluemd/detection.h"
#include "engines/cluemd/game/game.h"
#include "engines/cluemd/game/save_files.h"
#include "engines/cluemd/ui/shortcuts.h"
#include "engines/engine.h"

#include <utility>

namespace reluva::cluemd {

namespace {

constexpr const char *kNotYet = "Reluva can't do this for this game yet.";

/** The game, running. */
class CluemdEngine : public Engine {
public:
    CluemdEngine(System &system, GameTarget target) : _system(system), _target(std::move(target)) {}
    Error run() override { return play(_system, _target); }

private:
    System &_system;
    GameTarget _target;
};

/** The engine as the launcher sees it. */
class CluemdMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "cluemd"; }
    const char *name() const override { return kTitle; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(dir); }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return cluemd::verifyGameFiles(gameId, dir);
    }

    // DOS programs have no icon, so the launcher draws one of its own.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    // The game shows no version number.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        return {kTitle, "", "", isKnownRelease(dir) ? "English" : ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.actionBindings = true;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.resume = true;
        caps.pauseRestriction = kNotYet;
        caps.fpsRestriction = kNotYet;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        return target.gameId == kGameId ? describeSavedGames(target.path, target.savePath)
                                        : std::vector<SavedGameInfo>{};
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        std::vector<InputAction> actions = input::AdventurePointer::actions(input::PointerCommands::kBasic);
        for (InputAction &action : shortcutActions())
            actions.push_back(std::move(action));
        return actions;
    }

    std::vector<GameOption> engineOptions() const override {
        GameOption graphics;
        graphics.key = kGraphics;
        graphics.label = "Graphics";
        graphics.tooltip = "The game has two sets of pictures, for the two graphics cards most PCs had in 1989.";
        graphics.choices = {{kEgaGraphics, "EGA, 16 Colours"}, {kCgaGraphics, "CGA, 4 Colours"}};
        GameOption shape;
        shape.key = kPictureShape;
        shape.label = "Picture Shape";
        shape.tooltip = "The monitors of 1989 stretched the game's 320 by 200 pixels over a screen of 4 by 3, so each "
                        "was a fifth taller than wide.";
        shape.choices = {{kMonitorShape, "4:3, as on a 1989 Monitor"}, {kSquarePixels, "Square Pixels"}};
        GameOption numbers;
        numbers.key = kRandomNumbers;
        numbers.label = "Random Numbers";
        numbers.tooltip = "What the deal and the dice are drawn from. The original has so few numbers of its own that "
                          "the same people get one of 100 deals in the first game after it's started.";
        numbers.choices = {{kReluvaNumbers, "Reluva's"}, {kOriginalNumbers, "The Original's"}};
        GameOption levels;
        levels.key = kComputerLevels;
        levels.label = "Computer Players' Levels";
        levels.tooltip = "Comp 1, 2 and 3 play all alike in the original, which never tells its computer players their "
                         "level. Told, they suggest different things, but win about as often.";
        levels.choices = {{kOneLevel, "All Alike, as the Original"}, {kThreeLevels, "Different"}};
        return {graphics, shape, numbers, levels};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<CluemdEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::cluemd

namespace reluva {

const MetaEngine &cluemdMetaEngine() {
    static const cluemd::CluemdMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
