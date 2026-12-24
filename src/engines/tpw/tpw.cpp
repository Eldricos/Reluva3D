// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Theme Park World: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine. So far it recognises
// SimCoaster, plays its opening and its front end, to a world chosen,
// then shows its loading screen.

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/tpw/game_files.h"
#include "engines/tpw/games.h"
#include "engines/tpw/park/park.h"
#include "engines/tpw/options.h"
#include "engines/tpw/players.h"
#include "engines/tpw/saves.h"
#include "engines/tpw/ui/briefing.h"
#include "engines/tpw/ui/fly_in.h"
#include "engines/tpw/ui/globe.h"
#include "engines/tpw/ui/loading_screen.h"
#include "engines/tpw/ui/park_controls.h"
#include "engines/tpw/ui/park_screen.h"
#include "engines/tpw/ui/main_menu.h"
#include "engines/tpw/ui/opening.h"
#include "image/image.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include <utility>

namespace reluva::tpw {

namespace {

/**
 * The game running: its opening, its front end to a world chosen, then
 * that world's park, and others' as the player moves between them.
 */
class TpwEngine : public Engine {
public:
    TpwEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        // Continue Game: straight to the save's park, as Load A Game would
        // open it, its player as theirs.
        PlayerFile player;
        std::filesystem::path save;
        if (!_target.resumeSave.empty())
            if (Error err = findResume(save, player))
                return err;
        SearchSet files;
        std::vector<std::string> warnings;
        if (Error err = mountGame(files, _target.path, warnings))
            return err;
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle(("Reluva - " + _target.description).c_str());

        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioOff { // stops the output before the mixer goes
            System &sys;
            bool on;
            ~AudioOff() {
                if (on)
                    sys.stopAudio();
            }
        } audioOff{_sys, audioOut};
        if (save.empty() && !playOpening(_sys, audioOut ? &mixer : nullptr, _target.path, files))
            return Error::success();
        // After the movie, which plays as music, at its own full level: the
        // player's options, else the game's own levels (sound.sam's).
        _options = readOptions(_target.savePath, defaultOptions(files));
        applyOptions(_options, &mixer);
        int world = -1;
        if (save.empty()) {
            world = runFrontEnd(_sys, files, _target.savePath, audioOut ? &mixer : nullptr, &player, &save);
            if (world < 0)
                return Error::success();
        }

        // Each world's park in turn, as the Overview Map moves between them.
        _mixer = audioOut ? &mixer : nullptr;
        Next next{save.empty() ? world : -1, save};
        while (next.world >= 0 || !next.save.empty() || next.newPlayer) {
            // Select A New Player: the Personnel File again, then the
            // world or save the player chooses.
            if (next.newPlayer) {
                save.clear();
                const int chosen = runFrontEnd(_sys, files, _target.savePath, _mixer, &player, &save, true);
                if (chosen < 0)
                    break;
                next = Next{save.empty() ? chosen : -1, save};
                continue;
            }
            if (Error err = playWorld(files, next, player))
                return err;
        }
        _mixer = nullptr;
        return Error::success();
    }

private:
    /** The park to play next: a world's (by Globe::worlds()' order), or a saved game. */
    struct Next {
        int world = -1;
        std::filesystem::path save;
        bool newPlayer = false; // the Personnel File first, to choose a player
    };

