// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The card games' data viewer, in reluva-viewer: their menus, pictures,
// fonts, sounds, movies and texts (pages.h, and each page's file for its
// keys). Tab goes to the next page, Esc leaves.

#include "common/events.h"
#include "common/settings.h"
#include "common/system.h"
#include "engines/hasbroclassic/pages/pages.h"
#include "engines/viewer.h"

namespace reluva {

namespace {

using hasbroclassic::Page;

class HasbroClassicViewer : public Engine {
public:
    HasbroClassicViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error e = _files.open(_target.path))
            return e;
        if (Error e = _sys.initGraphics(hasbroclassic::kPageW, hasbroclassic::kPageH, PixelFormat::kRGBA32))
            return e;
        _screen.create(hasbroclassic::kPageW, hasbroclassic::kPageH, PixelFormat::kRGBA32);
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
            hasbroclassic::makePages(_screen, _files, audioOut ? &mixer : nullptr);
        size_t current = 0; // the menus, which open() needs
        const auto show = [&] {
            pages[current]->activate(_sys.getMillis());
            _sys.setWindowTitle(pages[current]->title());
        };
        show();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool pressed = ev.type == EventType::kKeyDown;
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (pressed && ev.key == key::kEscape)) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (!pressed)
                    continue;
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
            _sys.updateScreen(_screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
    hasbroclassic::GameFiles _files;
};

class HasbroClassicMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "hasbroclassic"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<HasbroClassicViewer>(system, target);
    }
};

} // namespace

const MetaViewer &hasbroclassicMetaViewer() {
    static const HasbroClassicMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
