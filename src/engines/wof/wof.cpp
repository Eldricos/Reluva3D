// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wheel of Fortune's MetaEngine: recognising the game, checking its files,
// and playing it.

#include "common/fs.h"
#include "common/mz.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/wof/formats/program.h"
#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/game.h"
#include "engines/wof/game_data.h"
#include "engines/wof/output.h"
#include "engines/wof/saves.h"

#include <utility>

namespace reluva::wof {

namespace {

constexpr const char *kGameId = "wof";
constexpr const char *kTitle = "Wheel of Fortune";
constexpr const char *kProgram = "MENU.EXE";
constexpr const char *kPuzzles = "ANSWERS.DAT";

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

/** Runs the game, from its title until the player leaves. */
class WofEngine : public Engine {
public:
    WofEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        GameData data;
        if (Error e = data.open(_target.path))
            return e;
        const Saves saves(_target.savePath);
        if (Error e = saves.load(data))
            return e;
        Output output(_sys, _target.settings);
        if (Error e = output.open())
            return e;
        _sys.setWindowTitle("Reluva - " + _target.description);
        Game game(data, {[&](TuneId id) { output.play(data.program.tune(id)); }, [&] { output.speaker().stop(); }},
                  {[&](const Puzzles &puzzles) { saves.keep(puzzles); },
                   [&](const std::vector<Champion> &champions) { saves.keep(champions); }});
        game.start(_sys.getMillis());
        while (!game.left()) {
            Event event;
            while (_sys.pollEvent(event)) {
                if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (event.type == EventType::kKeyDown)
                    game.handleKey(event.key, _sys.getMillis());
            }
            game.update(_sys.getMillis());
            _sys.updateScreen(game.screen());
            _sys.delayMillis(5);
        }
        return Error::success();
    }

private:
    System &_sys;
    GameTarget _target;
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
        caps.resumeRestriction = "The game has no saves: it's played through in one go. The champions and the puzzles "
                                 "played are kept.";
        caps.pauseRestriction =
            "Pausing with Pause/Break hasn't been checked with the game yet; losing focus pauses it.";
        caps.fpsRestriction = "The game keeps to its own timer, 64 ticks a second; a shared frame cap hasn't been "
                              "tested with it.";
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<WofEngine>(system, target);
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
