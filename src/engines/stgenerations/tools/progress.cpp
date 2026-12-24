// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's command that goes through the game's story by its own script, with the missions' and combats'
// results given, to see that every achievement of the story can be earned.

#include "engines/stgenerations/tools/progress.h"

#include "common/log.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/achievement_sets.h"
#include "engines/stgenerations/formats/resources.h"
#include "engines/stgenerations/game/campaign.h"
#include "engines/stgenerations/game/progress.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::stgenerations {

namespace {

achievements::AchievementSet ownSet() {
    achievements::AchievementSet set;
    if (Error err = builtInAchievements("stgenerations", "stgenerations", set))
        log::warning("%s", err.message.c_str());
    return set;
}

} // namespace

ProgressReport::ProgressReport()
    : _session(
          "stgenerations/stgenerations", ownSet(), achievements::Play::kFair, _unlocks,
          [this](const achievements::Event &event) {
              if (!event.achievement)
                  return;
              _earned.insert(event.achievement->id);
              std::printf("  earned: %s (%s)\n", event.achievement->title.c_str(), event.achievement->id.c_str());
          },
          [] { return 1; }) {
}

namespace {

// A bridge where every wait is over at once, up only while the story waits for the player.
class QuickBridge : public CampaignWorld {
public:
    enum Waiting { kNothing, kTransport, kTactical };

    void bridgeCommand(const std::string &command, const std::vector<std::string> & /*args*/) override {
        if (command == "ontransport")
            _waiting = kTransport;
        else if (command == "ontactical")
            _waiting = kTactical;
    }
    bool isBridgeShown() const override { return _waiting != kNothing; }
    bool isEnterpriseAt(const std::string & /*sun*/) const override { return true; }
    bool getObjectFlag(const std::string & /*object*/, int /*flag*/) const override { return false; }
    double getStardate() const override { return 48623.4; }
    bool isAudioQueueEmpty() const override { return true; }
    bool isWarping() const override { return false; }
    bool isZooming() const override { return false; }
    bool isEnterpriseIdle() const override { return true; }

    Waiting takeWaiting() { return std::exchange(_waiting, kNothing); }

private:
    Waiting _waiting = kNothing;
};

// One way through the story.
struct Story {
    const char *title;
    // Which away missions (by type) and combats are lost; the rest are won.
    std::set<int> missionsLost;
    std::set<int> combatsLost;
    // Which of JumpRandom's sections is taken.
    int random;
    // Whether the last mission ends with Picard still aboard.
    bool captainLost;
    // Roaming fleets met first, all beaten.
    int patrols;
    int difficulty;
};

const std::vector<Story> kStories = {
    {"everything won, at Captain", {}, {}, 0, false, 0, 0},
    // Past every mission the shortest way passes by.
    {"setbacks, to the Enterprise", {2, 6}, {2, 6, 7, 8, 25}, 0, false, 0, 1},
    {"four patrols beaten, and the captain lost", {}, {9}, 1, true, 4, 2},
};

void tell(Campaign &campaign, const Story &story, achievements::Session &session) {
    QuickBridge bridge;
    campaign.setWorld(&bridge);
    campaign.setRandom([&](int count) { return story.random % count; });
    campaign.start("NewGame");
    const Progress progress{campaign, nullptr, {}, nullptr};
    int patrols = 0;
    bool engaging = false;
    auto judge = [&] { session.tick([&](const std::string &name) { return progressFact(progress, name); }); };
    for (;;) {
        judge();
        const Campaign::Action action = campaign.next();
        switch (action.type) {
        case Campaign::Action::kBridge: {
            // On its way to the fight, which goes back to where the story waited.
            if (engaging)
                break;
            if (patrols < story.patrols) {
                campaign.startCombat(13 + patrols++);
                engaging = true;
                break;
            }
            const QuickBridge::Waiting waiting = bridge.takeWaiting();
            if (waiting == QuickBridge::kTransport)
                campaign.transport();
            else
                campaign.startCombat(-1);
            break;
        }
        case Campaign::Action::kActionGame: {
            const bool won = !story.missionsLost.count(action.number);
            std::printf("  mission %d %s\n", action.number, won ? "won" : "lost");
            campaign.noteDifficulty(story.difficulty);
            campaign.missionEnded(won, won && action.number == 13 && story.captainLost);
            break;
        }
        case Campaign::Action::kSpaceCombat: {
            engaging = false;
            const bool won = !story.combatsLost.count(action.number);
            std::printf("  combat %d %s\n", action.number, won ? "won" : "lost");
            campaign.noteDifficulty(story.difficulty);
            campaign.combatEnded(won ? Campaign::kCombatWon : Campaign::kCombatLost);
            break;
        }
        case Campaign::Action::kMovie:
            std::printf("  movie %d\n", action.number);
            break;
        case Campaign::Action::kScrollText:
            std::printf("  text %d\n", action.number);
            break;
        case Campaign::Action::kNone:
        case Campaign::Action::kOptions:
        case Campaign::Action::kEndGame:
            std::printf("  over: ending %d, %zu stars lost\n", int(progressFact(progress, "story.ending").value_or(0)),
                        campaign.getDestroyed().size());
            return;
        case Campaign::Action::kIntro:
        case Campaign::Action::kAutoSave:
            break;
        }
    }
}

int cmdProgress(int argc, char **argv) {
    std::filesystem::path cds[2];
    for (int i = 3; i + 1 < argc; i += 2)
        if (const std::string option = argv[i]; option == "--cd1" || option == "--cd2")
            cds[option == "--cd2"] = argv[i + 1];
        else
            argc = 0;
    if (argc < 3 || argc % 2 == 0) {
        std::fprintf(stderr, "usage: reluva-tool stgenerations progress <game folder> [--cd1 <dir>] [--cd2 <dir>]\n");
        return 2;
    }
    ResourceManager resources;
    resources.addSearchPaths(argv[2], cds[0], cds[1]);
    resources.openArchives();
    const std::unique_ptr<SeekableReadStream> script = resources.open({"STELLAR.DAT", "DESIGN/STATES.INI"});
    if (!script) {
        std::fprintf(stderr, "%s: no story\n", argv[2]);
        return 1;
    }
    const std::vector<uint8_t> text = script->readAll();
    ProgressReport report;
    for (const Story &story : kStories) {
        std::printf("%s\n", story.title);
        Campaign campaign;
        if (!campaign.load(std::string(text.begin(), text.end())))
            return 1;
        report.session().interrupt();
        tell(campaign, story, report.session());
    }
    size_t ofStory = 0;
    for (const achievements::Achievement &achievement : report.session().set().achievements) {
        if (report.earned().count(achievement.id))
            ++ofStory;
        else
            std::printf("not by the story alone: %s\n", achievement.id.c_str());
    }
    std::printf("%zu stories, achievements: %zu of %zu\n", kStories.size(), ofStory,
                report.session().set().achievements.size());
    return 0;
}

const reluva::tool::Commands kCommands("stgenerations",
                                       {
                                           {"progress", "<game folder> [--cd1 <dir>] [--cd2 <dir>]",
                                            "the story gone through by its script, a few ways, with the missions' and "
                                            "combats' results given, and the achievements each way earns",
                                            cmdProgress},
                                       });

} // namespace

} // namespace reluva::stgenerations
