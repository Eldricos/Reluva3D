// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the game says of its progress, its achievements earned by it, and the files fair play checks.
//
//   reluva-tests stgenerations.unit.progress

#include "engines/stgenerations/game/progress.h"

#include "common/achievements.h"
#include "common/bytes.h"
#include "common/serializer.h"
#include "engines/achievement_sets.h"
#include "engines/registry.h"
#include "engines/stgenerations/formats/level.h"
#include "engines/stgenerations/formats/opcodes.h"
#include "engines/stgenerations/formats/resources.h"
#include "engines/stgenerations/game/campaign.h"
#include "engines/stgenerations/game/combat.h"
#include "engines/stgenerations/game/mission.h"
#include "engines/stgenerations/game/random.h"
#include "engines/stgenerations/game/render3d.h"
#include "engines/stgenerations/game/walker.h"
#include "engines/stgenerations/play_files.h"
#include "engines/stgenerations/tools/scripted_system.h"
#include "tests/engines/stgenerations/support.h"

#include "tests/support/zip_writer.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stgenerations;

namespace {

using Bytes = std::vector<uint8_t>;
using Ids = std::vector<std::string>;

// The game's own set, judged as it's played: the ids earned, in order.
class Player {
public:
    Player() {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("stgenerations", "stgenerations", set))
            test::fail(err.message);
        session = std::make_unique<achievements::Session>(
            "stgenerations/stgenerations", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.push_back(event.achievement->id);
            },
            [] { return 1; });
    }

    void judge(const Progress &progress) const {
        session->tick([&](const std::string &name) { return progressFact(progress, name); });
    }
    void judge(const Campaign &campaign) const { judge({campaign, nullptr, {}, nullptr}); }

    std::unique_ptr<achievements::Session> session;
    Ids earned;

private:
    achievements::UnlockStore _store;
};

// A bridge that is never shown: the script runs straight on.
struct HiddenBridge : CampaignWorld {
    void bridgeCommand(const std::string &, const std::vector<std::string> &) override {}
    bool isBridgeShown() const override { return false; }
    bool isEnterpriseAt(const std::string &) const override { return false; }
    bool getObjectFlag(const std::string &, int) const override { return false; }
    double getStardate() const override { return 0; }
    bool isAudioQueueEmpty() const override { return true; }
    bool isWarping() const override { return false; }
    bool isZooming() const override { return false; }
    bool isEnterpriseIdle() const override { return true; }
};

// Goes through a story of missions ("m<type>") and combats ("c<number>"), won unless "-" follows, or "*" for a
// star lost with it.
class Told {
public:
    explicit Told(const Ids &parts, int difficulty = 0, bool clue = false) {
        std::string script = "[Start]\nMovie 1\n";
        for (size_t i = 0; i < parts.size(); i++) {
            const std::string next = "Then" + std::to_string(i);
            script += std::string(parts[i][0] == 'm' ? "ActionGame " : "SpaceCombat ") +
                      std::to_string(std::stoi(parts[i].substr(1))) + " " + next + " " + next + "\n[" + next + "]\n" +
                      (parts[i].back() == '*' ? "Destroy Amargosa\n" : "");
        }
        CHECK(campaign.load(script + "EndGame\n"));
        HiddenBridge bridge;
        campaign.setWorld(&bridge);
        campaign.start("Start");
        player.judge(campaign);
        campaign.next();
        for (const std::string &part : parts) {
            const Campaign::Action action = campaign.next();
            const bool won = part.back() != '-' && part.back() != '*';
            CHECK(action.number == std::stoi(part.substr(1)));
            campaign.noteDifficulty(difficulty);
            if (action.type == Campaign::Action::kActionGame)
                campaign.missionEnded(won, clue);
            else
                campaign.combatEnded(won ? Campaign::kCombatWon : Campaign::kCombatLost);
            player.judge(campaign);
        }
        CHECK(campaign.next().type == Campaign::Action::kEndGame);
        campaign.setWorld(nullptr);
        player.judge(campaign);
    }

    std::optional<int64_t> fact(const std::string &name) const {
        return progressFact({campaign, nullptr, {}, nullptr}, name);
    }

    Campaign campaign;
    Player player;
};

