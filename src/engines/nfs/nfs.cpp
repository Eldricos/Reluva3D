// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Need for Speed engine: Need for Speed III: Hot Pursuit and Need for
// Speed II SE (docs/engines/nfs/README.md).
//
// Everything in this engine must come from the game's data files, observed
// behaviour of the original, public format documentation, or documented
// reverse engineering of a legally owned copy. Never from leaked source
// code. See CONTRIBUTING.md.
//
// Each game is its retail program run in the x86 interpreter (host/):
// NFS III's nfs3.exe, NFS II SE's nfs2sen.exe or (renderer=glide) its 3dfx
// nfs2sea.exe, from the install or the CD, shown in the window by the Play
// page (ui/play_page.h). Without either NFS II SE shows what was found of
// it instead (nfs2se/status_page.h). The data viewer is reluva-viewer's
// (pages/viewer.cpp).

#include "common/config.h"
#include "common/verify.h"
#include "common/native_binding_sync.h"
#include "engines/engine.h"
#include "engines/nfs/folders.h"
#include "engines/nfs/formats/viv.h"
#include "engines/nfs/games.h"
#include "engines/nfs/nfs3/controls.h"
#include "engines/nfs/nfs2se/files.h"
#include "engines/nfs/nfs2se/status_page.h"
#include "engines/nfs/ui/page.h"
#include "engines/nfs/ui/play_page.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace reluva {

namespace {

using nfs::GameInfo;

class NfsEngine : public Engine {
public:
    NfsEngine(System &system, GameTarget target, const GameInfo &game)
        : _sys(system), _target(std::move(target)), _game(game) {}

    Error run() override {
        // The retail executable runs independently of the frontend event pump.
        // Do not suspend only the frontend while its virtual machine continues.
        struct PausePolicy {
            System &sys;
            ~PausePolicy() { sys.setFocusPauseAllowed(true); }
        } pausePolicy{_sys};
        _sys.setFocusPauseAllowed(false);
        auto settings = _target.settings;
        bool blocked = false;
        auto makePages = [&](const nfs::GameFolders &folders, audio::Mixer *mixer) {
            std::vector<std::unique_ptr<nfs::Page>> pages;
            if (_game.game == nfs::Game::kNfs3) {
                synchronizeKeys(folders.install, true, blocked, settings);
                pages.push_back(nfs::makePlayPage(folders, _target.savePath, mixer, settings));
            } else if (const auto program = nfs::nfs2se::playProgram(folders, glideChosen()); !program.empty())
                pages.push_back(nfs::makePlayPage(folders, _target.savePath, mixer, _target.settings, program));
            else
                pages.push_back(std::make_unique<nfs::nfs2se::StatusPage>(folders));
            return pages;
        };
        const Error err = nfs::runPages(_sys, _target, _game, makePages, false);
        if (!err && _game.game == nfs::Game::kNfs3)
            synchronizeKeys(nfs::findFolders(_target.path, _target.settings, _game.executable).install, false, blocked,
                            settings);
        return err;
    }

private:
    // Two-way synchronization of NFS III's keys with its config.dat, opted
    // into per target: as play starts, then once it's over. Entering, the
    // keys both sides then hold leave `settings`: they're the game's.
    void synchronizeKeys(const std::filesystem::path &install, bool entering, bool &blocked,
                         std::map<std::string, std::string> &settings) const {
        if (blocked || !_target.bindingConfig || _target.savePath.empty() ||
            _target.bindingConfig->get(_target.target, "native_binding_sync") != "1")
            return;
        const auto actions = nfs::nfs3::keyboardActions();
        Config &config = *_target.bindingConfig;
        input::ConfigBindingAdapter launcher(config, _target.target, actions);
        nfs::nfs3::KeyBindingAdapter native(install, _target.savePath / "game");
        native.preferBindings(launcher.readBindings());
        if (!input::synchronizeNativeBindings(config, _target.target, actions, native, entering, blocked) || !entering)
            return;
        settings = config.settingsFor(_target.target);
        std::set<std::string> invalid;
        input::useAcknowledgedNativeBindings(settings, launcher.readBaseline(invalid), native.readBindings());
    }

    // reluva.ini's renderer=glide: for NFS II SE, its 3dfx program.
    bool glideChosen() const {
        const auto it = _target.settings.find("renderer");
        return it != _target.settings.end() && it->second == "glide";
    }

