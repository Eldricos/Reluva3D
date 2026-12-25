// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's data viewer, in reluva-viewer: the places, pictures,
// texts and sounds (each page's file gives its keys). Tab goes to the next
// page, Esc leaves.

#include "common/settings.h"
#include "engines/carmen/pages/pages.h"
#include "engines/viewer.h"

namespace reluva {

namespace {

class CarmenViewer : public Engine {
public:
    CarmenViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        carmen::GameData data;
        if (Error err = data.open(carmen::releases(), _target.path))
            return err;
        if (Error err = _sys.initGraphics(carmen::kPageW, carmen::kPageH, PixelFormat::kRGBA32))
            return err;
        Surface screen;
        screen.create(carmen::kPageW, carmen::kPageH, PixelFormat::kRGBA32);
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool sound = !audio::startMixerOutput(_sys, mixer);
        const auto pages = carmen::makePages(data, sound ? &mixer : nullptr);
        size_t current = 0;
        const auto show = [&] { _sys.setWindowTitle(std::string(carmen::kTitle) + " " + pages[current]->name()); };
        show();
        for (bool running = true; running;) {
            Event event;
            while (running && _sys.pollEvent(event)) {
                if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher ||
                    (event.type == EventType::kKeyDown && event.key == key::kEscape)) {
                    running = false;
                } else if (event.type == EventType::kKeyDown && event.key == key::kTab) {
                    pages[current]->leave();
                    current = (current + 1) % pages.size();
                    show();
                } else if (event.type == EventType::kKeyDown) {
                    pages[current]->handleKey(event.key);
                }
            }
            pages[current]->draw(screen);
            _sys.updateScreen(screen);
            _sys.delayMillis(20);
        }
        if (sound)
            _sys.stopAudio();
        return Error::success();
    }

private:
    System &_sys;
    GameTarget _target;
};

class CarmenMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "carmen"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<CarmenViewer>(system, target);
    }
};

} // namespace

const MetaViewer &carmenMetaViewer() {
    static const CarmenMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
