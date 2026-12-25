// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Family Feud's MetaEngine: the releases it recognises and the files each
// needs. The game can't be played yet (docs/engines/familyfeud/PLAN.md).

#include "common/stream.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/familyfeud/formats/program.h"
#include "engines/familyfeud/formats/questions.h"
#include "graphics/esi_font.h"

namespace reluva::familyfeud {

namespace {

constexpr const char *kGameId = "familyfeud";
constexpr const char *kRelease = "Family Feud (ShareData, 1987)";
constexpr const char *kProgram = "menu.exe";

const FileSignature kReleaseProgram = {kProgram, "4d1bd4a92d89ae1e06db7969eb90ebc5", 69372};

// The program tells the release. The others are only there to tell its
// folder from any other with a menu.exe: a player may have changed the
// questions, which there's an editor for. champs.lst and flags.ff are
// written in play, so they tell nothing.
const std::vector<GameVariant> kVariants = {
    {kGameId,
     kRelease,
     "en",
     "dos",
     {kReleaseProgram, {"logo.cut", "", -1}, {"mono.esi", "", -1}, {"qs1.ff", "", -1}, {"fq1.ff", "", -1}}},
};

// Releases not listed yet, by their files alone; used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Family Feud (unknown release)",
     "",
     "dos",
     {{kProgram, "", -1},
      {"logo.cut", "", -1},
      {"board.cut", "", -1},
      {"mono.esi", "", -1},
      {"qs1.ff", "", -1},
      {"fq1.ff", "", -1}}},
};

// The listed release's program, pictures and fonts, as they left the
// publisher: old floppies lose sectors, and nothing in the game changes these.
const std::vector<FileSignature> kFixedFiles = {
    kReleaseProgram,
    {"ban.cut", "51a8ea58d8a1a45dd821726c13703ae4", 3360},
    {"board.cut", "d2ce36f5d250601fddbd5e19c4c10043", 10240},
    {"brof.cut", "014b89641db7d86f226828ff09bf2d92", 3328},
    {"champ.cut", "6d89fc8483a1a0282d3ea486e0b81a30", 4480},
    {"dadf.cut", "ba47353b4d128037676da94786d6ecd5", 3200},
    {"f1.cut", "10b819c4489dc511bfeecdec06e0c42c", 10560},
    {"f2.cut", "8b14dd9ecaf4697af33dcf7cdb3080fe", 10336},
    {"logo.cut", "ea2b95d2ecf228349803c0a0ad0059ba", 8064},
    {"momf.cut", "303e02d1b36f927c13dd8cacd80d8176", 3296},
    {"monox.cut", "9cfe4f55f1775695b7cfd09b475db735", 768},
    {"sisf.cut", "91d2188986a697e179f86526dcb72e56", 2784},
    {"micprint.esi", "941b38df79a501a5705bbf639bb22f8f", 1629},
    {"mono.esi", "33b382a89fecc0f4405d2454421c5e6d", 1629},
};

// What a reader says is wrong with a file, or nothing.
template<typename Read>
FileTest readsWith(Read read) {
    return [read](const std::filesystem::path &file) -> std::string {
        std::vector<uint8_t> bytes;
        if (!readFile(file, bytes))
            return "it can't be read";
        return read(bytes).message;
    };
}

// A file of a release that isn't listed. Its program has to have its tables
// where the listed one's are, and so its pictures' sizes are the same.
FileTest testUnlisted(const FileSignature &file) {
    const std::string extension = std::filesystem::path(file.name).extension().string();
    if (extension == ".exe")
        return readsWith([](const std::vector<uint8_t> &bytes) { return Program().load(bytes); });
    if (extension == ".esi")
        return readsWith([](const std::vector<uint8_t> &bytes) { return EsiFont().load(bytes); });
    return readsWith([size = size_t(file.size)](const std::vector<uint8_t> &bytes) {
        return bytes.size() < size ? Error::fail("it's cut short") : Error::success();
    });
}

bool isListed(const std::filesystem::path &dir) {
    return !detectFromTable(kGameId, kVariants, dir).empty();
}

/** The game, which so far only says it can't be played. */
class FamilyfeudEngine : public Engine {
public:
    Error run() override { return Error::fail("It can't be played yet: so far Reluva only reads its files."); }
};

/** The engine as the launcher sees it. */
class FamilyfeudMetaEngine : public MetaEngine {
public:
    const char *id() const override { return kGameId; }
    const char *name() const override { return "Family Feud"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        std::vector<DetectedGame> found = detectFromTable(id(), kVariants, dir);
        return found.empty() ? detectFromTable(id(), kFallback, dir) : found;
    }

    // Every file it came with: the questions read through, as a player may
    // change them, and the rest by size and hash in the listed release.
    Error verifyGameFiles(const std::string & /*gameId*/, const std::filesystem::path &dir) const override {
        std::vector<FileCheck> checks;
        if (isListed(dir))
            checks = releaseChecks({{kGameId, kRelease, "en", "dos", kFixedFiles}}, kGameId, dir);
        else
            for (const FileSignature &file : kFixedFiles)
                checks.push_back({file.name, testUnlisted(file)});
        const FileTest testQuestions = readsWith([](const std::vector<uint8_t> &bytes) {
            QuestionFile questions;
            return readQuestions(bytes, questions);
        });
        for (const bool fastMoney : {false, true})
            for (int i = 1; i <= (fastMoney ? kFastMoneyFiles : kRoundFiles); ++i)
                checks.push_back({questionFileName(fastMoney, i), testQuestions});
        return verifyFiles(dir, checks);
    }

    // A DOS program holds no icon, so the launcher draws one.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    // The program gives no version of its own.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        return {"Family Feud", "", "", isListed(dir) ? "English" : ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resumeRestriction = "The game has no saved games: it keeps only its champions.";
        caps.pauseRestriction = "The game can't be played in Reluva yet.";
        caps.fpsRestriction = "The game can't be played in Reluva yet.";
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<FamilyfeudEngine>();
    }
};

} // namespace

} // namespace reluva::familyfeud

namespace reluva {

const MetaEngine &familyfeudMetaEngine() {
    static const familyfeud::FamilyfeudMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