    /**
     * The loading screen while a world's park loads, then the park: as the
     * player left it, if they've played this world before; else set up as
     * their missions done leave it, with their objective if it's in this
     * world; or as a saved game left it. What it did is kept in the
     * player's file, and the park kept for when they come back.
          * @param next In, the park; out, the one the Overview Map or Load Game
     *     chose next, or the Personnel File for Select A New Player;
     *     none when the player quits or closes the window.
     */
    Error playWorld(const SearchSet &files, Next &next, PlayerFile &player) {
        const Next now = std::exchange(next, Next{});
        SavedGame saved;
        if (!now.save.empty())
            if (Error err = readSave(now.save, saved))
                return err;
        Surface screen;
        screen.create(kWidth, kHeight, PixelFormat::kRGBA32);
        image::Image loading;
        if (!composeLoadingScreen(files, languageOf(files), loading))
            for (int y = 0; y < std::min(loading.h, kHeight); ++y)
                std::memcpy(screen.row(y), loading.pixel(0, y), size_t(std::min(loading.w, kWidth)) * 4);
        _sys.updateScreen(screen);
        Park park;
        ParkScreen parkScreen;
        const bool loaded = !now.save.empty();
        const std::string folder =
            loaded ? saved.world + "/" : std::string(Globe::worlds()[size_t(std::max(0, now.world))].folder);
        const std::string world = folder.substr(0, folder.size() - 1);
        // The park kept from the player's last time here, its money, clock
        // and inbox as they left it (ch013 55:00).
        const bool resumed = !loaded && findKept(player, world, saved);
        if (Error err = park.load(files, world, loaded ? saved.mission : std::max(0, player.objective)))
            return err;
        // A saved park's state goes in before the screen sees it, so its
        // objects stand built.
        if (loaded || resumed)
            if (Error err = park.restoreState(saved.park))
                return err;
        if (resumed)
            park.setProgress(std::max(0, player.objective));
        if (Error err = parkScreen.load(files, park))
            return err;
        if (loaded || resumed)
            if (Error err = parkScreen.restoreState(saved.screen))
                return err;
        if (!_target.savePath.empty())
            parkScreen.setSaves(savesFolder(_target.savePath), player.name);
        // The player's shares are the company's they hold, as their file keeps them.
        parkScreen.setPlayer(player.name, loaded ? park.rank() : player.rank);
        parkScreen.advisor().setMixer(_mixer);
        parkScreen.setOptions(_options, _target.savePath, _mixer);
        for (const PlayerFile::World &w : player.worlds)
            for (int theme = 0; theme < 3; ++theme)
                if (Park::themeName(theme) == w.theme)
                    parkScreen.setWorld(theme, w.open, w.challenges);
        // A saved game keeps the player's standing as it was; a new park, or
        // one kept, takes it from their file, as the recording's golden
        // tickets spent elsewhere are gone on coming back.
        if (!loaded) {
            if (player.sharesIssued > 0)
                park.setShares({player.sharesIssued, player.sharesOwned, player.sharePrice});
            park.setPlayer(player.goldenTickets, player.rank);
            park.setChallengeRecord(player.challengesWon, player.challengesFailed);
            park.setRidesActivated(player.ridesActivated);
        }
        // The fly-in along the road to the gates, then the mission's
        // briefing over the park as it opens; a saved game opens straight
        // on its park (guessed), a kept one too (ch013 55:00).
        Briefing briefing;
        const bool briefed = !briefing.load(files);
        // Opened so, without its briefing, it shows a tip of the day first:
        // the recording's kept park (ch013 55:00); a saved game's (guessed).
        if (loaded || resumed)
            parkScreen.tipOnOpening();
        if (!loaded && !resumed) {
            FlyIn flyIn;
            if (!flyIn.load(files, folder.substr(0, folder.size() - 1)) && !playFlyIn(_sys, flyIn, parkScreen, park))
                return Error::success();
            soft3d::Rasterizer rasterizer;
            const ParkScreen::Camera start = parkScreen.startCamera(park);
            if (briefed &&
                !showBriefing(
                    _sys, briefing, park, player.name, [&](Surface &s) { parkScreen.draw(s, rasterizer, park, start); },
                    false, &parkScreen.advisor()))
                return Error::success();
        }
        const bool left = playPark(
            _sys, parkScreen, park,
            [&](const std::function<void(Surface &)> &drawPark, bool challenges) {
                return showBriefing(_sys, briefing, park, player.name, drawPark, challenges, &parkScreen.advisor());
            },
            _target.settings);
        keepPark(player, park, parkScreen);
        if (left && parkScreen.newPlayerRequested())
            next.newPlayer = true;
        else if (left && !parkScreen.loadRequest().empty())
            next.save = parkScreen.loadRequest();
        else if (left && parkScreen.travel() >= 0)
            for (size_t i = 0; i < Globe::worlds().size(); ++i)
                if (Globe::worlds()[i].theme == Park::themeName(parkScreen.travel()))
                    next.world = int(i);
        _options = parkScreen.options();
        // What the park did stays with the player, in their file too.
        keep(player, park);
        if (_target.savePath.empty() || !player.exists())
            return Error::success();
        PlayerSlots players = readPlayers(_target.savePath, {});
        for (PlayerFile &p : players)
            if (p.exists() && p.name == player.name)
                keep(p, park);
        return writePlayers(_target.savePath, players);
    }

    /**
     * The save `_target.resumeSave` names, a file in the saves folder,
     * and its player, from the Personnel File's.
     */
    Error findResume(std::filesystem::path &file, PlayerFile &player) const {
        const std::string &id = _target.resumeSave;
        const std::filesystem::path name(id);
        if (_target.savePath.empty() || name.filename() != name || id == "." || id == "..")
            return Error::fail("tpw: no saved game " + id);
        file = savesFolder(_target.savePath) / name;
        SavedGame saved;
        if (Error err = readSave(file, saved, true))
            return Error::fail("tpw: saved game " + id + " can't be loaded: " + err.message);
        for (const PlayerFile &p : readPlayers(_target.savePath, {}))
            if (p.exists() && p.name == saved.player) {
                player = p;
                return Error::success();
            }
        return Error::fail("tpw: saved game " + id + " is " + saved.player + "'s, who isn't in the Personnel File");
    }

