// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phantom of the Knight's data viewer, in reluva-viewer: the rooms,
// objects, sounds and text (pages.h, and each page's file for its keys).
// Tab goes to the next page, Esc leaves.

#include "common/settings.h"
#include "engines/terraglyph/pages/pages.h"
#include "engines/viewer.h"

namespace reluva {

namespace {

using terraglyph::Page;

class PhantomViewer : public Engine {
public:
    PhantomViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _data.open(_target.path))
            return err;
        if (Error err = _sys.initGraphics(terraglyph::kPageW, terraglyph::kPageH, PixelFormat::kRGBA32))
            return err;
        _screen.create(terraglyph::kPageW, terraglyph::kPageH, PixelFormat::kRGBA32);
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

        std::vector<std::unique_ptr<Page>> pages = terraglyph::makePages(_screen, _data, audioOut ? &mixer : nullptr);
        size_t current = 0;
        const auto show = [&] {
            pages[current]->activate(_sys.getMillis());
            _sys.setWindowTitle(pages[current]->title());
        };
        show();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (ev.type != EventType::kKeyDown)
                    continue;
                if (ev.key == key::kEscape) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (ev.key == key::kTab) {
                    pages[current]->deactivate();
                    // The rooms' page always has some, as open() needs the art file.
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
            _sys.updateScreen(_screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
    terraglyph::GameData _data;
};

class PhantomMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "terraglyph"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<PhantomViewer>(system, target);
    }
};

} // namespace

const MetaViewer &terraglyphMetaViewer() {
    static const PhantomMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
