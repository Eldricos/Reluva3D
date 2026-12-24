// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// StarCraft: the engine's MetaEngine (its name, the releases it recognises,
// importing them, making an Engine to run one) and its Engine, which runs the
// game's own program (host/player.h).

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/net.h"
#include "common/settings.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/starcraft/folders.h"
#include "engines/starcraft/formats/game_files.h"
#include "engines/starcraft/host/controls.h"
#include "engines/starcraft/host/player.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace reluva::starcraft {

namespace {

const char *const kGameId = "starcraft";
const char *const kNetwork = "network";
const char *const kOtherComputers = "networkaddress";
const char *const kProgram = "StarCraft.exe";
const char *const kLibrary = "storm.dll";
const char *const kData = "StarDat.mpq";
const char *const kPatch = "patch_rt.mpq";
const char *const kExpansionData = "BrooDat.mpq";

// The releases it recognises. StarDat.mpq is only looked for: the installer puts data made from the player's CD key in
// it, so its hash says nothing of the release.
const std::vector<GameVariant> kVariants = {
    {kGameId,
     "StarCraft (English, 1.05)",
     "en",
     "windows",
     {{kProgram, "fc0bfe9279440caae071142a986ec5c1", 1042432},
      {kLibrary, "edd3a87ec229bd60350170fc1a7730a0", 221184},
      {kPatch, "afaa7fc5e3725cab5861766d6f8a6727", 566212},
      {kData, "", -1}}},
    // As the CD installs it.
    {kGameId,
     "StarCraft (English, 1.00)",
     "en",
     "windows",
     {{kProgram, "e2622a21e9ee7bc42c85a79e7f3194f3", 979456},
      {kLibrary, "cf94e96d64d12f30d6a52e27e926347d", 205824},
      {kData, "", -1}}},
};
const std::vector<GameVariant> kFallback = {
    {kGameId, "StarCraft (unknown release)", "", "windows", {{kProgram, "", -1}, {kLibrary, "", -1}, {kData, "", -1}}},
};
// With Brood War. Its installer gives StarCraft.exe an icon of its own, through Windows, so the program's hash is left
// out: the library is told by its own.
const std::vector<GameVariant> kExpansionVariants = {
    {kGameId,
     "StarCraft: Brood War (English, 1.05)",
     "en",
     "windows",
     {{kProgram, "", 1042432},
      {kLibrary, "edd3a87ec229bd60350170fc1a7730a0", 221184},
      {kPatch, "", -1},
      {kExpansionData, "", -1},
      {kData, "", -1}}},
    // As the CD installs it.
    {kGameId,
     "StarCraft: Brood War (English, 1.04)",
     "en",
     "windows",
     {{kProgram, "", 1041408},
      {kLibrary, "2be67c64bb4d7ebbd79257b143900b78", 221184},
      {kExpansionData, "", -1},
      {kData, "", -1}}},
};
const std::vector<GameVariant> kExpansionFallback = {
    {kGameId,
     "StarCraft: Brood War (unknown release)",
     "",
     "windows",
     {{kProgram, "", -1}, {kLibrary, "", -1}, {kExpansionData, "", -1}, {kData, "", -1}}},
};

/** The game running: its program's pictures shown and the player's input passed on, until it ends or they leave. */
class StarcraftEngine : public Engine {
public:
    StarcraftEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        const std::vector<std::filesystem::path> cds = findCds(_target.path, _target.settings);
        if (cds.empty())
            return Error::fail(missingCd(_target.path, _target.settings));
        // Without an audio device the game still has its sound card, unheard.
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, audioOut};
        if (Error err = _sys.initGraphics(640, 480, PixelFormat::kRGBA32))
            return err;
        _screen.create(640, 480, PixelFormat::kRGBA32);
        _sys.updateScreen(_screen); // black while it loads
        _sys.setWindowTitle("Reluva - " + _target.description);
        Player player(_target.path, cds, _target.savePath, audioOut ? &mixer : nullptr, network());
        Controls controls(_target.settings, [&player](const Event &ev) { player.input(ev); });
        player.start();
        _sys.setPauseHandshake([&player, &controls](bool suspend) {
            if (suspend) {
                if (player.onNetwork()) // the others would wait for it
                    return false;
                controls.release();
                return player.suspend(std::chrono::milliseconds(500));
            }
            player.resume();
            return true;
        });
        struct HandshakeClear {
            System &sys;
            ~HandshakeClear() {
                sys.setPauseHandshake({});
                sys.setFocusPauseAllowed(true);
            }
        } handshakeClear{_sys};
        return play(player, controls);
    }

