// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The New Worlds data viewer, in reluva-viewer: it opens every .cat archive
// in the game folder and shows the missions, models, textures, maps,
// sounds, strings or fonts (see viewers.h for the keys). Tab switches
// between them; Esc leaves. On the missions page F5 plays the intro movie
// and F6 the side's.

#include "common/settings.h"
#include "engines/viewer.h"
#include "engines/newworlds/ui/cursors.h"
#include "engines/newworlds/ui/game_folder.h"
#include "engines/newworlds/render/movie_player.h"
#include "engines/newworlds/formats/paths.h"
#include "engines/newworlds/pages/viewers.h"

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
    NewWorldsViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = newworlds::openArchives(_target.path, _archives))
            return err;
        if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
            return err;
        _screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
        ModelViewer models(_sys, _screen, _archives);
        TextureViewer textures(_sys, _screen, _archives);
        MapViewer maps(_sys, _screen, _archives);
        const std::vector<newworlds::Level> levels = newworlds::readLevels(_target.path);
        maps.setLevels(levels);
        // One mixer for every page, playing for as long as the viewer runs;
        // without an audio device the pages show and don't play.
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
        audio::Mixer *const output = audioOut ? &mixer : nullptr;
        SoundViewer sounds(_sys, _screen, _archives, output, _target.path);
        StringViewer strings(_sys, _screen, _archives);
        FontViewer fonts(_sys, _screen, _archives);
        MissionViewer missions(_sys, _screen, _archives, levels, output, _target.path);
        newworlds::useGameIni(newworlds::findGameIni(_target.path, _target.savePath), missions);
        constexpr int kViewers = 7;
        const size_t counts[kViewers] = {missions.count(), models.count(),  textures.count(), maps.count(),
                                         sounds.count(),   strings.count(), fonts.count()};
        size_t total = 0;
        for (size_t c : counts)
            total += c;
        if (total == 0)
            return Error::fail("No missions, models, textures, maps, sounds, strings or fonts found in " +
                               newworlds::fs::toUtf8(_target.path));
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
        // The game's movies (docs/engines/newworlds/formats/media.md#movies): F5 (the intro) and F6 (the
        // side's movie) on the missions page; a race's movie when its
        // campaign is won there.
        newworlds::MoviePlayer movies(_sys, _screen, output, _target.path);
        activate();
        auto raceMovie = [](char side) {
            return side == 'K' ? "KLIWIN.BIK" : side == 'R' ? "ROMWIN.BIK" : "FEDWIN.BIK";
        };

        bool moviesOn = false;
        // A frame every kFrameMs at most: the loop sleeps for what's left
        // of it after the work, not a fixed time on top.
        constexpr uint64_t kFrameMs = 16;
        uint64_t frameStart = _sys.getMillis();
        int shownW = _screen.w;
        int shownH = _screen.h;
        // The game's own cursors (cursors.h), drawn over each frame where
        // the pointer is, the system's hidden; none over the movies.
        newworlds::GameCursors cursors;
        if (cursors.load(_archives))
            _sys.setMouseCursorVisible(false);
        struct CursorShow {
            System &sys;
            ~CursorShow() { sys.setMouseCursorVisible(true); }
        } cursorShow{_sys};
        _sys.setMouseConfinementAllowed(false);
        int pointerX = -1;
        int pointerY = -1;
        // The screen shown; the display resized to it first if it changed
        // (a mission played at the game's size, the pages at 640 x 480).
        auto present = [&]() -> Error {
            if (_screen.w != shownW || _screen.h != shownH) {
                if (Error err = _sys.initGraphics(_screen.w, _screen.h, PixelFormat::kRGBA32))
                    return err;
                shownW = _screen.w, shownH = _screen.h;
            }
            const bool cursorOn = cursors.loaded() && pointerX >= 0 && !movies.playing();
            if (cursorOn)
                cursors.draw(_screen, pointerX, pointerY,
                             viewer == 0 ? missions.cursorKind() : newworlds::CursorKind::kPoint);
            _sys.updateScreen(_screen);
            if (cursorOn)
                cursors.restore(_screen);
            return Error::success();
        };
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown ||
                    ev.type == EventType::kMouseUp) {
                    const bool outside = newworlds::clampPointer(ev, _screen);
                    pointerX = outside ? -1 : ev.mouseX, pointerY = ev.mouseY;
                    if (outside)
                        _sys.setMouseCursorVisible(true); // (over the bars round the frame)
                    else if (cursors.loaded())
                        _sys.setMouseCursorVisible(false);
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
            movies.update(_sys.getMillis());
            if (moviesOn && !movies.playing())
                activate(); // the page back (the movies ended or were skipped)
            moviesOn = movies.playing();
            if (moviesOn) {
                if (Error err = present())
                    return err;
                _sys.delayMillis(5);
                continue;
            }
            if (viewer == 0) {
                missions.update(_sys.getMillis());
                if (const char won = missions.takeCampaignWon()) {
                    // The race's movie, the page quiet under it (as F5/F6).
                    missions.deactivate();
                    moviesOn = movies.play({raceMovie(won)}) > 0;
                    if (!moviesOn)
                        activate();
                }
            } else if (viewer == 1)
                models.update(_sys.getMillis());
            else if (viewer == 3)
                maps.update(_sys.getMillis());
            else if (viewer == 4)
                sounds.update(_sys.getMillis());
            if (Error err = present())
                return err;
            const uint64_t spent = _sys.getMillis() - frameStart;
            _sys.delayMillis(uint32_t(spent < kFrameMs ? kFrameMs - spent : 1));
            frameStart = _sys.getMillis();
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
    newworlds::Archives _archives;
};

class NewWorldsMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "newworlds"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<NewWorldsViewer>(system, target);
    }
};

} // namespace

const MetaViewer &newWorldsMetaViewer() {
    static const NewWorldsMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
