// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The New Worlds data viewer, in reluva-viewer: it opens every .cat archive
// in the game folder and shows the missions, models, textures, maps,
// sounds, strings or fonts (see viewers.h for the keys). Tab switches
// between them; Esc leaves. On the missions page F5 plays the intro movie
// and F6 the side's.

#include "common/settings.h"
#include "engines/viewer.h"
#include "engines/newworlds/cursors.h"
#include "engines/newworlds/game_folder.h"
#include "engines/newworlds/movie_player.h"
#include "engines/newworlds/paths.h"
#include "engines/newworlds/viewers.h"

#include <memory>

namespace reluva {

namespace {

using newworlds::FontViewer;
using newworlds::MapViewer;
using newworlds::MissionViewer;
using newworlds::ModelViewer;
using newworlds::SoundViewer;
using newworlds::StringViewer;
using newworlds::TextureViewer;

constexpr int kScreenW = 640;
constexpr int kScreenH = 480;

class NewWorldsViewer : public Engine {
public:
    NewWorldsViewer(System& system, GameTarget target) : sys_(system), target_(std::move(target)) {}

    Error run() override {
        if (Error err = newworlds::openArchives(target_.path, archives_))
            return err;
        if (Error err = sys_.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
            return err;
        screen_.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
        ModelViewer models(sys_, screen_, archives_);
        TextureViewer textures(sys_, screen_, archives_);
        MapViewer maps(sys_, screen_, archives_);
        const std::vector<newworlds::Level> levels = newworlds::readLevels(target_.path);
        maps.setLevels(levels);
        // One mixer for every page, playing for as long as the viewer runs;
        // without an audio device the pages show and don't play.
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
        SoundViewer sounds(sys_, screen_, archives_, output, target_.path);
        StringViewer strings(sys_, screen_, archives_);
        FontViewer fonts(sys_, screen_, archives_);
        MissionViewer missions(sys_, screen_, archives_, levels, output, target_.path);
        newworlds::useGameIni(target_.path, missions);
        constexpr int kViewers = 7;
        const size_t counts[kViewers] = {missions.count(), models.count(),  textures.count(), maps.count(),
                                         sounds.count(),   strings.count(), fonts.count()};
        size_t total = 0;
        for (size_t c : counts)
            total += c;
        if (total == 0)
            return Error::fail("No missions, models, textures, maps, sounds, strings or fonts found in " +
                               newworlds::fs::toUtf8(target_.path));
        // Viewer 0 shows missions, 1 models, 2 textures, 3 maps, 4 sounds, 5 strings, 6 fonts;
        // Tab moves to the next one that has something to show. They draw
        // into the screen, so it must exist before the first activate().
        int viewer = 0;
        while (counts[viewer] == 0)
            viewer = (viewer + 1) % kViewers;
        auto activate = [&] {
            if (viewer == 0)
                missions.activate();
            else if (viewer == 1)
                models.activate();
            else if (viewer == 2)
                textures.activate();
            else if (viewer == 3)
                maps.activate();
            else if (viewer == 4)
                sounds.activate();
            else if (viewer == 5)
                strings.activate();
            else
                fonts.activate();
        };
        // The game's movies (install.md#movies): F5 (the intro) and F6 (the
        // side's movie) on the missions page; a race's movie when its
        // campaign is won there.
        newworlds::MoviePlayer movies(sys_, screen_, output, target_.path);
        activate();
        auto raceMovie = [](char side) {
            return side == 'K' ? "KLIWIN.BIK" : side == 'R' ? "ROMWIN.BIK" : "FEDWIN.BIK";
        };

        bool moviesOn = false;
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
            ~CursorShow() { sys.setMouseCursorVisible(true); }
        } cursorShow{sys_};
        sys_.setMouseConfinementAllowed(false);
        int pointerX = -1, pointerY = -1;
        // The screen shown; the display resized to it first if it changed
        // (a mission played at the game's size, the pages at 640 x 480).
        auto present = [&]() -> Error {
            if (screen_.w != shownW || screen_.h != shownH) {
                if (Error err = sys_.initGraphics(screen_.w, screen_.h, PixelFormat::kRGBA32))
                    return err;
                shownW = screen_.w, shownH = screen_.h;
            }
            const bool cursorOn = cursors.loaded() && pointerX >= 0 && !movies.playing();
            if (cursorOn)
                cursors.draw(screen_, pointerX, pointerY,
                             viewer == 0 ? missions.cursorKind() : newworlds::CursorKind::Point);
            sys_.updateScreen(screen_);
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
                // While the missions page is playing, or a run is under way
                // at any stage, Escape and Tab are the game's.
                const bool game = viewer == 0 && (missions.playing() || missions.inRun());
                if (ev.type == EventType::kKeyDown && ev.key == key::kEscape && !game)
                    return Error::success();
                if (ev.type == EventType::kKeyDown && ev.key == key::kTab && !game) {
                    if (viewer == 0)
                        missions.deactivate();
                    else if (viewer == 4)
                        sounds.deactivate();
                    do
                        viewer = (viewer + 1) % kViewers;
                    while (counts[viewer] == 0);
                    activate();
                    continue;
                }
                if (viewer == 0 && !game && ev.type == EventType::kKeyDown && !ev.repeat &&
                    (ev.key == key::kF1 + 4 || ev.key == key::kF1 + 5)) {
                    // The page stops (its voice clip and music) while the
                    // movie plays; it comes back when the movie ends.
                    missions.deactivate();
                    if (movies.play({ev.key == key::kF1 + 4 ? "STNW.BIK" : raceMovie(missions.side())}) == 0)
                        activate(); // (no movie to play)
                    else
                        moviesOn = true;
                    continue;
                }
                if (viewer == 0)
                    missions.handleEvent(ev);
                else if (viewer == 1)
                    models.handleEvent(ev);
                else if (viewer == 2 && ev.type == EventType::kKeyDown)
                    textures.handleKey(ev.key);
                else if (viewer == 3)
                    maps.handleEvent(ev);
                else if (viewer == 4 && ev.type == EventType::kKeyDown)
                    sounds.handleKey(ev.key);
                else if (viewer == 5 && ev.type == EventType::kKeyDown)
                    strings.handleKey(ev.key);
                else if (viewer == 6 && ev.type == EventType::kKeyDown)
                    fonts.handleKey(ev.key);
            }
            movies.update(sys_.getMillis());
            if (moviesOn && !movies.playing())
                activate(); // the page back (the movies ended or were skipped)
            moviesOn = movies.playing();
            if (moviesOn) {
                if (Error err = present())
                    return err;
                sys_.delayMillis(5);
                continue;
            }
            if (viewer == 0) {
                missions.update(sys_.getMillis());
                if (const char won = missions.takeCampaignWon()) {
                    // The race's movie, the page quiet under it (as F5/F6).
                    missions.deactivate();
                    moviesOn = movies.play({raceMovie(won)}) > 0;
                    if (!moviesOn)
                        activate();
                }
            } else if (viewer == 1)
                models.update(sys_.getMillis());
            else if (viewer == 3)
                maps.update(sys_.getMillis());
            else if (viewer == 4)
                sounds.update(sys_.getMillis());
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

class NewWorldsMetaViewer : public MetaViewer {
public:
    const char* engineId() const override { return "newworlds"; }

    std::unique_ptr<Engine> create(System& system, const GameTarget& target) const override {
        return std::make_unique<NewWorldsViewer>(system, target);
    }
};

} // namespace

const MetaViewer& newWorldsMetaViewer() {
    static const NewWorldsMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