    /** The player's park kept in a world (its folder in Data), if there's one, into `out`. */
    bool findKept(const PlayerFile &player, const std::string &world, SavedGame &out) const {
        if (const auto kept = _kept.find({player.name, world}); kept != _kept.end()) {
            out = kept->second;
            return true;
        }
        if (_target.savePath.empty() || !player.exists())
            return false;
        const std::filesystem::path file = findPark(parksFolder(_target.savePath), player.name, world);
        return !file.empty() && !readSave(file, out);
    }

    /**
     * Keeps the park left, for the player's next time in its world, in
     * their save folder if they have a file; a park lost to bankruptcy or
     * the sack isn't kept, so the next is new (guessed).
     */
    void keepPark(const PlayerFile &player, const Park &park, const ParkScreen &screen) {
        const std::filesystem::path folder =
            _target.savePath.empty() || !player.exists() ? std::filesystem::path{} : parksFolder(_target.savePath);
        if (park.bankrupt() || park.fired()) {
            _kept.erase({player.name, park.folder()});
            if (!folder.empty())
                forgetParks(folder, player.name, park.folder());
            return;
        }
        SavedGame kept;
        kept.player = player.name;
        kept.world = park.folder();
        kept.mission = park.progress();
        kept.day = park.day();
        kept.park = park.saveState();
        kept.screen = screen.saveState();
        if (!folder.empty())
            (void)tpw::keepPark(folder, kept);
        _kept[{player.name, park.folder()}] = std::move(kept);
    }

    // The share price, golden tickets, rank and challenges as the park
    // leaves them; the special rides activated, the objective and the
    // worlds opened.
    static void keep(PlayerFile &p, const Park &park) {
        p.sharesIssued = park.shares().issued;
        p.sharesOwned = park.shares().owned;
        p.sharePrice = park.shares().price;
        p.goldenTickets = park.goldenTickets();
        p.rank = park.rank();
        p.challengesWon = park.challengesWon();
        p.challengesFailed = park.challengesFailed();
        // The special rides activated in this world, with the others' kept.
        for (int id : park.ridesActivated())
            if (std::find(p.ridesActivated.begin(), p.ridesActivated.end(), id) == p.ridesActivated.end())
                p.ridesActivated.push_back(id);
        // Their objective now, where it's played, and the worlds opened.
        if (park.progress() < int(park.missions().size())) {
            p.objective = park.progress();
            p.objectiveTheme = Park::themeName(park.missions()[size_t(park.progress())].theme);
        }
        for (const int theme : park.themesOpened())
            for (PlayerFile::World &w : p.worlds)
                if (w.theme == Park::themeName(theme))
                    w.open = true;
        // Each world's challenges won, as the Personnel File counts them.
        for (int theme = 0; theme < 3; ++theme)
            for (PlayerFile::World &w : p.worlds)
                if (w.theme == Park::themeName(theme))
                    w.won = park.challengesWonIn(theme);
    }

    static constexpr int kWidth = kOpeningWidth;
    static constexpr int kHeight = kOpeningHeight;
    System &_sys;
    GameTarget _target;
    audio::Mixer *_mixer = nullptr; // while the parks play, if the sound's on
    GameOptions _options;
    std::map<std::pair<std::string, std::string>, SavedGame> _kept; // by player and world: this run's parks left
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a TpwEngine to run one.
 */
class TpwMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "tpw"; }
    const char *name() const override { return "Theme Park World"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), detectionTable(), dir);
        return found.empty() ? detectFromTable(id(), fallbackTable(), dir) : found;
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return tpw::planImport(source);
    }

    // Made for Theme Park World too, which isn't recognised yet.
    bool runsSeveralGames() const override { return true; }

    // The install's own program; an import copies it (games.cpp).
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return findGame(gameId) ? std::vector<std::string>{"Game.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        const GameInfo *game = findGame(gameId);
        if (!game)
            return title;
        title.name = game->name;
        for (const DetectedGame &found : detectFromTable(id(), detectionTable(), dir))
            if (found.gameId == gameId)
                title.language = "English";
        return title;
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return tpw::verifyGameFiles(gameId, dir);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (!findGame(gameId))
            return caps;
        // The game has no controls of its own to set (options.md).
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.actionBindings = true;
        caps.resume = true;
        // Everything runs by getMillis, and the park lets go of what's held as it pauses.
        caps.manualPause = true;
        caps.fpsRestriction = "Every screen waits 40 ms after each frame, so the game runs at 25 frames a second "
                              "at most, its animations' rate; a shared cap wouldn't change it.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return findGame(gameId) ? parkActions() : std::vector<InputAction>{};
    }

    // The saves Load A Game lists, every player's, by their files' names.
    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        std::vector<SavedGameInfo> out;
        if (!findGame(target.gameId) || target.savePath.empty())
            return out;
        for (const SaveSlot &slot : listSaves(savesFolder(target.savePath), {}))
            out.push_back(
                {slot.file.filename().string(), slot.name + " (" + slot.player + ")", writtenSeconds(slot.file)});
        return out;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<TpwEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::tpw

namespace reluva {

const MetaEngine &tpwMetaEngine() {
    static const tpw::TpwMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
