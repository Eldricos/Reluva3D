// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo: the engine's MetaEngine (its name, recognising and importing
// its games, making an Engine to run one) and its Engine, which runs the
// game's own program (host/player.h).

#include "audio/mixer.h"
#include "common/content_code.h"
#include "common/content_patch.h"
#include "common/developer.h"
#include "common/log.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/scoobydoo/content.h"
#include "engines/scoobydoo/detection.h"
#include "engines/scoobydoo/host/controls.h"
#include "engines/scoobydoo/host/player.h"
#include "engines/scoobydoo/host/preferences.h"
#include "engines/scoobydoo/host/speech.h"
#include "engines/scoobydoo/translation.h"

#include <array>
#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::scoobydoo {

namespace {

// How often the picture is shown again with subtitles on, in milliseconds.
constexpr uint32_t kSubtitleRefreshMs = 100;

// The launcher's settings, given to the program as Scooby.ini's
// (running.md); empty is the game's own way.
constexpr const char *kCulprit = "culprit";
constexpr const char *kStartingScene = "starting_scene"; // developer builds only

std::string setting(const GameTarget &target, const char *key) {
    const auto it = target.settings.find(key);
    return it == target.settings.end() ? std::string() : it->second;
}

/**
 * The game running: its program played (Player), its picture shown and
 * the player's input passed on, until it exits or the player leaves.
 */
class ScoobydooEngine : public Engine {
public:
    ScoobydooEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        // Without an audio device nothing is heard; the game still plays.
        _mixer = std::make_unique<audio::Mixer>(_sys.audioRate());
        _mixer->setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        _audioOut = !audio::startMixerOutput(_sys, *_mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, _audioOut};
        // With no save folder, what the program writes goes to the game's
        // own, and so would this; nothing is set then.
        if (!_target.savePath.empty()) {
            Preferences preferences = {{"Culprit", setting(_target, kCulprit)}};
            if (kDeveloperKeys)
                preferences["StartingScene"] = setting(_target, kStartingScene);
            if (Error err = writePreferences(_target.savePath, preferences))
                return err;
        }
        std::vector<std::string> unmet;
        std::vector<std::string> printed;
        if (Error err = startContent(_target, _content, &unmet, &printed))
            return err;
        for (const std::string &line : printed)
            log::warning("Mod script, %s", line.c_str());
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        if (Error err = _sys.initGraphics(Player::kWidth, Player::kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle("Reluva - " + _target.description);
        return play();
    }

private:
    Error play() {
        Player player(_target.path, _target.savePath, _audioOut ? _mixer.get() : nullptr);
        player.setContent(_content);
        Controls controls(_target.settings, [&player](const Event &ev) { player.input(ev); });
        // The game's lines said over it as subtitles, from the profile's
        // translation or the pack the tools name.
        std::vector<std::string> told;
        const std::shared_ptr<SubtitleTrack> subtitles = startSpeech(_sys, _target, _content.layers, player, &told);
        for (const std::string &line : told)
            log::warning("%s", line.c_str());
        // Cleared before the player goes, whose clock it reads.
        struct OverlayClear {
            System &sys;
            bool on;
            ~OverlayClear() {
                if (on)
                    sys.setScreenOverlay({});
            }
        } overlayClear{_sys, subtitles != nullptr};
        player.start();
        // The launcher's pause holds the program too: its own threads would
        // otherwise go on, their timers and films with them. Cleared before
        // the player goes.
        _sys.setPauseHandshake([&player, &controls](bool suspend) {
            if (suspend) {
                controls.release();
                return player.suspend(std::chrono::milliseconds(500));
            }
            player.resume();
            return true;
        });
        struct HandshakeClear {
            System &sys;
            ~HandshakeClear() { sys.setPauseHandshake({}); }
        } handshakeClear{_sys};
        Surface screen;
        screen.create(Player::kWidth, Player::kHeight, PixelFormat::kRGBA32);
        _sys.updateScreen(screen); // black while it loads
        std::vector<uint32_t> pixels;
        // The game draws its own pointer, and sets no Windows cursor while
        // it does (running.md).
        bool pointerShown = true;
        // With subtitles the picture is shown again now and then, so a line
        // goes on time while the game draws nothing new.
        uint32_t shownAt = 0;
        while (true) {
            if (const bool shown = player.cursor() != 0; shown != pointerShown) {
                pointerShown = shown;
                _sys.setMouseCursorVisible(shown);
            }
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                    continue;
                }
                controls.event(ev);
            }
            std::array<std::optional<GamepadState>, 2> pads;
            for (int i = 0; i < 2; ++i)
                if (GamepadState pad; _sys.readGamepad(i, pad))
                    pads[size_t(i)] = pad;
            controls.update(_sys.getMillis(), pads);
            if (player.frame(pixels)) {
                for (int y = 0; y < Player::kHeight; ++y) {
                    uint8_t *row = screen.row(y);
                    for (int x = 0; x < Player::kWidth; ++x, row += 4) {
                        const uint32_t v = pixels[size_t(y) * Player::kWidth + size_t(x)];
                        row[0] = uint8_t(v >> 16);
                        row[1] = uint8_t(v >> 8);
                        row[2] = uint8_t(v);
                        row[3] = 255;
                    }
                }
                _sys.updateScreen(screen);
                shownAt = _sys.getMillis();
            } else if (subtitles && _sys.getMillis() - shownAt >= kSubtitleRefreshMs) {
                _sys.updateScreen(screen);
                shownAt = _sys.getMillis();
            }
            bool ended = false;
            std::string error;
            if (player.finished(ended, error)) {
                if (error.empty())
                    return Error::success();
                return Error::fail(ended ? error
                                         : "The game went where Reluva can't follow it yet, and stopped: " + error);
            }
            _sys.delayMillis(5);
        }
    }