void testStory(const std::filesystem::path & /*tmp*/) {
    Campaign campaign;
    campaign.load("[Start]\nMovie 1\n");
    campaign.start("Start");
    const Progress progress{campaign, nullptr, {}, nullptr};
    CHECK(progressFact(progress, "story.ending") == 0 && progressFact(progress, "missions.amargosa") == 0);
    // Nothing played yet, no mission and no combat: no value.
    for (const char *name :
         {"story.difficulty", "mission.accomplished", "mission.health", "amargosa.probe", "amargosa.survivors",
          "antilios.trilithium-destroyed", "battle.result", "battle.systems-damaged", "no.such-fact"})
        CHECK(!progressFact(progress, name));

    const Told told({"m1", "m2-", "c1", "c2*", "c13", "c24", "c25"}, 1);
    CHECK(told.fact("missions.amargosa") == 2 && told.fact("missions.arvada") == 1 && told.fact("missions.halee") == 0);
    CHECK(told.fact("battles.won") == 4 && told.fact("battles.lost") == 1);
    // Combat 25 is the story's, though its number follows the roaming fleets'.
    CHECK(told.fact("battles.patrols-won") == 2);
    CHECK(told.fact("story.stars-lost") == 1 && told.fact("story.difficulty") == 1 && told.fact("story.ending") == 0);
    CHECK((told.player.earned == Ids{"station-keeping", "on-patrol"}));
}

void testEndings(const std::filesystem::path & /*tmp*/) {
    CHECK(
        (Told({"c9"}).player.earned == Ids{"history-rewritten", "every-star-shining", "undefeated", "captains-chair"}));
    // On through the last battle lost.
    CHECK((Told({"c9-", "m13"}, 1).player.earned == Ids{"brought-down-gently", "every-star-shining"}));
    CHECK((Told({"c1*", "m13"}).player.earned == Ids{"brought-down-gently", "captains-chair"}));
    // Without Picard it's an ending, but not the story finished.
    const Told alone({"m13"}, 0, true);
    CHECK(alone.fact("story.ending") == 1 && alone.player.earned == Ids{"a-captains-duty"});
    CHECK(Told({"m13-"}).player.earned.empty());
    // One easier part is enough to lose the chair.
    Told easier({"m1"}, 0);
    easier.campaign.noteDifficulty(2);
    easier.campaign.noteDifficulty(0);
    CHECK(easier.fact("story.difficulty") == 2);
    easier.campaign.start("Start");
    CHECK(!easier.fact("story.difficulty"));
}

void testSaves(const std::filesystem::path & /*tmp*/) {
    Told told({"m1", "c13"}, 0);
    auto saved = [&](uint32_t version) {
        MemoryWriteStream out;
        Serializer save(nullptr, &out);
        save.setVersion(version);
        told.campaign.sync(save);
        return out.data();
    };
    auto load = [](Campaign &campaign, const Bytes &data, uint32_t version) {
        MemoryReadStream in(data);
        Serializer s(&in, nullptr);
        s.setVersion(version);
        campaign.sync(s);
        CHECK(!s.err());
    };
    // What a saved game holds earns nothing.
    Player player;
    Campaign campaign;
    campaign.load("[Start]\nMovie 1\n[Then1]\nMovie 1\n");
    campaign.start("Start");
    player.judge(campaign);
    player.session->interrupt();
    load(campaign, saved(8), 8);
    player.judge(campaign);
    const Progress progress{campaign, nullptr, {}, nullptr};
    CHECK(progressFact(progress, "missions.amargosa") == 2 && progressFact(progress, "story.difficulty") == 0);
    CHECK(player.earned.empty());
    // An older one doesn't say how hard it was played.
    load(campaign, saved(7), 7);
    CHECK(progressFact(progress, "story.difficulty") == 2);
}

struct Chunk {
    uint16_t type;
    uint16_t count;
    Bytes data;
};

