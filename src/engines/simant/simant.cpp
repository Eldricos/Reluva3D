// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimAnt's MetaEngine, and the Engine that starts its program.

#include "audio/mixer.h"
#include "audio/sample_synth.h"
#include "common/content_code.h"
#include "common/content_patch.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/ne.h"
#include "common/settings.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/simant/content.h"
#include "engines/simant/controls.h"
#include "engines/simant/host.h"
#include "engines/simant/translation.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>

namespace reluva::simant {

namespace {

constexpr const char *kGameId = "simant";
constexpr const char *kScreenSize = "screen_size";

const std::vector<GameVariant> kVariants = {
    {kGameId,
     "SimAnt (1.34)",
     "en",
     "windows",
     {{kProgram, "1ed6bf3155fbc0b84931a68eea1ac61d", 516096},
      {"MWINNT.DAT", "7fc7ed79aa038d36ff229f0389eb2506", 211484},
      {"WINGANT.DAT", "c1f657b3b4caea2c8348b95964a951b1", 379458},
      {"SHARED.DAT", "dcbc09c8d8bb6eb0397bd54f94117212", 103953},
      {"SOUND.DAT", "53179b29c307979ae6a39d5032a0da1e", 288704}}},
};

// Releases not listed yet, by their files alone; used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "SimAnt (unknown release)",
     "",
     "windows",
     {{kProgram, "", -1}, {"MWINNT.DAT", "", -1}, {"SHARED.DAT", "", -1}}},
};

// The rest of an install, but for its readme and help.
constexpr std::array kOtherFiles = {"MWINNT.NDX", "WINGANT.DAT", "WINGANT.NDX", "SHARED.NDX", "SOUND.DAT", "SOUND.NDX",
                                    "SIMANT.CFG", "FONTRES.FON", "FONT1",       "FONT2",      "FONT3",     "FONT4"};
constexpr std::array kMusic = {
    "ANTTHME1", "ANTTHME2", "ANTTHME3", "ATTACK", "BADNEWS", "BLACKQ", "CALL2ARM", "DEFEAT",  "GAMETHME", "HAPPY1",
    "HAPPY2",   "HMANAWAR", "HMANTHME", "JOLLY1", "JOLLY2",  "JOLLY3", "JOLLY4",   "JOLLY5",  "NEWBODY",  "NEWCOLN2",
    "OMNIOUS1", "QN4DAY",   "REDQ",     "SAD1",   "SAD2",    "SAD3",   "SAD4",     "VICTORY", "VICTQNDD"};

// Whether a file in the game's folder is its own or a saved game, by its path there.
bool isTheGames(const std::string &relative) {
    const std::string name = text::toUpper(relative);
    for (const char *ending : {".ANT", ".DAT", ".NDX", ".MID", ".CFG", ".HLP", ".WRI"})
        if (name.ends_with(ending))
            return true;
    return name == kProgram || (name.starts_with("FONT") && name.find('/') == std::string::npos);
}

std::string testMidi(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    constexpr std::string_view kStart = "MThd";
    if (!readFile(file, bytes) || !std::ranges::equal(kStart, std::span(bytes).first(std::min<size_t>(4, bytes.size())),
                                                      [](char a, uint8_t b) { return uint8_t(a) == b; }))
        return "isn't a MIDI file";
    return {};
}

std::string testProgram(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    NeImage image;
    if (!readFile(file, bytes) || parseNe(bytes, image))
        return "isn't a Windows 3.1 program";
    return {};
}

std::vector<DetectedGame> detectIn(const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable("simant", kVariants, dir);
    return found.empty() ? detectFromTable("simant", kFallback, dir) : found;
}

/** The game's own program, running until the player quits. */
class SimantEngine : public Engine {
public:
    SimantEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        HostOptions options;
        options.game = _target.path;
        options.saves = _target.savePath;
        options.settings = _target.settings;
        std::vector<std::string> unmet;
        std::vector<std::string> printed;
        if (Error e = startContent(_target, options.content, &unmet, &printed))
            return e;
        for (const std::string &line : unmet)
            log::warning("%s", line.c_str());
        for (const std::string &line : printed)
            log::debug(1, "%s", line.c_str());
        // A translation's database, written where the profile keeps its own,
        // read over the mods'. Without a profile's, the tools name a pack.
        const auto pack = _target.settings.find("translation-pack");
        struct LettersOff { // Reluva's font's own again once the game is left
            bool on = false;
            ~LettersOff() {
                if (on)
                    font::setExtraLetters(nullptr);
            }
        } lettersOff;
        if (_target.content || pack != _target.settings.end()) {
            const std::filesystem::path folder =
                (_target.savePath.empty() ? std::filesystem::temp_directory_path() / "reluva-simant"
                                          : _target.savePath / ".reluva-cache") /
                "translation";
            std::vector<std::string> told;
            Translated translated;
            if (Error e = translateFiles(_target.path, options.content.layers, _target.content.get(),
                                         pack == _target.settings.end() ? "" : pack->second, folder, translated, &told))
                return e;
            options.program = std::move(translated.program);
            options.helpWords = std::move(translated.help);
            options.codePage = translated.codePage;
            lettersOff.on = bool(translated.letters);
            font::setExtraLetters(std::move(translated.letters));
            for (const std::string &line : told)
                log::warning("%s", line.c_str());
        }
        if (const auto size = _target.settings.find(kScreenSize); size != _target.settings.end()) {
            if (size->second == "800x600") {
                options.width = 800;
                options.height = 600;
            } else if (size->second == "1024x768") {
                options.width = 1024;
                options.height = 768;
            }
        }
        options.confirmQuit = [this](bool toLauncher) {
            return _sys.confirmQuit(_target.description +
                                        " is still running. Anything since the game was last saved will be lost.\n\n" +
                                        (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                    toLauncher);
        };
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool hasSound = !audio::startMixerOutput(_sys, mixer);
        if (hasSound) {
            options.mixer = &mixer;
            options.makeSynth = instruments();
        }
        const Error e = runGame(_sys, options);
        if (hasSound)
            _sys.stopAudio();
        return e;
    }

private:
    // What the music plays on: the player's own instruments, or nothing for
    // the FM synthesizer, which plays too if they can't be used.
    audio::MidiPlayer::MakeSynth instruments() {
        audio::MidiPlayer::MakeSynth make;
        const auto file = _target.settings.find(settings::kMidiInstruments);
        if (file == _target.settings.end() || file->second.empty())
            return make;
        if (const Error e = audio::loadInstruments(file->second, make))
            _sys.showError("Music Instruments", e.message + "\n\nThe music plays on Reluva's own instruments instead.");
        return make;
    }