private:
    std::string setting(const char *key) const {
        const auto found = _target.settings.find(key);
        return found == _target.settings.end() ? std::string() : found->second;
    }

    /** The machine's network, or none if it's off: every network it's on, and the computers named, asked for games. */
    Network network() {
        Network options;
        if (setting(kNetwork) == "off")
            return options;
        options.sockets = _sys.sockets();
        options.broadcastTo = _sys.broadcastAddresses();
        std::string names = setting(kOtherComputers);
        std::replace(names.begin(), names.end(), ',', ' ');
        std::istringstream words(names);
        std::vector<uint32_t> named;
        for (std::string name; words >> name;)
            if (uint32_t ip = 0; _sys.resolveHost(name, ip))
                named.push_back(ip);
        if (!named.empty() && options.broadcastTo.empty())
            options.broadcastTo.push_back(net::Address::broadcast(0).ip);
        options.broadcastTo.insert(options.broadcastTo.end(), named.begin(), named.end());
        return options;
    }

    Error play(Player &player, Controls &controls) {
        std::vector<uint32_t> pixels;
        bool pointer = true;
        while (true) {
            if (const bool shown = player.pointerShown(); shown != pointer) {
                pointer = shown;
                _sys.setMouseCursorVisible(shown);
            }
            _sys.setFocusPauseAllowed(!player.onNetwork());
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool toLauncher = ev.type == EventType::kReturnToLauncher;
                if (!toLauncher && ev.type != EventType::kQuit)
                    controls.event(ev);
                else if (confirmQuit(toLauncher))
                    return Error::success();
            }
            std::array<std::optional<GamepadState>, 2> pads;
            for (int i = 0; i < 2; ++i)
                if (GamepadState pad; _sys.readGamepad(i, pad))
                    pads[size_t(i)] = pad;
            controls.update(_sys.getMillis(), pads, player.takesCommands(), _screen.w, _screen.h);
            int width = 0;
            int height = 0;
            if (player.frame(pixels, width, height))
                if (Error err = show(pixels, width, height))
                    return err;
            std::string error;
            if (player.finished(error))
                return error.empty() ? Error::success() : Error::fail("StarCraft stopped: " + error);
            player.waitForFrame(std::chrono::milliseconds(5));
        }
    }

    Error show(const std::vector<uint32_t> &pixels, int width, int height) {
        if (width != _screen.w || height != _screen.h) {
            if (Error err = _sys.initGraphics(width, height, PixelFormat::kRGBA32))
                return err;
            _screen.create(width, height, PixelFormat::kRGBA32);
        }
        for (int y = 0; y < height; ++y) {
            const uint32_t *from = &pixels[size_t(y) * size_t(width)];
            uint8_t *to = _screen.row(y);
            for (int x = 0; x < width; ++x, to += 4) {
                to[0] = uint8_t(from[x] >> 16);
                to[1] = uint8_t(from[x] >> 8);
                to[2] = uint8_t(from[x]);
                to[3] = 255;
            }
        }
        _sys.updateScreen(_screen);
        return Error::success();
    }

    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(std::string("StarCraft is still running. Anything since the game was last saved will "
                                            "be lost.\n\n") +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a StarcraftEngine to run one.
 */
class StarcraftMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "starcraft"; }
    const char *name() const override { return "StarCraft"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kGameId)
            return title;
        title.name = "StarCraft";
        if (hasExpansion(dir))
            title.expansion = "Brood War";
        const std::vector<DetectedGame> found = known(dir);
        if (!found.empty()) {
            // "... (English, 1.05)"
            const std::string &release = found.front().description;
            const size_t version = release.rfind(' ') + 1;
            title.version = release.substr(version, release.size() - version - 1);
            title.language = "English";
        }
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"Readme.hlp", "Readme", ""},
                {"patch.txt", "Patch Notes", ""},
                {"License.txt", "License", ""},
                {"BroodUnits.doc", "Brood War's Units", ""},
                {"StarEdit.hlp", "Campaign Editor Help", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        const std::vector<DetectedGame> found = known(dir);
        return found.empty() ? detectFromTable(id(), hasExpansion(dir) ? kExpansionFallback : kFallback, dir) : found;
    }

    GameAddons addons(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameAddons addons;
        // Brood War's own installer has to add it: it needs what that makes from the CD key.
        if (gameId == kGameId && hasExpansion(dir))
            addons.expansion = AddonStatus::kInstalled;
        return addons;
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> &settings) const override {
        return gameId == kGameId ? missingCd(dir, settings) : std::string();
    }

    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? missingCampaigns(dir) : std::string();
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return starcraft::planImport(source, {id(), kGameId, "StarCraft", "en", "windows"},
                                     [this](const std::filesystem::path &dir) { return detect(dir); });
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return starcraft::addToImport(
            plan, source, [this](const std::filesystem::path &dir) { return detect(dir); }, message);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        std::vector<FileCheck> checks = hasExpansion(dir)
                                            ? releaseChecks(kExpansionVariants, kExpansionFallback, gameId, dir)
                                            : releaseChecks(kVariants, kFallback, gameId, dir);
        for (FileCheck &check : checks)
            if (check.name == kData || check.name == kPatch || check.name == kExpansionData)
                check.test = [release = check.test](const std::filesystem::path &file) {
                    const std::string fault = release ? release(file) : std::string();
                    return fault.empty() ? archiveFault(file) : fault;
                };
        for (FileCheck &check : filesIn(dir, "maps", {".scm", ".scx"}, mapFault, true))
            checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    std::vector<GameOption> options(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != kGameId)
            return {};
        GameOption network;
        network.key = kNetwork;
        network.label = "Network Play";
        network.tooltip = "Games with players on the same network, through the game's Multiplayer, Local Area Network "
                          "(IPX). Each player needs their own copy.";
        network.choices = {{"on", "On"}, {"off", "Off"}};
        GameOption others;
        others.key = kOtherComputers;
        others.label = "Other Players' Computers";
        others.tooltip = "Only for players whose games aren't found by themselves: their computers' names or "
                         "addresses, with commas between.";
        others.text = true;
        return {network, others};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.manualPause = true;
        caps.pauseRestriction = "Not in a game on the network, nor while looking for one.";
        caps.actionBindings = true;
        // Controls takes SDL's joystick events as they come, and polls the pads.
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = "Saved games are each player's own, picked in the game after their name.";
        caps.fpsRestriction = "The game draws as often as it can, and keeps its own time.";
        return caps;
    }

    std::vector<input::Action> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? controlActions() : std::vector<input::Action>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StarcraftEngine>(system, target);
    }

private:
    /** The releases in the table that `dir` is. */
    std::vector<DetectedGame> known(const std::filesystem::path &dir) const {
        return detectFromTable(id(), hasExpansion(dir) ? kExpansionVariants : kVariants, dir);
    }
};

} // namespace

} // namespace reluva::starcraft

namespace reluva {

const MetaEngine &starcraftMetaEngine() {
    static const starcraft::StarcraftMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
