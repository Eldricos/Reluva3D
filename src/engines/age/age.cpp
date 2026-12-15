// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Angel Game Engine: Angel Studios' games, starting with Midtown Madness 2.
// The game opens on its own menus and races (ui/screen.h); its data viewer
// (pages/) is in reluva-viewer.
//
// Sources: the file formats are worked out from the game's own data, and
// its behaviour from public footage (docs/engines/age/). The program is
// encrypted by its copy protection, so nothing comes from it. See
// CONTRIBUTING.md: never use leaked or unlicensed code.

#include "audio/mixer.h"
#include "common/content_code.h"
#include "common/content_fingerprint.h"
#include "common/log.h"
#include "common/settings.h"
#include "engines/age/filesystem.h"
#include "engines/age/game/options.h"
#include "engines/age/games.h"
#include "engines/age/ui/screen.h"
#include "engines/engine.h"
#include "video/movie.h"

#include <algorithm>
#include <cctype>

#include <memory>

namespace reluva {

namespace {

using namespace age;

// The launcher's setting (GameOption) for a host to let in only players with its files.
constexpr const char *kSameFilesOption = "same_files";

// The game folder's file of that name, in any letter case; empty if none.
std::filesystem::path findInFolder(const std::filesystem::path &dir, const std::string &name) {
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
        std::string file = entry.path().filename().string();
        std::transform(file.begin(), file.end(), file.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (file == name && entry.is_regular_file(ec))
            return entry.path();
    }
    return {};
}

class AgeEngine : public Engine {
public:
    AgeEngine(System &system, GameTarget target, const GameInfo &game)
        : _sys(system), _target(std::move(target)), _game(game) {}

    Error run() override {
        std::vector<std::string> warnings;
        ScriptFolders scripts;
        if (_target.content) {
            std::vector<std::string> printed;
            if (Error err = runContentScripts(*_target.content, _target.path, _target.savePath,
                                              _target.savePath / "cache", scripts, printed))
                return err;
            for (const std::string &line : printed)
                log::warning("Mod script, %s", line.c_str());
        }
        if (Error err = _target.content ? mountContentGame(_files, _target.path, *_target.content, warnings, scripts)
                                        : mountGame(_files, _target.path, warnings))
            return err;
        if (_target.content)
            startOptionsFrom(_target.savePath, _target.gameSavePath);
        if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
            return err;
        _screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);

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

        // The opening movie (Indeo 5), as the game opens; a key or click
        // skips it. Where it can't be played the splash picture stands in,
        // as the game's own "No Movie" shortcut leaves it out.
        bool opening = false;
        if (const auto movie = findInFolder(_target.path, "logos.avi"); !movie.empty()) {
            bool quit = false;
            opening = !video::playMovie(_sys, audioOut ? &mixer : nullptr, movie, quit);
            if (quit)
                return Error::success();
            if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
                return err;
        }

        ScreenContext ctx{_sys, _screen, _files, _game, warnings, audioOut ? &mixer : nullptr, _target.savePath};
        ctx.openingPlayed = opening;
        ctx.contentFingerprint = [this] { return fingerprint(); };
        const auto same = _target.settings.find(kSameFilesOption);
        ctx.sameContentOnly = same != _target.settings.end() && same->second == "1";
        std::vector<std::unique_ptr<Page>> pages;
        pages.push_back(std::make_unique<RaceScreen>(ctx));
        return runPages(_sys, _screen, pages, false);
    }

private:
    // What the game plays (P6.3): the profile's layers, mods, choices and
    // approved code, or without one its official layers; empty, and said,
    // if it can't be worked out.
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

    System &_sys;
    GameTarget _target;
    const GameInfo &_game;
    SearchSet _files;
    Surface _screen;
};

class AgeMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "age"; }
    const char *name() const override { return "Angel Game Engine"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), detectionTable(), dir);
        return found.empty() ? detectFromTable(id(), fallbackTable(), dir) : found;
    }

    // Mods are folders read as the game reads its own; it has no mods of its own to switch between.
    ContentSupport contentSupport() const override { return {true, false}; }
    // A mod may have a script (P6.8), once the player has agreed.
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentScriptCapability);
        return game;
    }
    Error reviewContentCode(const GameTarget & /*target*/, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = reviewContentScripts(session, scriptLimits().scriptBytes, review))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return scriptLimits(); }

    std::vector<GameOption> options(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != "mm2")
            return {};
        return {{kSameFilesOption,
                 "Network play: only players with the same files",
                 "Hosting, let in only players whose copies of Reluva play the same files: the same\n"
                 "release, the same mods in the same order, the same choices and the same code. Off,\n"
                 "anyone is let in, and both sides are told when the files differ.",
                 false,
                 {}}};
    }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return age::officialFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        if (target.gameId != "mm2")
            return std::nullopt;
        return mm2ContentLayout();
    }

    std::vector<ContentAddOn> addOnsIn(const GameTarget &target) const override {
        std::vector<ContentAddOn> out;
        for (const auto &archive : addOnArchivesIn(target.path))
            out.push_back({archive.filename().string(), {archive}});
        return out;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        const GameInfo *game = findGame(target.gameId);
        if (!game)
            game = &games().front();
        return std::make_unique<AgeEngine>(system, target, *game);
    }
};

} // namespace

const MetaEngine &ageMetaEngine() {
    static const AgeMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
