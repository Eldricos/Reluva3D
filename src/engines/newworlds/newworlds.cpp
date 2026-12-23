// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: New Worlds engine (clean-room reimplementation).
//
// Everything in this engine must come from the game's data files, observed
// behaviour of the original, or documented reverse engineering of a legally
// owned copy. Never from leaked source code. See CONTRIBUTING.md.
//
// The game starts as the original does: its movies, then its front end
// (front_end.h: the main menu, Single Player Campaign, Game Options), which
// runs the missions. What the engine reads is shown by its data viewer
// (pages/), in reluva-viewer.

#include "common/settings.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/newworlds/cursors.h"
#include "engines/newworlds/front_end.h"
#include "engines/newworlds/game_folder.h"
#include "engines/newworlds/movie_player.h"
#include "engines/newworlds/viewers.h"

#include <algorithm>
#include <memory>

namespace reluva {

namespace {

using newworlds::CatArchive;
using newworlds::MissionViewer;

// Detection table. Built with `reluva --hash`: each entry needs the size and
// the MD5 of the first kDetectionHashBytes bytes.
//
// Detection keys on glblgame.cat: patches tend to replace the executable but
// not the large archives, so the executable is only required to exist.
const std::vector<GameVariant> kVariants = {
    {"newworlds",
     "Star Trek: New Worlds",
     "en",
     "windows",
     {{"glblgame.cat", "9b5c322aef388f8e58e72b81bd9a91ad", 6883984}, {"STNW.exe", "", -1}}},
};

constexpr int kScreenW = 640;
constexpr int kScreenH = 480;

class NewWorldsEngine : public Engine {
public:
    NewWorldsEngine(System& system, GameTarget target) : sys_(system), target_(std::move(target)) {}