    // Whether to leave after the window was closed (or, `toLauncher`, the
    // launcher was asked for): the player is asked, as what the game hasn't
    // saved would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description +
                                    " is still running. What the game hasn't saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    std::unique_ptr<audio::Mixer> _mixer;
    bool _audioOut = false;
    ContentFolderStart _content;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a ScoobydooEngine to run one.
 */
class ScoobydooMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "scoobydoo"; }
    const char *name() const override { return "Scooby-Doo"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    // An install and an import both have it at the top.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kJinxId ? std::vector<std::string>{"Scooby.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != kJinxId)
            return {};
        return {"Scooby-Doo! Jinx at the Sphinx", "", "", ""};
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kJinxId ? scoobydoo::missingParts(dir) : std::string();
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kJinxId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, gameFileChecks(dir));
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kJinxId)
            return caps;
        caps.actionBindings = true;
        // Controls takes SDL's joystick events as they come, and polls the pads.
        caps.joystickEventMode = JoystickEventMode::kRaw;
        // It has no controls menu: its keys (a name typed, Escape) are fixed (running.md).
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = "The game keeps each player's mystery under their name, and picks it at its own "
                                 "Sign In screen.";
        caps.pauseRestriction = "Leaving the window pauses the game, its program held where it is; Pause/Break "
                                "hasn't been tried with it yet.";
        caps.fpsRestriction = "The game's own program paces itself, moving on every 33 ms; a shared frame cap hasn't "
                              "been tested with it.";
        return caps;
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return scoobydoo::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return scoobydoo::addToImport(plan, source, message);
    }

    std::vector<GameOption> engineOptions() const override {
        std::vector<GameOption> options = {
            {kCulprit,
             "Culprit",
             "Who the mummy turns out to be, in each new mystery",
             true,
             {{"", "Chosen at Random, as the Game Does"},
              {"SUSPECT_HELMUT", "Helmut"},
              {"SUSPECT_STARRY", "Starry"},
              {"SUSPECT_ISHMAEL", "Ishmael"},
              {"SUSPECT_JOSEPH", "Joseph"},
              {"SUSPECT_TURNBUCKLES", "The Turnbuckles"}}},
        };
        // Developer settings: not part of the game, for studying it; not
        // in release builds.
        if (kDeveloperKeys)
            options.push_back({kStartingScene,
                               "Developer: Start At",
                               "Where the game starts, past its logos",
                               true,
                               {{"", "The Logos, as the Game Does"},
                                {"SCENE_SIGN_IN", "The Sign In Screen"},
                                {"SCENE_SOUND_OPTIONS", "The Sound Screen"}}});
        return options;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kJinxId ? controlActions() : std::vector<InputAction>{};
    }

    // Mods are folders read over its drives; it has none of its own to
    // switch between. A mod may patch Scooby.exe (P6.7) and have a script
    // (P6.8), once the player has agreed. A translation is its spoken
    // lines, shown over it.
    ContentSupport contentSupport() const override { return {true, false, true, true}; }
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
        return scoobydoo::officialFiles(gameId);
    }
    std::vector<std::string> secretFiles(const std::string &gameId) const override {
        return scoobydoo::secretFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        return scoobydoo::contentLayout(target.path);
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<ScoobydooEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::scoobydoo

namespace reluva {

const MetaEngine &scoobydooMetaEngine() {
    static const scoobydoo::ScoobydooMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
