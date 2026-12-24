// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Starfighter's data viewer, in reluva-viewer (pages.h, and each page's
// file for its keys). Tab goes to the next page, Esc leaves.

#include "common/settings.h"
#include "engines/starfighter/pages/pages.h"
#include "engines/viewer.h"

namespace reluva {

namespace {

using starfighter::Page;

class StarfighterViewer : public Engine {
public:
    StarfighterViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _data.open(_target.path))
            return err;
        if (Error err = _sys.initGraphics(starfighter::kPageW, starfighter::kPageH, PixelFormat::kRGBA32))
            return err;
        _screen.create(starfighter::kPageW, starfighter::kPageH, PixelFormat::kRGBA32);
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
        const std::vector<std::unique_ptr<Page>> pages =
            starfighter::makePages(_screen, _data, audioOut ? &mixer : nullptr);

        size_t current = 0;
        const auto show = [&] {
            // One with nothing in it is passed over; the class files' always has some.
            while (pages[current]->count() == 0)
                current = (current + 1) % pages.size();
            pages[current]->activate(_sys.getMillis());
            _sys.setWindowTitle(pages[current]->title());
        };
        if (_data.filesEnding(".c3po").empty())
            return Error::fail("There's nothing to show in " + _target.path.string());
        show();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool key = ev.type == EventType::kKeyDown;
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (key && ev.key == key::kEscape)) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (key && ev.key == key::kTab) {
                    pages[current]->deactivate();
                    current = (current + 1) % pages.size();
                    show();
                } else if (key) {
                    pages[current]->handleKey(ev.key, _sys.getMillis());
                    _sys.setWindowTitle(pages[current]->title());
                }
            }
            pages[current]->update(_sys.getMillis());
            _sys.updateScreen(_screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
    starfighter::GameData _data;
};

class StarfighterMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "starfighter"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StarfighterViewer>(system, target);
    }
};

} // namespace

const MetaViewer &starfighterMetaViewer() {
    static const StarfighterMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