    Error run() override {
        if (Error err = newworlds::openArchives(target_.path, archives_))
            return err;
        const std::vector<newworlds::Level> levels = newworlds::readLevels(target_.path);
        // One mixer for the whole game, playing for as long as the engine
        // runs; without an audio device the game shows and doesn't play.
        audio::Mixer mixer(sys_.audioRate());
        mixer.setMasterVolume(settings::volume(target_.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(sys_, mixer);
        struct AudioStop {
            System& sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{sys_, audioOut};
        audio::Mixer* const output = audioOut ? &mixer : nullptr;
        // The front end, from the exe's own art: the game can't start
        // without it.
        newworlds::FrontEnd front(screen_, archives_, target_.path, output);
        if (!front.ready())
            return Error::fail("Star Trek: New Worlds can't start: " + front.why() + ".");
        if (Error err = sys_.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
            return err;
        screen_.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
        MissionViewer missions(sys_, screen_, archives_, levels, output, target_.path);
        newworlds::useGameIni(target_.path, missions);
        // What is up: the front end, or a mission run it started.
        enum class Mode { Front, Run };
        Mode mode = Mode::Front;
        // The game's movies (install.md#movies): the logos and the intro at
        // launch; a race's movie when its campaign is won.
        newworlds::MoviePlayer movies(sys_, screen_, output, target_.path);
        // The options' volumes, for the session (the music's is the
        // missions' own, under the movies' sound).
        auto applyVolumes = [&] {
            mixer.setTypeVolume(audio::SoundType::kEffects, front.effectsVolume() * audio::kMaxVolume / 127);
            mixer.setTypeVolume(audio::SoundType::kSpeech, front.voiceVolume() * audio::kMaxVolume / 127);
            missions.setMusicVolume(front.musicVolume());
        };
        applyVolumes();
        // What the screen shows when a movie ends: the front end, with its
        // fanfare after the intro or a race's movie, as the launcher comes
        // up again.
        bool fanfare = true;
        auto showAgain = [&] {
            if (mode == Mode::Front) {
                front.activate(fanfare);
                fanfare = false;
            }
        };
        movies.play({"LOGOS.BIK", "STNW.BIK"});
        if (!movies.playing())
            showAgain();
        auto raceMovie = [](char side) {
            return side == 'K' ? "KLIWIN.BIK" : side == 'R' ? "ROMWIN.BIK" : "FEDWIN.BIK";
        };

        bool moviesOn = movies.playing();
        // A frame every kFrameMs at most: the loop sleeps for what's left
        // of it after the work, not a fixed time on top.
        constexpr uint64_t kFrameMs = 16;
        uint64_t frameStart = sys_.getMillis();
        int shownW = screen_.w, shownH = screen_.h;
        // The game's own cursors (cursors.h), drawn over each frame where
        // the pointer is, the system's hidden; none over the movies.
        newworlds::GameCursors cursors;
        if (cursors.load(archives_))
            sys_.setMouseCursorVisible(false);
        struct CursorShow {
            System& sys;
            ~CursorShow() {
                sys.setMouseCursorVisible(true);
                sys.setMouseConfinementAllowed(true);
            }
        } cursorShow{sys_};
        int pointerX = -1, pointerY = -1;
        // The screen shown; the display resized to it first if it changed
        // (a mission played at the game's size, the menu at 640 x 480).
        auto present = [&]() -> Error {
            if (screen_.w != shownW || screen_.h != shownH) {
                if (Error err = sys_.initGraphics(screen_.w, screen_.h, PixelFormat::kRGBA32))
                    return err;
                shownW = screen_.w, shownH = screen_.h;
            }
            const bool cursorOn = cursors.loaded() && pointerX >= 0 && !movies.playing();
            if (cursorOn)
                cursors.draw(screen_, pointerX, pointerY,
                             mode == Mode::Run ? missions.cursorKind() : newworlds::CursorKind::Point);
            sys_.updateScreen(screen_);
            // (In a mission the pointer kept to the game's screen, as the
            // game's ClipCursor while it's active, 0x56086a, as far as the
            // player's display settings confine it; free over the movies
            // and the menu.)
            sys_.setMouseConfinementAllowed(mode == Mode::Run && !movies.playing());
            if (cursorOn)
                cursors.restore(screen_);
            return Error::success();
        };
        while (true) {
            Event ev;
            while (sys_.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown ||
                    ev.type == EventType::kMouseUp) {
                    const bool outside = newworlds::clampPointer(ev, screen_);
                    pointerX = outside ? -1 : ev.mouseX, pointerY = ev.mouseY;
                    if (outside)
                        sys_.setMouseCursorVisible(true); // (over the bars round the frame)
                    else if (cursors.loaded())
                        sys_.setMouseCursorVisible(false);
                }

                if (movies.playing()) {
                    movies.handleEvent(ev);
                    continue;
                }
                if (mode == Mode::Front) {
                    front.handleEvent(ev);
                    continue;
                }
                missions.handleEvent(ev);
            }
            movies.update(sys_.getMillis());
            if (moviesOn && !movies.playing())
                showAgain(); // the front end back (the movies ended or were skipped)
            moviesOn = movies.playing();
            if (moviesOn) {
                if (Error err = present())
                    return err;
                sys_.delayMillis(5);
                continue;
            }
            if (mode == Mode::Front) {
                front.update(sys_.getMillis());
                int w = 0, h = 0;
                if (front.takeResolution(w, h))
                    missions.setPlayResolution(w, h);
                applyVolumes();
                switch (front.take()) {
                case newworlds::FrontEnd::Action::Play:
                    if (missions.startRun(front.level(), front.side(), front.cadet()))
                        mode = Mode::Run;
                    else
                        front.activate(false);
                    break;
                case newworlds::FrontEnd::Action::Movie: moviesOn = movies.play({"STNW.BIK"}) > 0; break;
                case newworlds::FrontEnd::Action::Quit: return Error::success();
                case newworlds::FrontEnd::Action::None: break;
                }
            } else {
                missions.update(sys_.getMillis());
                if (const char won = missions.takeCampaignWon()) {
                    // The race's movie, the mission quiet under it; the
                    // front end then.
                    missions.deactivate();
                    mode = Mode::Front, fanfare = true;
                    moviesOn = movies.play({raceMovie(won)}) > 0;
                    if (!moviesOn)
                        showAgain();
                } else if (!missions.inRun()) { // back to the main menu
                    missions.deactivate();
                    mode = Mode::Front;
                    front.activate(true);
                }
            }
            if (Error err = present())
                return err;
            const uint64_t spent = sys_.getMillis() - frameStart;
            sys_.delayMillis(uint32_t(spent < kFrameMs ? kFrameMs - spent : 1));
            frameStart = sys_.getMillis();
        }
    }

private:
    System& sys_;
    GameTarget target_;
    Surface screen_;
    newworlds::Archives archives_;
};

class NewWorldsMetaEngine : public MetaEngine {
public:
    const char* id() const override { return "newworlds"; }
    const char* name() const override { return "New Worlds"; }

    GameTitleInfo titleInfo(const std::string& gameId, const std::filesystem::path& /*dir*/) const override {
        return gameId == "newworlds" ? GameTitleInfo{"Star Trek: New Worlds", "", "", ""} : GameTitleInfo{};
    }

    std::vector<std::string> iconCandidates(const std::string& gameId) const override {
        return gameId == "newworlds" ? std::vector<std::string>{"STNW.exe"} : std::vector<std::string>{};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path& dir) const override {
        return detectFromTable(id(), kVariants, dir);
    }

    // docs/engines/newworlds/install.md
    std::vector<GameDocument> documents(const std::string& /*gameId*/) const override {
        return {{"Readme.txt", "Readme", ""}};
    }

    // The release's files, and each .cat archive the game opens
    // (docs/engines/newworlds/install.md), as far as its directory.
    Error verifyGameFiles(const std::string& gameId, const std::filesystem::path& dir) const override {
        auto checks = releaseChecks(kVariants, gameId, dir);
        for (auto& check : filesIn(dir, "", {".cat"}, opensTest<CatArchive>()))
            checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    GameplayCapabilities gameplayCapabilities(const std::string& /*gameId*/) const override {
        GameplayCapabilities caps;
        caps.resumeRestriction = "Star Trek: New Worlds can't be played yet; reluva-viewer shows its data.";
        caps.pauseRestriction = caps.resumeRestriction;
        caps.fpsRestriction = caps.resumeRestriction;
        return caps;
    }

    std::unique_ptr<Engine> create(System& system, const GameTarget& target) const override {
        return std::make_unique<NewWorldsEngine>(system, target);
    }
};

} // namespace

const MetaEngine& newWorldsMetaEngine() {
    static const NewWorldsMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
