// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Galaxy Angel's data viewer, in reluva-viewer: its scenes, movies and
// battles, and all that's in its archives (pages.h, with the keys). Tab
// goes to the next page, Esc leaves.

#include "common/settings.h"
#include "engines/ikusa/pages/pages.h"
#include "engines/viewer.h"
#include "graphics/standard_fonts.h"

namespace reluva {

namespace {

using ikusa::galaxyangel::kPageH;
using ikusa::galaxyangel::kPageW;
using ikusa::galaxyangel::Page;

class IkusaViewer : public Engine {
public:
    IkusaViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error e = _data.open(_target.path))
            return e;
        if (Error e = ttf::loadStandardFont(ttf::StandardFont::kMsGothic, _font))
            return e;
        if (Error e = _sys.initGraphics(kPageW, kPageH, PixelFormat::kRGBA32))
            return e;
        _screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, !audio::startMixerOutput(_sys, mixer)};

        const std::vector<std::unique_ptr<Page>> pages =
            ikusa::galaxyangel::makePages(_screen, _font, _data, audioStop.on ? &mixer : nullptr);
        size_t current = 0;
        pages[current]->activate(_sys.getMillis());
        _sys.setWindowTitle(pages[current]->title());
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (ev.type != EventType::kKeyDown)
                    continue;
                if (ev.key == key::kTab) {
                    pages[current]->deactivate();
                    current = (current + 1) % pages.size();
                    pages[current]->activate(_sys.getMillis());
                } else {
                    pages[current]->handleKey(ev.key, _sys.getMillis());
                }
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
    ttf::Font _font;
    ikusa::galaxyangel::GameData _data;
};

class IkusaMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "ikusa"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<IkusaViewer>(system, target);
    }
};

} // namespace

const MetaViewer &ikusaMetaViewer() {
    static const IkusaMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