// A level of one floor, 20 by 20.
Bytes makeLevel() {
    Bytes vertices(32);
    const uint32_t corners[4][2] = {{0, 0}, {20, 0}, {20, 20}, {0, 20}};
    Bytes floor(292);
    writeLE32(&floor[0x3C], 1);
    writeLE32(&floor[0x74], 1);
    writeLE32(&floor[108], LevelFile::kFlagVisible);
    writeLE16(&floor[266], 4);
    for (int i = 0; i < 4; i++) {
        writeLE32(&vertices[i * 8], corners[i][0] << 16);
        writeLE32(&vertices[i * 8 + 4], corners[i][1] << 16);
        writeLE16(&floor[268 + i * 2], uint16_t(i));
    }
    const std::vector<Chunk> chunks = {{LevelFile::kChunkPalette, 256, Bytes(1024)},
                                       {LevelFile::kChunkVertices, 4, vertices},
                                       {LevelFile::kChunkSectors, 1, floor}};
    Bytes file(48 + chunks.size() * 16);
    writeLE32(&file[0], LevelFile::kVersion);
    for (int i = 0; i < LevelFile::kRecordSizeCount; i++)
        writeLE32(&file[4 + i * 4], LevelFile::kRecordSizes[i]);
    writeLE32(&file[40], uint32_t(chunks.size()));
    writeLE32(&file[44], uint32_t(chunks.size() * 16));
    for (size_t i = 0; i < chunks.size(); i++) {
        uint8_t *entry = &file[48 + i * 16];
        writeLE32(entry, uint32_t(chunks[i].data.size()));
        writeLE32(entry + 4, uint32_t(file.size()));
        writeLE16(entry + 8, chunks[i].type);
        writeLE16(entry + 10, 1);
        writeLE16(entry + 12, chunks[i].count);
        writeLE16(entry + 14, chunks[i].count);
        file.insert(file.end(), chunks[i].data.begin(), chunks[i].data.end());
    }
    return file;
}

// An SGEN file of a program's words.
Bytes makeScript(const std::vector<uint16_t> &program) {
    Bytes file(40);
    writeBE32(&file[0], tagBE('S', 'G', 'E', 'N'));
    writeLE16(&file[4], 22);
    writeLE16(&file[6], 2);
    writeLE32(&file[12], uint32_t(program.size() * 2));
    for (uint16_t word : program) {
        file.push_back(uint8_t(word));
        file.push_back(uint8_t(word >> 8));
    }
    writeLE32(&file[8], uint32_t(file.size() - 12));
    return file;
}

constexpr uint16_t kSetObjectives = 0x99;
constexpr uint16_t kObjectiveDone = 0x9A;
constexpr uint16_t kSetOutcome = 0x97;
constexpr uint16_t kEndMission = 0xBF;

