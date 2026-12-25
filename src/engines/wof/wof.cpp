// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wheel of Fortune's MetaEngine: recognising the game and checking its
// files. It can't be played yet (docs/engines/wof/PLAN.md).

#include "common/fs.h"
#include "common/mz.h"
#include "common/stream.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/wof/formats/program.h"
#include "engines/wof/formats/puzzles.h"

namespace reluva::wof {

namespace {

constexpr const char *kGameId = "wof";
constexpr const char *kTitle = "Wheel of Fortune";
constexpr const char *kProgram = "MENU.EXE";
constexpr const char *kPuzzles = "ANSWERS.DAT";
constexpr const char *kNotPlayable = "Wheel of Fortune can't be played in Reluva yet.";

// The puzzles by size alone, as the game writes to them each time it's
// played. CLIST.DAT, the champions, isn't needed: the game makes it.
const std::vector<GameVariant> kVariants = {
    {kGameId,
     "Wheel of Fortune (1987)",
     "en",
     "dos",
     {{kProgram, "4bffe8b742d17c12e6d7186e9f92f73b", 61172},
      {"WHEELS.DAT", "1725a0a6e7dc506a2ecfb169d5662b14", 187200},
      {"VALUES.DAT", "02d16461bee16b499df54def4ac60f00", 27360},
      {"GIRL.DAT", "d77e2bb6500f7d0af3fd5617c9b57bdb", 14112},
      {"CHAMPS.DAT", "8269be5225000fde8b6f4a970bb9b2be", 2688},
      {kPuzzles, "", 52616}}},
};

// Releases not listed yet, by their files alone; used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Wheel of Fortune (unknown release)",
     "",
     "dos",
     {{kProgram, "", -1},
      {"WHEELS.DAT", "", -1},
      {"VALUES.DAT", "", -1},
      {"GIRL.DAT", "", -1},
      {"CHAMPS.DAT", "", -1},
      {kPuzzles, "", -1}}},
};

// Whether the program is a listed release's, so that a file beside it that
// isn't that release's is damaged, not another release's.
bool knownProgram(const std::filesystem::path &dir) {
    std::vector<GameVariant> programs = kVariants;
    for (GameVariant &variant : programs)
        std::erase_if(variant.files, [](const FileSignature &file) { return file.name != kProgram; });
    return !detectFromTable(kGameId, programs, dir).empty();
}

std::string testProgram(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    MzImage program;
    if (!readFile(file, bytes) || parseMz(bytes, program))
        return "isn't a DOS program, or is cut short";
    return {};
}

// Whole when it holds the puzzles it says it does, and, if the program that
// has the key to them can be read, each has only what the board can show.
std::string testPuzzles(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    if (!readFile(file, bytes))
        return "can't be read";
    Puzzles puzzles;
    if (puzzles.parse(std::move(bytes)))
        return "doesn't hold as many puzzles as it says (cut short or damaged)";
    const auto beside = fs::findFile(file.parent_path(), kProgram);
    Program program;
    if (beside && readFile(*beside, bytes) && !readProgram(bytes, program) &&
        puzzles.firstDamaged(program.rowKeys) >= 0)
        return "has a damaged puzzle";
    return {};
}

/** Says the game can't be played yet, where the player will see it. */
class WofEngine : public Engine {
public:
    Error run() override { return Error::fail(kNotPlayable); }
};

/** The engine as the launcher sees it. */
class WofMetaEngine : public MetaEngine {
public:
    const char *id() const override { return kGameId; }
    const char *name() const override { return kTitle; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        std::vector<DetectedGame> found = detectFromTable(id(), kVariants, dir);
        return found.empty() ? detectFromTable(id(), kFallback, dir) : found;
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        std::vector<FileCheck> checks = releaseChecks(knownProgram(dir) ? kVariants : kFallback, gameId, dir);
        for (FileCheck &check : checks) {
            if (check.name == kPuzzles)
                check.test = testPuzzles;
            else if (check.name == kProgram && !check.test)
                check.test = testProgram;
        }
        return verifyFiles(dir, checks);
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const bool known = !detectFromTable(id(), kVariants, dir).empty();
        return {kTitle, "", "", known ? "English" : ""};
    }

    // A DOS program holds no icon, so the launcher draws one.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resumeRestriction = "The game has no saves: it's played through in one go.";
        caps.pauseRestriction = kNotPlayable;
        caps.fpsRestriction = kNotPlayable;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<WofEngine>();
    }
};

} // namespace

} // namespace reluva::wof

namespace reluva {

const MetaEngine &wofMetaEngine() {
    static const wof::WofMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