    System &_sys;
    GameTarget _target;
    const GameInfo &_game;
};

class NfsMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "nfs"; }
    const char *name() const override { return "Need for Speed"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId == "nfs3")
            return {"nfs3.exe"};
        if (gameId == "nfs2se")
            return {"nfs2sen.exe", "nfs2sea.exe"};
        return {};
    }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), nfs::detectionTable(), dir);
        if (found.empty())
            found = detectFromTable(id(), nfs::fallbackTable(), dir);
        // NFS II SE's CD has both its programs, which the fallback table
        // knows it by: one game found, not two.
        for (size_t i = 1; i < found.size(); ++i)
            if (found[i].gameId == found[i - 1].gameId)
                found.erase(found.begin() + static_cast<std::ptrdiff_t>(i--));
        return found;
    }

    // NFS III's one known release is the Classics re-release: that is its version.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId == "nfs2se")
            return {"Need for Speed II SE", "", "", ""};
        if (gameId != "nfs3")
            return {};
        const auto known = detectFromTable(id(), nfs::detectionTable(), dir);
        const bool classics =
            std::any_of(known.begin(), known.end(), [](const DetectedGame &g) { return g.gameId == "nfs3"; });
        return {"Need for Speed III: Hot Pursuit", "", classics ? "Classics" : "", ""};
    }

    // The release's files, and every .viv archive in the install's game
    // data (the cars', the front end's); the tracks NFS II SE leaves on its
    // CD aren't asked for.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        auto checks = releaseChecks(nfs::detectionTable(), nfs::fallbackTable(), gameId, dir);
        for (auto &check : filesIn(dir, "GameData", {".viv"}, archiveTest<nfs::VivArchive>(), true))
            checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    // The settings the game reads (ui/play_page.cpp, makePlayPage), for
    // every NFS game and each: the first choice of each is what the
    // engine does when it's set nowhere. The others (cdpath, serial, modem, broadcast,
    // wheelpedals, glidedll, glideboard) name things of the machine's, and
    // are set in reluva.ini.
    std::vector<GameOption> engineOptions() const override {
        auto choice = [](const char *key, const char *label, const char *tooltip,
                         std::vector<std::pair<std::string, std::string>> choices) {
            GameOption o;
            o.key = key;
            o.label = label;
            o.tooltip = tooltip;
            o.choices = std::move(choices);
            return o;
        };
        return {
            choice("renderer", "Renderer the Game Is Told Of",
                   "The game draws as for a Voodoo 2 (with fog) through Reluva's own THRASH; or as for its "
                   "Direct3D renderer; or its own Voodoo renderer runs on the Glide stand-in. Need for Speed "
                   "II SE: its 3dfx program on Glide, else its software program.",
                   {{"voodoo2", "Voodoo 2"}, {"direct3d", "Direct3D"}, {"glide", "Voodoo on Glide"}}),
            choice("renderscale", "Picture Size", "The game's 640x480 drawn at this many times its size on the GPU.",
                   {{"2", "2x"}, {"1", "1x"}, {"3", "3x"}, {"4", "4x"}}),
            choice("texturefilter", "Textures", "Filtered as the game's renderers ask, or point-sampled.",
                   {{"bilinear", "Filtered"}, {"point", "Point-Sampled"}}),
            choice("surround", "Dolby Surround",
                   "The game's Dolby Surround mode through a model of a Pro Logic decoder: to a 4.0 or 5.1 "
                   "device, the passive matrix alone, or folded back to stereo for headphones.",
                   {{"off", "Off (Stereo as Mixed)"},
                    {"prologic", "Pro Logic"},
                    {"passive", "Passive"},
                    {"headphones", "Headphones"}}),
            choice("joystick", "Game Controller", "A controller connected when the game starts, offered to it.",
                   {{"on", "Offered to the Game"}, {"off", "Left Out"}}),
            choice("forcefeedback", "Force Feedback", "The game's forces to a wheel's motor or a pad's rumble.",
                   {{"on", "On"}, {"off", "Off"}}),
            choice("network", "Network Play",
                   "The game's network play over the machine's network. Turn off for local pause.",
                   {{"on", "On"}, {"off", "Off"}}),
            choice("positionalupdates", "Positional Updates",
                   "Network races with the game's positional updates (for slow links); every player needs the "
                   "same.",
                   {{"off", "Off"}, {"on", "On"}}),
            choice("movielines", "Movies' Black Lines", "The lines the game leaves black between a movie's.",
                   {{"fill", "Filled In"}, {"keep", "Kept"}}),
        };
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "nfs2se" || gameId == "nfs3";
        caps.drivingControls = caps.actionBindings;
        caps.manualPause = caps.actionBindings;
        if (caps.actionBindings) {
            caps.joystickEventMode = JoystickEventMode::kRaw;
            // NFS III's keys are in config.dat (nfs3/controls.h); NFS II SE's
            // file isn't recorded well enough to write.
            if (gameId == "nfs3") {
                caps.nativeControls = NativeControls::kSynced;
            } else {
                caps.nativeControls = NativeControls::kLimited;
                caps.nativeControlsNotice = "Its Controls menu sets its keyboard keys and gives its actions to the "
                                            "controller set up here; set those there.";
            }
        }
        caps.resumeRestriction = "The game has no saved games to load.";
        caps.fpsRestriction = "NFS uses its original game timing; a frontend cap can delay input and queued rendering.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        if (!gameplayCapabilities(gameId).actionBindings)
            return {};
        auto actions = nfs::PlayPage::inputActions();
        if (gameId == "nfs3")
            for (auto &action : nfs::nfs3::keyboardActions())
                actions.push_back(std::move(action));
        return actions;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        const GameInfo *game = nfs::findGame(target.gameId);
        if (!game)
            game = &nfs::games().front();
        return std::make_unique<NfsEngine>(system, target, *game);
    }
};

} // namespace

const MetaEngine &nfsMetaEngine() {
    static const NfsMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
