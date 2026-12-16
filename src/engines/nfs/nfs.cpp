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

#include "common/content_fingerprint.h"
#include "common/log.h"
#include "engines/engine.h"
#include "engines/nfs/folders.h"
#include "engines/nfs/games.h"
#include "engines/nfs/nfs2se/files.h"
#include "engines/nfs/nfs2se/status_page.h"
#include "engines/nfs/ui/page.h"
#include "engines/nfs/ui/play_page.h"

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
        // A mod profile's folders, over the install for the game itself.
        std::vector<ContentFolderLayer> layers;
        std::vector<std::string> unmet;
        if (Error err = nfs::startContent(_target, layers, &unmet))
            return err;
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        auto makePages = [this, &layers](nfs::GameFolders folders, audio::Mixer *mixer) {
            folders.layers = layers;
            if (_target.content)
                folders.patches = _target.content->approvedPatches();
            std::vector<std::unique_ptr<nfs::Page>> pages;
            const auto same = _target.settings.find("same_files");
            const bool sameOnly = same != _target.settings.end() && same->second == "on";
            if (_game.game == nfs::Game::kNfs3) {
                auto play = nfs::makePlayPage(folders, _target.savePath, mixer, _target.settings);
                play->setContent([this] { return fingerprint(); }, sameOnly);
                pages.push_back(std::move(play));
            } else if (const auto program = nfs::nfs2se::playProgram(folders, glideChosen()); !program.empty()) {
                auto play = nfs::makePlayPage(folders, _target.savePath, mixer, _target.settings, program);
                play->setContent([this] { return fingerprint(); }, sameOnly);
                pages.push_back(std::move(play));
            } else
                pages.push_back(std::make_unique<nfs::nfs2se::StatusPage>(folders));
            return pages;
        };
        return nfs::runPages(_sys, _target, _game, makePages, false);
    }

private:
    // What the game plays (P6.3): the profile's layers, mods, choices and
    // approved code, or without one its official layers; empty, and said,
    // if it can't be worked out. On the exchange's thread: _target isn't
    // changed while the game runs.
    std::string fingerprint() const {
        ContentFingerprint print;
        const Error err = _target.content
                              ? fingerprintContentSession(*_target.content, print)
                              : fingerprintGameContent(_target.engineId, _target.gameId, _target.official, {}, print);
        if (err) {
            log::warning("The game's files can't be compared in network play: %s", err.message.c_str());
            return {};
        }
        return print.digest;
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

    // Mods are folders read over the install; the games have no mods of
    // their own to switch between.
    ContentSupport contentSupport() const override { return {true, false}; }
    // A mod may patch the program (P6.7) and have a script (P6.8), once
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
        if (Error e = nfs::reviewPatches(session, target.path, nfs::cdFolder(target), review);
            e || (e = reviewContentScripts(session, nfs::scriptLimits().scriptBytes, review)))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return nfs::scriptLimits(); }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return nfs::officialFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        if (target.gameId == "nfs2se")
            return nfs::nfs2se::contentLayout();
        if (target.gameId != "nfs3")
            return std::nullopt;
        return nfs::nfs3ContentLayout(target.path);
    }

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
            choice("renderer", "Renderer the game is told of",
                   "The game draws as for a Voodoo 2 (with fog) through Reluva's own THRASH; or as for its "
                   "Direct3D renderer; or its own Voodoo renderer runs on the Glide stand-in. Need for Speed "
                   "II SE: its 3dfx program on Glide, else its software program.",
                   {{"voodoo2", "Voodoo 2"}, {"direct3d", "Direct3D"}, {"glide", "Voodoo on Glide"}}),
            choice("renderscale", "Picture size", "The game's 640x480 drawn at this many times its size on the GPU.",
                   {{"2", "2x"}, {"1", "1x"}, {"3", "3x"}, {"4", "4x"}}),
            choice("texturefilter", "Textures", "Filtered as the game's renderers ask, or point-sampled.",
                   {{"bilinear", "Filtered"}, {"point", "Point-sampled"}}),
            choice("surround", "Dolby Surround",
                   "The game's Dolby Surround mode through a model of a Pro Logic decoder: to a 4.0 or 5.1 "
                   "device, the passive matrix alone, or folded back to stereo for headphones.",
                   {{"off", "Off (stereo as mixed)"},
                    {"prologic", "Pro Logic"},
                    {"passive", "Passive"},
                    {"headphones", "Headphones"}}),
            choice("joystick", "Game controller", "A controller connected when the game starts, offered to it.",
                   {{"on", "Offered to the game"}, {"off", "Left out"}}),
            choice("forcefeedback", "Force feedback", "The game's forces to a wheel's motor or a pad's rumble.",
                   {{"on", "On"}, {"off", "Off"}}),
            choice("network", "Network play", "The game's network play over the machine's network.",
                   {{"on", "On"}, {"off", "Off"}}),
            choice("same_files", "Network play: only players with the same files",
                   "Players with other mods, another order of them or another release of the game are told "
                   "of it; with this on, they're cut off. Only copies of Reluva can tell.",
                   {{"off", "Off"}, {"on", "On"}}),
            choice("positionalupdates", "Positional updates",
                   "Network races with the game's positional updates (for slow links); every player needs the "
                   "same.",
                   {{"off", "Off"}, {"on", "On"}}),
            choice("movielines", "Movies' black lines", "The lines the game leaves black between a movie's.",
                   {{"fill", "Filled in"}, {"keep", "Kept"}}),
        };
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
