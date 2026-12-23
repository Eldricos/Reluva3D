// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's data viewer, in reluva-viewer: the scenes, films, pictures,
// sounds and scripts (pages.h, and each page's file for its keys). Tab
// goes to the next page, Esc leaves.

#include "common/settings.h"
#include "engines/scoobydoo/game/progress.h"
#include "engines/scoobydoo/pages/pages.h"
#include "engines/viewer.h"

namespace reluva {

namespace {

using scoobydoo::Page;

class ScoobyViewer : public Engine {
public:
    ScoobyViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _data.open(_target.path))
            return err;
        if (Error err = _sys.initGraphics(scoobydoo::kPageW, scoobydoo::kPageH, PixelFormat::kRGBA32))
            return err;
        _screen.create(scoobydoo::kPageW, scoobydoo::kPageH, PixelFormat::kRGBA32);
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

        // The hosted game's saves, so that a player made in one plays on in the other.
        const std::filesystem::path saves =
            _target.savePath.empty() ? std::filesystem::path() : scoobydoo::saveFolder(_target.savePath);
        std::vector<std::unique_ptr<Page>> pages =
            scoobydoo::makePages(_screen, _data, audioOut ? &mixer : nullptr, saves);
        size_t current = 0;
        // The scripts' page always has some, as open() needs them.
        while (current + 1 < pages.size() && pages[current]->count() == 0)
            ++current;
        const auto show = [&] {
            pages[current]->activate(_sys.getMillis());
            _sys.setWindowTitle(pages[current]->title());
        };
        show();
        const Cursor *pointer = nullptr; // the cursor the system shows
        struct PointerReset {
            System &sys;
            ~PointerReset() { sys.setMouseCursor(nullptr); }
        } pointerReset{_sys};

        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) {
                    pages[current]->handleClick(ev.mouseX, ev.mouseY, _sys.getMillis());
                    _sys.setWindowTitle(pages[current]->title());
                    continue;
                }
                if (ev.type == EventType::kMouseUp && ev.button == MouseButton::kLeft) {
                    pages[current]->handleRelease(ev.mouseX, ev.mouseY, _sys.getMillis());
                    _sys.setWindowTitle(pages[current]->title());
                    continue;
                }
                if (ev.type == EventType::kMouseMove) {
                    pages[current]->handleMove(ev.mouseX, ev.mouseY);
                    continue;
                }
                if (ev.type != EventType::kKeyDown)
                    continue;
                if (ev.key == key::kEscape) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (ev.key == key::kTab) {
                    pages[current]->deactivate();
                    do
                        current = (current + 1) % pages.size();
                    while (pages[current]->count() == 0);
                    show();
                    continue;
                }
                pages[current]->handleKey(ev.key, _sys.getMillis());
                _sys.setWindowTitle(pages[current]->title());
            }
            pages[current]->update(_sys.getMillis());
            if (const Cursor *c = pages[current]->cursor(_sys.getMillis()); c != pointer) {
                pointer = c;
                _sys.setMouseCursor(c);
            }
            _sys.updateScreen(_screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
    scoobydoo::GameData _data;
};

class ScoobyMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "scoobydoo"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<ScoobyViewer>(system, target);
    }
};

} // namespace

const MetaViewer &scoobydooMetaViewer() {
    static const ScoobyMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
