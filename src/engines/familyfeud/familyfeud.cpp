// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Family Feud's MetaEngine: the releases it recognises, the files each
// needs, what the player can set, and the game run with them.

#include "audio/mixer.h"
#include "common/settings.h"
#include "common/stream.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/familyfeud/formats/program.h"
#include "engines/familyfeud/formats/questions.h"
#include "engines/familyfeud/game_data.h"
#include "engines/familyfeud/platform.h"
#include "engines/familyfeud/record_files.h"
#include "engines/familyfeud/ui/controls.h"
#include "engines/familyfeud/ui/show.h"
#include "graphics/esi_font.h"

namespace reluva::familyfeud {

namespace {

constexpr const char *kGameId = "familyfeud";
constexpr const char *kRelease = "Family Feud (ShareData, 1987)";
constexpr const char *kProgram = "menu.exe";
constexpr const char *kSound = "sound";
constexpr const char *kMono = "mono";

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

/** The game, running until the player leaves. */
class FamilyfeudEngine : public Engine {
public:
    FamilyfeudEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        GameData data;
        if (Error err = data.open(_target.path))
            return err;
        if (Error err = _sys.initGraphics(kFrameWidth, kFrameHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle(_target.description);

        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool hasSound = !audio::startMixerOutput(_sys, mixer);

        const RecordFiles files(_target.path, _target.savePath);
        Records records = files.load();
        const ShowOptions options{isOn(kSound, true), isOn(kMono, false)};
        Error err;
        {
            Platform platform(_sys, hasSound ? &mixer : nullptr, data.program(), _target.settings,
                              [this](bool toLauncher) { return confirmLeaving(toLauncher); });
            err = Show(platform, data, options, records, files).run();
        }
        if (hasSound)
            _sys.stopAudio();
        return err;
    }

private:
    bool isOn(const char *key, bool unset) const {
        const auto setting = _target.settings.find(key);
        return setting == _target.settings.end() ? unset : setting->second != "0";
    }

    bool confirmLeaving(bool toLauncher) {
        return _sys.confirmQuit(_target.description + " is still running, and a game isn't saved.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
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
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kLauncherOnly; // the game has no menu for them
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.manualPause = true;
        caps.maximumSafeFps = 240;
        return caps;
    }

    std::vector<GameOption> engineOptions() const override {
        GameOption sound;
        sound.key = kSound;
        sound.label = "Sound";
        sound.tooltip = "Whether the game starts with its sound on. In the game a key switches it: F1, unless it's "
                        "changed in Game Controls.";
        GameOption mono;
        mono.key = kMono;
        mono.label = "Drawn for a Monochrome Screen";
        mono.tooltip = "The board's covers and the families' names in black, which show better without colours: what "
                       "starting the game with MONO does.";
        mono.defaultOn = false;
        return {sound, mono};
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? playActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<FamilyfeudEngine>(system, target);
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
