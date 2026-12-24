// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Starfleet Academy's data viewer, in reluva-viewer (pages.h, and each
// page's file for its keys). Tab goes to the next page, Esc leaves.

#include "common/events.h"
#include "common/settings.h"
#include "engines/stacademy/pages/pages.h"
#include "engines/viewer.h"

namespace reluva {

namespace {

using stacademy::Page;

class AcademyViewer : public Engine {
public:
    AcademyViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        stacademy::GameFiles files;
        if (Error e = files.open(_target.path))
            return e;
        if (Error e = _sys.initGraphics(stacademy::kPageW, stacademy::kPageH, PixelFormat::kRGBA32))
            return e;
        Surface screen;
        screen.create(stacademy::kPageW, stacademy::kPageH, PixelFormat::kRGBA32);
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        const Error result = show(screen, stacademy::makePages(screen, files, audioOut ? &mixer : nullptr));
        if (audioOut)
            _sys.stopAudio();
        return result;
    }

private:
    Error show(Surface &screen, const std::vector<std::unique_ptr<Page>> &pages) {
        size_t current = 0;
        while (pages[current]->count() == 0)
            if (++current == pages.size())
                return Error::fail("the game's archives have nothing to show");
        const auto activate = [&] {
            pages[current]->activate(_sys.getMillis());
            _sys.setWindowTitle(pages[current]->title());
        };
        activate();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool leaves = ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape);
                if (leaves) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (ev.type != EventType::kKeyDown)
                    continue;
                if (ev.key == key::kTab) {
                    pages[current]->deactivate();
                    do
                        current = (current + 1) % pages.size();
                    while (pages[current]->count() == 0);
                    activate();
                    continue;
                }
                pages[current]->handleKey(ev.key, _sys.getMillis());
                _sys.setWindowTitle(pages[current]->title());
            }
            pages[current]->update(_sys.getMillis());
            _sys.updateScreen(screen);
            _sys.delayMillis(10);
        }
    }

    System &_sys;
    GameTarget _target;
};

class AcademyMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "stacademy"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<AcademyViewer>(system, target);
    }
};

} // namespace

const MetaViewer &stacademyMetaViewer() {
    static const AcademyMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