void testMission(const std::filesystem::path & /*tmp*/) {
    const uint16_t P = kOpPush;
    // Amargosa's counter of survivors: a local that each signal adds to. The objective is done on event 60.
    const std::vector<uint16_t> program = {1,
                                           0xE004,
                                           0x8000,
                                           kEventEnterState,
                                           0xFFFF,
                                           P,
                                           1,
                                           kOpAllocLocals,
                                           kOpPush32,
                                           1,
                                           0,
                                           kSetObjectives,
                                           kOpEnd,
                                           Mission::kEventSignal,
                                           0xFFFF,
                                           P,
                                           0,
                                           kOpGetLocal,
                                           kOpInc,
                                           P,
                                           0,
                                           kOpSetLocal,
                                           kOpEnd,
                                           60,
                                           0xFFFF,
                                           kOpPush32,
                                           1,
                                           0,
                                           kObjectiveDone,
                                           kOpEnd,
                                           0x3000,
                                           0x2000,
                                           0x1000};
    const Bytes scriptBytes = makeScript(program);
    MemoryReadStream scriptStream(scriptBytes);
    ScriptFile script;
    CHECK(script.load(scriptStream));
    const Bytes levelBytes = makeLevel();
    MemoryReadStream levelStream(levelBytes);
    LevelFile level;
    CHECK(level.load(levelStream));
    LevelRenderer renderer(level);
    Walker walker(level);
    walker.place(2, 2, 0);
    Mission mission(level, script, renderer, walker, nullptr);
    mission.start();
    mission.update(10);

    Campaign campaign;
    campaign.load("[Start]\nMovie 1\n");
    campaign.start("Start");
    Player player;
    auto fact = [&](const std::string &name, const char *folder = "AMARGOS1") {
        return progressFact({campaign, &mission, folder, nullptr}, name);
    };
    auto judge = [&] { player.judge({campaign, &mission, "AMARGOS1", nullptr}); };
    judge();
    ScriptVM &vm = mission.getVM();
    const int counter = vm.findInstance(0xE004);
    CHECK(fact("amargosa.survivors") == 0 && !fact("amargosa.survivors", "ANTILIOS"));
    for (int i = 0; i < 7; i++) {
        CHECK(player.earned.empty());
        vm.sendEvent(vm.getInstance(counter), Mission::kEventSignal, {});
        judge();
    }
    CHECK(fact("amargosa.survivors") == 7 && player.earned == Ids{"all-hands"});

    // A target chosen is nothing until the probe goes; it's sent into the star, a planet, the ship, or nothing.
    const int64_t kWhere[] = {3, 4, 1, 2, 2, 2};
    for (int target = 1; target <= 6; target++) {
        vm.setGlobal(5, int16_t(target));
        vm.setGlobal(11, 0);
        CHECK(fact("amargosa.probe") == 0);
        vm.setGlobal(11, 1);
        CHECK(fact("amargosa.probe") == kWhere[target - 1]);
    }
    vm.setGlobal(40, 4);
    CHECK(fact("antilios.trilithium-destroyed", "ANTILIOS") == 4 && !fact("antilios.trilithium-destroyed"));

    CHECK(fact("mission.accomplished") == 0 && fact("mission.health") == 50);
    vm.sendEvent(vm.getInstance(counter), 60, {});
    mission.update(10);
    judge();
    CHECK(fact("mission.accomplished") == 1 && (player.earned == Ids{"all-hands", "picture-of-health"}));

    // A fight that has only begun.
    ResourceManager resources;
    RandomSource random(1);
    const SpaceCombat combat(resources, nullptr, random);
    const Progress fighting{campaign, nullptr, {}, &combat};
    CHECK(progressFact(fighting, "battle.result") == 0 && progressFact(fighting, "battle.systems-damaged") == 0);
}

// The engine with a mission aboard the Enterprise that is won at once; `clue` when Picard was left behind.
void writeGame(const std::filesystem::path &game, bool clue) {
    std::vector<uint16_t> program = {1,         0xE001, 0x8000, kEventEnterState, 0xFFFF, kOpPushSelf,          0x31,
                                     kOpPush32, 1,      0,      kSetObjectives,   kOpEnd, Mission::kEventStart, 0xFFFF,
                                     kOpPush32, 1,      0,      kObjectiveDone};
    if (clue)
        program.insert(program.end(), {kOpPush32, 1, 0, kSetOutcome});
    program.insert(program.end(), {kOpPush, 500, kOpPushSelf, 0x32, kOpEnd, Mission::kEventTimer, 0xFFFF, kEndMission,
                                   kOpEnd, 0x3000, 0x2000, 0x1000});
    const std::string story = "[Start]\r\nActionGame 13 Won Lost\r\n[Lost]\r\nEndGame\r\n"
                              "[Won]\r\nIfClue Jump Alone\r\nEndGame\r\n[Alone]\r\nScrollText 2\r\nOptions\r\n";
    std::filesystem::create_directories(game / "DATA");
    std::filesystem::create_directories(game / "disc1" / "GENS");
    writeFile(game / "DATA" / "ENTERP.DAT", test::buildZip({{"enterp/game.lv2", makeLevel(), {}},
                                                            {"enterp/game.bin", makeScript(program), {}},
                                                            {"enterp/picture.bmp", test::toBytes("a picture"), {}}}));
    writeFile(game / "DATA" / "OPTIONS.DAT",
              test::buildZip({{"CAPTAINS.BMP", stgtest::makeBMP8(64, 48, Bytes(64 * 48, 1), false), {}}}));
    writeFile(game / "disc1" / "GENS" / "STELLAR.DAT",
              test::buildZip({{"DESIGN/STATES.INI", test::toBytes(story), {}},
                              {"DESIGN/UNIVERSE.INI", test::toBytes("[Universe]\r\nNumSuns=0\r\n"), {}}}));
    writeFile(game / "disc1" / "GENS" / "COMBAT.DAT",
              test::buildZip({{"SHIPS.DB", test::toBytes("ships"), {}}, {"HIT.WAV", test::toBytes("a sound"), {}}}));
}

