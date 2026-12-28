// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Island: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine, which plays the game's own
// program in the x86 interpreter (docs/engines/legoisland/systems/running.md).

#include "audio/mixer.h"
#include "common/content_patch.h"
#include "common/content_script.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/legoisland/content.h"
#include "engines/legoisland/detection.h"
#include "engines/legoisland/host/player.h"
#include "engines/legoisland/play_settings.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace reluva::legoisland {

namespace {

/**
 * The game running: its program played (Player), its frames shown, the
 * player's input passed on, until it ends or the player leaves.
 */
class LegoislandEngine : public Engine {
public:
    LegoislandEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (!fs::findFile(_target.path, "ISLE.EXE") || !fs::findFile(_target.path, "LEGO1.DLL"))
            return Error::fail("LEGO Island's program, ISLE.EXE and LEGO1.DLL, isn't in " + _target.path.string());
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
        return play();
    }

private:
    Error play() {
        // A mod profile's folders, over the game folder.
        ContentFolderStart content;
        std::vector<std::string> unmet;
        std::vector<std::string> printed;
        if (Error e = startContent(_target, content, &unmet, &printed))
            return e;
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        for (const std::string &line : printed)
            log::warning("Mod script, %s", line.c_str());
        Player player(_target.path, _target.savePath, _audioOut ? _mixer.get() : nullptr);
        player.setContent(std::move(content.layers), std::move(content.patches));
        const PlaySettings settings = playSettings(_target.settings);
        player.setFrameRate(settings.frameRate);
        player.setTurningByTime(settings.turningByTime);
        player.setJoystick(settings.joystick);
        player.setGpu(settings.gpu);
        for (const auto &[name, value] : settings.registry)
            player.setSetting(name, value);
        player.start();
        // Losing focus stops the program and its clock, which run on a
        // thread of their own, not only the frames shown.
        struct PauseScope {
            System &sys;
            Player &player;
            ~PauseScope() {
                sys.setPauseHandshake({});
                player.pause(false);
            }
        } pauseScope{_sys, player};
        _sys.setPauseHandshake([&player](bool suspend) { return player.pause(suspend); });
        int width = 640;
        int height = 480;
        auto screen = [&] {
            log::warnIfFailed(_sys.initGraphics(width, height, PixelFormat::kRGBA32), "no picture");
            _screen.create(width, height, PixelFormat::kRGBA32);
        };
        screen();
        _sys.setWindowTitle("Reluva - " + _target.description);
        _sys.updateScreen(_screen); // black while it loads
        std::vector<uint32_t> pixels;
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                    continue;
                }
                player.input(ev);
            }
            int w = 0;
            int h = 0;
            if (player.frame(pixels, w, h)) {
                if (w != width || h != height) {
                    width = w;
                    height = h;
                    screen();
                }
                // 0xAARRGGBB to R, G, B, A in memory.
                for (int y = 0; y < height; ++y) {
                    uint8_t *row = _screen.row(y);
                    for (int x = 0; x < width; ++x, row += 4) {
                        const uint32_t v = pixels[size_t(y) * size_t(width) + size_t(x)];
                        row[0] = uint8_t(v >> 16);
                        row[1] = uint8_t(v >> 8);
                        row[2] = uint8_t(v);
                        row[3] = 255;
                    }
                }
                _sys.updateScreen(_screen);
            }
            if (const std::string out = player.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            bool ended = false;
            std::string error;
            if (player.finished(ended, error))
                return error.empty() ? Error::success()
                                     : Error::fail("The game went where Reluva can't follow it yet, and stopped "
                                                   "(what it hadn't saved is lost): " +
                                                   error);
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
    Surface _screen;
    std::unique_ptr<audio::Mixer> _mixer;
    bool _audioOut = false;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a LegoislandEngine to run one.
 */
class LegoislandMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "legoisland"; }
    const char *name() const override { return "LEGO Island"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == "legoisland" ? std::vector<std::string>{"ISLE.EXE"} : std::vector<std::string>{};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    // Mods are folders read over the game's; it has none of its own to
    // switch between.
    ContentSupport contentSupport() const override { return {true, false}; }
    // A mod may patch the programs (P6.7) and have a script (P6.8), once
    // the player has agreed.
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
        return legoisland::officialFiles(gameId);
    }
    std::vector<std::string> secretFiles(const std::string &gameId) const override {
        return legoisland::secretFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        return legoisland::contentLayout(target.path);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, gameFileChecks(dir));
    }

    // The game streams its worlds from the CD's SI archives (systems/game-files.md),
    // and an install has only NOCD.SI of them.
    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        if (gameId != kGameId || hasCdScripts(dir))
            return {};
        return "LEGO Island plays its worlds from its CD's LEGO\\SCRIPTS folder as it runs, and that folder "
               "isn't here.";
    }

    // The language comes from detection; only 1.0 is known by its files.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        return {"LEGO Island", "", knownRelease(dir) ? "1.0" : "", ""};
    }

    // Continue Game, manual pause and the frame cap aren't offered: the game's
    // own program runs in the x86 interpreter, and keeps its own saves and
    // frame rate.
    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        // It reads the arrows and the mouse as they are; its setup only turns
        // the joystick on or off (an engine option here).
        caps.nativeControls = NativeControls::kLauncherOnly;
        // Player::input takes SDL's joystick events as they come.
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.resumeRestriction = "The game keeps its own saved games (History.gsi, Players.gsi) and loads them itself.";
        caps.pauseRestriction = "Pausing with Pause/Break hasn't been checked with the game yet; losing "
                                "focus pauses it.";
        caps.fpsRestriction = "Use the engine's own Frame rate setting: with turning by frame, the frame rate sets "
                              "how fast the player turns.";
        return caps;
    }

    // The CD's readme, which the installer and an import copy beside the
    // program (systems/game-files.md); nothing in the game opens it.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"README.HLP", "Read Me (Windows Help)", ""}};
    }

    // The game turns the player a set amount each frame it shows, however
    // long the frame took (systems/running.md): Reluva turns it by time
    // instead, unless the original's way is chosen, when the frame rate is
    // how fast it turns. The first choice of each is the default.
    std::vector<GameOption> engineOptions() const override {
        GameOption turning;
        turning.key = "turning";
        turning.label = "Turning";
        turning.tooltip = "The original turns the player a set amount each frame, too fast on today's machines. By "
                          "time, it turns as fast as at 20 frames a second, however many there are.";
        turning.choices = {{"time", "By Time"}, {"frame", "By Frame, as the Original (20 Frames a Second to Match)"}};
        GameOption o;
        o.key = "framerate";
        o.label = "Frame Rate";
        o.tooltip = "At most this many frames a second.";
        o.choices = {{std::to_string(kDefaultFrameRate), "60 a Second"},
                     {"20", "20 a Second"},
                     {"30", "30 a Second"},
                     {"15", "15 a Second"},
                     {"0", "As Many as It Draws"}};
        // The setup's (CONFIG.EXE's) choices that matter here; its video
        // memory and palette ones are the stand-ins' to decide.
        auto choice = [](const char *key, const char *label, const char *tooltip,
                         std::vector<std::pair<std::string, std::string>> choices) {
            GameOption c;
            c.key = key;
            c.label = label;
            c.tooltip = tooltip;
            c.choices = std::move(choices);
            return c;
        };
        auto flag = [](const char *key, const char *label, const char *tooltip, bool on) {
            GameOption c;
            c.key = key;
            c.label = label;
            c.tooltip = tooltip;
            c.defaultOn = on;
            return c;
        };
        return {turning,
                o,
                choice("drawing", "3D Drawn By",
                       "Who draws the game's 3D: the GPU, or the processor, by the same rules (the same "
                       "pictures but for a little rounding). Without a GPU, the processor draws it.",
                       {{"gpu", "The GPU"}, {"processor", "The Processor"}}),
                choice("device", "3D Device",
                       "The setup's 3D device. Hardware smooths the game's textures; software, the setup's "
                       "RGB Emulation, draws them unsmoothed.",
                       {{"hardware", "Hardware"}, {"software", "Software (RGB Emulation)"}}),
                choice("islandquality", "Island Model Quality",
                       "The setup's Island Model Quality: High draws the island's detailed model, its roads "
                       "marked; Fast, the plain one. Lowest is what the setup chose on machines with under 12 MB.",
                       {{"2", "High"}, {"1", "Fast"}, {"0", "Lowest"}}),
                choice("islandtexture", "Island Texture Quality", "The setup's Island Texture Quality.",
                       {{"1", "High"}, {"0", "Fast"}}),
                flag("music", "Music", "The game's music.", true),
                flag("sound3d", "3D Sound", "Sounds placed around the player, as the setup's 3D Sound.", true),
                flag("drawcursor", "The Game's Own Cursor",
                     "The game draws its own pointer, as the setup's Draw Cursor.", false),
                flag("usejoystick", "Use a Joystick",
                     "The first joystick or game controller connected steers, as the setup's Use Joystick.", false)};
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        const std::vector<GamePart> parts = findGameParts(source);
        if (parts.empty())
            return {};
        ImportPlan plan;
        plan.game = DetectedGame{id(), kGameId, "LEGO Island", "en", "windows"};
        for (const GamePart &part : parts) {
            addPartToImport(plan, part);
            // Which release, from the game's own files where they are.
            if (part.kind == GamePart::kInstall)
                if (const std::vector<DetectedGame> found = detectGame(id(), part.dir); !found.empty())
                    plan.game = found[0];
        }
        noteImport(plan);
        plan.addPatchLabel.clear(); // the game had no patches
        plan.addFolderLabel = "Add CD or Installed Game...";
        plan.addFolderTooltip = "Copy the game's CD too (or a copy of it), or the game as its installer left it";
        return {plan};
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        const std::vector<GamePart> parts = findGameParts(file);
        if (parts.empty()) {
            message = "not LEGO Island's CD, nor the game as its installer left it";
            return false;
        }
        const size_t before = plan.files.size();
        for (const GamePart &part : parts)
            addPartToImport(plan, part);
        if (plan.files.size() == before) {
            message = "its files are being copied already";
            return false;
        }
        noteImport(plan);
        return true;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<LegoislandEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::legoisland

namespace reluva {

const MetaEngine &legoislandMetaEngine() {
    static const legoisland::LegoislandMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