    System &_sys;
    GameTarget _target;
};

/** The engine as the launcher sees it. */
class SimantMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "simant"; }
    const char *name() const override { return "SimAnt"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectIn(dir); }

    // An installed copy, wherever it is, with the saves made in it.
    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        std::vector<DetectedGame> found = detectIn(source);
        if (found.empty())
            return {};
        ImportPlan plan;
        plan.game = std::move(found[0]);
        plan.addPatchLabel.clear();
        plan.addFolderLabel.clear();
        addFolderToImport(plan, source, {}, {}, isTheGames);
        plan.notes = {"The installed game, with any games saved in it."};
        return {std::move(plan)};
    }

    // Every file by its name, those detection knows by size and hash too,
    // and in any release the program and its music by what they are.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        std::vector<FileCheck> checks = releaseChecks(kVariants, kFallback, gameId, dir);
        const auto add = [&](const std::string &name, const FileTest &test) {
            const auto same = std::ranges::find_if(checks, [&](const FileCheck &c) { return c.name == name; });
            if (same == checks.end())
                checks.push_back({name, test});
            else if (!same->test)
                same->test = test;
        };
        add(kProgram, testProgram);
        for (const char *name : kOtherFiles)
            add(name, {});
        for (const char *name : kMusic)
            add(std::string("SOUND/") + name + ".MID", testMidi);
        return verifyFiles(dir, checks);
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const bool known = !detectFromTable(id(), kVariants, dir).empty();
        return {"SimAnt", "", known ? "1.34" : "", known ? "English" : ""};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"README.WRI", "Readme", ""}, {"SIMANT.HLP", "Help", "the Window menu in the game, or F1"}};
    }

    std::vector<GameOption> engineOptions() const override {
        GameOption instruments{settings::kMidiInstruments,
                               "Music Instruments",
                               "A sound font (.sf2) or DLS file of your own for the music to play on. Left empty, "
                               "Reluva's own instruments, which sound like a sound card of the time.",
                               true,
                               {}};
        instruments.text = true;
        instruments.fileTypes = "sf2;dls";
        return {{kScreenSize,
                 "Screen Size",
                 "The size of the Windows desktop the game's windows are on.",
                 false,
                 {{"640x480", "640x480"}, {"800x600", "800x600"}, {"1024x768", "1024x768"}}},
                instruments};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = "The game loads its saves only from its own menus, not as it starts.";
        caps.manualPause = true;
        caps.fpsRestriction = "The game's own program sets its pace; a shared frame cap hasn't been tested with it.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? actions() : std::vector<InputAction>{};
    }

    // Mods are folders read over its copy; it has none of its own to switch
    // between. A mod may patch SIMANTW.EXE (P6.7) and have a script (P6.8),
    // once the player has agreed. A translation's words are written into
    // its SHARED database, and its help's given to the help's viewer.
    ContentSupport contentSupport() const override { return {true, false, true, false}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        if (Error e = releaseFiles(target.path, over, files))
            return e;
        adapter = translationAdapter();
        return Error::success();
    }
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentPatchCapability);
        game.capabilities.emplace_back(kContentScriptCapability);
        return game;
    }
    Error reviewContentCode(const GameTarget &target, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = reviewPatches(session, target.path, review);
            e || (e = reviewContentScripts(session, scriptLimits().scriptBytes, review)))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return scriptLimits(); }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return simant::officialFiles(gameId);
    }
    std::vector<std::string> secretFiles(const std::string &gameId) const override {
        return simant::secretFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        return simant::contentLayout(target.path);
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<SimantEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::simant

namespace reluva {

const MetaEngine &simantMetaEngine() {
    static const simant::SimantMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
