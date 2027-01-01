// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games: the engine's MetaEngine (its name, the releases it
// recognises, importing them, making an Engine to run one) and its Engine,
// which runs the game's own program (host/player.h).

#include "audio/mixer.h"
#include "common/net.h"
#include "common/settings.h"
#include "common/system.h"
#include "emulation/x86/dplay.h"
#include "engines/engine.h"
#include "engines/hasbroclassic/detection.h"
#include "engines/hasbroclassic/game/saved_games.h"
#include "engines/hasbroclassic/host/player.h"

#include <chrono>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::hasbroclassic {

namespace {

// The setting for the movies it opens with: "0" leaves them out.
const char *const kOpeningMovies = "opening_movie";

constexpr uint32_t kThisMachine = 0x7f000001; // 127.0.0.1

/**
 * The game running: its program played (Player), its picture shown and the
 * player's input passed on, until it exits or the player leaves.
 */
class HasbroClassicEngine : public Engine {
public:
    HasbroClassicEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        // Without an audio device nothing is heard; the game still plays.
        _mixer = std::make_unique<audio::Mixer>(_sys.audioRate());
        _mixer->setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, *_mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, audioOut};
        if (Error err = _sys.initGraphics(Player::kWidth, Player::kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle("Reluva - " + _target.description);
        return play(audioOut ? _mixer.get() : nullptr);
    }

private:
    Error play(audio::Mixer *mixer) {
        Player player(_target.path, _target.savePath, mixer);
        if (const auto movies = _target.settings.find(kOpeningMovies);
            movies != _target.settings.end() && movies->second == "0")
            player.setSkipOpeningMovies();
        if (!_target.resumeSave.empty()) {
            SavedGame save;
            int number = -1;
            if (Error e = openSavedGame(_target.path, _target.savePath, _target.resumeSave, save, number))
                return e;
            player.setSavedGame(std::move(save), number);
        }
        player.setNetwork(network(), _sys.sockets());
        player.start();
        // The launcher's pause holds the program too, or its threads and
        // its clock would go on. Cleared before the player goes.
        _sys.setPauseHandshake([&player](bool suspend) {
            if (suspend)
                return player.suspend(std::chrono::milliseconds(500));
            player.resume();
            return true;
        });
        struct HandshakeClear {
            System &sys;
            ~HandshakeClear() {
                sys.setPauseHandshake({});
                sys.setFocusPauseAllowed(true); // off when it's left during a session
            }
        } handshakeClear{_sys};
        Surface screen;
        screen.create(Player::kWidth, Player::kHeight, PixelFormat::kRGBA32);
        _sys.updateScreen(screen); // black while it loads
        std::vector<uint32_t> pixels;
        bool pointerShown = true;
        bool inSession = false;
        while (true) {
            if (const bool shown = player.pointerShown(); shown != pointerShown) {
                pointerShown = shown;
                _sys.setMouseCursorVisible(shown);
            }
            // The others at a table on the network don't wait for a game paused.
            if (const bool now = player.inSession(); now != inSession) {
                inSession = now;
                _sys.setFocusPauseAllowed(!now);
            }
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                    continue;
                }
                player.input(ev);
            }
            if (player.frame(pixels)) {
                show(pixels, screen);
                _sys.updateScreen(screen);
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

    // Games are looked for on the local networks and on this machine, or at
    // the address the player types, on the game's own TCP/IP page. No socket
    // is opened before the player goes there.
    x86::DirectPlay::Network network() {
        x86::DirectPlay::Network n;
        n.open = [this](uint16_t port) {
            std::unique_ptr<net::UdpSocket> socket;
            return _sys.openUdp(port, socket) ? nullptr : std::move(socket);
        };
        n.resolve = [this](const std::string &host, uint32_t &ip) { return _sys.resolveHost(host, ip); };
        n.search.push_back(net::Address::broadcast(x86::kDirectPlayPort));
        for (const uint32_t ip : _sys.broadcastAddresses())
            n.search.push_back({ip, x86::kDirectPlayPort});
        n.search.push_back({kThisMachine, x86::kDirectPlayPort});
        return n;
    }

    static void show(const std::vector<uint32_t> &pixels, Surface &screen) {
        size_t i = 0;
        for (int y = 0; y < Player::kHeight; ++y) {
            uint8_t *row = screen.row(y);
            for (int x = 0; x < Player::kWidth; ++x, row += 4, ++i) {
                row[0] = uint8_t(pixels[i] >> 16);
                row[1] = uint8_t(pixels[i] >> 8);
                row[2] = uint8_t(pixels[i]);
                row[3] = 255;
            }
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
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a HasbroClassicEngine to run one.
 */
class HasbroClassicMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "hasbroclassic"; }
    const char *name() const override { return "Hasbro Classic Games"; }

    // The board games' collection is to join the cards'.
    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kClassicCardId ? std::vector<std::string>{"ClassicCard.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kClassicCardId)
            return title;
        title.name = "Parker Brothers Classic Card Games";
        if (const auto found = detectGame(id(), dir); !found.empty() && found[0].language == "en")
            title.language = "English";
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kClassicCardId)
            return {};
        return {{"ReadmeCard.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kClassicCardId ? hasbroclassic::missingContent(dir) : std::string();
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kClassicCardId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, gameFileChecks(dir));
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return hasbroclassic::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return hasbroclassic::addToImport(plan, source, message);
    }

    std::vector<GameOption> options(const std::string &gameId, const std::filesystem::path &) const override {
        if (gameId != kClassicCardId)
            return {};
        GameOption movies;
        movies.key = kOpeningMovies;
        movies.label = "Play Opening Movies";
        movies.tooltip =
            "The logos and the introduction, and the movie shown to a new player. The tutorials play either way.";
        return {movies};
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        if (target.gameId != kClassicCardId)
            return {};
        return hasbroclassic::savedGames(target.path, target.savePath);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kClassicCardId)
            return caps;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resume = true;
        caps.manualPause = true;
        caps.pauseRestriction = "Not while playing over the network: the others wouldn't wait.";
        caps.fpsRestriction = "The game's animations move on by how often its program draws, so a frame limit would "
                              "slow them down.";
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<HasbroClassicEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::hasbroclassic

namespace reluva {

const MetaEngine &hasbroclassicMetaEngine() {
    static const hasbroclassic::HasbroClassicMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