void testEngine(const std::filesystem::path &tmp) {
    const MetaEngine &engine = *findEngine("stgenerations");
    for (bool clue : {false, true}) {
        const std::filesystem::path game = tmp / (clue ? "alone" : "away");
        writeGame(game, clue);
        Player player;
        GameTarget target;
        target.target = "stg";
        target.engineId = "stgenerations";
        target.gameId = "stgenerations";
        target.path = game;
        target.savePath = game / "saves";
        target.settings["story"] = "Start";
        target.settings["difficulty"] = "2";
        target.achievements = player.session.get();
        ScriptedSystem sys;
        sys.key(3000, key::kSpace);
        sys.quit(12000);
        const Error err = engine.create(sys, target)->run();
        if (err)
            test::fail(err.message);
        // What a mission leaves the story is known once it's over.
        CHECK(player.earned ==
              (clue ? Ids{"a-captains-duty"} : Ids{"brought-down-gently", "every-star-shining", "undefeated"}));
    }
}

std::string sentence(const std::string &what) {
    return "The files of its " + what + " aren't a known release's.";
}

void testPlayFiles(const std::filesystem::path &tmp) {
    writeGame(tmp / "known", false);
    const auto known = playFiles(tmp / "known", {}, {});
    CHECK(known.size() == 3 && known[0].count == 2 && known[1].count == 2 && known[2].count == 1);
    const std::vector<PlayRelease> releases = {{"known", {known[0].digest, known[1].digest, known[2].digest}}};

    int copies = 0;
    auto altered = [&](auto change) {
        const auto copy = tmp / std::to_string(++copies);
        writeGame(copy, false);
        change(copy);
        return alteredPlayFiles(playFiles(copy, {}, {}), releases);
    };
    const Bytes bare = test::buildZip({});
    // Pictures, sounds and loose files decide nothing.
    CHECK(altered([](const auto &copy) {
              writeFile(copy / "DATA" / "enterp", test::toBytes("loose"));
              writeFile(copy / "DATA" / "COMMON.DAT",
                        test::buildZip({{"COMMON/X.BMP", test::toBytes("a picture"), {}}}));
          }).empty());
    CHECK(altered([&](const auto &copy) { writeFile(copy / "DATA" / "ENTERP.DAT", bare); }) ==
          Ids{sentence("away missions")});
    CHECK(altered([](const auto &copy) {
              writeFile(copy / "DATA" / "ENTERP.DAT",
                        test::buildZip(
                            {{"enterp/game.lv2", makeLevel(), {}}, {"enterp/game.bin", test::toBytes("another"), {}}}));
          }) == Ids{sentence("away missions")});
    CHECK(altered([&](const auto &copy) { writeFile(copy / "disc1" / "GENS" / "COMBAT.DAT", bare); }) ==
          Ids{sentence("space combats")});
    CHECK(altered([](const auto &copy) {
              writeFile(copy / "disc1" / "GENS" / "STELLAR.DAT",
                        test::buildZip({{"DESIGN/STATES.INI", test::toBytes("[Start]\r\nEndGame\r\n"), {}}}));
          }) == Ids{sentence("story")});

    // The engine's own reasons: the stand-in is no release's.
    GameTarget target;
    target.engineId = "stgenerations";
    target.gameId = "stgenerations";
    target.path = tmp / "known";
    const MetaEngine &engine = *findEngine("stgenerations");
    Ids problems = {sentence("story"), sentence("away missions"), sentence("space combats")};
    CHECK(engine.fairPlayProblems(target) == problems);
    problems.push_back("Its story or combat setting is set, in reluva.ini.");
    target.settings["combat"] = "3";
    CHECK(engine.fairPlayProblems(target) == problems);
    target.settings = {{"story", "Amargosa2"}};
    CHECK(engine.fairPlayProblems(target) == problems);
    CHECK(engine.gameplayCapabilities("stgenerations").achievementFacts == progressFacts());
}

const test::Suite kSuite("stgenerations.unit.progress", {{"story", testStory},
                                                         {"endings", testEndings},
                                                         {"saves", testSaves},
                                                         {"mission", testMission},
                                                         {"engine", testEngine},
                                                         {"play files", testPlayFiles}});

} // namespace
